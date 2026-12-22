/* Test of net.c: a host (A) and two partners (B, C) in one process with a played internet between them */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include "netside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <process.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "ws2_32.lib")

int g_de;
int t_port, t_ssdp;
int t_answer = 1500, t_knock = 1500, t_keep = 400, t_silent = 900, t_dead = 3000, t_upnp = 600, t_half = 60000;
volatile LONG t_blocks, t_sockets;
static int g_ok, g_bad, t_part;
static char t_log[1 << 20];
static CRITICAL_SECTION c_log, c_sim;
static const NetSide *const S[3] = { &A_side, &B_side, &C_side };
enum { A, B, C };

void Check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fflush(stdout);
    if (ok) g_ok++; else g_bad++;
}
void Log(const char *fmt, ...)
{
    size_t n;
    va_list a;
    EnterCriticalSection(&c_log);
    n = strlen(t_log);
    if (n < sizeof(t_log) - 600) {
        va_start(a, fmt);
        n += sprintf(t_log + n, "    %6lu ", GetTickCount() % 1000000);
        n += _vsnprintf(t_log + n, 500, fmt, a);
        va_end(a);
        strcpy(t_log + n, "\n");
    }
    LeaveCriticalSection(&c_log);
}
static double Now(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return c.QuadPart * 1000.0 / f.QuadPart; }
static DWORD Rnd(void) { static DWORD x = 2463534242u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x >> 3; }

/* the played internet */
enum { OPEN, CONE, CAREFUL, STERN };
enum { APART, HOME, SAMEPC };
#define ATTACKER 0x420012C6u                 /* 198.18.0.66 */
typedef struct { DWORD ip; WORD port, inner, outer; int forwarded; } Conn;
static struct {
    int nat[3], online[3], where, keepPort;
    double delay, jitter, loss, twice, late, kbs, queue;
    int cut;
    Conn conn[3][256]; int nconn[3];
    WORD coneOuter[3], coneInner[3];
    WORD fwdOuter, fwdInner;
    double busy[3];
    int stunAsked, packets, lost, biggest;
    WORD nextPort;
} sim;
typedef struct { double at; int n; WORD to, port; DWORD ip; BYTE b[1500]; } Way;
static Way *q_[16384]; static int nq;
static SOCKET simSock;
static HANDLE simWake;
static struct { BYTE b[1400]; int n, side; } old_[512]; static int nold;

static DWORD Wan(int side) { return side == A ? 0x016433C6u : side == B ? 0x027100CBu : 0x037100CBu; }
DWORD Sim_Stun(int side, int i) { return sim.online[side] ? 0x000200C0u | (DWORD)(10 + i) << 24 : 0; }                 /* 192.0.2.10 */
int Sim_Cards(int side, DWORD *c) { c[0] = 0x004DA8C0u | (DWORD)(10 + side) << 24; c[1] = 0x00FFFFFF; c[2] = 0x0100007F; c[3] = 0xFF; return 2; }

static void Later(int side, WORD to, DWORD ip, WORD port, const BYTE *b, int n)
{
    double t = Now(), at;
    int k, copies = 1;
    if (sim.cut) return;
    sim.packets++;
    if (n > sim.biggest) sim.biggest = n;
    if (sim.kbs > 0 && side >= 0) {
        if (sim.busy[side] < t) sim.busy[side] = t;
        if (sim.busy[side] - t > sim.queue) { sim.lost++; return; }
        sim.busy[side] += (n + 28) / sim.kbs;
        t = sim.busy[side];
    }
    if (Rnd() % 10000 < sim.loss * 10000) { sim.lost++; return; }
    if (Rnd() % 10000 < sim.twice * 10000) copies = 2;
    while (copies--) {
        Way *w;
        if (nq >= 16384 || (w = (Way *)malloc(sizeof(Way))) == NULL) { sim.lost++; return; }
        at = t + sim.delay + sim.jitter * (Rnd() % 1000) / 1000 + (Rnd() % 10000 < sim.late * 10000 ? sim.jitter * 3 + 5 : 0);
        w->at = at; w->n = n; w->to = to; w->ip = ip; w->port = port;
        memcpy(w->b, b, n);
        for (k = nq++; k > 0 && q_[(k - 1) / 2]->at > at; k = (k - 1) / 2) q_[k] = q_[(k - 1) / 2];
        q_[k] = w;
    }
    SetEvent(simWake);
}

static Conn *Outer(int side, WORD inner, DWORD ip, WORD port)                /* the router's table */
{
    int i;
    Conn *c;
    WORD outer = 0;
    for (i = 0; i < sim.nconn[side]; i++) {
        c = &sim.conn[side][i];
        if (c->ip == ip && c->port == port && c->inner == inner) return c;
    }
    if (sim.nat[side] == STERN) outer = htons(++sim.nextPort);
    else {
        if (!sim.coneOuter[side] || sim.coneInner[side] != inner) { sim.coneInner[side] = inner; sim.coneOuter[side] = sim.keepPort || sim.nat[side] == OPEN ? inner : htons(++sim.nextPort); }
        outer = sim.coneOuter[side];
    }
    c = &sim.conn[side][sim.nconn[side] < 256 ? sim.nconn[side]++ : Rnd() % 256];
    c->ip = ip; c->port = port; c->inner = inner; c->outer = outer; c->forwarded = 0;
    return c;
}

static void Arrive(int from, int side, DWORD ip, WORD port, WORD outer, const BYTE *b, int n)
{
    int i;
    if (!sim.online[side]) return;
    if (side == A && sim.fwdOuter && outer == sim.fwdOuter) {
        for (i = 0; i < sim.nconn[side]; i++)
            if (sim.conn[side][i].ip == ip && sim.conn[side][i].port == port && sim.conn[side][i].outer == outer) break;
        if (i == sim.nconn[side] && i < 256) {
            Conn *c = &sim.conn[side][sim.nconn[side]++];
            c->ip = ip; c->port = port; c->inner = sim.fwdInner; c->outer = outer; c->forwarded = 1;
        }
        Later(from, sim.fwdInner, ip, port, b, n);
        return;
    }
    if (sim.nat[side] == OPEN) { Later(from, outer, ip, port, b, n); return; }
    if (sim.nat[side] == CONE && outer == sim.coneOuter[side]) { Later(from, sim.coneInner[side], ip, port, b, n); return; }
    for (i = 0; i < sim.nconn[side]; i++) {
        Conn *c = &sim.conn[side][i];
        if (c->ip == ip && c->port == port && c->outer == outer) { Later(from, c->inner, ip, port, b, n); return; }
    }
}

