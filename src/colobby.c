/* co-op lobby and the connection between two WicFix */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wicfix.h"
#include "mapstart.h"
#include "coop.h"
#include "ui.h"
#include "net.h"
#include "share.h"
#include "mission.h"
#pragma comment(lib, "ws2_32.lib")

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#ifndef LOBBY_PORT
#define LOBBY_PORT 48020
#define FIND_PORT  48021                     /* UDP */
#endif
#define MAGIC      0x4F434657u               /* "WFCO" */
#define PROTO      3
#define TITLELEN   40
#define NAMELEN    24
#define VERLEN     24
#define SILENCE    15000                     /* ms without a message: the other one is gone */
#ifdef LOBBY_TEST
#define LISTEN_AT  htonl(INADDR_LOOPBACK)
#else
#define LISTEN_AT  INADDR_ANY
#endif

const char *Wf_Version(void);
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...);
extern char g_ini[];

/* messages */
#pragma pack(push, 1)
enum { M_HELLO = 1, M_STATE, M_READY, M_REFUSE, M_BYE };
typedef struct { DWORD magic; WORD type, len; } Head;
typedef struct { BYTE proto; char ver[VERLEN]; wchar_t name[NAMELEN]; } Hello;
typedef struct { char folder[32]; BYTE diff, anywhere, orders, tanks, own, state; DWORD run, allow; wchar_t name[NAMELEN]; BYTE brief;
                 BYTE films, seen;
                 BYTE kind, side, waves; wchar_t title[TITLELEN]; } State;
typedef struct { BYTE ready, phase, cheat[MC_COUNT]; wchar_t name[NAMELEN]; DWORD brief, film; } Ready;                                   /* partner */
typedef struct { BYTE why; char ver[VERLEN]; } Refuse;
typedef struct { DWORD magic; BYTE proto, full; WORD port; DWORD id; char ver[VERLEN]; wchar_t name[NAMELEN]; char folder[32]; BYTE kind; } Announce;
#pragma pack(pop)
enum { HS_LOBBY, HS_LOADING, HS_OPEN, HS_FILM };   /* State.state */
enum { PH_MENU, PH_JOINING, PH_MISSION };    /* Ready.phase */
enum { E_NONE, E_FULL, E_VERSION, E_NOBODY, E_LOST, E_PORT, E_NET };

/* shared by the two threads */
enum { L_OFF, L_HOST, L_SEARCH, L_MATE };
typedef struct { char ip[16]; char ver[VERLEN]; wchar_t name[NAMELEN]; char folder[32]; DWORD id, seen; int full, kind; } Found;
static CRITICAL_SECTION s_cs;
static struct {
    int linked;
    wchar_t other[NAMELEN];
    State st;
    Ready rd;
    int dirty;
    int err;
    char errVer[VERLEN];
    char mine[40];
    Found found[8];
    int nfound;
} s_sh;
static volatile LONG s_stop;
static HANDLE s_thread, s_stuck;
static int s_mode, s_have, s_ini;
static char s_ip[16];
static WORD s_port;
static int s_byCode;
static wchar_t s_code[40], s_answer[40];

/* own choices, kept in wicfix.ini [Coop] */
static wchar_t s_name[NAMELEN];
static int s_map, s_diff = 1, s_role;
static CoopRules s_rules = { 1, 1, 3, 0, 1 };
static char s_typed[16];
static int s_cheat;
static DWORD s_pick;
static int s_films = 1;

/* main thread */
static int s_startWant;
#define FILM_MAX 300000                      /* ms, the longest take 146 s */
static DWORD s_filmRun, s_filmAt, s_filmEnd;
static int s_again;
static DWORD s_goAt, s_joinedRun, s_joinAt;
static int s_phase, s_failed;
static int s_ran = -1, s_won, s_go;
static DWORD s_goSince;
static DWORD s_wonBits;
static DWORD s_followAt;
static void Keep(const char *key, const char *v);
static void KeepInt(const char *key, int v);

/* survival or an own mission instead of the campaign (Lobby_SetMission) */
enum { K_CAMPAIGN, K_SURVIVAL, K_STORY, K_COUNT };   /* State.kind */
#define RAN_OWN 1000
static WmMission s_own;
static int s_kind;                           /* 0 = the campaign mission s_map is chosen */
static int OwnOk(const State *t)
{
    int m = Map_Find(t->folder);
    return m >= 0 && Map_Get(m)->startable && t->kind < K_COUNT && t->side >= 1 && t->side <= 3 && t->diff <= 2;
}
static const char *const k_order[] = {
    "berlin1", "seattle2", "seattle3", "usfarmland1", "ustown4", "usfarmland3", "usfarmland5", "ustown3", "europe4", "europe2",
    "norway1", "russia2", "russia4", "russia3", "newyork1", "usfarmland2", "ustown1", "usfarmland4", "seattle4", "seattle1" };
static int s_maps[NEL(k_order)], s_nmaps;
static const struct { DWORD id; const wchar_t *name[2]; const char *key; } k_role[] = {
    { 0x10E00313, { L"Armor", L"Panzer" }, "armor" }, { 0x0E0002CB, { L"Infantry", L"Infanterie" }, "infantry" },
    { 0x1ABF03DF, { L"Support", L"Unterstützung" }, "support" }, { 0x0AE8026E, { L"Air", L"Luft" }, "air" } };

static void Lock(void) { EnterCriticalSection(&s_cs); }
static void Unlock(void) { LeaveCriticalSection(&s_cs); }

/* texts from outside */
static void CleanW(wchar_t *s, int cap)
{
    int i, k = 0;
    s[cap - 1] = 0;
    for (i = 0; s[i]; i++)
        if (s[i] >= 0x20 && !(s[i] >= 0x7F && s[i] < 0xA0) && !(s[i] >= 0xD800 && s[i] < 0xE000) && !(s[i] >= 0x2000 && s[i] < 0x2070) &&
            s[i] < 0xFE00)
            s[k++] = s[i];
    memset(s + k, 0, (cap - k) * sizeof(*s));
}

static void CleanA(char *s, int cap)
{
    int i;
    s[cap - 1] = 0;
    for (i = 0; s[i]; i++)
        if (s[i] < 0x21 || s[i] > 0x7E)
            s[i] = '?';
    memset(s + i, 0, cap - i);
}

/* "192.168.1.2" -> the same without blanks and leading zeros; 0 = no address */
static int ParseIp(const char *t, char out[16])
{
    int v[4], i, n;
    for (i = 0; i < 4; i++) {
        while (*t == ' ')
            t++;
        for (n = v[i] = 0; *t >= '0' && *t <= '9' && n < 4; t++, n++)
            v[i] = v[i] * 10 + *t - '0';
        while (*t == ' ')
            t++;
        if (!n || n > 3 || v[i] > 255 || (i < 3 && *t++ != '.'))
            return 0;
    }
    if (*t || v[0] == 0 || v[0] >= 224)
        return 0;
    sprintf(out, "%d.%d.%d.%d", v[0], v[1], v[2], v[3]);
    return 1;
}

static int LobbyMap(const char *folder)
{
    int i, m = Map_Find(folder);
    for (i = 0; i < s_nmaps; i++)
        if (s_maps[i] == m)
            return i;
    return -1;
}

/* worker thread */
typedef struct { SOCKET s; char ip[16]; BYTE buf[512]; int have, hello; DWORD since, heard, told; } Conn;

static void SetErr(int e, const char *ver)
{
    Lock();
    s_sh.err = e;
    lstrcpynA(s_sh.errVer, ver ? ver : "", VERLEN);
    Unlock();
}

static void Block0(SOCKET s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }

static void Take(Conn *c, SOCKET s, DWORD ip)
{
    BOOL on = TRUE;
    struct in_addr a;
    memset(c, 0, sizeof(*c));
    a.s_addr = ip;
    c->s = s;
    c->since = c->heard = GetTickCount();
    lstrcpynA(c->ip, inet_ntoa(a), sizeof(c->ip));
    Block0(s);
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
}

static const char *LogIp(const char *ip)
{
    unsigned a = 0, b = 0;
    sscanf(ip, "%u.%u", &a, &b);
    return a == 127 || a == 10 || (a == 192 && b == 168) || (a == 172 && b >= 16 && b < 32) || (a == 169 && b == 254) ? ip : "an internet address";
}

static void Drop(Conn *c, const char *why)
{
    if (c->s == INVALID_SOCKET)
        return;
    closesocket(c->s);
    if (c->hello)
        Log("Lobby: connection to %s closed (%s)", LogIp(c->ip), why);
    c->s = INVALID_SOCKET;
    c->hello = 0;
    Lock();
    s_sh.linked = 0;
    if (s_mode == L_HOST)
        memset(&s_sh.rd, 0, sizeof(s_sh.rd));
    Unlock();
}

static int Say(Conn *c, int type, const void *data, int len)
{
    BYTE b[300];
    Head *h = (Head *)b;
    if (c->s == INVALID_SOCKET)
        return 0;
    h->magic = MAGIC;
    h->type = (WORD)type;
    h->len = (WORD)len;
    memcpy(b + sizeof(Head), data, len);
    if (send(c->s, (const char *)b, sizeof(Head) + len, 0) != (int)sizeof(Head) + len) {
        Drop(c, "sending failed");
        return 0;
    }
    return 1;
}

static void OnMessage(Conn *c, int type, BYTE *d)
{
    if (s_mode == L_HOST && type == M_HELLO && !c->hello) {
        Hello *h = (Hello *)d;
        CleanA(h->ver, VERLEN);
        CleanW(h->name, NAMELEN);
        if (h->proto != PROTO || strcmp(h->ver, Wf_Version()) != 0) {
            Refuse r;
            memset(&r, 0, sizeof(r));
            r.why = E_VERSION;
            lstrcpynA(r.ver, Wf_Version(), VERLEN);
            Log("Lobby: %s has WicFix %s, refused", LogIp(c->ip), h->ver);
            SetErr(E_VERSION, h->ver);
            if (Say(c, M_REFUSE, &r, sizeof(r)))
                shutdown(c->s, SD_SEND);
            return;
        }
        c->hello = 1;
        Lock();
        s_sh.linked = 1;
        s_sh.err = E_NONE;
        lstrcpynW(s_sh.other, h->name, NAMELEN);
        s_sh.dirty = 1;
        Unlock();
        Log("Lobby: partner connected from %s", LogIp(c->ip));
    } else if (s_mode == L_HOST && type == M_READY && c->hello) {
        Ready *r = (Ready *)d;
        CleanW(r->name, NAMELEN);
        r->ready = r->ready != 0;
        if (r->phase > PH_MISSION)
            r->phase = PH_MENU;
        Lock();
        s_sh.rd = *r;
        lstrcpynW(s_sh.other, r->name, NAMELEN);
        Unlock();
    } else if (s_mode == L_MATE && type == M_STATE) {
        State *t = (State *)d;
        CleanA(t->folder, sizeof(t->folder));
        CleanW(t->name, NAMELEN);
        CleanW(t->title, TITLELEN);
        if ((t->kind ? !OwnOk(t) : LobbyMap(t->folder) < 0) ||
            t->diff > 3 || t->tanks > 6 || t->own > 1 || t->brief > 1 || t->state > HS_FILM || (t->state == HS_FILM && t->kind)) {
            Drop(c, "message makes no sense");
            return;
        }
        Lock();
        s_sh.st = *t;
        s_sh.linked = 1;
        s_sh.err = E_NONE;
        lstrcpynW(s_sh.other, t->name, NAMELEN);
        Unlock();
        if (!c->hello)
            Log("Lobby: in the lobby of %s", LogIp(c->ip));
        c->hello = 1;
    } else if (s_mode == L_MATE && type == M_REFUSE) {
        Refuse *r = (Refuse *)d;
        CleanA(r->ver, VERLEN);
        Drop(c, "refused");
        Log("Lobby: %s refused (%d, WicFix %s)", LogIp(c->ip), r->why, r->ver);
        SetErr(r->why == E_VERSION ? E_VERSION : E_FULL, r->ver);
        InterlockedExchange(&s_stop, 1);
    } else if (type == M_BYE) {
        Drop(c, "the other one has left");
        if (s_mode == L_MATE)
            SetErr(E_LOST, NULL);
    }
}