int Sim_Send(int side, SOCKET s, const BYTE *b, int n, DWORD ip, WORD port)
{
    struct sockaddr_in me;
    int len = sizeof(me), i;
    WORD inner;
    memset(&me, 0, sizeof(me));
    getsockname(s, (struct sockaddr *)&me, &len);
    inner = me.sin_port;
    if (n > 1400) { Check(0, "packet too big for the internet"); return -1; }
    EnterCriticalSection(&c_sim);
    if (ip == 0x0100007F) {
        if (sim.where == SAMEPC) Later(side, port, 0x0100007F, inner, b, n);
    } else if ((ip & 0xFFFFFF) == 0x4DA8C0) {
        if (sim.where != APART) Later(side, port, 0x004DA8C0u | (DWORD)(10 + side) << 24, inner, b, n);
    } else if (sim.online[side]) {
        Conn *c = Outer(side, inner, ip, port);
        if (nold < 512 && b[0] >= 0xD0) { memcpy(old_[nold].b, b, n); old_[nold].n = n; old_[nold++].side = side; }
        if ((ip & 0xFFFFFF) == 0x0200C0 && port == htons(3478)) {
            BYTE r[64] = { 1, 1, 0, 12 };
            int x = !((ip >> 24) & 1);
            WORD p = c->outer; DWORD w = Wan(side);
            sim.stunAsked++;
            memcpy(r + 4, b + 4, 16);
            r[20] = 0; r[21] = (BYTE)(x ? 0x20 : 1); r[22] = 0; r[23] = 8; r[24] = 0; r[25] = 1;
            memcpy(r + 26, &p, 2); memcpy(r + 28, &w, 4);
            if (x) { r[26] ^= 0x21; r[27] ^= 0x12; for (i = 0; i < 4; i++) r[28 + i] ^= b[4 + i]; }
            Arrive(side, side, ip, port, c->outer, r, 32);
        } else
            for (i = 0; i < 3; i++)
                if (ip == Wan(i) && i != side && !(sim.where != APART)) Arrive(side, i, Wan(side), c->outer, port, b, n);
    }
    LeaveCriticalSection(&c_sim);
    return n;
}

int Sim_Recv(int side, SOCKET s, BYTE *b, int cap, DWORD *ip, WORD *port)
{
    BYTE t[1600];
    int n = recvfrom(s, (char *)t, sizeof(t), 0, NULL, NULL);
    (void)side;
    *ip = 0; *port = 0;
    if (n < 6) return n < 0 ? n : 0;
    memcpy(ip, t, 4); memcpy(port, t + 4, 2);
    n = min(n - 6, cap);
    memcpy(b, t + 6, n);
    return n;
}

static unsigned __stdcall SimThread(void *arg)
{
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    for (;;) {
        double wait = 20;
        EnterCriticalSection(&c_sim);
        while (nq) {
            Way *w = q_[0], *l;
            struct sockaddr_in a;
            BYTE t[1600];
            int k = 0, c;
            wait = w->at - Now();
            if (wait > 0) break;
            l = q_[--nq];
            while ((c = 2 * k + 1) < nq) { if (c + 1 < nq && q_[c + 1]->at < q_[c]->at) c++; if (q_[c]->at >= l->at) break; q_[k] = q_[c]; k = c; }
            q_[k] = l;
            memcpy(t, &w->ip, 4); memcpy(t + 4, &w->port, 2); memcpy(t + 6, w->b, w->n);
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET; a.sin_addr.s_addr = 0x0100007F; a.sin_port = w->to;
            sendto(simSock, (char *)t, w->n + 6, 0, (struct sockaddr *)&a, sizeof(a));
            free(w);
            wait = 20;
        }
        LeaveCriticalSection(&c_sim);
        WaitForSingleObject(simWake, wait < 1 ? 1 : (DWORD)wait);
    }
}

static void World(int natA, int natB, int where, int keepPort)
{
    EnterCriticalSection(&c_sim);
    while (nq) free(q_[--nq]);
    memset(&sim, 0, sizeof(sim));
    sim.nat[A] = natA; sim.nat[B] = natB; sim.nat[C] = CAREFUL;
    sim.online[A] = sim.online[B] = sim.online[C] = 1;
    sim.where = where; sim.keepPort = keepPort;
    sim.delay = 12; sim.jitter = 2;
    sim.nextPort = (WORD)(40000 + Rnd() % 9000);
    nold = 0;
    LeaveCriticalSection(&c_sim);
}
static void Line(double delay, double jitter, double loss, double twice, double late, double kbs, double queue)
{
    EnterCriticalSection(&c_sim);
    sim.delay = delay; sim.jitter = jitter; sim.loss = loss; sim.twice = twice; sim.late = late; sim.kbs = kbs; sim.queue = queue;
    sim.packets = sim.lost = 0;
    LeaveCriticalSection(&c_sim);
}

/* the played router (UPnP), only on 127.0.0.1 */
enum { R_OFF, R_GOOD, R_TAKEN, R_DOUBLE, R_NO, R_CHUNKED, R_MUTE };
static volatile int r_mode, r_adds, r_deletes;
static char r_last[4000];

static void Answer(SOCKET s, const char *status, const char *body)
{
    char t[4000];
    int n, i, k;
    if (r_mode == R_CHUNKED) {               /* in small bites */
        n = sprintf(t, "HTTP/1.1 %s\r\nTransfer-Encoding: chunked\r\n\r\n", status);
        for (i = 0; body[i]; i += k) { k = min(50, (int)strlen(body + i)); n += sprintf(t + n, "%x\r\n%.*s\r\n", k, k, body + i); }
        n += sprintf(t + n, "0\r\n\r\n");
        for (i = 0; i < n; i += k) { k = min(97, n - i); send(s, t + i, k, 0); Sleep(1); }
    } else {
        n = sprintf(t, "HTTP/1.1 %s\r\nContent-Type: text/xml\r\nContent-Length: %d\r\n\r\n%s", status, (int)strlen(body), body);
        send(s, t, n, 0);
    }
}

static unsigned __stdcall RouterThread(void *arg)
{
    SOCKET u = socket(AF_INET, SOCK_DGRAM, 0), l = socket(AF_INET, SOCK_STREAM, 0), s;
    struct sockaddr_in a, f;
    char b[4000], t[1500];
    (void)arg;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_addr.s_addr = 0x0100007F;
    a.sin_port = htons((WORD)t_ssdp); bind(u, (struct sockaddr *)&a, sizeof(a));
    a.sin_port = htons((WORD)(t_ssdp + 1)); bind(l, (struct sockaddr *)&a, sizeof(a)); listen(l, 5);
    for (;;) {
        fd_set r;
        int n, len = sizeof(f);
        FD_ZERO(&r); FD_SET(u, &r); FD_SET(l, &r);
        select(0, &r, NULL, NULL, NULL);
        if (FD_ISSET(u, &r) && (n = recvfrom(u, b, sizeof(b) - 1, 0, (struct sockaddr *)&f, &len)) > 0) {
            b[n] = 0;
            if (r_mode && strstr(b, "M-SEARCH") && strstr(b, "InternetGatewayDevice:1")) {
                n = sprintf(t, "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=120\r\nST: x\r\nLocation: http://127.0.0.1:%d/root.xml\r\n\r\n", t_ssdp + 1);
                sendto(u, t, n, 0, (struct sockaddr *)&f, len);
            }
        }
        if (!FD_ISSET(l, &r) || (s = accept(l, NULL, NULL)) == INVALID_SOCKET) continue;
        for (n = 0; n < (int)sizeof(b) - 1; ) {
            char *e, *c;
            int k = recv(s, b + n, sizeof(b) - 1 - n, 0);
            if (k <= 0) break;
            b[n += k] = 0;
            e = strstr(b, "\r\n\r\n");
            c = strstr(b, "Content-Length:");
            if (e && (!c || n >= e + 4 - b + atoi(c + 15))) break;
        }
        b[max(n, 0)] = 0;
        if (r_mode == R_MUTE) { Sleep(50); closesocket(s); continue; }
        if (!strncmp(b, "GET /root.xml ", 14))
            Answer(s, "200 OK", "<?xml version=\"1.0\"?><root><device><deviceList><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1"
                   "</serviceType><serviceId>a</serviceId><controlURL>/ctl/ip</controlURL></service></serviceList></device></deviceList></device></root>");
        else if (!strncmp(b, "POST /ctl/ip ", 13) && strstr(b, "#GetExternalIPAddress\"")) {
            struct in_addr w; w.s_addr = Wan(A);
            sprintf(t, "<s:Envelope><s:Body><u:R><NewExternalIPAddress>%s</NewExternalIPAddress></u:R></s:Body></s:Envelope>", r_mode == R_DOUBLE ? "10.0.0.5" : inet_ntoa(w));
            Answer(s, "200 OK", t);
        } else if (!strncmp(b, "POST /ctl/ip ", 13) && strstr(b, "#AddPortMapping\"")) {
            const char *x = strstr(b, "<NewExternalPort>"), *y = strstr(b, "<NewInternalPort>");
            int ext = x ? atoi(x + 17) : 0, in = y ? atoi(y + 17) : 0;
            strcpy(r_last, b);
            if (r_mode == R_NO || (r_mode == R_TAKEN && ext == t_port + 4))
                Answer(s, "500 Internal Server Error", r_mode == R_NO ? "<s:Fault><errorCode>501</errorCode></s:Fault>" : "<s:Fault><errorCode>718</errorCode></s:Fault>");
            else {
                r_adds++;
                EnterCriticalSection(&c_sim);
                if (r_mode != R_DOUBLE) { sim.fwdOuter = htons((WORD)ext); sim.fwdInner = htons((WORD)in); }
                LeaveCriticalSection(&c_sim);
                Answer(s, "200 OK", "<ok/>");
            }
        } else if (!strncmp(b, "POST /ctl/ip ", 13) && strstr(b, "#DeletePortMapping\"")) {
            r_deletes++;
            EnterCriticalSection(&c_sim); sim.fwdOuter = 0; LeaveCriticalSection(&c_sim);
            Answer(s, "200 OK", "<ok/>");
        } else
            Answer(s, "404 Not Found", "?");
        closesocket(s);
    }
}

/* lobby and game at the host, and what the partner sends them */
static void Fill(BYTE *b, int n, DWORD *x) { int i; for (i = 0; i < n; i++) { *x = *x * 1664525 + 1013904223; b[i] = (BYTE)(*x >> 24); } }
static volatile int v_hold;                  /* the game does not read for so long (ms) */
typedef struct { DWORD out, in, seed; } Head;