static void Hear(Conn *c)
{
    static const BYTE k_len[] = { 0, sizeof(Hello), sizeof(State), sizeof(Ready), sizeof(Refuse), 0 };
    int n = recv(c->s, (char *)c->buf + c->have, sizeof(c->buf) - c->have, 0);
    if (n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) {
        Drop(c, n ? "connection broken" : "closed by the other side");
        return;
    }
    if (n < 0)
        return;
    c->have += n;
    c->heard = GetTickCount();
    while (c->s != INVALID_SOCKET && c->have >= (int)sizeof(Head)) {
        Head h;
        BYTE d[256];
        memcpy(&h, c->buf, sizeof(h));
        if (h.magic != MAGIC || h.type < M_HELLO || h.type > M_BYE || h.len != k_len[h.type]) {
            Drop(c, "not the language of the lobby");
            return;
        }
        if (c->have < (int)sizeof(Head) + h.len)
            break;
        memcpy(d, c->buf + sizeof(Head), h.len);
        c->have -= sizeof(Head) + h.len;
        memmove(c->buf, c->buf + sizeof(Head) + h.len, c->have);
        OnMessage(c, h.type, d);
    }
}

/* own IPv4 addresses, those of a home network first */
static int OwnIps(DWORD *ip, int max)
{
    char host[256];
    struct hostent *he;
    int i, k, n = 0, pass;
    if (gethostname(host, sizeof(host)) != 0 || (he = gethostbyname(host)) == NULL || he->h_addrtype != AF_INET)
        return 0;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; he->h_addr_list[i] && n < max; i++) {
            const BYTE *b = (const BYTE *)he->h_addr_list[i];
            int home = b[0] == 192 && b[1] == 168;
            for (k = 0; k < n; k++)
                if (ip[k] == *(const DWORD *)b)
                    break;
            if (k == n && home == !pass && b[0] != 127)
                ip[n++] = *(const DWORD *)b;
        }
    return n;
}

/* one socket per own address */
static int OpenAnnounce(SOCKET *u, int max)
{
    DWORD ip[8];
    int i, n = OwnIps(ip, NEL(ip)), k = 0;
    char t[40] = "";
#ifdef LOBBY_TEST
    n = 0;
#endif
    for (i = 0; i <= n && k < max; i++) {
        struct sockaddr_in a;
        BOOL on = TRUE;
        SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET)
            break;
        memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = i < n ? ip[i] : htonl(INADDR_LOOPBACK);
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on));
        if (bind(s, (struct sockaddr *)&a, sizeof(a)) != 0) {
            closesocket(s);
            continue;
        }
        if (i < n && i < 2)
            sprintf(t + strlen(t), "%s%s", i ? " / " : "", inet_ntoa(a.sin_addr));
        Block0(s);
        u[k++] = s;
    }
    Lock();
    strcpy(s_sh.mine, t);
    Unlock();
    return k;
}

static void SayAnnounce(SOCKET *u, int n, DWORD id, int full)
{
    Announce m;
    struct sockaddr_in to;
    int i;
    memset(&m, 0, sizeof(m));
    m.magic = MAGIC;
    m.proto = PROTO;
    m.full = (BYTE)full;
    m.port = LOBBY_PORT;
    m.id = id;
    lstrcpynA(m.ver, Wf_Version(), VERLEN);
    Lock();
    lstrcpynW(m.name, s_sh.st.name, NAMELEN);
    lstrcpynA(m.folder, s_sh.st.folder, sizeof(m.folder));
    m.kind = s_sh.st.kind;
    Unlock();
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(FIND_PORT);
    for (i = 0; i < n; i++) {
        to.sin_addr.s_addr = i == n - 1 ? htonl(INADDR_LOOPBACK) : INADDR_BROADCAST;
        sendto(u[i], (const char *)&m, sizeof(m), 0, (struct sockaddr *)&to, sizeof(to));
    }
}

static int Due(Conn *c, DWORD now)
{
    int d;
    Lock();
    d = s_sh.dirty;
    s_sh.dirty = 0;
    Unlock();
    if (!d && now - c->told < 1000)
        return 0;
    c->told = now;
    return 1;
}

static void RunHost(void)
{
    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP), u[9];
    struct sockaddr_in a;
    BOOL on = TRUE;
    Conn c;
    DWORD id, said = 0;
    int nu, i;
    SOCKET bye = INVALID_SOCKET;
    DWORD byeAt = 0;
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    id = q.LowPart ^ GetCurrentProcessId() << 16 ^ GetTickCount();
    memset(&c, 0, sizeof(c));
    c.s = INVALID_SOCKET;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(LOBBY_PORT);
    a.sin_addr.s_addr = LISTEN_AT;
    if (ls != INVALID_SOCKET)
        setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
    if (ls == INVALID_SOCKET || bind(ls, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(ls, 4) != 0) {
        Log("Lobby: port %d cannot be opened (error %d)", LOBBY_PORT, WSAGetLastError());
        SetErr(E_PORT, NULL);
        if (ls != INVALID_SOCKET)
            closesocket(ls);
        return;
    }
    Block0(ls);
    nu = OpenAnnounce(u, NEL(u));
    Log("Lobby: open on port %d (%d network addresses)", LOBBY_PORT, nu ? nu - 1 : 0);
    while (!s_stop) {
        fd_set r;
        struct timeval tv = { 0, 100000 };
        DWORD now;
        FD_ZERO(&r);
        FD_SET(ls, &r);
        if (c.s != INVALID_SOCKET)
            FD_SET(c.s, &r);
        if (select(0, &r, NULL, NULL, &tv) == SOCKET_ERROR) {
            Sleep(100);
            FD_ZERO(&r);
        }
        now = GetTickCount();
        if (c.s != INVALID_SOCKET && FD_ISSET(c.s, &r))
            Hear(&c);
        if (FD_ISSET(ls, &r)) {
            int len = sizeof(a);
            SOCKET s = accept(ls, (struct sockaddr *)&a, &len);
            if (s != INVALID_SOCKET && c.s != INVALID_SOCKET) {
                Conn x;
                Refuse f;
                memset(&f, 0, sizeof(f));
                f.why = E_FULL;
                lstrcpynA(f.ver, Wf_Version(), VERLEN);
                Take(&x, s, a.sin_addr.s_addr);
                {
                    BYTE b[sizeof(Head) + sizeof(Refuse)];
                    Head h = { MAGIC, M_REFUSE, sizeof(Refuse) };
                    memcpy(b, &h, sizeof(h));
                    memcpy(b + sizeof(h), &f, sizeof(f));
                    send(s, (const char *)b, sizeof(b), 0);
                }
                shutdown(s, SD_SEND);
                if (bye != INVALID_SOCKET)
                    closesocket(bye);
                bye = s;
                byeAt = now;
            } else if (s != INVALID_SOCKET)
                Take(&c, s, a.sin_addr.s_addr);
        }
        if (c.s != INVALID_SOCKET && (now - c.heard > SILENCE || (!c.hello && now - c.since > 5000)))
            Drop(&c, "nothing heard for too long");
        if (c.s != INVALID_SOCKET && c.hello && Due(&c, now)) {
            State t;
            Lock();
            t = s_sh.st;
            Unlock();
            Say(&c, M_STATE, &t, sizeof(t));
        }
        if (bye != INVALID_SOCKET && now - byeAt > 1500) {
            char junk[256];
            recv(bye, junk, sizeof(junk), 0);
            closesocket(bye);
            bye = INVALID_SOCKET;
        }
        if (now - said >= 1000) {
            said = now;
            SayAnnounce(u, nu, id, c.s != INVALID_SOCKET);
        }
    }
    if (c.hello)
        Say(&c, M_BYE, "", 0);
    if (bye != INVALID_SOCKET)
        closesocket(bye);
    Drop(&c, "lobby closed");
    for (i = 0; i < nu; i++)
        closesocket(u[i]);
    closesocket(ls);
}

/* connect without blocking the stop: 1 = connected */
static int Dial(Conn *c)
{
    struct sockaddr_in a;
    DWORD t0 = GetTickCount();
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET)
        return 0;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(s_port);
    a.sin_addr.s_addr = inet_addr(s_ip);
    Block0(s);
    connect(s, (struct sockaddr *)&a, sizeof(a));
    while (!s_stop && GetTickCount() - t0 < 5000) {
        fd_set w, x;
        struct timeval tv = { 0, 100000 };
        FD_ZERO(&w);
        FD_SET(s, &w);
        FD_ZERO(&x);
        FD_SET(s, &x);
        if (select(0, NULL, &w, &x, &tv) == SOCKET_ERROR || FD_ISSET(s, &x))
            break;
        if (FD_ISSET(s, &w)) {
            Hello h;
            Take(c, s, a.sin_addr.s_addr);
            memset(&h, 0, sizeof(h));
            h.proto = PROTO;
            lstrcpynA(h.ver, Wf_Version(), VERLEN);
            Lock();
            lstrcpynW(h.name, s_sh.rd.name, NAMELEN);
            Unlock();
            return Say(c, M_HELLO, &h, sizeof(h));
        }
    }
    closesocket(s);
    return 0;
}

static void RunMate(void)
{
    Conn c;
    DWORD last = 0;
    int was = 0;
    memset(&c, 0, sizeof(c));
    c.s = INVALID_SOCKET;
    while (!s_stop) {
        fd_set r;
        struct timeval tv = { 0, 100000 };
        DWORD now = GetTickCount();
        if (c.s == INVALID_SOCKET) {
            if (last && (LONG)(now - last) < 3000) {
                Sleep(50);
                continue;
            }
            last = now;
            if (!Dial(&c)) {
                if (!s_stop)
                    SetErr(was ? E_LOST : E_NOBODY, NULL);
                last = GetTickCount() | 1;
                continue;
            }
        }
        FD_ZERO(&r);
        FD_SET(c.s, &r);
        if (select(0, &r, NULL, NULL, &tv) > 0)
            Hear(&c);
        now = GetTickCount();
        was |= c.hello;
        if (c.s != INVALID_SOCKET && (now - c.heard > SILENCE || (!c.hello && now - c.since > 5000)))
            Drop(&c, "nothing heard for too long");
        if (c.s == INVALID_SOCKET) {
            Lock();
            if (s_sh.err == E_NONE)
                s_sh.err = E_LOST;
            Unlock();
            last = now | 1;
        } else if (c.hello && Due(&c, now)) {
            Ready t;
            Lock();
            t = s_sh.rd;
            Unlock();
            Say(&c, M_READY, &t, sizeof(t));
        }
    }
    if (c.hello)
        Say(&c, M_BYE, "", 0);
    Drop(&c, "left the lobby");
}