static int Exchange(SOCKET s, DWORD out, DWORD in, DWORD seedOut, DWORD seedIn, int hold, int ms)
{
    static __declspec(thread) BYTE o[16384], want[16384], got[16384];
    DWORD sent = 0, have = 0;
    int on = 0, off = 0, n, shut = 0, end = 0;
    double t0 = Now(), h = t0 + hold;
    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);
    for (;;) {
        fd_set r, w;
        struct timeval tv = { 0, 20000 };
        if (Now() - t0 > ms) { printf("    too slow: %lu of %lu out, %lu of %lu in\n", sent, out, have, in); return 0; }
        if (off == on && sent < out) { on = min((int)sizeof(o), (int)(out - sent)); off = 0; Fill(o, on, &seedOut); }
        if (sent == out && !shut) { shutdown(s, SD_SEND); shut = 1; }
        FD_ZERO(&r); FD_ZERO(&w);
        if (end && shut) return 1;
        if (Now() >= h && !end) FD_SET(s, &r);
        if (off < on) FD_SET(s, &w);
        if (!r.fd_count && !w.fd_count) { Sleep(5); continue; }
        select(0, &r, &w, NULL, &tv);
        if (FD_ISSET(s, &w)) {
            n = send(s, (char *)o + off, on - off, 0);
            if (n > 0) { off += n; sent += n; }
            else if (WSAGetLastError() != WSAEWOULDBLOCK) { printf("    send error %d after %lu\n", WSAGetLastError(), sent); return 0; }
        }
        if (FD_ISSET(s, &r)) {
            n = recv(s, (char *)got, sizeof(got), 0);
            if (n == 0) { end = 1; if (have != in) { printf("    closed early: %lu of %lu out, %lu of %lu in\n", sent, out, have, in); return 0; } continue; }
            if (n < 0) { if (WSAGetLastError() == WSAEWOULDBLOCK) continue; printf("    receive error %d after %lu\n", WSAGetLastError(), have); return 0; }
            Fill(want, n, &seedIn);
            if (memcmp(want, got, n) != 0) { printf("    wrong data after %lu\n", have); return 0; }
            have += n;
        }
    }
}

static volatile LONG v_served, v_bad, v_open;
static unsigned __stdcall ServeOne(void *p)
{
    SOCKET s = (SOCKET)p;
    Head h;
    int n = 0, k, on = 1;
    InterlockedIncrement(&v_open);
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof(on));
    while (n < (int)sizeof(h) && (k = recv(s, (char *)&h + n, sizeof(h) - n, 0)) > 0) n += k;
    if (n == sizeof(h) && h.seed == 0) {                                     /* echo */
        char b[4096];
        while ((k = recv(s, b, sizeof(b), 0)) > 0) send(s, b, k, 0);
    } else if (n == sizeof(h)) {
        if (Exchange(s, h.in, h.out, h.seed + 1, h.seed, v_hold, 60000)) InterlockedIncrement(&v_served); else InterlockedIncrement(&v_bad);
    }
    closesocket(s);
    InterlockedDecrement(&v_open);
    return 0;
}
static unsigned __stdcall ServeThread(void *p)
{
    SOCKET l = (SOCKET)p, s;
    while ((s = accept(l, NULL, NULL)) != INVALID_SOCKET) CloseHandle((HANDLE)_beginthreadex(NULL, 0, ServeOne, (void *)s, 0, NULL));
    return 0;
}
static void Serve(int svc)
{
    SOCKET l = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    BOOL on = 1;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_addr.s_addr = 0x0100007F; a.sin_port = htons((WORD)(t_port + svc));
    setsockopt(l, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&on, sizeof(on));
    if (bind(l, (struct sockaddr *)&a, sizeof(a)) || listen(l, 20)) { printf("port %d taken\n", t_port + svc); exit(2); }
    CloseHandle((HANDLE)_beginthreadex(NULL, 0, ServeThread, (void *)l, 0, NULL));
}

static SOCKET Dial(int side, int svc)
{
    const char *ip = S[side]->address();
    SOCKET s;
    struct sockaddr_in a;
    int on = 1;
    if (!ip) return INVALID_SOCKET;
    s = socket(AF_INET, SOCK_STREAM, 0);
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_addr.s_addr = inet_addr(ip); a.sin_port = htons((WORD)S[side]->port(t_port + svc));
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&on, sizeof(on));
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) { closesocket(s); return INVALID_SOCKET; }
    return s;
}
typedef struct { int side, svc; DWORD out, in; int hold, ms, ok; double took; } Job;
static unsigned __stdcall JobThread(void *p)
{
    Job *j = (Job *)p;
    Head h = { j->out, j->in, 77 + j->out };
    double t = Now();
    SOCKET s = Dial(j->side, j->svc);
    j->ok = 0;
    if (s != INVALID_SOCKET) {
        send(s, (char *)&h, sizeof(h), 0);
        j->ok = Exchange(s, h.out, h.in, h.seed, h.seed + 1, j->hold, j->ms);
        closesocket(s);
    }
    j->took = Now() - t;
    return 0;
}
static HANDLE Go(Job *j) { return (HANDLE)_beginthreadex(NULL, 0, JobThread, j, 0, NULL); }
static int Done(HANDLE h, int ms) { int r = WaitForSingleObject(h, ms) == WAIT_OBJECT_0; CloseHandle(h); return r; }
static int Carry(int side, int svc, DWORD out, DWORD in, int ms)
{
    Job j = { side, svc, out, in, 0, ms };
    return Done(Go(&j), ms + 2000) && j.ok;
}

static int Echo(int side, int svc, int count, int pause, double *avg, double *worst)
{
    Head h = { 0, 0, 0 };
    SOCKET s = Dial(side, svc);
    int i, k, n, ms = 8000;
    *avg = *worst = 0;
    if (s == INVALID_SOCKET) return 0;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms));
    send(s, (char *)&h, sizeof(h), 0);
    for (i = 0; i < count; i++) {
        BYTE b[64], r[64];
        double t = Now();
        for (k = 0; k < 64; k++) b[k] = (BYTE)(i * 3 + k);
        send(s, (char *)b, 64, 0);
        for (n = 0; n < 64 && (k = recv(s, (char *)r + n, 64 - n, 0)) > 0; ) n += k;
        if (n < 64 || memcmp(b, r, 64)) { closesocket(s); return 0; }
        t = Now() - t;
        *avg += t / count;
        if (t > *worst) *worst = t;
        if (pause) Sleep(pause);
    }
    closesocket(s);
    return 1;
}