static void Heard(const Announce *m, const char *ip)
{
    Found f;
    int i;
    DWORD now = GetTickCount();
    memset(&f, 0, sizeof(f));
    lstrcpynA(f.ip, ip, sizeof(f.ip));
    memcpy(f.ver, m->ver, VERLEN);
    memcpy(f.name, m->name, sizeof(f.name));
    CleanA(f.ver, VERLEN);
    CleanW(f.name, NAMELEN);
    memcpy(f.folder, m->folder, sizeof(f.folder));
    CleanA(f.folder, sizeof(f.folder));
    f.kind = m->kind < K_COUNT ? m->kind : 0;
    f.id = m->id;
    f.full = m->full != 0;
    f.seen = now;
    Lock();
    for (i = 0; i < s_sh.nfound; i++)
        if (s_sh.found[i].id == f.id)
            break;
    if (i < s_sh.nfound) {
        if (strcmp(s_sh.found[i].ip, f.ip) == 0 || now - s_sh.found[i].seen > 3000)
            s_sh.found[i] = f;
    } else if (s_sh.nfound < NEL(s_sh.found))
        s_sh.found[s_sh.nfound++] = f;
    Unlock();
}

static void RunSearch(void)
{
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in a;
    BOOL on = TRUE;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(FIND_PORT);
    a.sin_addr.s_addr = LISTEN_AT;
    if (s != INVALID_SOCKET)
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof(on));
    if (s == INVALID_SOCKET || bind(s, (struct sockaddr *)&a, sizeof(a)) != 0) {
        Log("Lobby: cannot search, port %d (error %d)", FIND_PORT, WSAGetLastError());
        SetErr(E_PORT, NULL);
        if (s != INVALID_SOCKET)
            closesocket(s);
        return;
    }
    Block0(s);
    while (!s_stop) {
        fd_set r;
        struct timeval tv = { 0, 100000 };
        int i;
        FD_ZERO(&r);
        FD_SET(s, &r);
        if (select(0, &r, NULL, NULL, &tv) > 0) {
            char b[512];
            int len = sizeof(a), n = recvfrom(s, b, sizeof(b), 0, (struct sockaddr *)&a, &len);
            Announce m;
            memset(&m, 0, sizeof(m));
            if (n == (int)sizeof(m) || n == (int)FIELD_OFFSET(Announce, folder)) {
                memcpy(&m, b, n);
                if (m.magic == MAGIC && m.port == LOBBY_PORT)
                    Heard(&m, inet_ntoa(a.sin_addr));
            }
        }
        Lock();
        for (i = 0; i < s_sh.nfound; i++)
            if (GetTickCount() - s_sh.found[i].seen > 6000) {
                memmove(&s_sh.found[i], &s_sh.found[i + 1], (s_sh.nfound - i - 1) * sizeof(s_sh.found[0]));
                s_sh.nfound--;
                i--;
            }
        Unlock();
    }
    closesocket(s);
}

static DWORD WINAPI Worker(LPVOID mode)
{
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) {
        SetErr(E_NET, NULL);
        return 0;
    }
    __try {
        if ((int)(INT_PTR)mode == L_HOST)
            RunHost();
        else if ((int)(INT_PTR)mode == L_MATE)
            RunMate();
        else
            RunSearch();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Lobby: exception %08X in the network part", GetExceptionCode());
        SetErr(E_NET, NULL);
    }
    WSACleanup();
    return 0;
}

/* main thread */
static const wchar_t *MyName(void)
{
    return s_name[0] ? s_name : s_mode == L_HOST ? TR(L"Player 1", L"Spieler 1") : TR(L"Player 2", L"Spieler 2");
}

static void Stop(void)
{
    if (s_thread) {
        InterlockedExchange(&s_stop, 1);
        if (WaitForSingleObject(s_thread, 1500) != WAIT_OBJECT_0) {
            Log("Lobby: the network part does not end");
            s_stuck = s_thread;
        } else
            CloseHandle(s_thread);
        s_thread = NULL;
    }
    s_mode = L_OFF;
}

/* cheats of the partner */
static DWORD AllowNow(void)
{
    DWORD m = 0;
    int k;
    for (k = 0; k < MC_COUNT; k++)
        if (Cheat_McMax(k) && (s_cheat == 1 || (s_cheat == 2 && (s_pick >> k & 1))))
            m |= 1u << k;
    return m;
}

DWORD Lobby_Allowed(void)
{
    DWORD m;
    if (s_mode != L_MATE)
        return 0;
    Lock();
    m = s_sh.linked ? s_sh.st.allow : 0;
    Unlock();
    return m;
}

int Lobby_PartnerCheats(BYTE *v)
{
    DWORD m = s_mode == L_HOST ? AllowNow() : 0;
    int k, on;
    if (!m)
        return 0;
    Lock();
    on = s_sh.linked && s_sh.rd.phase == PH_MISSION;
    memcpy(v, s_sh.rd.cheat, MC_COUNT);
    Unlock();
    for (k = 0; k < MC_COUNT; k++)
        if (!(m >> k & 1))
            v[k] = 0;
    return on;
}

int Lobby_MateBriefed(DWORD no)
{
    int r;
    if (s_mode != L_HOST)
        return -1;
    Lock();
    r = !s_sh.linked ? -1 : s_sh.rd.phase == PH_MISSION && s_sh.rd.brief == no;
    Unlock();
    return r;
}

static void Publish(int state, DWORD run)
{
    State t;
    memset(&t, 0, sizeof(t));
    lstrcpynA(t.folder, Map_Get(s_maps[s_map])->folder, sizeof(t.folder));
    t.diff = (BYTE)s_diff;
    t.anywhere = (BYTE)s_rules.anywhere;
    t.orders = (BYTE)s_rules.orders;
    t.tanks = (BYTE)s_rules.tanks;
    t.own = (BYTE)s_rules.own;
    t.brief = (BYTE)s_rules.brief;
    t.films = (BYTE)s_films;
    t.seen = (BYTE)(state == HS_FILM && s_filmEnd);
    if (s_kind) {
        lstrcpynA(t.folder, s_own.map, sizeof(t.folder));
        t.kind = (BYTE)s_kind;
        t.diff = (BYTE)s_own.difficulty;
        t.side = (BYTE)s_own.team;
        t.waves = (BYTE)s_own.waves;
        t.anywhere = 1;
        t.tanks = t.brief = t.films = 0;
        if (s_kind == K_STORY)
            MultiByteToWideChar(CP_UTF8, 0, s_own.name, -1, t.title, TITLELEN);
        CleanW(t.title, TITLELEN);
    }
    t.allow = AllowNow();
    t.state = (BYTE)state;
    t.run = run;
    lstrcpynW(t.name, MyName(), NAMELEN);
    Lock();
    if (memcmp(&t, &s_sh.st, sizeof(t)) != 0) {
        s_sh.st = t;
        s_sh.dirty = 1;
    }
    Unlock();
}

static void Answer(int ready)
{
    BYTE v[MC_COUNT];
    DWORD brief = s_phase == PH_MISSION ? Brief_Answer() : 0, film = s_filmEnd ? s_filmRun : 0;
    memset(v, 0, sizeof(v));
    if (s_phase == PH_MISSION)
        Cheat_MateWant(v);
    Lock();
    if (s_sh.rd.ready != ready || s_sh.rd.phase != s_phase || wcscmp(s_sh.rd.name, MyName()) != 0 || memcmp(s_sh.rd.cheat, v, sizeof(v)) != 0 ||
        s_sh.rd.brief != brief || s_sh.rd.film != film) {
        memcpy(s_sh.rd.cheat, v, sizeof(v));
        s_sh.rd.ready = (BYTE)ready;
        s_sh.rd.phase = (BYTE)s_phase;
        s_sh.rd.brief = brief;
        s_sh.rd.film = film;
        memset(s_sh.rd.name, 0, sizeof(s_sh.rd.name));
        lstrcpynW(s_sh.rd.name, MyName(), NAMELEN);
        s_sh.dirty = 1;
    }
    Unlock();
}

static void Open(int mode, const char *ip)
{
    Stop();
    if (s_stuck) {
        if (WaitForSingleObject(s_stuck, 0) != WAIT_OBJECT_0) {
            Cheat_Msg(5000, TR(L"The network is still busy, try again in a moment", L"Das Netzwerk ist noch beschäftigt, versuch es gleich noch einmal"));
            return;
        }
        CloseHandle(s_stuck);
        s_stuck = NULL;
    }
    memset(&s_sh, 0, sizeof(s_sh));
    s_mode = mode;
    s_stop = 0;
    s_startWant = 0;
    s_phase = PH_MENU;
    s_failed = 0;
    s_joinedRun = 0;
    s_ran = -1;
    s_won = s_go = 0;
    s_followAt = 0;
    s_filmRun = s_filmEnd = 0;
    s_again = 0;
    if (ip)
        lstrcpynA(s_ip, ip, sizeof(s_ip));
    s_port = (WORD)(s_byCode ? Net_Port(LOBBY_PORT) : LOBBY_PORT);
    if (mode == L_HOST)
        Publish(HS_LOBBY, GetTickCount() | 1);
    else if (mode == L_MATE)
        Answer(0);
    s_thread = CreateThread(NULL, 0, Worker, (LPVOID)(INT_PTR)mode, 0, NULL);
    if (!s_thread)
        SetErr(E_NET, NULL);
}

/* invitation over the internet (net.c) */
static void Leave(void)
{
    Stop();
    Net_Stop();
    s_byCode = 0;
    s_answer[0] = 0;
    memset(&s_sh, 0, sizeof(s_sh));
}

static void JoinCode(void)
{
    Leave();
    s_byCode = 1;
    Net_Join(s_code);
}

static const char *GameAt(void)
{
    static char t[32];
    if (!s_byCode)
        return s_ip;
    sprintf(t, "%s:%d", s_ip, Net_Port(COOP_PORT));
    return t;
}

static void NetFrame(void)
{
    NetInfo ni;
    Net_Frame();
    if (!s_byCode)
        return;
    Net_Info(&ni);
    if (ni.state == NI_LINKED && s_mode == L_OFF && Net_Address())
        Open(L_MATE, Net_Address());
    else if (ni.state == NI_FAILED && s_mode == L_MATE && s_phase == PH_MENU)
        Stop();
}

static const wchar_t *Pasted(const wchar_t *t, const wchar_t *old)
{
    int n = lstrlenW(old);
    return n && wcsncmp(t, old, n) == 0 && Net_IsCode(t + n) ? t + n : t;
}

/* end of a mission (coend.c) */
void Lobby_Ended(int won)
{
    if (s_mode != L_HOST || s_ran < 0)
        return;
    s_won = won;
    if (won && s_ran < 32 && !(s_wonBits >> s_ran & 1)) {
        char k[48];
        s_wonBits |= 1u << s_ran;
        sprintf(k, "Won_%s", Map_Get(s_maps[s_ran])->folder);
        KeepInt(k, 1);
    }
    if (won && Lobby_Next(1))
        Cheat_Msg(12000, TR(L"Continue: both of you go on with %s", L"Weiter: Für euch beide geht es weiter mit %s"),
                  Map_Get(s_maps[s_ran + 1])->name[g_de != 0]);
}