/* helpers for the parts */
static NetInfo I(int side) { NetInfo n; S[side]->info(&n); return n; }
static int St(int side) { return I(side).state; }
static void Frames(int ms) { double t = Now(); int i; do { for (i = 0; i < 3; i++) S[i]->frame(); Sleep(5); } while (Now() - t < ms); }
#define UNTIL(cond, ms) do { double t_ = Now(); while (!(cond) && Now() - t_ < (ms)) Frames(5); } while (0)
static int Text(int side, const wchar_t *part) { return wcsstr(I(side).text, part) != NULL; }
static void AllStop(void)
{
    int i;
    for (i = 0; i < 3; i++) S[i]->stop();
    UNTIL(!A_side.running() && !B_side.running() && !C_side.running(), 8000);
}
static int Clean(void) { AllStop(); return !A_side.running() && !B_side.running() && !C_side.running() && !t_blocks && !t_sockets; }
static int Invite(wchar_t *code)
{
    A_side.invite();
    UNTIL(St(A) == NI_CODE, 5000);
    lstrcpynW(code, I(A).code, 40);
    return St(A) == NI_CODE && A_side.isCode(code) == 1;
}
static int Both(int side, int ms) { UNTIL(St(A) == NI_LINKED && St(side) == NI_LINKED, ms); return St(A) == NI_LINKED && St(side) == NI_LINKED; }
static int Link(int natA, int natB)
{
    wchar_t code[40];
    World(natA, natB, APART, 1);
    if (!Invite(code)) return 0;
    B_side.join(code);
    return Both(B, 5000);
}

/* part 2: every kind of router */
static void Way1(const char *what, int natA, int natB, int where, int router, int keepPort, int expect, int answer)
{
    wchar_t code[40] = L"", ans[40] = L"";
    char t[200];
    double t0, tCode, tLink = 0;
    int ok, needed = 0, adds = r_adds, dels = r_deletes, w0 = g_bad;
    World(natA, natB, where, keepPort);
    r_mode = router;
    t0 = Now();
    ok = Invite(code);
    tCode = Now() - t0;
    t0 = Now();
    B_side.join(code);
    UNTIL((St(A) == NI_LINKED && St(B) == NI_LINKED) || St(B) == NI_ANSWER || St(B) == NI_FAILED, 5000);
    if (St(B) == NI_ANSWER) {
        needed = 1;
        lstrcpynW(ans, I(B).code, 40);
        ok &= A_side.isCode(ans) == 2;
        A_side.accept(ans);
        t0 = Now();
        UNTIL((St(A) == NI_LINKED && St(B) == NI_LINKED) || St(A) == NI_FAILED, 6000);
    }
    tLink = Now() - t0;
    if (expect) ok &= St(A) == NI_LINKED && St(B) == NI_LINKED && needed == answer && Carry(B, 0, 3000, 50000, 4000) && Carry(B, 1, 50000, 3000, 4000);
    else ok &= St(A) != NI_LINKED && St(B) != NI_LINKED;
    sprintf(t, "%-58s code after %4.0f ms, %s %4.0f ms", what, tCode, expect ? needed ? "linked, answer +" : "linked after    " : "refused after   ", tLink);
    Check(ok, t);
    if (!expect) { Check(Text(A, L"strict") && Text(B, L"strict"), "... both are told that the routers are strict and what helps"); }
    if (g_bad != w0) printf("    states %d %d, codes %ls %ls\n    A: %ls\n    B: %ls\n", St(A), St(B), code, ans, I(A).text, I(B).text);
    ok = Clean();
    if (router == R_GOOD || router == R_TAKEN || router == R_CHUNKED || router == R_DOUBLE) ok &= r_adds > adds && r_deletes > dels && !sim.fwdOuter;
    if (!ok) { sprintf(t, "... and everything is given back (threads %d%d, blocks %ld, sockets %ld, opened %d, closed %d)", A_side.running(), B_side.running(), t_blocks, t_sockets, r_adds - adds, r_deletes - dels); Check(0, t); }
    r_mode = R_OFF;
}

static void Part2(void)
{
    Serve(0); Serve(1);
    Way1("no router at the host", OPEN, CAREFUL, APART, R_OFF, 1, 1, 0);
    Way1("friendly router at the host, port changed", CONE, CAREFUL, APART, R_OFF, 0, 1, 0);
    Way1("friendly router, partner strict", CONE, STERN, APART, R_OFF, 1, 1, 0);
    Way1("both routers only let answers in", CAREFUL, CAREFUL, APART, R_OFF, 1, 1, 1);
    Way1("... and change the ports", CAREFUL, CAREFUL, APART, R_OFF, 0, 1, 1);
    Way1("both strict", STERN, STERN, APART, R_OFF, 0, 0, 1);
    Way1("same home network, router lets nobody back in", CAREFUL, CAREFUL, HOME, R_OFF, 1, 1, 0);
    Way1("two games on one PC", CAREFUL, CAREFUL, SAMEPC, R_OFF, 1, 1, 0);
    Way1("UPnP refused", CAREFUL, CAREFUL, APART, R_NO, 1, 1, 1);
    Way1("UPnP router does not answer", CAREFUL, CAREFUL, APART, R_MUTE, 1, 1, 1);
    Check(Clean(), "everything is given back");
}