/* Host, also before the lobby is open */
int Lobby_SetMission(const struct WmMission *m, const wchar_t **why)
{
    static wchar_t t[160];
    int state;
    Lock();
    state = s_sh.st.state;
    Unlock();
    t[0] = 0;
    if (!s_have)
        lstrcpynW(t, TR(L"Playing for two does not work with this game version", L"Zu zweit spielen geht mit dieser Spielversion nicht"), NEL(t));
    else if (s_mode == L_MATE)
        lstrcpynW(t, TR(L"You are in someone else's lobby. There the host chooses.", L"Du bist in einer fremden Lobby. Dort wählt der Host."), NEL(t));
    else if (Coop_Running() || s_startWant || s_go || (s_mode == L_HOST && state != HS_LOBBY))
        lstrcpynW(t, TR(L"A mission for two is still running", L"Es läuft noch eine Mission zu zweit"), NEL(t));
    else if (m && !Wm_Check(m, t, NEL(t)) && !t[0])
        lstrcpynW(t, TR(L"The mission cannot be started", L"Die Mission lässt sich nicht starten"), NEL(t));
    if (t[0]) {
        if (why)
            *why = t;
        return 0;
    }
    s_kind = !m ? K_CAMPAIGN : m->mode == WM_SURVIVAL ? K_SURVIVAL : K_STORY;
    if (m)
        s_own = *m;
    Log("Lobby: chosen: %s%s", !m ? "a mission of the campaign" : s_kind == K_SURVIVAL ? "survival on " : "own mission on ", m ? s_own.map : "");
    return 1;
}

static const wchar_t *KindName(const State *t)
{
    static wchar_t w[72];
    if (t->kind == K_STORY)
        lstrcpynW(w, t->title[0] ? t->title : TR(L"Custom mission", L"Eigene Mission"), NEL(w));
    else if (t->waves)
        _snwprintf(w, NEL(w) - 1, TR(L"Survival, %d waves", L"Überleben, %d Wellen"), t->waves);
    else
        lstrcpynW(w, TR(L"Survival, endless", L"Überleben, endlos"), NEL(w));
    w[NEL(w) - 1] = 0;
    return w;
}

static int StartOwn(const wchar_t **why)
{
    Coop_OwnSession(&s_rules);
    if (!Wm_HostLan(&s_own, why))
        return 0;
    s_ran = RAN_OWN;
    Log("Lobby: start of %s on %s, orders %d, own branch %d", s_kind == K_SURVIVAL ? "survival" : "an own mission", s_own.map, s_rules.orders, s_rules.own);
    return 1;
}

static int StartCampaign(const wchar_t **why)
{
    Coop_LobbySession(&s_rules);
    if (!Map_HostLan(Map_Get(s_maps[s_map])->folder, s_diff, why))
        return 0;
    s_ran = s_map;
    Log("Lobby: start of %s, difficulty %d, rules: anywhere %d, orders %d, first units %d, own branch %d", Map_Get(s_maps[s_map])->folder, s_diff,
        s_rules.anywhere, s_rules.orders, s_rules.tanks, s_rules.own);
    return 1;
}

int Lobby_Next(int mission)
{
    return s_mode == L_HOST && s_ran >= 0 && (!mission || (s_ran != RAN_OWN && s_ran + 1 < s_nmaps));
}

void Lobby_Go(int what)
{
    s_go = what;
    Log("Lobby: %s", what == 1 ? "on to the next mission" : "the same mission again");
}

static void Over(void)
{
    if (s_ran < 0)
        return;
    if (s_ran != RAN_OWN) {
        if (s_go == 2)
            s_map = s_ran;
        else if (s_won && s_ran + 1 < s_nmaps)
            s_map = s_ran + 1;
        Keep("Mission", Map_Get(s_maps[s_map])->folder);
    }
    s_ran = -1;
    s_won = 0;
    s_goSince = GetTickCount();
}

/* the films before a mission */
static int FilmStart(DWORD run, const char *folder)      /* 0 = there is nothing to see */
{
    s_filmRun = run;
    s_filmAt = GetTickCount();
    s_filmEnd = 0;
    if (Movie_Play(folder)) {
        Menu_Close();
        return 1;
    }
    s_filmEnd = s_filmAt | 1;
    return 0;
}

static void FilmFrame(void)
{
    if (s_filmRun && !s_filmEnd && !Movie_Running()) {
        s_filmEnd = GetTickCount() | 1;
        Log("Lobby: films seen after %u s", (unsigned)((s_filmEnd - s_filmAt) / 1000));
    }
}

/* host, through with the films: dark until the loading begins */
static int FilmDark(void)
{
    return s_mode == L_HOST && s_sh.st.state == HS_FILM && s_filmEnd && (s_sh.rd.film == s_filmRun || GetTickCount() - s_filmEnd < 2000);
}

static int Launch(DWORD now, DWORD run)
{
    const wchar_t *why = NULL;
    if (s_kind ? StartOwn(&why) : StartCampaign(&why)) {
        s_goAt = now;
        s_won = s_go = s_again = 0;
        Publish(HS_LOADING, run + 1);
        Menu_Close();
        return 1;
    }
    Coop_LobbyCancel();
    Cheat_Msg(6000, L"%s", why ? why : TR(L"Not possible right now", L"Gerade nicht möglich"));
    return 0;
}

static void HostFrame(void)
{
    CoopInfo ci;
    DWORD now = GetTickCount(), run;
    int state, linked, his;
    Coop_Info(&ci);
    FilmFrame();
    Lock();
    state = s_sh.st.state;
    run = s_sh.st.run;
    linked = s_sh.linked;
    his = linked && (s_sh.rd.film == run || !s_sh.rd.ready);
    Unlock();
    if (s_go && state == HS_LOBBY) {
        if (!Map_InMenu())
            s_goSince = now;
        else if (now - s_goSince >= 1500) {
            s_again = s_go == 2;
            s_go = 0;
            s_startWant = 1;
        }
    }
    if (s_startWant && state == HS_LOBBY) {
        s_startWant = 0;
        if (!s_kind && s_films && !s_again && linked && FilmStart(run + 1, Map_Get(s_maps[s_map])->folder)) {
            Log("Lobby: films before %s", Map_Get(s_maps[s_map])->folder);
            Publish(HS_FILM, run + 1);
            return;
        }
        s_again = 0;
        if (Launch(now, run))
            return;
    }
    if (state == HS_FILM && s_filmEnd && !linked) {
        Log("Lobby: the partner has gone during the films");
        Cheat_Msg(8000, TR(L"Your partner is no longer there. Back in the lobby", L"Dein Mitspieler ist nicht mehr da. Zurück in der Lobby"));
        s_startWant = 0;
        state = HS_LOBBY;
    } else if (state == HS_FILM && s_filmEnd && Map_InMenu() && (LONG)(now - s_filmEnd) > 700 &&
               (his || s_startWant || now - s_filmAt > FILM_MAX)) {
        if (!his)
            Log("Lobby: loading without waiting for the partner's film");
        s_startWant = 0;
        if (Launch(now, run))
            return;
        state = HS_LOBBY;
    }
    if (state == HS_LOADING) {
        if (ci.running && ci.waiting)
            state = HS_OPEN;
        else if (!ci.running && !ci.loading && !Map_LanPending() && now - s_goAt > 15000 && Map_InMenu()) {
            Coop_LobbyCancel();
            Log("Lobby: the mission did not start");
            Cheat_Msg(8000, TR(L"The mission could not be started (details in wicfix.log)",
                               L"Die Mission konnte nicht gestartet werden (Details in wicfix.log)"));
            state = HS_LOBBY;
        }
    } else if (state == HS_OPEN && !ci.running && !ci.loading) {
        state = HS_LOBBY;
        Over();
    }
    Lock();
    run = s_sh.st.run;
    Unlock();
    Publish(state, run);
}

static void MateFrame(void)
{
    State t;
    int linked, ready, m;
    const wchar_t *why = NULL;
    DWORD now = GetTickCount();
    Lock();
    t = s_sh.st;
    linked = s_sh.linked;
    ready = s_sh.rd.ready;
    Unlock();
    if (s_filmRun && !s_filmEnd) {
        FilmFrame();
        if (s_filmEnd)
            s_followAt = now | 1;
    }
    if (s_phase == PH_MENU && linked && ready && t.state == HS_FILM && t.run != s_filmRun && Map_InMenu())
        FilmStart(t.run, t.folder);
    if (s_phase == PH_MENU && linked && ready && t.state == HS_OPEN && t.run != s_joinedRun && (m = Map_Find(t.folder)) >= 0 &&
        Map_InMenu()) {
        s_joinedRun = t.run;
        s_failed = 0;
        Mate_Expect(t.folder, t.kind ? Map_OwnSide(m, t.side == 3 ? 2 : 1) : Map_CampaignSide(m), k_role[s_role].id, (t.anywhere ? CR_ANYWHERE : 0) | (t.own ? 0 : CR_SAME), MyName());
        if (t.kind)
            Mate_ExpectOwn(t.side == 3 ? 2 : 1);
        if (Map_JoinLan(GameAt(), &why)) {
            s_phase = PH_JOINING;
            s_joinAt = now;
            Log("Lobby: joining the mission of %s", s_byCode ? "the inviting host" : LogIp(s_ip));
            Menu_Close();
        } else {
            Mate_Cancel();
            s_failed = 1;
            Cheat_Msg(6000, L"%s", why ? why : TR(L"Not possible right now", L"Gerade nicht möglich"));
        }
    } else if (s_phase == PH_JOINING) {
        if (Mate_Running()) {
            s_phase = PH_MISSION;
            s_followAt = 0;
        }
        else if (t.state == HS_LOBBY && now - s_joinAt > 3000 && !Map_LanPending() && Map_InMenu()) {
            Mate_Cancel();
            s_phase = PH_MENU;
            ready = 0;
        } else if (now - s_joinAt > 40000 && !Map_LanPending() && Map_InMenu()) {
            Mate_Cancel();
            s_phase = PH_MENU;
            s_failed = 1;
            Log("Lobby: joining did not work");
            Cheat_Msg(8000, TR(L"Joining did not work. Menu, Co-op: try again", L"Beitreten hat nicht geklappt. Menü, Koop: noch einmal versuchen"));
        }
    } else if (s_phase == PH_MISSION && !Mate_Running()) {
        s_phase = PH_MENU;
        if (End_Mate()) {
            ready = 1;
            s_followAt = now | 1;
        }
        else if (t.state != HS_OPEN)
            ready = 0;
        else
            s_failed = 1;
    }
    if (s_failed && s_phase == PH_MENU && t.state == HS_LOBBY)
        s_failed = ready = 0;
    Answer(ready);
}

void Lobby_Frame(int mainMenu)
{
    (void)mainMenu;
    NetFrame();
    if (s_mode == L_HOST)
        HostFrame();
    else if (s_mode == L_MATE)
        MateFrame();
}