static void Part5(void)
{
    wchar_t code[40], c2[40];
    NetInfo n;
    Serve(0); Serve(1);
    Way1("UPnP opens the port", CAREFUL, CAREFUL, APART, R_GOOD, 1, 1, 0);
    Way1("UPnP, both strict", STERN, STERN, APART, R_GOOD, 0, 1, 0);
    Way1("UPnP, port already taken by another PC", CAREFUL, STERN, APART, R_TAKEN, 1, 1, 0);
    Way1("UPnP, answers in small bites", CAREFUL, STERN, APART, R_CHUNKED, 1, 1, 0);
    Way1("UPnP of the inner of two routers", CAREFUL, CAREFUL, APART, R_DOUBLE, 1, 1, 1);
    r_mode = R_GOOD; World(CAREFUL, CAREFUL, APART, 1);
    Check(Invite(code) && strstr(r_last, "<NewProtocol>UDP</NewProtocol>") && strstr(r_last, "<NewLeaseDuration>3600</NewLeaseDuration>") && strstr(r_last, "<NewInternalClient>127.0.0.1</NewInternalClient>"),
          "the router is asked for one UDP port, for this PC, for an hour");
    AllStop(); r_mode = R_OFF;
    /* no internet */
    World(CAREFUL, CAREFUL, HOME, 1); sim.online[A] = sim.online[B] = 0;
    A_side.invite(); UNTIL(St(A) == NI_CODE, 5000); lstrcpynW(code, I(A).code, 40);
    Check(St(A) == NI_CODE && Text(A, L"home network"), "no internet: the code says that it is for the home network");
    B_side.join(code);
    Check(Both(B, 4000), "... and works there");
    AllStop();
    World(CAREFUL, CAREFUL, APART, 1); sim.online[B] = 0;
    Invite(code); B_side.join(code); UNTIL(St(B) == NI_FAILED, 6000);
    Check(St(B) == NI_FAILED && Text(B, L"online"), "partner without internet is told so");
    sim.online[B] = 1; AllStop();
    /* wrong codes */
    B_side.join(L"abc"); n = I(B);
    Check(n.state == NI_FAILED && wcsstr(n.text, L"check every character") && !B_side.address(), "a wrong code is refused at once");
    World(CAREFUL, CAREFUL, APART, 1);
    Invite(code); B_side.join(code); UNTIL(St(B) == NI_ANSWER, 5000); lstrcpynW(c2, I(B).code, 40);
    B_side.join(c2);
    Check(St(B) == NI_FAILED, "the answer is no invitation");
    A_side.accept(L"nonsense"); UNTIL(Text(A, L"does not belong"), 1000);
    Check(Text(A, L"does not belong") && St(A) == NI_CODE, "a wrong answer is refused, the code stays");
    A_side.invite(); UNTIL(St(A) == NI_CODE, 5000);
    A_side.accept(c2); UNTIL(Text(A, L"does not belong"), 1000);
    Check(Text(A, L"does not belong") && wcscmp(I(A).code, code) != 0, "the answer to an older invitation is refused");
    A_side.accept(code); Frames(100);
    Check(Text(A, L"does not belong"), "his own invitation is no answer");
    g_de = 1; Check(Text(A, L"gehört nicht"), "... in German"); g_de = 0;
    Check(Clean(), "everything is given back");
}

/* part 3: the tunnel */
static void Rate(const char *what, int ok, double mb, double ms)
{
    char t[200];
    sprintf(t, "%s: %.1f MB in %.1f s = %.0f KB/s (%d packets, %d lost)", what, mb, ms / 1000, mb * 1024 / (ms / 1000), sim.packets, sim.lost);
    Check(ok, t);
}
static void Part3(void)
{
    Job j[8];
    HANDLE h[8];
    char t[200];
    double avg, worst, t0;
    int i, ok, k;
    SOCKET s, many[12];
    Serve(0); Serve(1);
    Check(Link(OPEN, CAREFUL), "linked");
    Line(15, 1, 0, 0, 0, 0, 0);
    j[0] = (Job){ B, 1, 1000, 12 << 20, 0, 20000 };
    Done(Go(&j[0]), 22000); Rate("good line, 30 ms", j[0].ok, 12, j[0].took);
    Check(sim.lost == 0 && sim.packets < 12 * 1024 * 1024 / 1000 * 3 / 2, "... without needless repeats");
    ok = Echo(B, 0, 60, 5, &avg, &worst);
    sprintf(t, "small messages on it: %.0f ms, at worst %.0f ms", avg, worst); Check(ok && avg < 45, t);
    sprintf(t, "ping shown: %d ms", I(B).ping); Check(I(B).ping >= 28 && I(B).ping <= 45, t);

    Line(20, 15, 0.10, 0.03, 0.05, 0, 0);
    j[0] = (Job){ B, 1, 3 << 19, 3 << 19, 0, 25000 };
    h[0] = Go(&j[0]); Sleep(300);
    ok = Echo(B, 0, 60, 0, &avg, &worst);
    k = Done(h[0], 26000);
    Rate("10 % lost, 3 % twice, 5 % late, 40-70 ms, both ways", k && j[0].ok, 3, j[0].took);
    sprintf(t, "small messages next to it: %.0f ms, at worst %.0f ms", avg, worst); Check(ok && avg < 220 && worst < 1500, t);

    Line(20, 2, 0, 0, 0, 250, 80);
    j[0] = (Job){ B, 1, 1000, 1 << 20, 0, 20000 };
    h[0] = Go(&j[0]); Sleep(300);
    ok = Echo(B, 0, 40, 0, &avg, &worst);
    k = Done(h[0], 21000);
    Rate("slow line, 250 KB/s", k && j[0].ok && j[0].took < 7000 && sim.lost < sim.packets / 8, 1, j[0].took);
    sprintf(t, "small messages next to it: %.0f ms, at worst %.0f ms", avg, worst); Check(ok && avg < 250, t);

    Line(5, 1, 0, 0, 0, 0, 0);
    v_hold = 1500;
    j[0] = (Job){ B, 1, 2 << 20, 1000, 0, 10000 };
    h[0] = Go(&j[0]); Sleep(200);
    ok = Echo(B, 0, 60, 5, &avg, &worst);
    k = Done(h[0], 11000);
    sprintf(t, "one side does not read for a while: nothing lost, the other connection still %.0f ms", avg); Check(k && j[0].ok && ok && avg < 30, t);
    v_hold = 0;

    for (i = 0; i < 6; i++) { j[i] = (Job){ B, i & 1, 300000 + i, 200000 + i, 0, 10000 }; h[i] = Go(&j[i]); }
    for (ok = 1, i = 0; i < 6; i++) ok &= Done(h[i], 11000) && j[i].ok;
    Check(ok, "six connections at once");
    Line(2, 0, 0, 0, 0, 0, 0);
    t0 = Now(); for (ok = 1, i = 0; i < 150 && ok; i++) ok = Carry(B, i & 1, 100 + i, 2000, 3000);
    sprintf(t, "150 connections one after the other (%d ok, %.0f ms each)", i, (Now() - t0) / 150); Check(ok, t);
    for (i = 0; i < 12; i++) many[i] = Dial(B, 0);
    Sleep(200);
    for (k = i = 0; i < 12; i++) { char c; u_long nb = 1; ioctlsocket(many[i], FIONBIO, &nb); if (many[i] != INVALID_SOCKET && recv(many[i], &c, 1, 0) < 0 && WSAGetLastError() == WSAEWOULDBLOCK) k++; }
    for (i = 0; i < 12; i++) closesocket(many[i]);
    sprintf(t, "of twelve at the same time eight stay, the others are closed (%d)", k); Check(k == 8, t);
    UNTIL(!v_open, 3000); Frames(100);
    Check(!v_open && Carry(B, 1, 5000, 5000, 3000), "all of them end at the host too, a new one works");
    s = Dial(B, 2); k = 1; if (s != INVALID_SOCKET) { char c; int ms = 3000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms)); t0 = Now(); k = recv(s, &c, 1, 0); closesocket(s); }
    Check(s != INVALID_SOCKET && k <= 0 && Now() - t0 < 2500, "nobody listens at the host: closed at once");
    { Head hd = { 5 << 20, 0, 9 }; struct linger hard = { 1, 0 }; char b[8192] = { 0 };
      s = Dial(B, 1); send(s, (char *)&hd, sizeof(hd), 0); for (i = 0; i < 40; i++) send(s, b, sizeof(b), 0);
      setsockopt(s, SOL_SOCKET, SO_LINGER, (char *)&hard, sizeof(hard)); closesocket(s); UNTIL(!v_open, 3000); }
    Check(!v_open && Carry(B, 1, 5000, 5000, 3000), "a connection torn off in the middle ends at the host too");
    Check(v_bad <= 1, "the host's game has received every byte too, except on the torn one");
    sprintf(t, "biggest packet %d bytes", sim.biggest); Check(sim.biggest <= 1200, t);
    t0 = Now(); B_side.stop(); UNTIL(St(A) == NI_CODE, 3000);
    sprintf(t, "partner leaves: the host knows after %.0f ms, his code still counts", Now() - t0); Check(St(A) == NI_CODE && Text(A, L"is gone"), t);
    Check(Clean(), "everything is given back");
}

/* part 4: interruptions, attackers, stopping at any time */
static void Cut(int on) { EnterCriticalSection(&c_sim); sim.cut = on; LeaveCriticalSection(&c_sim); }
static void NewPort(int side) { EnterCriticalSection(&c_sim); sim.nconn[side] = 0; sim.coneOuter[side] = 0; sim.keepPort = 0; LeaveCriticalSection(&c_sim); }

static void Attack(int side, int rounds)
{
    int i, k, n;
    BYTE b[1400];
    WORD to = side == A ? sim.coneInner[A] : sim.coneInner[B];
    for (i = 0; i < rounds; i++) {
        EnterCriticalSection(&c_sim);
        if (i % 4 == 3 || !nold) { n = 1 + Rnd() % 1300; for (k = 0; k < n; k++) b[k] = (BYTE)Rnd(); if (i & 4) b[0] = (BYTE)(0xD0 + Rnd() % 5); }
        else {
            k = i / 4 % nold; n = old_[k].n; memcpy(b, old_[k].b, n);
            if (i % 4 == 1) b[Rnd() % n] ^= 1 << Rnd() % 8;
            if (i % 4 == 2) n = Rnd() % n + 1;
        }
        Later(-1, to, ATTACKER, htons(666), b, n);
        LeaveCriticalSection(&c_sim);
        if (i % 50 == 0) Sleep(1);
    }
}