const wchar_t *Lobby_Cover(void)
{
    static char s_folder[32];
    static State s_st;
    int state, linked, ready, m;
    DWORD now = GetTickCount();
    if (s_mode == L_HOST && s_kind)
        return s_go && s_ran < 0 && Map_InMenu() ? KindName(&s_sh.st) : NULL;
    if (FilmDark())
        return Map_InMenu() ? Map_Get(s_maps[s_map])->name[g_de != 0] : NULL;
    if (s_mode == L_HOST)
        return s_go && s_ran < 0 && Map_InMenu() ? Map_Get(s_maps[s_map])->name[g_de != 0]
             : s_ran >= 0 && Coop_Cover() ? Map_Get(s_maps[s_ran])->name[g_de != 0] : NULL;
    if (s_mode == L_MATE && s_phase != PH_MENU && Mate_Cover()) {
        Lock();
        state = s_sh.st.brief && s_sh.linked;
        lstrcpynA(s_folder, s_sh.st.folder, sizeof(s_folder));
        Unlock();
        m = Map_Find(s_folder);
        return state && m >= 0 ? Map_Get(m)->name[g_de != 0] : NULL;
    }
    if (s_mode != L_MATE || !s_followAt || s_failed || s_phase == PH_MISSION)
        return NULL;
    Lock();
    state = s_sh.st.state;
    linked = s_sh.linked;
    ready = s_sh.rd.ready;
    s_st = s_sh.st;
    lstrcpynA(s_folder, s_sh.st.folder, sizeof(s_folder));
    Unlock();
    if (state == HS_FILM)
        s_followAt = now | 1;
    if (!linked || !ready || (LONG)(now - s_followAt) > 180000 || (state == HS_LOBBY && (LONG)(now - s_followAt) > 5000)) {
        s_followAt = 0;
        return NULL;
    }
    m = Map_Find(s_folder);
    if (s_st.kind)
        return Map_InMenu() ? KindName(&s_st) : NULL;
    return m >= 0 && Map_InMenu() ? Map_Get(m)->name[g_de != 0] : NULL;
}

static const wchar_t *FilmLine(void)
{
    static wchar_t w[96];
    int on, done;
    if (!s_filmRun)
        return NULL;
    Lock();
    on = s_sh.linked && s_sh.rd.ready && s_sh.st.state == HS_FILM && s_sh.st.run == s_filmRun;
    done = s_mode == L_HOST ? s_sh.rd.film == s_filmRun : s_sh.st.seen;
    _snwprintf(w, NEL(w) - 1, !s_filmEnd ? TR(L"%s is through with the film. Esc skips it", L"%s ist mit dem Film fertig. Esc überspringt ihn")
                              : TR(L"%s is still watching the film", L"%s sieht noch den Film"),
               s_sh.other[0] ? s_sh.other : TR(L"Your partner", L"Dein Mitspieler"));
    Unlock();
    w[NEL(w) - 1] = 0;
    if (!s_filmEnd && !(on && done))
        return GetTickCount() - s_filmAt < 7000 ? TR(L"Film for both of you. Esc skips it", L"Film für euch beide. Esc überspringt ihn") : NULL;
    return on && (!s_filmEnd || !done) ? w : NULL;
}

const wchar_t *Lobby_Line(void)
{
    const wchar_t *t = Coop_Line();
    int state, linked, ready;
    if (!t)
        t = Mate_Line();
    if (!t)
        t = FilmLine();
    if (t || s_mode != L_MATE || s_phase == PH_MISSION)
        return t;
    Lock();
    state = s_sh.st.state;
    linked = s_sh.linked;
    ready = s_sh.rd.ready;
    Unlock();
    if (!linked || !ready || s_failed)
        return NULL;
    return s_phase == PH_JOINING ? TR(L"Joining the mission", L"Du kommst in die Mission")
         : state == HS_LOADING ? TR(L"The host is loading the mission, you follow in a moment", L"Der Host lädt die Mission, du kommst gleich nach")
         : state == HS_OPEN && !Map_InMenu() ? TR(L"The host is waiting. Go to the main menu", L"Der Host wartet. Geh ins Hauptmenü") : NULL;
}

/* wicfix.ini */
static void Keep(const char *key, const char *v) { WritePrivateProfileStringA("Coop", key, v, g_ini); }
static void KeepInt(const char *key, int v)
{
    char b[16];
    sprintf(b, "%d", v);
    Keep(key, b);
}

static int IniInt(const char *key, int def, int max)
{
    int v = (int)GetPrivateProfileIntA("Coop", key, def, g_ini);
    return v < 0 || v > max ? def : v;
}

static void ReadIni(void)
{
    CoopInfo ci;
    char b[64], list[400];
    int i;
    for (i = 0; i < NEL(k_order); i++) {
        int m = Map_Find(k_order[i]), k, busy;
        if (m < 0)
            continue;
        busy = Map_AiSlots(m, 0) | Map_AiSlots(m, 1);
        if (Map_IdleAi(m))
            busy &= ~(1 << Map_IdleAi(m));
        for (k = 1; k < 16 && (busy & 1 << k); k++)
            ;
        if (k < 16)
            s_maps[s_nmaps++] = m;
    }
    for (i = 0; i < s_nmaps && i < 32; i++) {
        sprintf(b, "Won_%s", Map_Get(s_maps[i])->folder);
        s_wonBits |= (DWORD)(IniInt(b, 0, 1) << i);
    }
    GetPrivateProfileStringA("Coop", "Name", "", b, sizeof(b), g_ini);
    MultiByteToWideChar(CP_ACP, 0, b, -1, s_name, NAMELEN);
    CleanW(s_name, NAMELEN);
    GetPrivateProfileStringA("Coop", "Mission", "seattle2", b, sizeof(b), g_ini);
    s_map = LobbyMap(b);
    if (s_map < 0)
        s_map = LobbyMap("seattle2") < 0 ? 0 : LobbyMap("seattle2");
    s_diff = IniInt("Difficulty", 1, 3);
    s_rules.anywhere = IniInt("DropAnywhere", 1, 1);
    s_rules.orders = IniInt("Reinforcements", 1, 1);
    s_rules.tanks = IniInt("FirstTanks", 3, 6);
    s_rules.brief = IniInt("Briefing", 1, 1);
    s_films = IniInt("Films", 1, 1);
    Coop_Info(&ci);
    s_rules.own = !ci.same || IniInt("OwnBranch", 0, 1);
    s_cheat = IniInt("PartnerCheats", 0, 2);
    GetPrivateProfileStringA("Coop", "PartnerCheatList", "", list, sizeof(list), g_ini);
    for (i = 0; i < MC_COUNT; i++) {
        const char *id = Cheat_McId(i), *q = strstr(list, id);
        if (q && (q == list || q[-1] == ',') && (q[strlen(id)] == ',' || !q[strlen(id)]))
            s_pick |= 1u << i;
    }
    GetPrivateProfileStringA("Coop", "Branch", "armor", b, sizeof(b), g_ini);
    for (i = 0; i < NEL(k_role); i++)
        if (_stricmp(b, k_role[i].key) == 0)
            s_role = i;
    GetPrivateProfileStringA("Coop", "HostAddress", "", b, sizeof(b), g_ini);
    if (!ParseIp(b, s_typed))
        s_typed[0] = 0;
}

/* page "Koop" */
enum { R_NAME, R_OPEN, R_SEARCH, R_ADDR, R_JOIN, R_MANUAL, R_ME, R_MATE, R_MYIP, R_MAP, R_DIFF, R_ANY, R_ORDERS, R_BRIEF, R_UNITS, R_TANKS, R_START, R_CLOSE,
       R_READY, R_BRANCH, R_AGAIN, R_ALONE, R_GIVETANKS, R_GIVEPOINTS, R_STATE, R_CHEATS, R_INVITE, R_CODE, R_ANSWER, R_CAMPAIGN, R_FILMS,
       R_FOUND = 100, R_CHEAT0 = 200 };

static UiRow *Row(UiRow *o, int *n, int max, int id, int kind, const wchar_t *label, const wchar_t *value, const wchar_t *desc)
{
    static UiRow dummy;
    UiRow *r = *n < max ? &o[(*n)++] : &dummy;
    memset(r, 0, sizeof(*r));
    r->id = id;
    r->kind = kind;
    r->bar = -1.0f;
    lstrcpynW(r->label, label, NEL(r->label));
    if (value)
        lstrcpynW(r->value, value, NEL(r->value));
    if (desc)
        lstrcpynW(r->desc, desc, NEL(r->desc));
    return r;
}
#define ROW(id, kind, label, value, desc) Row(o, &n, max, id, kind, label, value, desc)
#define HEAD(t) Row(o, &n, max, -1, UR_HEAD, t, NULL, NULL)

static const wchar_t *DiffName(int d)
{
    return d == 0 ? TR(L"Easy", L"Leicht") : d == 1 ? TR(L"Normal", L"Normal") : d == 2 ? TR(L"Hard", L"Schwer") : TR(L"Very hard", L"Sehr schwer");
}
static const wchar_t *UnitsName(int own) { return own ? TR(L"Own role", L"Eigene Truppengattung") : TR(L"Like the host", L"Wie der Host"); }
static const wchar_t *OnOff(int v) { return v ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"); }

static const wchar_t *ErrText(int e, const char *ver)
{
    static wchar_t t[120];
    switch (e) {
    case E_FULL:    return TR(L"This lobby already has two players.", L"In dieser Lobby sind schon zwei Spieler.");
    case E_VERSION:
        _snwprintf(t, NEL(t) - 1, TR(L"The other PC has WicFix %S, here it is %S. Both need the same version.",
                                     L"Der andere PC hat WicFix %S, hier ist %S. Beide brauchen dieselbe Version."), ver, Wf_Version());
        t[NEL(t) - 1] = 0;
        return t;
    case E_NOBODY:  return TR(L"No lobby answers at this address. Trying again.", L"Unter dieser Adresse antwortet keine Lobby. Ich versuche es weiter.");
    case E_LOST:    return TR(L"The connection to the host is gone. Trying again.", L"Die Verbindung zum Host ist weg. Ich versuche es weiter.");
    case E_PORT:    return TR(L"The network port is in use by another program.", L"Der Netzwerkanschluss ist schon belegt (zweites Spiel mit Lobby?).");
    default:        return TR(L"The network is not available.", L"Das Netzwerk ist nicht verfügbar.");
    }
}

static void Note(UiRow *o, int *n, int max, const wchar_t *t)
{
    int cut = lstrlenW(t);
    wchar_t a[72];
    if (cut >= NEL(a) - 1) {
        for (cut = NEL(a) - 2; cut > 0 && t[cut - 1] != L' '; cut--)
            ;
    }
    lstrcpynW(a, t, cut + 1);
    Row(o, n, max, -1, UR_NOTE, a, NULL, t + cut);
}

static void RowCode(UiRow *o, int *n, int max, const wchar_t *label, const NetInfo *ni)
{
    Row(o, n, max, R_CODE, UR_ACTION, label, ni->code, TR(L"Click to copy it, then paste it into the chat with your friend.",
                                                         L"Anklicken kopiert ihn, dann füg ihn in den Chat mit deinem Freund ein."));
}

static int RowsInvite(UiRow *o, int n, int max)
{
    NetInfo ni;
    UiRow *r;
    Net_Info(&ni);
    if (ni.state == NI_OFF) {
        ROW(R_INVITE, UR_ACTION, TR(L"Friend over the internet", L"Freund übers Internet"), TR(L"Invite", L"Einladen"),
            TR(L"Makes a code for your friend. Public servers (Google, Cloudflare and others) are asked for your address, the code contains it.",
               L"Macht einen Code für deinen Freund. Öffentliche Server (Google, Cloudflare und andere) werden nach deiner Adresse gefragt, sie steckt "
               L"im Code."));
        return n;
    }
    if (ni.code[0])
        RowCode(o, &n, max, TR(L"Code for your friend", L"Code für deinen Freund"), &ni);
    Note(o, &n, max, ni.text);
    if (ni.code[0]) {
        r = ROW(R_ANSWER, UR_TEXT, TR(L"Answer of your friend", L"Antwort deines Freundes"), s_answer,
                TR(L"Only if the game of your friend shows an answer code.", L"Nur wenn das Spiel deines Freundes einen Antwort-Code zeigt."));
        if (!s_answer[0])
            lstrcpynW(r->value, TR(L"(none)", L"(keine)"), NEL(r->value));
    }
    if (ni.state == NI_FAILED)
        ROW(R_INVITE, UR_ACTION, TR(L"New invitation", L"Neue Einladung"), TR(L"Invite", L"Einladen"),
            TR(L"The old code then no longer works.", L"Der alte Code gilt dann nicht mehr."));
    return n;
}

static int RowsNet(UiRow *o, int max)
{
    NetInfo ni;
    int n = 0;
    Net_Info(&ni);
    HEAD(TR(L"Invitation", L"Einladung"));
    Note(o, &n, max, ni.text);
    if (ni.state == NI_ANSWER)
        RowCode(o, &n, max, TR(L"Answer for your friend", L"Antwort für deinen Freund"), &ni);
    if (ni.state == NI_FAILED)
        ROW(R_JOIN, UR_ACTION, TR(L"The same code again", L"Derselbe Code noch einmal"), TR(L"Join", L"Beitreten"), NULL);
    ROW(R_CLOSE, UR_ACTION, TR(L"Back", L"Zurück"), TR(L"Leave", L"Verlassen"), NULL);
    return n;
}

static int RowsOff(UiRow *o, int max, const CoopInfo *ci)
{
    UiRow *r;
    int n = 0, i, nf;
    Found f[8];
    wchar_t t[72];
    int err;
    char ver[VERLEN];
    Lock();
    memcpy(f, s_sh.found, sizeof(f));
    nf = s_mode == L_SEARCH ? s_sh.nfound : 0;
    err = s_sh.err;
    memcpy(ver, s_sh.errVer, VERLEN);
    Unlock();
    Note(o, &n, max, TR(L"Play the campaign together with a second PC in the home network. Both need the same WicFix.",
                        L"Spielt die Kampagne zu zweit im Heimnetz. Beide PCs brauchen dasselbe WicFix."));
    r = ROW(R_NAME, UR_TEXT, TR(L"Your name", L"Dein Name"), s_name, TR(L"Shown to your partner in the lobby.", L"So sieht dich dein Mitspieler in der Lobby."));
    if (!s_name[0])
        lstrcpynW(r->value, TR(L"(none)", L"(keiner)"), NEL(r->value));
    HEAD(TR(L"You are the host", L"Du bist der Host"));
    r = ROW(R_OPEN, UR_ACTION, TR(L"Open a lobby", L"Lobby eröffnen"), TR(L"Open", L"Eröffnen"),
            TR(L"You choose mission and rules, your partner joins you.", L"Du wählst Mission und Regeln, dein Mitspieler kommt dazu."));
    if (!s_have) {
        r->flags |= URF_NA;
        lstrcpynW(r->desc, TR(L"Not available with this version of the game (details in wicfix.log).",
                              L"Mit dieser Spielversion nicht verfügbar (Details in wicfix.log)."), NEL(r->desc));
    }
    HEAD(TR(L"Join a lobby", L"Einer Lobby beitreten"));
    r = ROW(R_SEARCH, UR_ACTION, TR(L"In the home network", L"Im Heimnetz"),
            s_mode == L_SEARCH ? TR(L"Stop", L"Beenden") : TR(L"Search", L"Suchen"),
            TR(L"Shows the lobbies that are open right now.", L"Zeigt die Lobbys, die gerade offen sind."));
    if (!s_have)
        r->flags |= URF_NA;
    if (s_mode == L_SEARCH && !nf && !err)
        Note(o, &n, max, TR(L"Searching. The host must have opened the lobby.", L"Ich suche. Der Host muss seine Lobby eröffnet haben."));
    for (i = 0; i < nf; i++) {
        int same = strcmp(f[i].ver, Wf_Version()) == 0;
        _snwprintf(t, NEL(t) - 1, L"%s  (%S)", f[i].name[0] ? f[i].name : TR(L"Lobby", L"Lobby"), f[i].ip);
        t[NEL(t) - 1] = 0;
        r = ROW(R_FOUND + i, UR_ACTION, t, f[i].full ? TR(L"Full", L"Voll") : !same ? TR(L"Other version", L"Andere Version") : TR(L"Join", L"Beitreten"),
                !same ? TR(L"Both PCs need the same version of WicFix.", L"Beide PCs brauchen dieselbe Version von WicFix.") : NULL);
        if (f[i].full || !same)
            r->flags |= URF_NA;
    }
    r = ROW(R_ADDR, UR_TEXT, TR(L"Invitation code or address", L"Einladungscode oder Adresse"), s_code,
            TR(L"The code your friend has sent you (Ctrl+V pastes it). In the home network also the address the host sees in the lobby.",
               L"Der Code, den dein Freund dir geschickt hat (Strg+V fügt ihn ein). Im Heimnetz auch die Adresse, die beim Host in der Lobby steht."));
    if (!s_code[0])
        _snwprintf(r->value, NEL(r->value) - 1, L"%S", s_typed);
    r = ROW(R_JOIN, UR_ACTION, s_code[0] ? TR(L"Join with this code", L"Mit diesem Code beitreten") : TR(L"Join this address", L"Bei dieser Adresse beitreten"),
            TR(L"Join", L"Beitreten"), NULL);
    if (!s_have || (!s_typed[0] && !s_code[0]))
        r->flags |= URF_NA;
    if (err)
        Note(o, &n, max, ErrText(err, ver));
    HEAD(TR(L"Without a lobby", L"Ohne Lobby"));
    r = ROW(R_MANUAL, UR_TOGGLE, TR(L"LAN game on a campaign map runs the mission", L"LAN-Spiel auf einer Kampagnenkarte startet die Mission"), NULL,
            TR(L"The way of the first test version: the partner needs no WicFix, but gets no story.",
               L"Der Weg der ersten Testversion: Der Mitspieler braucht kein WicFix, bekommt aber keine Geschichte."));
    if (ci->on)
        r->flags |= URF_ON;
    if (!ci->have)
        r->flags |= URF_NA;
    return n;
}

static int RowsCheats(UiRow *o, int n, int max)
{
    wchar_t w[72];
    UiRow *r;
    int k;
    HEAD(TR(L"Cheats for your partner", L"Cheats für den Mitspieler"));
    r = ROW(R_CHEATS, UR_CHOICE, TR(L"Your partner may use cheats", L"Mitspieler darf cheaten"),
            s_cheat == 1 ? TR(L"All", L"Alle") : s_cheat == 2 ? TR(L"Selection", L"Auswahl") : TR(L"No", L"Nein"),
            s_cheat == 2 ? TR(L"Only those switched on below. You can change this while the mission runs.",
                              L"Nur die hier unten eingeschalteten. Du kannst das auch während der Mission ändern.")
                         : TR(L"Your partner switches them on in their own menu, they count for their units only. Also possible while the mission runs.",
                              L"Er schaltet sie in seinem eigenen Menü ein, sie gelten nur für seine Einheiten. Geht auch während der Mission."));
    r->pos = s_cheat;
    r->n = 3;
    for (k = 0; s_cheat == 2 && k < MC_COUNT; k++)
        if (Cheat_McLabel(k, w, NEL(w))) {
            r = ROW(R_CHEAT0 + k, UR_TOGGLE, w, NULL, NULL);
            if (s_pick >> k & 1)
                r->flags |= URF_ON;
        }
    return n;
}

/* the host's or the manual co-op mission runs */
static int RowsMission(UiRow *o, int max, const CoopInfo *ci)
{
    UiRow *r;
    int n = 0;
    const MapInfo *mi = Map_Get(ci->map);
    HEAD(TR(L"Now", L"Jetzt"));
    ROW(R_STATE, UR_INFO, TR(L"Co-op mission", L"Koop-Mission"), ci->loading ? TR(L"is loading", L"wird geladen") : mi ? mi->name[g_de != 0] : L"",
        TR(L"Game speed, pause and saving are locked in a co-op mission.", L"Spieltempo, Pause und Speichern sind in einer Koop-Mission gesperrt."));
    ROW(R_MATE, UR_INFO, TR(L"Partner", L"Mitspieler"),
        ci->free < 1 ? TR(L"no free slot here", L"hier kein Platz frei") : !ci->mates ? TR(L"nobody", L"noch keiner")
        : !ci->ready ? TR(L"is loading", L"lädt") : ci->name[0] ? ci->name : TR(L"is here", L"ist da"), NULL);
    if (ci->hold)
        ROW(R_ALONE, UR_ACTION, TR(L"Start without a partner", L"Ohne Mitspieler starten"), TR(L"Start", L"Starten"),
            TR(L"The mission begins now. Your partner can still join later.", L"Die Mission beginnt jetzt. Dein Mitspieler kann später noch dazukommen."));
    HEAD(TR(L"Help your partner", L"Mitspieler unterstützen"));
    r = ROW(R_GIVETANKS, UR_ACTION, TR(L"Three units", L"Drei Einheiten"), TR(L"Give", L"Geben"),
            TR(L"Tanks, or what fits your partner's role. They appear close to your own units.",
               L"Panzer oder was zu seiner Truppengattung passt. Sie erscheinen bei deinen eigenen Einheiten."));
    if (!ci->setUp)
        r->flags |= URF_NA;
    r = ROW(R_GIVEPOINTS, UR_ACTION, TR(L"1000 points", L"1000 Punkte"), TR(L"Give", L"Geben"),
            TR(L"Points for reinforcements. Your partner starts with as many as your side has.",
               L"Punkte für Verstärkung. Am Anfang bekommt er so viele, wie deine Seite hat."));
    if (!ci->setUp)
        r->flags |= URF_NA;
    return ci->lobby && s_mode == L_HOST ? RowsCheats(o, n, max) : n;
}

static int RowsOwn(UiRow *o, int n, int max, int ready, int same)
{
    int m = Map_Find(s_own.map);
    UiRow *r;
    ROW(R_MAP + 1000, UR_INFO, TR(L"Mission", L"Mission"), KindName(&s_sh.st), NULL);
    ROW(R_MAP + 1001, UR_INFO, TR(L"Map", L"Karte"), m >= 0 ? Map_Get(m)->name[g_de != 0] : L"", NULL);
    ROW(R_DIFF + 1000, UR_INFO, TR(L"Difficulty", L"Schwierigkeit"), DiffName(s_own.difficulty),
        TR(L"With two players about 60 % more enemies come.", L"Zu zweit kommen etwa 60 % mehr Gegner."));
    ROW(R_CAMPAIGN, UR_ACTION, TR(L"Play the campaign instead", L"Doch die Kampagne spielen"), TR(L"Change", L"Wechseln"), NULL);
    HEAD(TR(L"Rules for your partner", L"Regeln für den Mitspieler"));
    r = ROW(R_ORDERS, UR_TOGGLE, TR(L"Call reinforcements", L"Verstärkung rufen"), NULL,
            TR(L"On: your partner gets points and can order units.", L"An: Dein Mitspieler bekommt Punkte und kann Einheiten bestellen."));
    if (s_rules.orders)
        r->flags |= URF_ON;
    r = ROW(R_UNITS, UR_CHOICE, TR(L"Partner's units", L"Einheiten des Mitspielers"), UnitsName(s_rules.own),
            TR(L"At the start your partner gets the same units as you.", L"Am Anfang bekommt dein Mitspieler dieselben Einheiten wie du."));
    r->pos = s_rules.own;
    r->n = 2;
    if (!same)
        r->flags |= URF_NA;
    n = RowsCheats(o, n, max);
    HEAD(TR(L"Start", L"Los geht's"));
    r = ROW(R_START, UR_ACTION, TR(L"Start the mission for both", L"Mission für beide starten"), TR(L"Start", L"Starten"),
            ready ? TR(L"Your game loads first, then your partner's. The mission begins when both are there.",
                       L"Erst lädt dein Spiel, dann das deines Mitspielers. Die Mission beginnt, wenn beide da sind.")
                  : TR(L"Possible as soon as your partner is ready.", L"Geht, sobald dein Mitspieler bereit ist."));
    if (!ready || !Map_InMenu())
        r->flags |= URF_NA;
    ROW(R_CLOSE, UR_ACTION, TR(L"Close the lobby", L"Lobby schließen"), TR(L"Close", L"Schließen"), NULL);
    return n;
}

static int RowsHost(UiRow *o, int max)
{
    UiRow *r;
    int n = 0, linked, ready, err, phase;
    wchar_t other[NAMELEN], t[72];
    char mine[40], ver[VERLEN];
    CoopInfo ci;
    Coop_Info(&ci);
    Lock();
    linked = s_sh.linked;
    ready = s_sh.rd.ready;
    phase = s_sh.rd.phase;
    err = s_sh.err;
    memcpy(other, s_sh.other, sizeof(other));
    memcpy(mine, s_sh.mine, sizeof(mine));
    memcpy(ver, s_sh.errVer, VERLEN);
    Unlock();
    HEAD(TR(L"Players", L"Spieler"));
    _snwprintf(t, NEL(t) - 1, TR(L"%s (you)", L"%s (du)"), MyName());
    t[NEL(t) - 1] = 0;
    ROW(R_ME, UR_INFO, t, TR(L"Host", L"Host"), NULL);
    r = ROW(R_MATE, UR_INFO, linked && other[0] ? other : TR(L"Partner", L"Mitspieler"),
            !linked ? TR(L"not here yet", L"noch nicht da") : phase != PH_MENU ? TR(L"in a mission", L"in einer Mission")
            : ready ? TR(L"Ready", L"Bereit") : TR(L"not ready yet", L"noch nicht bereit"),
            TR(L"Your partner opens the menu, Co-op, Join a lobby.", L"Dein Mitspieler öffnet das Menü, Koop, Einer Lobby beitreten."));
    if (linked && ready)
        r->flags |= URF_ON;
    if (!linked) {
        r = ROW(R_MYIP, UR_INFO, TR(L"Your address for the partner", L"Deine Adresse für den Mitspieler"), NULL,
                TR(L"Only needed if the search on the other PC finds nothing. If there are two, the first one is that of the home network.",
                   L"Nur nötig, wenn die Suche am anderen PC nichts findet. Bei zwei Adressen ist die erste die im Heimnetz."));
        _snwprintf(r->value, NEL(r->value) - 1, L"%S", mine[0] ? mine : "...");
        n = RowsInvite(o, n, max);
    }
    if (err)
        Note(o, &n, max, ErrText(err, ver));
    HEAD(TR(L"Mission", L"Mission"));
    if (s_kind)
        return RowsOwn(o, n, max, linked && ready, ci.same);
    r = ROW(R_MAP, UR_CHOICE, TR(L"Mission", L"Mission"), Map_Get(s_maps[s_map])->name[g_de != 0],
            TR(L"In the order of the campaign. When a mission is won, the next one is chosen automatically.",
               L"In der Reihenfolge der Kampagne. Ist eine Mission gewonnen, wird die nächste von selbst ausgewählt."));
    r->pos = s_map;
    r->n = s_nmaps;
    r = ROW(R_DIFF, UR_CHOICE, TR(L"Difficulty", L"Schwierigkeit"), DiffName(s_diff),
            TR(L"For both of you. The harder, the more damage you take and the less you deal.",
               L"Gilt für euch beide. Je schwerer, desto mehr Schaden steckt ihr ein und desto weniger teilt ihr aus."));
    r->pos = s_diff;
    r->n = 4;
    r = ROW(R_FILMS, UR_TOGGLE, TR(L"Films before the mission", L"Filme vor der Mission"), NULL,
            TR(L"On: the phone calls and films of the campaign, for both of you. Everybody can skip them with Esc.",
               L"An: die Telefonate und Filme der Kampagne, für euch beide. Jeder kann sie mit Esc überspringen."));
    if (s_films)
        r->flags |= URF_ON;
    r = ROW(R_BRIEF, UR_TOGGLE, TR(L"Briefing", L"Einsatzbesprechung"), NULL,
            TR(L"On: before the mission both of you see the pictures and hear the narrator. It starts when both have clicked.",
               L"An: Vor der Mission seht ihr beide die Bilder und hört den Erzähler. Es geht los, wenn beide geklickt haben."));
    if (s_rules.brief)
        r->flags |= URF_ON;
    HEAD(TR(L"Rules for your partner", L"Regeln für den Mitspieler"));
    r = ROW(R_ANY, UR_TOGGLE, TR(L"Drop anywhere", L"Absetzen überall"), NULL,
            TR(L"On: reinforcements land anywhere on the map. Off: only in the zones of the map, often far away.",
               L"An: Verstärkung landet überall auf der Karte. Aus: nur in den Zonen der Karte, oft weit weg."));
    if (s_rules.anywhere)
        r->flags |= URF_ON;
    r = ROW(R_ORDERS, UR_TOGGLE, TR(L"Call reinforcements", L"Verstärkung rufen"), NULL,
            TR(L"On: your partner gets points and can order units.", L"An: Dein Mitspieler bekommt Punkte und kann Einheiten bestellen."));
    if (s_rules.orders)
        r->flags |= URF_ON;
    r = ROW(R_UNITS, UR_CHOICE, TR(L"Partner's units", L"Einheiten des Mitspielers"), UnitsName(s_rules.own),
            s_rules.own ? TR(L"Your partner chooses armor, infantry, support or air and orders like in multiplayer.",
                             L"Dein Mitspieler wählt Panzer, Infanterie, Unterstützung oder Luft und bestellt wie im Mehrspieler.")
                        : TR(L"Your partner can order the same units and tactical aid as you.",
                             L"Dein Mitspieler kann dieselben Einheiten und Hilfswaffen anfordern wie du."));
    r->pos = s_rules.own;
    r->n = 2;
    if (!ci.same)
        r->flags |= URF_NA;
    r = ROW(R_TANKS, UR_CHOICE, TR(L"Units at the start", L"Einheiten beim Start"), NULL,
            s_rules.own ? TR(L"They fit your partner's role and appear close to your units when the mission gives you some.",
                             L"Sie passen zu seiner Truppengattung und erscheinen bei deinen Einheiten, sobald du welche hast.")
                        : TR(L"Tanks. They appear close to your units when the mission gives you some.",
                             L"Panzer. Sie erscheinen bei deinen Einheiten, sobald du in der Mission welche hast."));
    _snwprintf(r->value, NEL(r->value) - 1, L"%d", s_rules.tanks);
    r->pos = s_rules.tanks;
    r->n = 7;
    n = RowsCheats(o, n, max);
    HEAD(TR(L"Start", L"Los geht's"));
    r = ROW(R_START, UR_ACTION, TR(L"Start the mission for both", L"Mission für beide starten"), TR(L"Start", L"Starten"),
            linked && ready ? TR(L"Your game loads first, then your partner's. The mission begins when both are there.",
                                 L"Erst lädt dein Spiel, dann das deines Mitspielers. Die Mission beginnt, wenn beide da sind.")
                            : TR(L"Possible as soon as your partner is ready.", L"Geht, sobald dein Mitspieler bereit ist."));
    if (!linked || !ready || !Map_InMenu())
        r->flags |= URF_NA;
    ROW(R_CLOSE, UR_ACTION, TR(L"Close the lobby", L"Lobby schließen"), TR(L"Close", L"Schließen"), NULL);
    return n;
}

static int RowsMate(UiRow *o, int max)
{
    UiRow *r;
    State t;
    int n = 0, linked, ready, err, m, cheats;
    wchar_t w[72];
    char ver[VERLEN];
    Lock();
    t = s_sh.st;
    linked = s_sh.linked;
    ready = s_sh.rd.ready;
    err = s_sh.err;
    memcpy(ver, s_sh.errVer, VERLEN);
    Unlock();
    if (!linked) {
        NetInfo ni;
        Net_Info(&ni);
        if (s_byCode && ni.state != NI_LINKED)
            return RowsNet(o, max);
        if (s_byCode && (err == E_LOST || err == E_NOBODY))
            Note(o, &n, max, TR(L"The lobby of your friend does not answer. Trying again.", L"Die Lobby deines Freundes antwortet nicht. Ich versuche es weiter."));
        else
            Note(o, &n, max, err ? ErrText(err, ver) : TR(L"Connecting to the lobby.", L"Ich verbinde dich mit der Lobby."));
        r = ROW(R_STATE, UR_INFO, TR(L"Address of the host", L"Adresse des Hosts"), s_byCode ? TR(L"by invitation", L"per Einladung") : NULL, NULL);
        if (!s_byCode)
            _snwprintf(r->value, NEL(r->value) - 1, L"%S", s_ip);
        ROW(R_CLOSE, UR_ACTION, TR(L"Leave the lobby", L"Lobby verlassen"), TR(L"Leave", L"Verlassen"), NULL);
        return n;
    }
    HEAD(TR(L"Players", L"Spieler"));
    ROW(R_MATE, UR_INFO, t.name[0] ? t.name : TR(L"Host", L"Host"), TR(L"Host", L"Host"), NULL);
    _snwprintf(w, NEL(w) - 1, TR(L"%s (you): ready", L"%s (du): bereit"), MyName());
    w[NEL(w) - 1] = 0;
    r = ROW(R_READY, UR_TOGGLE, w, NULL, TR(L"The host can start as soon as you are ready.", L"Der Host kann starten, sobald du bereit bist."));
    if (ready)
        r->flags |= URF_ON;
    if (t.own) {
        r = ROW(R_BRANCH, UR_CHOICE, TR(L"Your role", L"Deine Truppengattung"), k_role[s_role].name[g_de != 0],
                TR(L"Which units you start with and can order in the mission.", L"Mit welchen Einheiten du startest und welche du bestellen kannst."));
        r->pos = s_role;
        r->n = NEL(k_role);
    } else
        ROW(R_UNITS + 1000, UR_INFO, TR(L"Your units", L"Deine Einheiten"), UnitsName(0),
            TR(L"You can order the same units and tactical aid as the host.", L"Du kannst dieselben Einheiten und Hilfswaffen anfordern wie der Host."));
    HEAD(TR(L"Chosen by the host", L"Vom Host gewählt"));
    m = Map_Find(t.folder);
    if (t.kind)
        ROW(R_MAP + 1001, UR_INFO, TR(L"Mission", L"Mission"), KindName(&t), NULL);
    ROW(R_MAP + 1000, UR_INFO, t.kind ? TR(L"Map", L"Karte") : TR(L"Mission", L"Mission"), m >= 0 ? Map_Get(m)->name[g_de != 0] : L"", NULL);
    ROW(R_DIFF + 1000, UR_INFO, TR(L"Difficulty", L"Schwierigkeit"), DiffName(t.diff), NULL);
    if (!t.kind)
        ROW(R_FILMS + 1000, UR_INFO, TR(L"Films before the mission", L"Filme vor der Mission"), OnOff(t.films), NULL);
    ROW(R_ANY + 1000, UR_INFO, TR(L"Drop anywhere", L"Absetzen überall"), OnOff(t.anywhere), NULL);
    ROW(R_ORDERS + 1000, UR_INFO, TR(L"Call reinforcements", L"Verstärkung rufen"), OnOff(t.orders), NULL);
    for (m = cheats = 0; m < MC_COUNT; m++)
        cheats += t.allow >> m & 1;
    r = ROW(R_CHEATS + 1000, UR_INFO, TR(L"Cheats for you", L"Cheats für dich"), TR(L"none", L"keine"),
            cheats ? TR(L"In the mission you find them in this menu. Everything else is locked.",
                        L"In der Mission findest du sie hier im Menü. Alles andere ist gesperrt.") : NULL);
    if (cheats)
        _snwprintf(r->value, NEL(r->value) - 1, TR(L"%d allowed", L"%d erlaubt"), cheats);
    HEAD(TR(L"Start", L"Los geht's"));
    if (s_failed && t.state == HS_OPEN)
        ROW(R_AGAIN, UR_ACTION, TR(L"The mission is running", L"Die Mission läuft"), TR(L"Join again", L"Wieder beitreten"),
            TR(L"Your units are gone, but you see the objectives so far.", L"Deine Einheiten sind weg, aber du siehst die bisherigen Aufträge."));
    else
        Note(o, &n, max, t.state == HS_LOADING ? TR(L"The host is loading the mission. You follow automatically.", L"Der Host lädt die Mission. Du kommst von selbst nach.")
                       : TR(L"The host starts the mission. Your game then loads automatically.", L"Der Host startet die Mission. Du lädst dann von selbst."));
    ROW(R_CLOSE, UR_ACTION, TR(L"Leave the lobby", L"Lobby verlassen"), TR(L"Leave", L"Verlassen"), NULL);
    return n;
}

static int Rows(UiRow *o, int max)
{
    CoopInfo ci;
    Coop_Info(&ci);
    if (ci.loading || ci.running)
        return RowsMission(o, max, &ci);
    if (s_mode == L_HOST)
        return RowsHost(o, max);
    if (s_mode == L_MATE)
        return RowsMate(o, max);
    if (s_byCode)
        return RowsNet(o, max);
    return RowsOff(o, max, &ci);
}

static int Turn(int op, int v, int pos, int n)
{
    if (op == UO_SET)
        return v < 0 ? 0 : v >= n ? n - 1 : v;
    return (pos + (op == UO_STEP ? v : 1) + n) % n;
}

static void Act(int id, int op, int v)
{
    char ip[16];
    CoopInfo ci;
    Coop_Info(&ci);
    if (op == UO_TEXT) {
        const wchar_t *t = Menu_InputText();
        char b[64];
        if (id == R_NAME) {
            memset(s_name, 0, sizeof(s_name));
            lstrcpynW(s_name, t, NAMELEN);
            CleanW(s_name, NAMELEN);
            WideCharToMultiByte(CP_ACP, 0, s_name, -1, b, sizeof(b), NULL, NULL);
            b[sizeof(b) - 1] = 0;
            Keep("Name", b);
        } else if (id == R_ADDR) {
            wchar_t old[16];
            _snwprintf(old, NEL(old), L"%S", s_typed);
            t = Pasted(t, s_code[0] ? s_code : old);
            memset(b, 0, sizeof(b));
            WideCharToMultiByte(CP_ACP, 0, t, -1, b, sizeof(b) - 1, NULL, NULL);
            s_code[0] = 0;
            if (Net_IsCode(t) == 1)
                lstrcpynW(s_code, t, NEL(s_code));
            else if (Net_IsCode(t) == 2)
                Menu_Toast(6000, 1, TR(L"This is an answer. The one who has invited enters it.", L"Das ist eine Antwort. Die gibt der ein, der eingeladen hat."));
            else if (ParseIp(b, ip)) {
                strcpy(s_typed, ip);
                Keep("HostAddress", s_typed);
            } else if (!b[0])
                s_typed[0] = 0;
            else
                Menu_Toast(6000, 1, TR(L"This code is wrong, please check every character. (An address looks like this: 192.168.1.2)",
                                       L"Dieser Code stimmt nicht, bitte prüf jedes Zeichen. (Eine Adresse sieht so aus: 192.168.1.2)"));
        } else if (id == R_ANSWER) {
            const wchar_t *none = TR(L"(none)", L"(keine)");
            t = Pasted(t, s_answer[0] ? s_answer : none);
            s_answer[0] = 0;
            if (t[0] && wcscmp(t, none) != 0) {
                lstrcpynW(s_answer, t, NEL(s_answer));
                Net_Accept(s_answer);
            }
        }
        return;
    }
    if (op != UO_SET && op != UO_STEP && op != UO_RUN)
        return;
    if (id >= R_FOUND && id < R_FOUND + 8) {
        Found f;
        memset(&f, 0, sizeof(f));
        Lock();
        if (s_mode == L_SEARCH && id - R_FOUND < s_sh.nfound)
            f = s_sh.found[id - R_FOUND];
        Unlock();
        if (op == UO_RUN && f.ip[0] && !f.full && s_have) {
            Leave();
            Open(L_MATE, f.ip);
        }
        return;
    }
    if (id >= R_CHEAT0 && id < R_CHEAT0 + MC_COUNT) {
        DWORD bit = 1u << (id - R_CHEAT0);
        char list[400] = "";
        int k;
        s_pick = (op == UO_SET ? v != 0 : !(s_pick & bit)) ? s_pick | bit : s_pick & ~bit;
        for (k = 0; k < MC_COUNT; k++)
            if (s_pick >> k & 1)
                sprintf(list + strlen(list), "%s%s", list[0] ? "," : "", Cheat_McId(k));
        Keep("PartnerCheatList", list);
        return;
    }
    switch (id) {
    case R_CHEATS:
        KeepInt("PartnerCheats", s_cheat = Turn(op, v, s_cheat, 3));
        break;
    case R_OPEN:
        if (op == UO_RUN && s_have)
            Open(L_HOST, NULL);
        break;
    case R_SEARCH:
        if (op != UO_RUN || !s_have)
            break;
        if (s_mode == L_SEARCH)
            Stop();
        else
            Open(L_SEARCH, NULL);
        break;
    case R_JOIN:
        if (op != UO_RUN || !s_have)
            break;
        if (s_code[0])
            JoinCode();
        else if (s_typed[0])
            Open(L_MATE, s_typed);
        break;
    case R_INVITE:
        if (op == UO_RUN && s_mode == L_HOST) {
            s_answer[0] = 0;
            Net_Invite();
        }
        break;
    case R_CODE:
        if (op == UO_RUN) {
            NetInfo ni;
            char c[40];
            Net_Info(&ni);
            sprintf(c, "%.39S", ni.code);
            if (c[0] && Clip_Set(c))
                Menu_Toast(4000, 0, TR(L"Copied. Paste it into the chat with your friend", L"Kopiert. Füg ihn in den Chat mit deinem Freund ein"));
        }
        break;
    case R_CLOSE:
        if (op != UO_RUN)
            break;
        if (s_mode == L_MATE)
            Mate_Cancel();
        Leave();
        break;
    case R_MANUAL:
        if (ci.have)
            Coop_SetHost(op == UO_SET ? v != 0 : !ci.on);
        break;
    case R_CAMPAIGN:
        if (op == UO_RUN)
            Lobby_SetMission(NULL, NULL);
        break;
    case R_MAP:
        s_map = Turn(op, v, s_map, s_nmaps);
        Keep("Mission", Map_Get(s_maps[s_map])->folder);
        break;
    case R_DIFF:
        KeepInt("Difficulty", s_diff = Turn(op, v, s_diff, 4));
        break;
    case R_ANY:
        KeepInt("DropAnywhere", s_rules.anywhere = op == UO_SET ? v != 0 : !s_rules.anywhere);
        break;
    case R_FILMS:
        KeepInt("Films", s_films = op == UO_SET ? v != 0 : !s_films);
        break;
    case R_BRIEF:
        KeepInt("Briefing", s_rules.brief = op == UO_SET ? v != 0 : !s_rules.brief);
        break;
    case R_ORDERS:
        KeepInt("Reinforcements", s_rules.orders = op == UO_SET ? v != 0 : !s_rules.orders);
        break;
    case R_UNITS:
        if (ci.same)
            KeepInt("OwnBranch", s_rules.own = Turn(op, v, s_rules.own, 2));
        break;
    case R_TANKS:
        KeepInt("FirstTanks", s_rules.tanks = Turn(op, v, s_rules.tanks, 7));
        break;
    case R_BRANCH:
        s_role = Turn(op, v, s_role, NEL(k_role));
        Keep("Branch", k_role[s_role].key);
        break;
    case R_START:
        if (op == UO_RUN && s_mode == L_HOST) {
            Lock();
            s_startWant = s_sh.linked && s_sh.rd.ready;
            Unlock();
        }
        break;
    case R_READY:
        if (s_mode == L_MATE) {
            int now;
            Lock();
            now = s_sh.rd.ready;
            Unlock();
            Answer(op == UO_SET ? v != 0 : !now);
        }
        break;
    case R_AGAIN:
        if (op == UO_RUN && s_mode == L_MATE) {
            s_joinedRun = 0;
            s_failed = 0;
            Answer(1);
        }
        break;
    case R_ALONE:
        if (op == UO_RUN && ci.hold)
            Coop_StartAlone();
        break;
    case R_GIVETANKS:
        if (op == UO_RUN && ci.setUp)
            Coop_Give(3, 0);
        break;
    case R_GIVEPOINTS:
        if (op == UO_RUN && ci.setUp)
            Coop_Give(0, 1000);
        break;
    }
}

#include "coview.inc"

static const UiPage k_page = { PG_COOP, UIS_MISSIONS, IC_MAN, { L"Co-op", L"Koop" }, Rows, Act, NULL, NULL, NULL };

void Lobby_Install(int have)
{
    if (!s_ini) {
        s_ini = 1;
        InitializeCriticalSection(&s_cs);
        ReadIni();
    }
    s_have = have && s_nmaps > 0;
    Menu_AddPage(&k_page);
}