static void Part4(void)
{
    wchar_t code[40], c2[40];
    char t[200];
    Job j;
    HANDLE h;
    double t0;
    int i, ok;
    Serve(0); Serve(1);
    Check(Link(OPEN, CONE), "linked");
    j = (Job){ B, 1, 3 << 20, 3 << 20, 0, 15000 };
    Line(10, 2, 0.01, 0, 0, 2000, 100);
    h = Go(&j); Sleep(300); Cut(1); Frames(1300);
    ok = Text(A, L"interrupted") && Text(B, L"interrupted") && St(A) == NI_LINKED;
    Cut(0);
    Check(Done(h, 16000) && j.ok && ok, "line dead for a moment: shown, then the same connection goes on, nothing lost");
    j = (Job){ B, 1, 2 << 20, 2 << 20, 0, 15000 };
    h = Go(&j); Sleep(300); NewPort(B);
    Check(Done(h, 16000) && j.ok, "the partner's router changes his port: goes on");
    j = (Job){ B, 1, 2 << 20, 2 << 20, 0, 15000 }; sim.nat[A] = CONE;
    h = Go(&j); Sleep(300); NewPort(A);
    Check(Done(h, 16000) && j.ok, "the host's router changes his port: goes on");
    UNTIL(!v_open, 3000);
    Check(!v_open && !v_bad, "the host's game has received every byte too");
    AllStop();
    Check(Link(CONE, CAREFUL), "linked again"); lstrcpynW(code, I(A).code, 40);
    Cut(1); UNTIL(St(A) == NI_CODE, 5000); NewPort(A); Cut(0); UNTIL(wcscmp(I(A).code, code) != 0, 4000);
    Check(St(A) == NI_CODE && A_side.isCode(I(A).code) == 1 && wcscmp(I(A).code, code) != 0 && Text(A, L"Send this code"), "the host has a new address: new code, he is told to send it");
    B_side.join(I(A).code);
    Check(Both(B, 4000), "... which brings both together again");
    AllStop();
    Check(Link(OPEN, CAREFUL), "linked again"); lstrcpynW(code, I(A).code, 40);
    { SOCKET s = Dial(B, 1); char c; int ms = 6000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms));
      Cut(1); t0 = Now(); i = recv(s, &c, 1, 0); sprintf(t, "line dead for good: the game is told after %.1f s", (Now() - t0) / 1000);
      Check(i <= 0 && Now() - t0 > 2000 && Now() - t0 < 4500, t); closesocket(s); }
    UNTIL(St(A) == NI_CODE, 2000);
    Check(St(A) == NI_CODE && Text(A, L"still counts") && St(B) != NI_LINKED, "... the host waits with the same code");
    Cut(0); t0 = Now(); ok = Both(B, 4000);
    sprintf(t, "line back: linked again after %.0f ms", Now() - t0); Check(ok && Carry(B, 0, 10000, 10000, 4000), t);
    /* strangers */
    t0 = Now(); j = (Job){ B, 1, 2 << 20, 2 << 20, 0, 20000 }; h = Go(&j);
    sim.coneInner[A] = htons((WORD)(t_port + 4));
    Attack(A, 12000);
    Check(Done(h, 21000) && j.ok && St(A) == NI_LINKED && St(B) == NI_LINKED, "12000 old, changed and random packets at the host: no harm");
    sim.coneInner[B] = htons((WORD)(t_port + 5));
    Attack(B, 8000);
    Check(Carry(B, 1, 100000, 100000, 5000) && St(B) == NI_LINKED, "8000 at the partner: no harm");
    C_side.join(code); UNTIL(St(C) == NI_FAILED, 3000);
    Check(St(C) == NI_FAILED && Text(C, L"Somebody else") && St(A) == NI_LINKED && Carry(B, 0, 1000, 1000, 3000), "a second partner with the same code is refused, the first stays");
    B_side.stop();
    Check(Both(C, 4000) && Carry(C, 0, 1000, 1000, 3000), "... and comes in when the first has left");
    C_side.stop(); UNTIL(St(A) == NI_CODE, 2000);
    Attack(A, 4000); Frames(200);
    Check(St(A) == NI_CODE, "the packets of the old link played back: nobody comes in");
    B_side.join(code); Check(Both(B, 4000), "the first one comes again with the same code");
    A_side.stop(); t0 = Now(); UNTIL(St(B) == NI_FAILED, 3000);
    sprintf(t, "host leaves: the partner is told after %.0f ms", Now() - t0); Check(St(B) == NI_FAILED && Text(B, L"ended") && !B_side.address(), t);
    AllStop();
    World(OPEN, CAREFUL, APART, 1);
    Invite(code); Invite(c2);
    B_side.join(code); Frames(1800);
    Check(wcscmp(code, c2) != 0 && St(A) == NI_CODE && St(B) != NI_LINKED, "a new invitation makes the old code worthless");
    B_side.join(c2); Check(Both(B, 4000), "... the new one works");
    Check(Clean(), "everything is given back");
}

static void Part6(void)
{
    char t[200];
    Job j;
    HANDLE h;
    double t0, worst = 0;
    int i, ok;
    Serve(0); Serve(1);
    r_mode = R_GOOD;
    for (ok = 1, i = 0; i < 24 && ok; i++) {
        World(i & 1 ? OPEN : CAREFUL, CAREFUL, APART, 1);
        A_side.invite(); Frames(i * 37 % 400);
        if (i % 3) { UNTIL(St(A) == NI_CODE, 3000); B_side.join(I(A).code); Frames(i * 53 % 300); }
        if (i % 4 == 1) { j = (Job){ B, 1, 1 << 20, 1 << 20, 0, 300 }; if (B_side.address()) { h = Go(&j); Sleep(30); if (i & 8) B_side.stop(); else A_side.stop(); WaitForSingleObject(h, 5000); CloseHandle(h); } }
        if (i % 5 == 2) { B_side.stop(); B_side.join(I(A).code); A_side.invite(); }
        t0 = Now(); ok = Clean(); if (Now() - t0 > worst) worst = Now() - t0;
    }
    r_mode = R_OFF;
    sprintf(t, "stopped at 24 different moments: nothing left behind (%d, blocks %ld, sockets %ld), at worst %.0f ms", i, t_blocks, t_sockets, worst); Check(ok && worst < 3000, t);
    Check(!sim.fwdOuter, "no port left open in the router");
    Check(!strstr(t_log, "exception"), "no exception in any of it");
}

int main(int argc, char **argv)
{
    WSADATA wd;
    struct sockaddr_in a;
    int part = argc > 2 ? atoi(argv[2]) : 0, i;
    if (!part) {
        for (i = 1; i <= 6; i++) { char c[MAX_PATH + 20]; sprintf(c, "\"\"%s\" part %d\"", argv[0], i); part |= system(c); }
        return part != 0;
    }
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    t_part = part;
    InitializeCriticalSection(&c_log); InitializeCriticalSection(&c_sim);
    timeBeginPeriod(1);
    WSAStartup(MAKEWORD(2, 2), &wd);
    t_port = 48600 + part * 20; t_ssdp = t_port + 12;
    simWake = CreateEvent(NULL, FALSE, FALSE, NULL);
    simSock = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_addr.s_addr = 0x0100007F;
    bind(simSock, (struct sockaddr *)&a, sizeof(a));
    _beginthreadex(NULL, 0, SimThread, NULL, 0, NULL);
    _beginthreadex(NULL, 0, RouterThread, NULL, 0, NULL);
    printf("nettest part %d\n", part);
    if (part == 1) { A_side.unit(); Check(!t_blocks && !t_sockets, "everything is given back"); }
    if (part == 2) Part2();
    if (part == 3) Part3();
    if (part == 4) Part4();
    if (part == 5) Part5();
    if (part == 6) Part6();
    if (g_bad || getenv("NETLOG")) printf("--- log ---\n%s", t_log);
    printf("nettest part %d: %d ok, %d failed\n", part, g_ok, g_bad);
    return g_bad != 0;
}
