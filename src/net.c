/* internet connection with an invitation code */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wicfix.h"
#include "net.h"
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define MS(x)  ((LONGLONG)(x) * 1000)

#ifndef NET_PORT
/* what goes through: lobby, game (COOP_PORT), voice chat of the game */
static const WORD k_svc[] = { 48020, 48000, 52999 };
#define NET_SVC(i) k_svc[i]
#define NET_PORT   48022
#define NET_BIND   htonl(INADDR_ANY)
#define NET_LAN    1
#define NET_SSDP   inet_addr("239.255.255.250"), 1900
#define T_ANSWER   4000                      /* ms until the partner gets an answer code */
#define T_KNOCK    15000
#define T_KEEP     2000
#define T_SILENT   4500
#define T_DEAD     15000
#define T_UPNP     3000
#define T_HALF     60000
#endif
#define NTRY       4
#define PROTO      1
#define MAXPKT     1200
#define MAXDATA    1060
#define NSVC       3
#define NSTREAM    8
#define OUTBUF     0x80000u                  /* per connection */
#define INBUF      0x40000u
#define NSEG       1024
#define NRANGE     64
#define NSENT      4096
#define NACK       256
#define MAXFLY     240
#define MINCWND    (8 * MAXPKT)
#define MAXCWND    (MAXFLY * MAXPKT)
#define STRETCH    200000

/* ChaCha20-Poly1305 (RFC 8439), HChaCha20 as key derivation */
static DWORD Rd32(const BYTE *p) { DWORD v; memcpy(&v, p, 4); return v; }
static void Wr32(BYTE *p, DWORD v) { memcpy(p, &v, 4); }
#define QR(a, b, c, d) (a += b, d = _rotl(d ^ a, 16), c += d, b = _rotl(b ^ c, 12), a += b, d = _rotl(d ^ a, 8), c += d, b = _rotl(b ^ c, 7))

static void ChaRounds(DWORD x[16])
{
    int i;
    for (i = 0; i < 10; i++) {
        QR(x[0], x[4], x[8], x[12]); QR(x[1], x[5], x[9], x[13]); QR(x[2], x[6], x[10], x[14]); QR(x[3], x[7], x[11], x[15]);
        QR(x[0], x[5], x[10], x[15]); QR(x[1], x[6], x[11], x[12]); QR(x[2], x[7], x[8], x[13]); QR(x[3], x[4], x[9], x[14]);
    }
}

static void ChaInit(DWORD x[16], const BYTE key[32], const BYTE last[16])
{
    memcpy(x, "expand 32-byte k", 16);
    memcpy(x + 4, key, 32);
    memcpy(x + 12, last, 16);
}

static void ChaXor(const BYTE key[32], DWORD ctr, const BYTE nonce[12], BYTE *p, int n)
{
    DWORD s[16], x[16];
    BYTE last[16];
    int i;
    Wr32(last, ctr);
    memcpy(last + 4, nonce, 12);
    ChaInit(s, key, last);
    while (n > 0) {
        memcpy(x, s, sizeof(x));
        ChaRounds(x);
        for (i = 0; i < 16; i++)
            x[i] += s[i];
        for (i = 0; i < 64 && i < n; i++)
            p[i] ^= ((BYTE *)x)[i];
        p += 64;
        n -= 64;
        s[12]++;
    }
}

static void HCha(const BYTE key[32], const BYTE in[16], BYTE out[32])
{
    DWORD x[16];
    ChaInit(x, key, in);
    ChaRounds(x);
    memcpy(out, x, 16);
    memcpy(out + 16, x + 12, 16);
}

typedef struct { DWORD r[5], h[5], pad[4]; } Poly;

static void PolyInit(Poly *p, const BYTE key[32])
{
    memset(p, 0, sizeof(*p));
    p->r[0] = Rd32(key) & 0x3FFFFFF;
    p->r[1] = Rd32(key + 3) >> 2 & 0x3FFFF03;
    p->r[2] = Rd32(key + 6) >> 4 & 0x3FFC0FF;
    p->r[3] = Rd32(key + 9) >> 6 & 0x3F03FFF;
    p->r[4] = Rd32(key + 12) >> 8 & 0x00FFFFF;
    memcpy(p->pad, key + 16, 16);
}

static void PolyAdd(Poly *p, const BYTE *m, int n)
{
    const DWORD *r = p->r;
    DWORD *h = p->h, s[5], c;
    int i;
    for (i = 1; i < 5; i++)
        s[i] = r[i] * 5;
    for (; n > 0; m += 16, n -= 16) {
        BYTE b[16];
        ULONGLONG d[5];
        memset(b, 0, sizeof(b));
        memcpy(b, m, n < 16 ? n : 16);
        h[0] += Rd32(b) & 0x3FFFFFF;
        h[1] += Rd32(b + 3) >> 2 & 0x3FFFFFF;
        h[2] += Rd32(b + 6) >> 4 & 0x3FFFFFF;
        h[3] += Rd32(b + 9) >> 6;
        h[4] += Rd32(b + 12) >> 8 | 1u << 24;
        d[0] = (ULONGLONG)h[0] * r[0] + (ULONGLONG)h[1] * s[4] + (ULONGLONG)h[2] * s[3] + (ULONGLONG)h[3] * s[2] + (ULONGLONG)h[4] * s[1];
        d[1] = (ULONGLONG)h[0] * r[1] + (ULONGLONG)h[1] * r[0] + (ULONGLONG)h[2] * s[4] + (ULONGLONG)h[3] * s[3] + (ULONGLONG)h[4] * s[2];
        d[2] = (ULONGLONG)h[0] * r[2] + (ULONGLONG)h[1] * r[1] + (ULONGLONG)h[2] * r[0] + (ULONGLONG)h[3] * s[4] + (ULONGLONG)h[4] * s[3];
        d[3] = (ULONGLONG)h[0] * r[3] + (ULONGLONG)h[1] * r[2] + (ULONGLONG)h[2] * r[1] + (ULONGLONG)h[3] * r[0] + (ULONGLONG)h[4] * s[4];
        d[4] = (ULONGLONG)h[0] * r[4] + (ULONGLONG)h[1] * r[3] + (ULONGLONG)h[2] * r[2] + (ULONGLONG)h[3] * r[1] + (ULONGLONG)h[4] * r[0];
        for (c = 0, i = 0; i < 5; i++) {
            d[i] += c;
            c = (DWORD)(d[i] >> 26);
            h[i] = (DWORD)d[i] & 0x3FFFFFF;
        }
        h[0] += c * 5;
        h[1] += h[0] >> 26;
        h[0] &= 0x3FFFFFF;
    }
}

static void PolyEnd(Poly *p, BYTE tag[16])
{
    DWORD *h = p->h, g[5], c, mask;
    ULONGLONG f;
    int i, k;
    for (k = 0; k < 2; k++) {
        for (c = 0, i = 0; i < 5; i++) {
            h[i] += c;
            c = h[i] >> 26;
            h[i] &= 0x3FFFFFF;
        }
        h[0] += c * 5;
    }
    for (c = 5, i = 0; i < 5; i++) {
        g[i] = h[i] + c;
        c = g[i] >> 26;
        g[i] &= 0x3FFFFFF;
    }
    mask = 0 - c;
    for (i = 0; i < 5; i++)
        h[i] = (h[i] & ~mask) | (g[i] & mask);
    g[0] = h[0] | h[1] << 26;
    g[1] = h[1] >> 6 | h[2] << 20;
    g[2] = h[2] >> 12 | h[3] << 14;
    g[3] = h[3] >> 18 | h[4] << 8;
    for (f = 0, i = 0; i < 4; i++) {
        f += (ULONGLONG)g[i] + p->pad[i];
        Wr32(tag + 4 * i, (DWORD)f);
        f >>= 32;
    }
}

static void AeadTag(const BYTE key[32], const BYTE nonce[12], const BYTE *ad, int adLen, const BYTE *c, int n, BYTE tag[16])
{
    BYTE k[32], len[16];
    Poly p;
    memset(k, 0, sizeof(k));
    ChaXor(key, 0, nonce, k, sizeof(k));
    PolyInit(&p, k);
    PolyAdd(&p, ad, adLen);
    PolyAdd(&p, c, n);
    memset(len, 0, sizeof(len));
    Wr32(len, adLen);
    Wr32(len + 8, n);
    PolyAdd(&p, len, sizeof(len));
    PolyEnd(&p, tag);
}

static void Seal(const BYTE key[32], const BYTE nonce[12], const BYTE *ad, int adLen, BYTE *p, int n)
{
    ChaXor(key, 1, nonce, p, n);
    AeadTag(key, nonce, ad, adLen, p, n, p + n);
}

static int Unseal(const BYTE key[32], const BYTE nonce[12], const BYTE *ad, int adLen, BYTE *p, int n)
{
    BYTE tag[16], bad = 0;
    int i;
    AeadTag(key, nonce, ad, adLen, p, n, tag);
    for (i = 0; i < 16; i++)
        bad |= tag[i] ^ p[n + i];
    if (bad)
        return 0;
    ChaXor(key, 1, nonce, p, n);
    return 1;
}

static int Random(void *p, int n)
{
    typedef BOOLEAN (WINAPI *Gen)(PVOID, ULONG);
    static Gen f;
    if (!f)
        f = (Gen)(void *)GetProcAddress(LoadLibraryA("advapi32.dll"), "SystemFunction036");   /* RtlGenRandom */
    return f && f(p, n);
}

/* The secret of a code is short */
static void Stretch(ULONGLONG secret, BYTE key[32])
{
    BYTE in[16];
    DWORD i;
    memcpy(key, "WicFix co-op invitation, key 001", 32);
    memset(in, 0, sizeof(in));
    memcpy(in + 8, &secret, 8);
    for (i = 0; i < STRETCH; i++) {
        Wr32(in, i);
        HCha(key, in, key);
    }
}

static void SubKey(const BYTE key[32], int no, BYTE out[32])
{
    BYTE in[16];
    memset(in, 0, sizeof(in));
    in[0] = (BYTE)no;
    HCha(key, in, out);
}

/* the code */
typedef struct { DWORD ip; WORD port; } Addr;
typedef struct { int kind; Addr a; ULONGLONG secret; } Code;

/* 32 signs without I, L, O, U */
static const char k_abc[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

static void Put(BYTE *bit, int *n, ULONGLONG v, int count)
{
    while (count-- > 0)
        bit[(*n)++] = (BYTE)(v >> count & 1);
}

static ULONGLONG Take(const BYTE *bit, int *n, int count)
{
    ULONGLONG v = 0;
    while (count-- > 0)
        v = v << 1 | bit[(*n)++];
    return v;
}

/* finds every single wrong sign and every pair of swapped neighbours */
static int Crc12(const BYTE *bit, int n)
{
    int c = 0xFFF, i, f;
    for (i = 0; i < n; i++) {
        f = (c >> 11 ^ bit[i]) & 1;
        c = c << 1 & 0xFFF;
        if (f)
            c ^= 0x80F;
    }
    return c;
}

static void CodeText(const Code *c, wchar_t out[40])
{
    BYTE bit[100];
    int n = 0, i, k = 0, usual = ntohs(c->a.port) == NET_PORT;
    Put(bit, &n, c->kind - 1, 1);
    Put(bit, &n, ntohl(c->a.ip), 32);
    if (!usual)
        Put(bit, &n, ntohs(c->a.port), 16);
    if (c->kind == 1) {
        Put(bit, &n, c->secret, 35);
        if (!usual)
            Put(bit, &n, 0, 4);
    } else
        Put(bit, &n, c->secret, usual ? 15 : 19);
    Put(bit, &n, Crc12(bit, n), 12);
    for (i = 0; i < n; ) {
        if (i && i % 20 == 0)
            out[k++] = L'-';
        out[k++] = (wchar_t)k_abc[Take(bit, &i, 5)];
    }
    out[k] = 0;
}

static int CodeRead(const wchar_t *t, Code *c)           /* the kind, 0 = no code or a typing error */
{
    BYTE bit[100];
    int n = 0, i = 0, usual, body;
    memset(c, 0, sizeof(*c));
    for (; t && *t; t++) {
        wchar_t ch = *t;
        const char *q;
        if (ch <= L' ' || ch == L'-' || ch == L'_' || ch == L'*' || ch == L'`' || ch == L'"' || ch == L'\'' || ch == 0xA0 || ch == 0xAD ||
            (ch >= 0x2000 && ch < 0x2070) || ch == 0x2212 || ch == 0xFEFF)
            continue;
        if (ch >= L'a' && ch <= L'z')
            ch -= 32;
        ch = ch == L'O' ? L'0' : ch == L'I' || ch == L'L' ? L'1' : ch == L'U' ? L'V' : ch;
        if (ch >= 0x80 || (q = strchr(k_abc, (char)ch)) == NULL || n + 5 > NEL(bit))
            return 0;
        Put(bit, &n, q - k_abc, 5);
    }
    if (n != 60 && n != 80 && n != 100)
        return 0;
    body = n - 12;
    i = body;
    if ((int)Take(bit, &i, 12) != Crc12(bit, body))
        return 0;
    c->kind = 1 + bit[0];
    if (n == (c->kind == 1 ? 60 : 100))
        return 0;
    usual = n == (c->kind == 1 ? 80 : 60);
    i = 1;
    c->a.ip = htonl((DWORD)Take(bit, &i, 32));
    c->a.port = htons(usual ? (WORD)NET_PORT : (WORD)Take(bit, &i, 16));
    c->secret = Take(bit, &i, c->kind == 1 ? 35 : body - i);
    if (c->kind == 1 && !usual && Take(bit, &i, 4) != 0)
        return 0;
    if (!c->a.port || (c->a.ip & 0xFF) == 0 || (c->a.ip & 0xFF) >= 224)
        return 0;
    return c->kind;
}

/* shared by the two threads */
enum { X_NONE, X_WORK, X_CODE, X_CODE_STRICT, X_CODE_HOME, X_CODE_AGAIN, X_FIND, X_NOWAY, X_HERE, X_STALL, X_ANSWER, X_ANSWER_STRICT, X_NONET, X_FULL,
       X_VERSION, X_OVER, X_BADCODE, X_BADANSWER, X_BROKEN };
static const wchar_t *const k_text[][2] = {
    { L"", L"" },
    { L"Preparing the invitation.", L"Ich bereite die Einladung vor." },
    { L"Send this code to your friend. If your friend's game shows an answer, enter that answer here.",
      L"Schick diesen Code deinem Freund. Zeigt sein Spiel eine Antwort an, gib diese Antwort hier ein." },
    { L"Send this code to your friend. Your router is strict: if it does not work, let your friend invite you instead.",
      L"Schick diesen Code deinem Freund. Dein Router ist streng: Klappt es nicht, soll dein Freund dich einladen." },
    { L"No internet found. This code only works on PCs in your home network.",
      L"Kein Internet gefunden. Dieser Code gilt nur für PCs in deinem Heimnetz." },
    { L"The connection to your friend is gone. The code still counts, the connection comes back automatically.",
      L"Die Verbindung zu deinem Freund ist weg. Der Code gilt weiter, er kommt von selbst zurück." },
    { L"Looking for the way to your friend.", L"Ich suche den Weg zu deinem Freund." },
    { L"No way to your friend, both routers are strict. Let your friend invite you. If that fails too, allow UPnP in one of the routers or use a "
      L"phone as hotspot.",
      L"Kein Weg zu deinem Freund, beide Router sind streng. Lass dich von ihm einladen. Klappt das auch nicht: In einem Router UPnP erlauben oder "
      L"ein Handy als Hotspot nehmen." },
    { L"Your friend is connected.", L"Dein Freund ist verbunden." },
    { L"The connection is interrupted. I am trying to get it back.", L"Die Verbindung ist unterbrochen. Ich versuche, sie zurückzuholen." },
    { L"Send this answer to your friend. It has to be entered below the invitation there, then you are connected.",
      L"Schick diese Antwort deinem Freund. Er gibt sie bei seiner Einladung ein, dann seid ihr verbunden." },
    { L"Send this answer to your friend, it has to be entered below the invitation there. Your router is strict: if it does not work, invite your friend instead.",
      L"Schick diese Antwort deinem Freund, er gibt sie bei seiner Einladung ein. Dein Router ist streng: Klappt es nicht, lade du ihn ein." },
    { L"No internet found, and no answer from your home network. Is your PC online, and has your friend opened the lobby?",
      L"Kein Internet gefunden und keine Antwort aus dem Heimnetz. Ist dein PC online, und hat dein Freund seine Lobby offen?" },
    { L"Somebody else already uses this invitation. Ask your friend for a new code.",
      L"Diese Einladung benutzt schon jemand. Lass dir von deinem Freund einen neuen Code geben." },
    { L"Your friend has another version of WicFix. Both need the same one.", L"Dein Freund hat eine andere Version von WicFix. Beide brauchen dieselbe." },
    { L"Your friend has ended the invitation.", L"Dein Freund hat die Einladung beendet." },
    { L"This code is wrong. Please check every character.", L"Dieser Code stimmt nicht. Bitte prüf jedes Zeichen." },
    { L"This answer does not belong to your invitation. Your friend must enter your current code.",
      L"Diese Antwort gehört nicht zu deiner Einladung. Dein Freund muss deinen jetzigen Code eingeben." },
    { L"The network of this PC does not work right now (details in wicfix.log).", L"Das Netzwerk dieses PCs geht gerade nicht (Details in wicfix.log)." },
};

enum { WANT_NONE, WANT_HOST, WANT_MATE };
static INIT_ONCE s_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION s_cs;
static struct { DWORD serial; int mode; Code code, answer; int answers; } s_want;
static struct { int state, host, text, ping; wchar_t code[40]; } s_info = { NI_OFF, 0, X_NONE, -1, L"" };
static char s_here[16];
static WORD s_port[NSVC];
static int s_running;
static const WORD k_none[NSVC] = { 0 };

static BOOL CALLBACK Once(PINIT_ONCE o, PVOID p, PVOID *c) { (void)o; (void)p; (void)c; InitializeCriticalSection(&s_cs); return TRUE; }
static void Lock(void) { InitOnceExecuteOnce(&s_once, Once, NULL, NULL); EnterCriticalSection(&s_cs); }
static void Unlock(void) { LeaveCriticalSection(&s_cs); }

static LONGLONG Us(void)
{
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart)
        QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return c.QuadPart / f.QuadPart * 1000000 + c.QuadPart % f.QuadPart * 1000000 / f.QuadPart;
}

/* everything of one invitation (worker thread only) */
#define NSTUN  5
#define NCARD  6
#define NHTTP  0x10000
typedef struct { DWORD ip; BYTE id[12]; int tries; LONGLONG at; Addr seen; } Stun;
typedef struct { volatile LONG refs; volatile DWORD ip[NSTUN]; } Lookup;
typedef struct { DWORD ip, mask; } Card;

enum { UP_OFF, UP_SEARCH, UP_DESC, UP_EXTERN, UP_ADD, UP_ON, UP_RENEW, UP_DELETE, UP_NONE };
typedef struct {
    int state, tries, nsvc, svc, tryNo, mapped, adding;
    SOCKET s[NCARD], h;
    LONGLONG at, until;
    DWORD me, router, outside;
    WORD rport, port;
    char type[2][80], ctl[2][200];
    char req[1600];
    char *buf;
    int reqLen, sent, have;
} Upnp;

enum { SG_FREE, SG_WAY, SG_LOST, SG_DONE };
typedef struct { DWORD id, off; WORD len; BYTE state, flags; ULONGLONG pn; } Seg;
typedef struct { DWORD a, b; } Range;
typedef struct {
    int used, svc, dialing, full, openDue, eof, finSent, finHave, shut, rst;
    BYTE gen;
    SOCKET s;
    BYTE *out, *in;
    DWORD outBase, outNext, outEnd, outMax;
    Seg *seg;
    DWORD segHead, segTail;                  /* ids */
    int nLost;
    DWORD inBase, inTop, finOff, told;
    Range r[NRANGE];
    int nr;
    LONGLONG shutAt;
} Stream;
typedef struct { ULONGLONG pn; LONGLONG at; DWORD seg; WORD size; BYTE used, slot, gen, data; } Sent;

typedef struct {
    int host;
    DWORD serial;
    LONGLONG now, t0;
    SOCKET u;
    Card card[NCARD];
    int ncard;
    /* outside address */
    Lookup *look;
    Stun st[NSTUN];
    LONGLONG stunFirst, stunAgain;
    int stunNo, stunSeen, stunEnd, stunDue;
    Addr mine;
    int strict;
    Upnp up;
    Code code;                               /* host: the invitation */
    int codeOk, homeOnly;
    /* handshake */
    BYTE kHand[32], kLink[32], kTag[32];
    BYTE cookie[32];
    BYTE np[16], nh[16];                     /* of this link */
    LONGLONG helloAt, pickAt, firstAt, tries0;
    int hellos, guess;
    Addr pick;
    int pickRank;
    Addr knock;
    LONGLONG knockAt, knockT0;
    int answers, refused;                    /* refused: text number */
    /* link */
    int have, sure, was, bye;                /* keys are there */
    Addr peer;
    BYTE tx[32], rx[32];
    ULONGLONG txPn, rxTop;
    DWORD rxSeen[NSENT / 32];
    LONGLONG heard, said, searchAt;
    int ackDue, pingDue, winAll, blocked, recent;
    LONGLONG recentAt;
    Sent sent[NSENT];
    ULONGLONG oldest, recover;
    int fly, flyN, cwnd, ssthresh, backoff, probe;
    LONGLONG rtt, var, ptoAt, ackedAt, rackAt, paceAt;
    double pace;
    Stream s[NSTREAM];
    int turn;
    SOCKET ls[NSVC];
    int doors, samePc, place;
    /* for the log */
    double in, outb;
    DWORD nOut, nLost;
} Net;

/* the socket */
#ifndef NET_UDP_HOOK
static int UdpSend(SOCKET s, const BYTE *b, int n, const Addr *to)
{
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = to->ip;
    a.sin_port = to->port;
    return sendto(s, (const char *)b, n, 0, (struct sockaddr *)&a, sizeof(a));
}

static int UdpRecv(SOCKET s, BYTE *b, int cap, Addr *from)
{
    struct sockaddr_in a;
    int len = sizeof(a), n = recvfrom(s, (char *)b, cap, 0, (struct sockaddr *)&a, &len);
    from->ip = a.sin_addr.s_addr;
    from->port = a.sin_port;
    return n;
}
#endif

static int Same(const Addr *a, const Addr *b) { return a->ip == b->ip && a->port == b->port; }
static int IsHome(DWORD ip)
{
    const BYTE *b = (const BYTE *)&ip;
    return b[0] == 10 || b[0] == 127 || (b[0] == 192 && b[1] == 168) || (b[0] == 172 && (b[1] & 0xF0) == 16) || (b[0] == 169 && b[1] == 254);
}

static void NoBlock(SOCKET s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
static void Shut(SOCKET *s) { if (*s != INVALID_SOCKET) closesocket(*s); *s = INVALID_SOCKET; }

static SOCKET UdpOpen(DWORD ip, WORD port)
{
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in a;
    BOOL on = TRUE, off = FALSE;
    DWORD got;
    int size = 0x40000;
    if (s == INVALID_SOCKET)
        return s;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = ip;
    a.sin_port = htons(port);
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
    if (bind(s, (struct sockaddr *)&a, sizeof(a)) != 0) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on));
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&size, sizeof(size));
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char *)&size, sizeof(size));
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof(off), NULL, 0, &got, NULL, NULL);   /* SIO_UDP_CONNRESET */
    NoBlock(s);
    return s;
}

static WORD PortOf(SOCKET s)                 /* network order */
{
    struct sockaddr_in a;
    int len = sizeof(a);
    memset(&a, 0, sizeof(a));
    return getsockname(s, (struct sockaddr *)&a, &len) == 0 ? a.sin_port : 0;
}

/* own IPv4 addresses, those of a home network first */
static int Cards(Card *c, int max)
{
#ifdef NET_TEST
    return Test_Cards(&c->ip, max);
#else
    ULONG size = 0;
    MIB_IPADDRTABLE *t;
    DWORD i;
    int n = 0, pass;
    if (GetIpAddrTable(NULL, &size, FALSE) != ERROR_INSUFFICIENT_BUFFER || (t = (MIB_IPADDRTABLE *)malloc(size + 512)) == NULL)
        return 0;
    size += 512;
    if (GetIpAddrTable(t, &size, FALSE) == NO_ERROR)
        for (pass = 0; pass < 2; pass++)
            for (i = 0; i < t->dwNumEntries && n < max; i++) {
                DWORD ip = t->table[i].dwAddr;
                if (ip && (ip & 0xFF) != 127 && (ip & 0xFFFF) != 0xFEA9 && ((ip & 0xFFFF) == 0xA8C0) == !pass) {
                    c[n].ip = ip;
                    c[n++].mask = t->table[i].dwMask;
                }
            }
    free(t);
    return n;
#endif
}

/* STUN: what does this socket look like from outside? (RFC 5389) */
static int StunRead(const BYTE *p, int n, const BYTE id[12], Addr *a)
{
    static const BYTE cookie[4] = { 0x21, 0x12, 0xA4, 0x42 };
    int len, at, found = 0;
    if (n < 20 || p[0] != 1 || p[1] != 1 || memcmp(p + 4, cookie, 4) != 0 || memcmp(p + 8, id, 12) != 0)
        return 0;
    len = p[2] << 8 | p[3];
    if (len & 3 || 20 + len > n)
        return 0;
    for (at = 20; at + 4 <= 20 + len; ) {
        int type = p[at] << 8 | p[at + 1], l = p[at + 2] << 8 | p[at + 3];
        const BYTE *v = p + at + 4;
        if (at + 4 + l > 20 + len)
            return 0;
        if (l >= 8 && v[1] == 1 && (type == 0x0020 || type == 0x8020 || (type == 0x0001 && !found))) {
            BYTE b[6];
            int i, x = type != 0x0001;
            for (i = 0; i < 6; i++)
                b[i] = v[2 + i] ^ (x ? cookie[i < 2 ? i : i - 2] : 0);
            memcpy(&a->port, b, 2);
            memcpy(&a->ip, b + 2, 4);
            found = 1 + x;
            if (x)
                break;
        }
        at += 4 + ((l + 3) & ~3);
    }
    return found && a->port && (a->ip & 0xFF) && (a->ip & 0xFF) < 224;
}

#ifndef NET_TEST
static const struct { const char *name; WORD port; } k_stun[NSTUN] = {
    { "stun.l.google.com", 19302 }, { "stun.cloudflare.com", 3478 }, { "stun.nextcloud.com", 3478 }, { "stun.sipgate.net", 3478 },
    { "stun1.l.google.com", 19302 } };
#define STUN_PORT(i) k_stun[i].port

static void LookupFree(Lookup *l) { if (l && InterlockedDecrement(&l->refs) == 0) free(l); }

typedef struct { Lookup *l; int i; } LookupArg;
static DWORD WINAPI LookupThread(LPVOID p)
{
    LookupArg a = *(LookupArg *)p;
    struct addrinfo hint, *r = NULL;
    WSADATA wd;
    free(p);
    if (WSAStartup(MAKEWORD(2, 2), &wd) == 0) {
        memset(&hint, 0, sizeof(hint));
        hint.ai_family = AF_INET;
        hint.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(k_stun[a.i].name, NULL, &hint, &r) == 0 && r) {
            a.l->ip[a.i] = ((struct sockaddr_in *)r->ai_addr)->sin_addr.s_addr;
            freeaddrinfo(r);
        }
        WSACleanup();
    }
    LookupFree(a.l);
    return 0;
}

static void Lookups(Net *n)
{
    int i;
    if ((n->look = (Lookup *)calloc(1, sizeof(Lookup))) == NULL)
        return;
    n->look->refs = 1;
    for (i = 0; i < NSTUN; i++) {
        LookupArg *a = (LookupArg *)malloc(sizeof(*a));
        HANDLE t;
        if (!a)
            continue;
        a->l = n->look;
        a->i = i;
        InterlockedIncrement(&n->look->refs);
        t = CreateThread(NULL, 0x10000, LookupThread, a, 0, NULL);
        if (t)
            CloseHandle(t);
        else {
            InterlockedDecrement(&n->look->refs);
            free(a);
        }
    }
}
#else
static void LookupFree(Lookup *l) { (void)l; }
static void Lookups(Net *n)
{
    int i;
    for (i = 0; i < NSTUN; i++)
        n->st[i].ip = Test_Stun(i);
}
#endif

static void StunAsk(Net *n, int i)
{
    BYTE b[20] = { 0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42 };
    Addr to;
    if (!n->st[i].tries)
        Random(n->st[i].id, 12);
    memcpy(b + 8, n->st[i].id, 12);
    to.ip = n->st[i].ip;
    to.port = htons(STUN_PORT(i));
    UdpSend(n->u, b, sizeof(b), &to);
    n->st[i].tries++;
    n->st[i].at = n->now;
}

static void StunAnswer(Net *n, const BYTE *p, int len, const Addr *from)
{
    Addr a = { 0, 0 };
    int i, k;
    for (i = 0; i < NSTUN; i++)
        if (n->st[i].tries && n->st[i].ip == from->ip && StunRead(p, len, n->st[i].id, &a))
            break;
    if (i == NSTUN)
        return;
    if (!n->st[i].seen.port)
        n->stunSeen++;
    if (!n->stunFirst)
        n->stunFirst = n->now;
    n->st[i].seen = a;
    if (!n->mine.port) {
        n->mine = a;
        n->stunNo = i;
    } else if (n->stunEnd && i == n->stunNo) {
        if (!Same(&n->mine, &a))
            Log("Net: the outside address has changed");
        n->mine = a;
        n->stunDue = 0;
    }
    if (!n->stunEnd)
        for (k = 0; k < NSTUN; k++)
            if (n->st[k].seen.port && n->st[k].seen.port != n->mine.port)
                n->strict = 1;
}

static void StunPass(Net *n)
{
    int i, open = 0;
    if (!n->stunEnd) {
        for (i = 0; i < NSTUN; i++) {
            if (!n->st[i].ip && n->look && n->look->ip[i])
                n->st[i].ip = n->look->ip[i];
            if (n->st[i].seen.port)
                continue;
            if (n->st[i].ip && n->st[i].tries < 4 && n->now - n->st[i].at >= MS(250) << n->st[i].tries)
                StunAsk(n, i);
            open = 1;
        }
        if (!open || n->stunSeen >= 3 || (n->stunFirst && n->now - n->stunFirst > MS(700)) || n->now - n->t0 > MS(3000)) {
            n->stunEnd = 1;
            n->stunAgain = n->now;
            Log("Net: %d of %d servers have told the outside address%s", n->stunSeen, NSTUN, n->strict ? ", strict router" : "");
        }
    } else if (!n->sure && n->now - n->stunAgain > (n->stunDue ? MS(2000) : MS(15000))) {
        n->stunAgain = n->now;
        for (i = 0; i < NSTUN; i++) {
            if (!n->st[i].ip && n->look)
                n->st[i].ip = n->look->ip[i];
            if (n->st[i].ip && (!n->mine.port || i == n->stunNo)) {
                n->st[i].tries = 0;
                StunAsk(n, i);
            }
        }
    }
}

static void UpClose(Upnp *u)
{
    int i;
    for (i = 0; i < NCARD; i++)
        Shut(&u->s[i]);
    Shut(&u->h);
    free(u->buf);
    u->buf = NULL;
}

static void UpStart(Net *n)
{
    Upnp *u = &n->up;
    int i;
    for (i = 0; i < n->ncard; i++)
        if (n->card[i].mask != 0xFFFFFFFF && IsHome(n->card[i].ip))
            u->s[i] = UdpOpen(n->card[i].ip, 0);
    u->state = UP_SEARCH;
    u->until = n->now + MS(T_UPNP * 5 / 6);
}

static void UpFail(Net *n, const char *why)
{
    if (n->up.state == UP_SEARCH || n->up.state < UP_ON)
        Log("Net: port not opened by the router (%s)", why);
    UpClose(&n->up);
    n->up.state = UP_NONE;
}

/* "http://1.2.3.4:5000/desc.xml" */
static int UpUrl(const char *t, DWORD router, WORD *port, char *path, int cap)
{
    char ip[16];
    int i, p = 80;
    if (_strnicmp(t, "http://", 7) != 0)
        return 0;
    for (t += 7, i = 0; i < 15 && ((*t >= '0' && *t <= '9') || *t == '.'); i++)
        ip[i] = *t++;
    ip[i] = 0;
    if (inet_addr(ip) != router)
        return 0;
    if (*t == ':')
        for (p = 0, t++; *t >= '0' && *t <= '9' && p < 65536; t++)
            p = p * 10 + *t - '0';
    if (p < 1 || p > 65535)
        return 0;
    for (i = 0; t[i] > ' ' && t[i] != '<' && t[i] != '"'; i++)
        if (i >= cap - 2)
            return 0;
    if (i && *t != '/')
        return 0;
    memcpy(path, t, i);
    path[i] = 0;
    if (!i)
        strcpy(path, "/");
    *port = htons((WORD)p);
    return 1;
}

static void UpAsk(Net *n, const char *path, const char *action, const char *args)
{
    Upnp *u = &n->up;
    struct sockaddr_in a;
    struct in_addr r;
    char body[900];
    int len = 0;
    r.s_addr = u->router;
    Shut(&u->h);
    if (!u->buf && (u->buf = (char *)malloc(NHTTP + 1)) == NULL)
        return;
    u->have = u->sent = 0;
    if (action) {
        len = _snprintf(body, sizeof(body), "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
                        action, u->type[u->svc], args, action);
        if (len < 0 || len >= (int)sizeof(body))
            return;
        u->reqLen = _snprintf(u->req, sizeof(u->req), "POST %s HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n"
                              "SOAPAction: \"%s#%s\"\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
                              path, inet_ntoa(r), ntohs(u->rport), u->type[u->svc], action, len, body);
    } else
        u->reqLen = _snprintf(u->req, sizeof(u->req), "GET %s HTTP/1.1\r\nHost: %s:%u\r\nConnection: close\r\n\r\n", path, inet_ntoa(r), ntohs(u->rport));
    if (u->reqLen < 0 || u->reqLen >= (int)sizeof(u->req))
        return;
    u->h = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (u->h == INVALID_SOCKET)
        return;
    NoBlock(u->h);
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = u->router;
    a.sin_port = u->rport;
    connect(u->h, (struct sockaddr *)&a, sizeof(a));
}

static int UpAnswer(Net *n, int writable, int readable)      /* 0 = still coming, else the status */
{
    Upnp *u = &n->up;
    const char *e, *c;
    int k, status = 0;
    if (u->h == INVALID_SOCKET || !u->buf)
        return -1;
    if (writable && u->sent < u->reqLen) {
        k = send(u->h, u->req + u->sent, u->reqLen - u->sent, 0);
        if (k > 0)
            u->sent += k;
        else if (WSAGetLastError() != WSAEWOULDBLOCK)
            return -1;
    }
    k = 1;
    while (readable && u->have < NHTTP && (k = recv(u->h, u->buf + u->have, NHTTP - u->have, 0)) > 0)
        u->have += k;
    if (k < 0 && WSAGetLastError() != WSAEWOULDBLOCK)
        return -1;
    u->buf[u->have] = 0;
    e = strstr(u->buf, "\r\n\r\n");
    if (k != 0 && u->have < NHTTP) {
        if (!e)
            return 0;
        for (c = u->buf; c < e && _strnicmp(c, "\nContent-Length:", 16) != 0; c++)
            ;
        if (c >= e || u->have - (int)(e + 4 - u->buf) < atoi(c + 16))
            return 0;
    }
    Shut(&u->h);
    if (!e || sscanf(u->buf, "HTTP/1.%*d %d", &status) != 1)
        return -1;
    for (c = u->buf; c < e && _strnicmp(c, "\nTransfer-Encoding: chunked", 27) != 0; c++)
        ;
    if (c < e) {
        char *q = (char *)e + 4, *o = q, *end;
        while ((k = (int)strtoul(q, &end, 16)) > 0 && end > q && (end = strstr(end, "\r\n")) != NULL && k <= u->buf + u->have - (end + 2)) {
            memmove(o, end + 2, k);
            o += k;
            q = end + 2 + k;
        }
        *o = 0;
        u->have = (int)(o - u->buf);
    }
    return status > 0 ? status : -1;
}

static const char *UpTag(const char *from, const char *to, const char *tag, char *out, int cap)
{
    size_t l = strlen(tag);
    const char *q = from;
    int i;
    for (; q && q < to; q++)
        if ((q = strstr(q, tag)) == NULL || q >= to)
            return NULL;
        else if (q > from && q[l] == '>' && (q[-1] == '<' || q[-1] == ':'))
            break;
    if (!q || q >= to)
        return NULL;
    for (q += l + 1; *q && *q <= ' '; q++)
        ;
    for (i = 0; q < to && *q > ' ' && *q != '<' && i < cap - 1; i++)
        out[i] = *q++;
    out[i] = 0;
    return *q == '<' || *q <= ' ' ? out : NULL;
}

/* the services in the description that can open a port */
static void UpServices(Upnp *u)
{
    const char *q = u->buf, *e;
    u->nsvc = 0;
    while (u->nsvc < 2 && (q = strstr(q, "<service>")) != NULL && (e = strstr(q, "</service>")) != NULL) {
        char type[80], ctl[200];
        WORD port;
        const char *c;
        if (UpTag(q, e, "serviceType", type, sizeof(type)) && (strstr(type, ":WANIPConnection:") || strstr(type, ":WANPPPConnection:")) &&
            UpTag(q, e, "controlURL", ctl, sizeof(ctl) - 1) && ctl[0]) {
            for (c = type; *c && (isalnum((BYTE)*c) || strchr(":-._", *c)); c++)
                ;
            if (!*c) {
                strcpy(u->type[u->nsvc], type);
                if (_strnicmp(ctl, "http://", 7) == 0) {
                    if (UpUrl(ctl, u->router, &port, u->ctl[u->nsvc], sizeof(u->ctl[0])) && port == u->rport)
                        u->nsvc++;
                } else {
                    _snprintf(u->ctl[u->nsvc], sizeof(u->ctl[0]) - 1, "%s%s", ctl[0] == '/' ? "" : "/", ctl);
                    u->nsvc++;
                }
            }
        }
        q = e;
    }
}

static void UpOpen(Net *n, int state)
{
    Upnp *u = &n->up;
    char args[600];
    struct in_addr me;
    me.s_addr = u->me;
    _snprintf(args, sizeof(args) - 1, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>UDP</NewProtocol>"
              "<NewInternalPort>%u</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>"
              "<NewPortMappingDescription>WicFix</NewPortMappingDescription><NewLeaseDuration>3600</NewLeaseDuration>",
              ntohs(u->port), ntohs(PortOf(n->u)), inet_ntoa(me));
    args[sizeof(args) - 1] = 0;
    UpAsk(n, u->ctl[u->svc], "AddPortMapping", args);
    u->state = state;
    u->until = n->now + MS(2500);
}

static void UpDelete(Net *n)
{
    Upnp *u = &n->up;
    char args[200];
    sprintf(args, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>UDP</NewProtocol>", ntohs(u->port));
    UpAsk(n, u->ctl[u->svc], "DeletePortMapping", args);
    u->state = UP_DELETE;
    u->until = n->now + MS(2000);
}

static void UpNext(Net *n)
{
    Upnp *u = &n->up;
    if (++u->svc < u->nsvc) {
        u->tryNo = 0;
        u->port = PortOf(n->u);
        UpAsk(n, u->ctl[u->svc], "GetExternalIPAddress", "");
        u->state = UP_EXTERN;
        u->until = n->now + MS(2000);
    } else
        UpFail(n, "refused");
}

static void UpPass(Net *n, fd_set *r, fd_set *w, fd_set *x)
{
    Upnp *u = &n->up;
    char t[40];
    int i, k;
    if (u->state == UP_OFF || u->state == UP_NONE)
        return;
    if (u->state == UP_SEARCH) {
        static const char *const k_what[] = { "urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
                                              "urn:schemas-upnp-org:service:WANIPConnection:1" };
        for (i = 0; i < NCARD; i++) {
            char b[1500];
            Addr from;
            struct sockaddr_in a;
            const char *q;
            char path[200];
            int len = sizeof(a);
            if (u->s[i] == INVALID_SOCKET || !FD_ISSET(u->s[i], r))
                continue;
            while ((k = recvfrom(u->s[i], b, sizeof(b) - 1, 0, (struct sockaddr *)&a, &len)) > 0) {
                b[k] = 0;
                from.ip = a.sin_addr.s_addr;
                for (q = b; *q && _strnicmp(q, "\nLOCATION:", 10) != 0; q++)
                    ;
                if (!*q || strncmp(b, "HTTP/1.", 7) != 0 || !IsHome(from.ip))
                    continue;
                for (q += 10; *q == ' ' || *q == '\t'; q++)
                    ;
                if (!UpUrl(q, from.ip, &u->rport, path, sizeof(path)))
                    continue;
                u->router = from.ip;
                u->me = n->card[i].ip;
                for (k = 0; k < NCARD; k++)
                    Shut(&u->s[k]);
                UpAsk(n, path, NULL, NULL);
                u->state = UP_DESC;
                u->until = n->now + MS(2500);
                return;
            }
        }
        if (n->now - u->at >= MS(700) && u->tries < 3) {
            u->at = n->now;
            u->tries++;
            for (i = 0; i < NCARD; i++)
                for (k = 0; u->s[i] != INVALID_SOCKET && k < NEL(k_what); k++) {
                    char b[300];
                    struct sockaddr_in a;
                    DWORD where[] = { NET_SSDP };
                    int len = sprintf(b, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: %s\r\n\r\n", k_what[k]);
                    memset(&a, 0, sizeof(a));
                    a.sin_family = AF_INET;
                    a.sin_addr.s_addr = where[0];
                    a.sin_port = htons((WORD)where[1]);
                    sendto(u->s[i], b, len, 0, (struct sockaddr *)&a, sizeof(a));
                }
        }
        if (n->now > u->until)
            UpFail(n, "no answer to the search");
        return;
    }
    if (u->state == UP_ON) {
        if (n->now - u->at > MS(20 * 60000))
            UpOpen(n, UP_RENEW);
        return;
    }
    k = n->now > u->until || (u->h != INVALID_SOCKET && FD_ISSET(u->h, x)) ? -1
      : UpAnswer(n, u->h != INVALID_SOCKET && FD_ISSET(u->h, w), u->h != INVALID_SOCKET && FD_ISSET(u->h, r));
    if (!k)
        return;
    switch (u->state) {
    case UP_DESC:
        if (k == 200)
            UpServices(u);
        if (!u->nsvc) {
            UpFail(n, k == 200 ? "no such service" : "no description");
            break;
        }
        u->svc = -1;
        UpNext(n);
        break;
    case UP_EXTERN:
        u->outside = k == 200 && UpTag(u->buf, u->buf + u->have, "NewExternalIPAddress", t, sizeof(t)) ? inet_addr(t) : 0;
        if (!u->outside || u->outside == INADDR_NONE)
            UpNext(n);
        else
            UpOpen(n, UP_ADD);
        break;
    case UP_ADD:
        if (k == 200) {
            u->mapped = 1;
            u->at = n->now;
            u->state = UP_ON;
            Log("Net: the router has opened the port");
        } else if (k > 0 && UpTag(u->buf, u->buf + u->have, "errorCode", t, sizeof(t)) && atoi(t) == 718 && ++u->tryNo < 3) {
            u->port = htons((WORD)(NET_PORT + 100 + (u->tryNo * 977 + GetTickCount()) % 1000));
            UpOpen(n, UP_ADD);
        } else
            UpNext(n);
        break;
    case UP_RENEW:
        u->at = k == 200 ? n->now : n->now - MS(15 * 60000);
        u->state = UP_ON;
        break;
    case UP_DELETE:
        Log("Net: port closed again (%s)", k == 200 ? "ok" : "no answer, it closes by itself within the hour");
        u->mapped = 0;
        UpClose(u);
        u->state = UP_NONE;
        break;
    }
    if (u->state == UP_ON) {
        free(u->buf);
        u->buf = NULL;
    }
}

/* streams */
#define LEFT(a, b) ((LONG)((a) - (b)))
#define SEG(t, i)  (&(t)->seg[(i) % NSEG])
enum { DF_SVC = 3, DF_END = 4, DF_RESET = 8 };

static void StreamFree(Stream *t)
{
    BYTE gen = t->gen;
    if (t->used) {
        Shut(&t->s);
        free(t->out);
    }
    memset(t, 0, sizeof(*t));
    t->s = INVALID_SOCKET;
    t->gen = gen;
}

static int StreamOpen(Stream *t, BYTE gen, int svc, SOCKET s)
{
    BOOL on = TRUE;
    StreamFree(t);
    t->out = (BYTE *)malloc(OUTBUF + INBUF + NSEG * sizeof(Seg));
    t->gen = gen;
    if (!t->out)
        return 0;
    t->in = t->out + OUTBUF;
    t->seg = (Seg *)(t->in + INBUF);
    t->used = 1;
    t->svc = svc;
    t->s = s;
    t->outMax = t->told = INBUF;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&on, sizeof(on));
    NoBlock(s);
    return 1;
}

static Seg *SegNew(Stream *t, DWORD off, int len, int flags)
{
    Seg *g = SEG(t, t->segTail);
    g->id = t->segTail++;
    g->off = off;
    g->len = (WORD)len;
    g->flags = (BYTE)flags;
    g->state = SG_LOST;
    t->nLost++;
    return g;
}

static void StreamReset(Stream *t)
{
    static const struct linger hard = { 1, 0 };
    if (!t->used || t->rst)
        return;
    if (t->s != INVALID_SOCKET)
        setsockopt(t->s, SOL_SOCKET, SO_LINGER, (const char *)&hard, sizeof(hard));
    Shut(&t->s);
    t->rst = 1;
    t->segHead = t->segTail;
    t->nLost = 0;
    t->outBase = t->outNext = t->outEnd;
    SegNew(t, t->outEnd, 0, DF_RESET);
}

static int CanRead(const Stream *t) { return !t->eof && !t->rst && !t->dialing && t->outEnd - t->outBase < OUTBUF; }

static void StreamRead(Net *n, Stream *t)
{
    while (CanRead(t)) {
        DWORD at = t->outEnd % OUTBUF, k = min(OUTBUF - (t->outEnd - t->outBase), OUTBUF - at);
        int r = recv(t->s, (char *)t->out + at, k, 0);
        if (r > 0) {
            t->outEnd += r;
            n->outb += r;
        } else if (r == 0)
            t->eof = 1;
        else {
            if (WSAGetLastError() != WSAEWOULDBLOCK)
                StreamReset(t);
            return;
        }
    }
}

static void StreamWrite(Net *n, Stream *t)
{
    if (t->rst || t->dialing)
        return;
    t->full = 0;
    while (t->inTop != t->inBase) {
        DWORD at = t->inBase % INBUF, k = min(t->inTop - t->inBase, INBUF - at);
        int r = send(t->s, (const char *)t->in + at, k, 0);
        if (r <= 0) {
            if (WSAGetLastError() == WSAEWOULDBLOCK)
                t->full = 1;
            else
                StreamReset(t);
            return;
        }
        t->inBase += r;
        n->in += r;
        if (t->inBase + INBUF - t->told >= INBUF / 4)
            n->ackDue = 1;
    }
    if (t->finHave && t->inBase == t->finOff && !t->shut) {
        shutdown(t->s, SD_SEND);
        t->shut = 1;
        t->shutAt = n->now;
    }
}

/* 0 = no room or too many gaps: the packet counts as lost and comes again */
static int StreamData(Net *n, Stream *t, DWORD off, const BYTE *p, int len, int flags)
{
    DWORD end = off + len;
    int i, k;
    if (t->rst)
        return 1;
    if (LEFT(end, t->inBase + INBUF) > 0)
        return 0;
    if (flags & DF_END) {
        t->finHave = 1;
        t->finOff = end;
    }
    if (LEFT(off, t->inTop) < 0) {
        k = min(LEFT(t->inTop, off), len);
        off += k;
        p += k;
        len -= k;
    }
    if (len > 0) {
        for (i = 0; i < t->nr && LEFT(t->r[i].b, off) < 0; i++)
            ;
        for (k = i; k < t->nr && LEFT(t->r[k].a, end) <= 0; k++)      /* touches i..k-1 */
            ;
        if (k == i) {
            if (off != t->inTop) {
                if (t->nr == NRANGE)
                    return 0;
                memmove(&t->r[i + 1], &t->r[i], (t->nr - i) * sizeof(t->r[0]));
                t->nr++;
                t->r[i].a = off;
                t->r[i].b = end;
            }
        } else {
            if (LEFT(off, t->r[i].a) < 0)
                t->r[i].a = off;
            t->r[i].b = LEFT(end, t->r[k - 1].b) > 0 ? end : t->r[k - 1].b;
            memmove(&t->r[i + 1], &t->r[k], (t->nr - k) * sizeof(t->r[0]));
            t->nr -= k - i - 1;
        }
        k = min((DWORD)len, INBUF - off % INBUF);
        memcpy(t->in + off % INBUF, p, k);
        memcpy(t->in, p + k, len - k);
        if (off == t->inTop)
            t->inTop = end;
        if (t->nr && LEFT(t->r[0].a, t->inTop) <= 0) {
            if (LEFT(t->r[0].b, t->inTop) > 0)
                t->inTop = t->r[0].b;
            memmove(&t->r[0], &t->r[1], --t->nr * sizeof(t->r[0]));
        }
    }
    StreamWrite(n, t);
    return 1;
}

static int StreamDone(const Stream *t)
{
    return t->segHead == t->segTail && (t->rst || (t->shut && t->finSent && t->outBase == t->outEnd));
}

static Seg *SegNext(Net *n, Stream **ts)
{
    int i;
    DWORD k;
    n->blocked = 0;
    for (i = 0; i < NSTREAM; i++) {
        Stream *t = &n->s[(n->turn + i) % NSTREAM];
        Seg *g = NULL;
        if (!t->used)
            continue;
        if (t->nLost > 0) {
            for (k = t->segHead; k != t->segTail && SEG(t, k)->state != SG_LOST; k++)
                ;
            if (k != t->segTail)
                g = SEG(t, k);
            else
                t->nLost = 0;
        }
        if (!g && !t->rst && t->segTail - t->segHead < NSEG) {
            DWORD len = min(t->outEnd - t->outNext, MAXDATA);
            LONG room = LEFT(t->outMax, t->outNext);
            if (len && room <= 0)
                n->blocked = 1;
            else {
                len = min(len, (DWORD)max(room, 0));
                if (len || t->openDue || (t->eof && !t->finSent && t->outNext == t->outEnd)) {
                    int end = t->eof && t->outNext + len == t->outEnd;
                    g = SegNew(t, t->outNext, len, end ? DF_END : 0);
                    t->outNext += len;
                    t->finSent |= end;
                }
            }
        }
        if (g) {
            t->openDue = 0;
            n->turn = (n->turn + i + 1) % NSTREAM;
            *ts = t;
            return g;
        }
    }
    return NULL;
}

static void SegState(Stream *t, DWORD id, ULONGLONG pn, int state)
{
    Seg *g = SEG(t, id);
    if (LEFT(id, t->segHead) < 0 || LEFT(id, t->segTail) >= 0 || g->state == SG_DONE)
        return;
    if (state == SG_LOST && (g->state != SG_WAY || g->pn != pn))
        return;
    if (g->state == SG_LOST)
        t->nLost--;
    if (state == SG_LOST)
        t->nLost++;
    g->state = (BYTE)state;
    while (t->segHead != t->segTail && SEG(t, t->segHead)->state == SG_DONE)
        t->outBase = SEG(t, t->segHead)->off + SEG(t, t->segHead)->len, t->segHead++;
}

/* the link: packets, acknowledgements, speed */
enum { P_KNOCK = 0xD0, P_HELLO, P_WELCOME, P_FIRST, P_DATA };
enum { F_PING = 1, F_ACK, F_WINDOW, F_STREAM, F_BYE };
enum { WF_FULL = 1, WF_VERSION = 2 };
typedef struct { BYTE b[MAXPKT + 16]; int n, head; ULONGLONG pn; } Pkt;

static void PktNonce(ULONGLONG pn, BYTE nonce[12]) { memset(nonce, 0, 12); memcpy(nonce, &pn, 8); }

static void PktBegin(Net *n, Pkt *p)
{
    p->n = 1;
    p->b[0] = P_DATA;
    if (!n->sure) {
        p->b[0] = P_FIRST;
        memcpy(p->b + 1, n->np, 16);
        memcpy(p->b + 17, n->nh, 16);
        p->n = 33;
    }
    p->pn = n->txPn++;
    memcpy(p->b + p->n, &p->pn, 6);
    p->n += 6;
    p->head = p->n;
}

static void Lose(Net *n, Sent *q)
{
    Stream *t = &n->s[q->slot];
    n->fly -= q->size;
    n->flyN--;
    q->used = 0;
    if (q->data && t->used && t->gen == q->gen)
        SegState(t, q->seg, q->pn, SG_LOST);
}

static void PktSend(Net *n, Pkt *p, const Addr *to, int answer, Stream *t, Seg *g)
{
    BYTE nonce[12];
    PktNonce(p->pn, nonce);
    Seal(n->tx, nonce, p->b, p->head, p->b + p->head, p->n - p->head);
    p->n += 16;
    UdpSend(n->u, p->b, p->n, to);
    n->nOut++;
    if (answer) {
        Sent *q = &n->sent[p->pn % NSENT];
        if (q->used)
            Lose(n, q);
        q->pn = p->pn;
        q->at = n->now;
        q->size = (WORD)p->n;
        q->used = 1;
        q->data = g != NULL;
        if (g) {
            q->slot = (BYTE)(t - n->s);
            q->gen = t->gen;
            q->seg = g->id;
            g->state = SG_WAY;
            g->pn = p->pn;
            t->nLost--;
        }
        n->fly += p->n;
        n->flyN++;
        n->said = n->now;
        n->ptoAt = 0;
    }
}

static int Seen(const Net *n, ULONGLONG pn)
{
    return pn <= n->rxTop && (n->rxTop - pn >= NSENT || (n->rxSeen[pn / 32 % NEL(n->rxSeen)] >> (pn & 31) & 1));
}

static void Mark(Net *n, ULONGLONG pn)
{
    if (pn > n->rxTop) {
        ULONGLONG i;
        if (pn - n->rxTop >= NSENT)
            memset(n->rxSeen, 0, sizeof(n->rxSeen));
        else
            for (i = n->rxTop + 1; i <= pn; i++)
                n->rxSeen[i / 32 % NEL(n->rxSeen)] &= ~(1u << (i & 31));
        n->rxTop = pn;
    }
    n->rxSeen[pn / 32 % NEL(n->rxSeen)] |= 1u << (pn & 31);
    n->recent++;
}

static void AddAck(Net *n, Pkt *p)
{
    int i, words = 2 + n->recent / 24;
    BYTE *b = p->b + p->n;
    if (words > NACK / 32)
        words = NACK / 32;
    b[0] = F_ACK;
    memcpy(b + 1, &n->rxTop, 6);
    b[7] = (BYTE)words;
    memset(b + 8, 0, words * 4);
    for (i = 0; i < words * 32 && (ULONGLONG)i + 1 < n->rxTop; i++)
        if (Seen(n, n->rxTop - 1 - i))
            b[8 + i / 8] |= 1 << (i & 7);
    p->n += 8 + words * 4;
    for (i = 0; i < NSTREAM; i++) {
        Stream *t = &n->s[i];
        if (t->used && !t->rst && (n->winAll || t->told != t->inBase + INBUF)) {
            b = p->b + p->n;
            t->told = t->inBase + INBUF;
            b[0] = F_WINDOW;
            b[1] = (BYTE)i;
            b[2] = t->gen;
            Wr32(b + 3, t->told);
            p->n += 7;
        }
    }
    n->ackDue = n->winAll = 0;
}

static void Ping(Net *n, const Addr *to)
{
    Pkt p;
    PktBegin(n, &p);
    p.b[p.n++] = F_PING;
    PktSend(n, &p, to, 1, NULL, NULL);
}

static LONGLONG Pto(const Net *n)
{
    LONGLONG t = n->rtt ? n->rtt + max(4 * n->var, MS(10)) + MS(5) : MS(300);
    t <<= min(n->backoff, 6);
    return min(max(t, MS(30)), MS(1000));
}

static LONGLONG Rack(const Net *n) { return n->rtt + max(max(MS(10), n->rtt / 8), 2 * n->var); }

static void Slower(Net *n, ULONGLONG pn)
{
    if (pn <= n->recover)
        return;
    n->recover = n->txPn - 1;
    n->cwnd = n->ssthresh = max(n->cwnd * 7 / 10, MINCWND);
}

static void FindLost(Net *n)
{
    ULONGLONG i;
    n->rackAt = 0;
    while (n->oldest < n->txPn && !(n->sent[n->oldest % NSENT].used && n->sent[n->oldest % NSENT].pn == n->oldest))
        n->oldest++;
    if (n->txPn - n->oldest > NSENT)
        n->oldest = n->txPn - NSENT;
    for (i = n->oldest; i < n->txPn; i++) {
        Sent *q = &n->sent[i % NSENT];
        if (!q->used || q->pn != i)
            continue;
        if (q->at >= n->ackedAt)
            break;
        if (n->now - q->at >= Rack(n)) {
            if (q->data)
                n->nLost++;
            Lose(n, q);
            Slower(n, i);
        } else if (!n->rackAt)
            n->rackAt = q->at + Rack(n);
    }
}

static int OnAck(Net *n, const BYTE *b, int words)
{
    ULONGLONG top = 0, pn;
    int i, got = 0, busy = n->fly + 3 * MAXPKT >= n->cwnd;
    memcpy(&top, b, 6);
    if (top >= n->txPn)
        return 0;
    for (i = -1; i < words * 32; i++) {
        Sent *q;
        if (i >= 0 && !(b[7 + i / 8] >> (i & 7) & 1))
            continue;
        if (top < (ULONGLONG)(i + 1))
            break;
        pn = top - 1 - i;
        q = &n->sent[pn % NSENT];
        if (!q->used || q->pn != pn)
            continue;
        if (i < 0) {
            LONGLONG r = max(n->now - q->at, 1), d;
            if (!n->rtt) {
                n->rtt = r;
                n->var = r / 2;
            } else {
                d = r > n->rtt ? r - n->rtt : n->rtt - r;
                n->var += (d - n->var) / 4;
                n->rtt += (r - n->rtt) / 8;
                n->rtt = max(n->rtt, 1);
            }
        }
        if (q->at > n->ackedAt)
            n->ackedAt = q->at;
        got += q->size;
        n->fly -= q->size;
        n->flyN--;
        q->used = 0;
        if (q->data && n->s[q->slot].used && n->s[q->slot].gen == q->gen)
            SegState(&n->s[q->slot], q->seg, pn, SG_DONE);
    }
    if (got) {
        n->backoff = 0;
        n->ptoAt = 0;
        if (busy)
            n->cwnd += n->cwnd < n->ssthresh ? got : max(MAXPKT * got / n->cwnd, 1);
        n->cwnd = min(n->cwnd, MAXCWND);
        FindLost(n);
    }
    return 1;
}

static void HostDial(Stream *t, BYTE gen, int svc)
{
    struct sockaddr_in a;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!StreamOpen(t, gen, svc, s)) {
        Shut(&s);
        return;
    }
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons(NET_SVC(svc));
    t->dialing = 1;
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0 && WSAGetLastError() != WSAEWOULDBLOCK)
        StreamReset(t);
}

static int Frames(Net *n, const BYTE *b, int len)
{
    int at = 0, ok = 1, data = 0;
    while (at < len) {
        const BYTE *p = b + at;
        int left = len - at;
        switch (p[0]) {
        case F_PING:
            n->ackDue = n->winAll = 1;
            at++;
            break;
        case F_ACK:
            if (left < 8 || p[7] > NACK / 32 || left < 8 + p[7] * 4 || !OnAck(n, p + 1, p[7]))
                return 0;
            at += 8 + p[7] * 4;
            break;
        case F_WINDOW:
            if (left < 7 || p[1] >= NSTREAM)
                return 0;
            if (n->s[p[1]].used && n->s[p[1]].gen == p[2] && LEFT(Rd32(p + 3), n->s[p[1]].outMax) > 0 &&
                LEFT(Rd32(p + 3), n->s[p[1]].outBase) <= (LONG)OUTBUF)
                n->s[p[1]].outMax = Rd32(p + 3);
            at += 7;
            break;
        case F_STREAM: {
            int l;
            Stream *t;
            if (left < 10 || p[1] >= NSTREAM || data++)
                return 0;
            l = p[8] | p[9] << 8;
            if (left < 10 + l || (p[3] & DF_SVC) >= NSVC)
                return 0;
            t = &n->s[p[1]];
            if (n->host && p[2] == (BYTE)(t->gen + 1))
                HostDial(t, p[2], p[3] & DF_SVC);
            if (t->used && t->gen == p[2]) {
                if (p[3] & DF_RESET)
                    StreamFree(t);
                else
                    ok = StreamData(n, t, Rd32(p + 4), p + 10, l, p[3]);
            }
            n->ackDue = 1;
            at += 10 + l;
            break;
        }
        case F_BYE:
            n->bye = 1;
            at++;
            break;
        default:
            return 0;
        }
    }
    return ok;
}

static void Flush(Net *n)
{
    int i;
    double rate = 1.5 * n->cwnd / (double)max(n->rtt, MS(1));         /* bytes per microsecond */
    if (rate < 0.1)
        rate = 0.1;
    n->pace = min(n->pace + rate * (double)(n->now - n->paceAt), max(12.0 * MAXPKT, rate * MS(20)));
    n->paceAt = n->now;
    for (i = 0; i < 500; i++) {
        Stream *t = NULL;
        Seg *g = NULL;
        Pkt p;
        if (n->probe > 0 || (n->fly + MAXPKT <= n->cwnd && n->flyN < MAXFLY && n->pace > 0 && n->now - n->heard < MS(T_SILENT)))
            g = SegNext(n, &t);
        if (!g && !n->ackDue && !n->pingDue)
            break;
        PktBegin(n, &p);
        if (n->ackDue)
            AddAck(n, &p);
        if (g) {
            BYTE *b = p.b + p.n;
            DWORD at = g->off % OUTBUF;
            int k = min(g->len, OUTBUF - at);
            b[0] = F_STREAM;
            b[1] = (BYTE)(t - n->s);
            b[2] = t->gen;
            b[3] = (BYTE)(t->svc | g->flags);
            Wr32(b + 4, g->off);
            b[8] = (BYTE)g->len;
            b[9] = (BYTE)(g->len >> 8);
            memcpy(b + 10, t->out + at, k);
            memcpy(b + 10 + k, t->out, g->len - k);
            p.n += 10 + g->len;
            n->pace -= p.n;
            if (n->probe)
                n->probe--;
        } else if (n->pingDue)
            p.b[p.n++] = F_PING;
        if (g || n->pingDue)
            n->pingDue = 0, PktSend(n, &p, &n->peer, 1, t, g);
        else
            PktSend(n, &p, &n->peer, 0, NULL, NULL);
    }
}

static void Derive(const Net *n, const BYTE np[16], const BYTE nh[16], BYTE toHost[32], BYTE toMate[32])
{
    BYTE k[32];
    HCha(n->kLink, np, k);
    HCha(k, nh, k);
    SubKey(k, 1, toHost);
    SubKey(k, 2, toMate);
}

/* new keys: everything of a link before is over */
static void LinkBegin(Net *n, const BYTE np[16], const BYTE nh[16], const Addr *peer)
{
    int i;
    memmove(n->np, np, 16);
    memmove(n->nh, nh, 16);
    Derive(n, np, nh, n->host ? n->rx : n->tx, n->host ? n->tx : n->rx);
    for (i = 0; i < NSTREAM; i++) {
        StreamFree(&n->s[i]);
        n->s[i].gen = 0;
    }
    memset(n->sent, 0, sizeof(n->sent));
    memset(n->rxSeen, 0, sizeof(n->rxSeen));
    n->peer = *peer;
    n->txPn = n->oldest = 1;                 /* 0 = nothing has come yet */
    n->rxTop = n->recover = 0;
    n->fly = n->flyN = n->backoff = n->probe = n->ackDue = n->pingDue = n->winAll = n->blocked = n->recent = n->bye = 0;
    n->cwnd = 16 * MAXPKT;
    n->ssthresh = MAXCWND;
    n->rtt = n->var = n->ptoAt = n->ackedAt = n->rackAt = n->searchAt = 0;
    n->pace = 12.0 * MAXPKT;
    n->paceAt = n->recentAt = n->heard = n->said = n->now;
    n->in = n->outb = 0;
    n->nOut = n->nLost = 0;
    n->have = 1;
    n->sure = n->host;
}

static void LinkEnd(Net *n, const char *why)
{
    int i;
    if (n->sure)
        Log("Net: link closed (%s); %.0f KB out, %.0f KB in, %lu packets, %lu lost, %d ms", why, n->outb / 1024, n->in / 1024, n->nOut, n->nLost,
            (int)(n->rtt / 1000));
    for (i = 0; i < NSTREAM; i++)
        StreamFree(&n->s[i]);
    n->have = n->sure = 0;
    n->stunDue = 1;
    n->stunAgain = 0;
    n->hellos = 0;
    n->helloAt = n->pickAt = 0;
    n->tries0 = n->now;
}

/* how the two find each other */
static void HandSend(Net *n, int type, const BYTE *body, int len, const Addr *to)
{
    BYTE b[128], k[32], nonce[12];
    b[0] = (BYTE)type;
    if (!Random(b + 1, 16))
        return;
    memcpy(b + 17, body, len);
    memset(nonce, 0, sizeof(nonce));
    HCha(n->kHand, b + 1, k);
    Seal(k, nonce, b, 17, b + 17, len);
    UdpSend(n->u, b, 17 + len + 16, to);
}

static int HandOpen(Net *n, BYTE *b, int len, int body)
{
    BYTE k[32], nonce[12];
    if (len != 17 + body + 16 || n->guess <= 0)
        return 0;
    n->guess--;
    memset(nonce, 0, sizeof(nonce));
    HCha(n->kHand, b + 1, k);
    if (!Unseal(k, nonce, b, 17, b + 17, body))
        return 0;
    n->guess++;
    return 1;
}

static void HelloTo(Net *n, const Addr *to)
{
    BYTE b[17];
    b[0] = PROTO;
    memcpy(b + 1, n->np, 16);
    HandSend(n, P_HELLO, b, sizeof(b), to);
}

static void KnockAt(Net *n, const Addr *to)
{
    BYTE b[2] = { PROTO, 0 };
    HandSend(n, P_KNOCK, b, sizeof(b), to);
}

static void Everywhere(Net *n, void (*f)(Net *, const Addr *), int home)
{
    Addr a;
    int i, k;
    if (!n->host)
        f(n, &n->code.a);
    if (n->knock.port)
        f(n, &n->knock);
    if (n->was && !Same(&n->peer, &n->code.a) && !Same(&n->peer, &n->knock))
        f(n, &n->peer);
    if (n->host || !home || !NET_LAN)
        return;
    for (i = -1; i < n->ncard; i++) {
        a.ip = htonl(INADDR_LOOPBACK);
        if (i >= 0) {
            if (n->card[i].mask == 0xFFFFFFFF || !n->card[i].mask || (n->card[i].ip & 0xFF) == 127)
                continue;
            a.ip = n->card[i].ip | ~n->card[i].mask;
        }
        for (k = 0; k < NTRY; k++) {
            a.port = htons((WORD)(NET_PORT + k));
            f(n, &a);
        }
    }
}

static void HostNumber(const Net *n, const BYTE np[16], BYTE nh[16])
{
    BYTE k[32];
    HCha(n->cookie, np, k);
    memcpy(nh, k, 16);
}

static int Taken(const Net *n, const BYTE np[16])
{
    return n->sure && n->now - n->heard < MS(T_SILENT) && memcmp(np, n->np, 8) != 0;
}

static void OnHello(Net *n, BYTE *b, int len, const Addr *from)
{
    BYTE w[34];
    if (!n->host || !HandOpen(n, b, len, 17))
        return;
    w[0] = PROTO;
    w[1] = (BYTE)(b[17] != PROTO ? WF_VERSION : Taken(n, b + 18) ? WF_FULL : 0);
    memcpy(w + 2, b + 18, 16);
    HostNumber(n, b + 18, w + 18);
    HandSend(n, P_WELCOME, w, sizeof(w), from);
}

static void OnWelcome(Net *n, BYTE *b, int len, const Addr *from)
{
    int rank = (from->ip & 0xFF) == 127 ? 0 : IsHome(from->ip) ? 1 : 2;
    if (n->host || n->have || !HandOpen(n, b, len, 34) || memcmp(b + 19, n->np, 16) != 0)
        return;
    n->refused = b[18] & WF_VERSION || b[17] != PROTO ? X_VERSION : b[18] & WF_FULL ? X_FULL : 0;
    if (n->refused)
        return;
    if (!n->pickAt || rank < n->pickRank) {
        n->pick = *from;
        n->pickRank = rank;
        n->pickAt = rank ? n->now + (rank == 1 ? MS(60) : MS(300)) : n->now;
        memcpy(n->nh, b + 35, 16);
    }
}

static void OnKnock(Net *n, BYTE *b, int len, const Addr *from)
{
    if (n->host || !HandOpen(n, b, len, 2))
        return;
    n->knock = *from;
    if (!n->have && !n->pickAt && n->now - n->knockAt >= MS(100)) {
        n->knockAt = n->now;
        HelloTo(n, from);
    }
}

static void NewTry(Net *n)
{
    if (!Random(n->np + 8, 8))
        n->np[8]++;
    n->pickAt = 0;
    n->hellos = 0;
    n->helloAt = 0;
    n->tries0 = n->now;
}

static void DoorsOpen(Net *n)
{
    DWORD pid = GetCurrentProcessId();
    char t[16];
    WORD port[NSVC];
    int i, k;
    BOOL on = TRUE;
    if (n->doors)
        return;
    n->doors = 1;
    sprintf(t, "127.77.%lu.%lu", pid >> 2 & 0xFF, 1 + (pid >> 10) % 253);
    for (i = 0; i < NSVC; i++) {
        port[i] = NET_SVC(i);
        /* Both games on one PC */
        if (n->samePc && i == 2)
            continue;
        for (k = n->samePc; k < 2 && n->ls[i] == INVALID_SOCKET && (!k || i < 2); k++) {
            struct sockaddr_in a;
            SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET;
            a.sin_addr.s_addr = inet_addr(t);
            a.sin_port = k ? 0 : htons(NET_SVC(i));
            setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof(on));
            if (s == INVALID_SOCKET || bind(s, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(s, 4) != 0) {
                Shut(&s);
                continue;
            }
            NoBlock(s);
            n->ls[i] = s;
            port[i] = ntohs(PortOf(s));
        }
        if (n->ls[i] == INVALID_SOCKET)
            Log("Net: cannot open a port of my own for %s (error %d)", i == 0 ? "the lobby" : i == 1 ? "the game" : "the voice chat", WSAGetLastError());
    }
    Lock();
    if (s_want.serial == n->serial) {
        strcpy(s_here, t);
        memcpy(s_port, port, sizeof(s_port));
    }
    Unlock();
}

static void Sure(Net *n)
{
    n->sure = 1;
    n->refused = 0;
    Log("Net: linked over %s%s", (n->peer.ip & 0xFF) == 127 ? "this PC" : IsHome(n->peer.ip) ? "the home network" : "the internet",
        n->was ? " again" : "");
    if (!n->host && !n->doors)
        n->samePc = (n->peer.ip & 0xFF) == 127;
    n->was = 1;
    if (!n->host)
        DoorsOpen(n);
}

static void OnPacket(Net *n, BYTE *b, int len, const Addr *from)
{
    BYTE nonce[12], nh[16], toHost[32], toMate[32];
    ULONGLONG pn = 0;
    int head = 7, fresh = 0;
    if (b[0] == P_FIRST) {
        head = 39;
        if (!n->host || len < head + 16)
            return;
        if (!n->have || memcmp(b + 1, n->np, 16) != 0 || memcmp(b + 17, n->nh, 16) != 0) {
            HostNumber(n, b + 1, nh);
            if (memcmp(nh, b + 17, 16) != 0 || n->guess <= 0)
                return;
            n->guess--;
            Derive(n, b + 1, nh, toHost, toMate);
            fresh = 1;
        }
    }
    if (len < head + 16 || (!fresh && !n->have))
        return;
    memcpy(&pn, b + head - 6, 6);
    PktNonce(pn, nonce);
    if (!pn || (!fresh && Seen(n, pn)) || !Unseal(fresh ? toHost : n->rx, nonce, b, head, b + head, len - head - 16))
        return;
    if (fresh) {
        n->guess++;
        if (Taken(n, b + 1))
            return;
        if (n->sure)
            LinkEnd(n, "he comes in anew");
        LinkBegin(n, b + 1, nh, from);
        Random(n->cookie, sizeof(n->cookie));
        Sure(n);
    }
    n->heard = n->now;
    if (pn > n->rxTop)
        n->peer = *from;
    if (!n->sure)
        Sure(n);
    if (Frames(n, b + head, len - head - 16))
        Mark(n, pn);
}

static void UdpIn(Net *n)
{
    BYTE b[2048];
    Addr from;
    int i, len;
    for (i = 0; i < 400; i++) {
        len = UdpRecv(n->u, b, sizeof(b), &from);
        if (len < 0 && WSAGetLastError() == WSAEWOULDBLOCK)
            break;
        if (len < 20)
            continue;
        switch (b[0]) {
        case 1:         StunAnswer(n, b, len, &from); break;
        case P_KNOCK:   OnKnock(n, b, len, &from); break;
        case P_HELLO:   OnHello(n, b, len, &from); break;
        case P_WELCOME: OnWelcome(n, b, len, &from); break;
        case P_FIRST:
        case P_DATA:    OnPacket(n, b, len, &from); break;
        }
    }
}

/* the worker */
static ULONGLONG Tag(const Net *n, WORD port)
{
    ULONGLONG v;
    memcpy(&v, n->kTag, 8);
    return v & ((1u << (ntohs(port) == NET_PORT ? 15 : 19)) - 1);
}

static int Wanted(Net *n)                    /* 0 = the menu wants something else by now */
{
    int same;
    Code c;
    Lock();
    same = s_want.serial == n->serial;
    c = s_want.answer;
    if (same && s_want.answers != n->answers) {
        n->answers = s_want.answers;
        n->knockT0 = 0;
        n->refused = X_BADANSWER;
        if (c.kind == 2 && c.secret == Tag(n, c.a.port)) {
            n->refused = 0;
            n->knock = c.a;
            n->knockT0 = n->now;
            n->knockAt = 0;
        }
    }
    Unlock();
    return same;
}

static void MakeCode(Net *n)
{
    Addr a = n->mine;
    int home = 0;
    if (!n->stunEnd || (n->up.state > UP_OFF && n->up.state < UP_ON && n->now - n->t0 < MS(T_UPNP)))
        return;
    if (n->up.mapped && (!a.port || a.ip == n->up.outside) && !IsHome(n->up.outside)) {
        a.ip = n->up.outside;
        a.port = n->up.port;
    }
    if (!a.port) {
        a.ip = n->ncard ? n->card[0].ip : htonl(INADDR_LOOPBACK);
        a.port = PortOf(n->u);
        home = 1;
    }
    if (n->codeOk && Same(&a, &n->code.a))
        return;
    if (n->codeOk && (n->sure || (home && !n->homeOnly)))
        return;
    if (n->codeOk) {                         /* a new address */
        n->was = 0;
        n->knockT0 = 0;
    }
    n->code.a = a;
    n->homeOnly = home;
    n->codeOk = 1;
}

static void Show(Net *n)
{
    int state = NI_WORKING, text = X_WORK, answer = 0;
    wchar_t code[40] = L"";
    Code c;
    if (n->sure) {
        state = NI_LINKED;
        text = n->now - n->heard > MS(T_SILENT) ? X_STALL : X_HERE;
    } else if (n->host) {
        if (n->codeOk) {
            state = NI_CODE;
            text = n->refused ? n->refused : n->was ? X_CODE_AGAIN : n->homeOnly ? X_CODE_HOME : n->strict && !n->up.mapped ? X_CODE_STRICT : X_CODE;
            if (n->knockT0 && !n->was) {
                state = n->now - n->knockT0 < MS(T_KNOCK) ? NI_LINKING : NI_FAILED;
                text = state == NI_LINKING ? X_FIND : X_NOWAY;
            }
        }
    } else {
        state = NI_LINKING;
        text = X_FIND;
        if (n->refused) {
            state = NI_FAILED;
            text = n->refused;
        } else if (n->now - n->tries0 > MS(T_ANSWER) && n->stunEnd) {
            answer = n->mine.port != 0;
            state = answer ? NI_ANSWER : NI_FAILED;
            text = !answer ? X_NONET : n->strict ? X_ANSWER_STRICT : X_ANSWER;
        }
    }
    if (n->host && n->codeOk)
        CodeText(&n->code, code);
    if (answer) {
        c.kind = 2;
        c.a = n->mine;
        c.secret = Tag(n, c.a.port);
        CodeText(&c, code);
    }
    Lock();
    if (s_want.serial == n->serial) {
        if (s_info.state != state)
            Log("Net: %s", state == NI_CODE ? "the invitation is ready" : state == NI_LINKING ? "looking for the way" : state == NI_ANSWER ? "no way in, answer code shown"
                : state == NI_LINKED ? "both are here" : state == NI_FAILED ? "no link" : "working");
        s_info.state = state;
        s_info.text = text;
        s_info.ping = n->sure && n->rtt ? (int)((n->rtt + 500) / 1000) : -1;
        lstrcpynW(s_info.code, code, NEL(s_info.code));
    }
    Unlock();
}

static void Probe(Net *n)
{
    int i, k = 0;
    DWORD id;
    n->backoff++;
    if (n->backoff == 3)
        n->cwnd = MINCWND;
    for (i = 0; i < NSTREAM && k < 2; i++)
        for (id = n->s[i].segHead; n->s[i].used && id != n->s[i].segTail && k < 2; id++)
            if (SEG(&n->s[i], id)->state == SG_WAY) {
                SegState(&n->s[i], id, SEG(&n->s[i], id)->pn, SG_LOST);
                k++;
            }
    n->probe = k;
    if (!k)
        n->pingDue = 1;
    n->ptoAt = n->now + Pto(n);
}

static void Timers(Net *n)
{
    LONGLONG quiet = n->now - n->heard;
    int i;
    if (n->now - n->firstAt >= MS(10)) {
        n->guess = min(n->guess + (int)((n->now - n->firstAt) / 1000), 1000);
        n->firstAt = n->now;
    }
    StunPass(n);
    if (n->host)
        MakeCode(n);
    if (!n->have) {
        if (n->host) {
            if (n->knock.port && n->now - n->knockAt >= (n->now - n->knockT0 < MS(T_KNOCK) ? MS(200) : MS(1000))) {
                n->knockAt = n->now;
                KnockAt(n, &n->knock);
            }
        } else if (n->pickAt && n->now >= n->pickAt) {
            BYTE np[16], nh[16];
            memcpy(np, n->np, 16);
            memcpy(nh, n->nh, 16);
            LinkBegin(n, np, nh, &n->pick);
        } else if (n->refused != X_OVER && n->now - n->helloAt >= (n->hellos < 15 ? MS(200) : n->hellos < 30 ? MS(500) : MS(1000))) {
            n->helloAt = n->now;
            Everywhere(n, HelloTo, n->hellos < 15 || n->hellos % 3 == 0);
            n->hellos++;
        }
        return;
    }
    if (n->bye) {
        LinkEnd(n, "ended over there");
        NewTry(n);
        if (!n->host)
            n->refused = X_OVER;
        return;
    }
    if (quiet > (n->sure ? MS(T_DEAD) : MS(3000))) {
        LinkEnd(n, "nothing heard for too long");
        NewTry(n);
        return;
    }
    if (!n->sure) {
        if (n->now - n->searchAt >= MS(150)) {
            n->searchAt = n->now;
            Ping(n, &n->peer);
        }
        return;
    }
    if (n->now - n->recentAt > MS(500)) {
        n->recentAt = n->now;
        n->recent /= 2;
    }
    if (quiet > MS(T_SILENT) && n->now - n->searchAt >= MS(300)) {
        n->searchAt = n->now;
        Ping(n, &n->peer);
        Everywhere(n, Ping, 1);
    } else if (n->now - n->said >= MS(T_KEEP))
        n->pingDue = 1;
    if (n->rackAt && n->now >= n->rackAt)
        FindLost(n);
    if (n->flyN > 0) {
        if (!n->ptoAt)
            n->ptoAt = n->said + Pto(n);
        if (n->now >= n->ptoAt)
            Probe(n);
    } else if (n->blocked && n->now - n->said > MS(400))
        n->pingDue = 1;
    for (i = 0; i < NSTREAM; i++) {
        Stream *t = &n->s[i];
        if (t->used && t->shut && !t->eof && n->now - t->shutAt > MS(T_HALF))
            StreamReset(t);
        if (t->used && StreamDone(t))
            StreamFree(t);
    }
}

static LONGLONG Wait(const Net *n)
{
    LONGLONG t = MS(50);
    if (n->sure) {
        if (n->rackAt)
            t = min(t, n->rackAt - n->now);
        if (n->flyN && n->ptoAt)
            t = min(t, n->ptoAt - n->now);
        if (n->pace <= 0)
            t = min(t, MS(2));
    } else
        t = MS(20);
    return max(t, MS(1));
}

static void Pass(Net *n, int closing)
{
    fd_set r, w, x;
    struct timeval tv;
    int i, k, wait = (int)Wait(n);
    Upnp *u = &n->up;
    FD_ZERO(&r);
    FD_ZERO(&w);
    FD_ZERO(&x);
    FD_SET(n->u, &r);
    for (i = 0; i < NSVC; i++)
        if (n->ls[i] != INVALID_SOCKET)
            FD_SET(n->ls[i], &r);
    for (i = 0; i < NSTREAM; i++) {
        Stream *t = &n->s[i];
        if (!t->used || t->s == INVALID_SOCKET)
            continue;
        if (t->dialing) {
            FD_SET(t->s, &w);
            FD_SET(t->s, &x);
        } else {
            if (CanRead(t))
                FD_SET(t->s, &r);
            if (t->full)
                FD_SET(t->s, &w);
        }
    }
    for (i = 0; i < NCARD; i++)
        if (u->s[i] != INVALID_SOCKET)
            FD_SET(u->s[i], &r);
    if (u->h != INVALID_SOCKET) {
        FD_SET(u->h, &r);
        FD_SET(u->h, &x);
        if (u->sent < u->reqLen)
            FD_SET(u->h, &w);
    }
    tv.tv_sec = 0;
    tv.tv_usec = wait;
    if (select(0, &r, &w, &x, &tv) == SOCKET_ERROR) {
        Sleep(10);
        FD_ZERO(&r);
        FD_ZERO(&w);
        FD_ZERO(&x);
    }
    n->now = Us();
    UpPass(n, &r, &w, &x);                   /* before others */
    for (i = 0; i < NSTREAM; i++) {
        Stream *t = &n->s[i];
        if (!t->used || t->s == INVALID_SOCKET)
            continue;
        if (t->dialing) {
            if (FD_ISSET(t->s, &x))
                StreamReset(t);
            else if (FD_ISSET(t->s, &w)) {
                t->dialing = 0;
                StreamWrite(n, t);
            }
        } else {
            if (FD_ISSET(t->s, &w))
                StreamWrite(n, t);
            if (t->s != INVALID_SOCKET && FD_ISSET(t->s, &r))
                StreamRead(n, t);
        }
    }
    for (i = 0; i < NSVC; i++) {
        SOCKET s;
        if (n->ls[i] == INVALID_SOCKET || !FD_ISSET(n->ls[i], &r) || (s = accept(n->ls[i], NULL, NULL)) == INVALID_SOCKET)
            continue;
        for (k = 0; k < NSTREAM; k++)
            if (!n->s[(n->place + k) % NSTREAM].used)
                break;
        if (k == NSTREAM || !n->sure || closing) {
            closesocket(s);
            continue;
        }
        k = (n->place + k) % NSTREAM;
        n->place = k + 1;
        if (StreamOpen(&n->s[k], (BYTE)(n->s[k].gen + 1), i, s))
            n->s[k].openDue = 1;
        else
            closesocket(s);
    }
    if (FD_ISSET(n->u, &r))
        UdpIn(n);
    Timers(n);
    if (n->sure)
        Flush(n);
}

static void NetFree(Net *n)
{
    int i;
    for (i = 0; i < NSTREAM; i++)
        StreamFree(&n->s[i]);
    for (i = 0; i < NSVC; i++)
        Shut(&n->ls[i]);
    UpClose(&n->up);
    Shut(&n->u);
    LookupFree(n->look);
    SecureZeroMemory(n, sizeof(*n));
    free(n);
}

static Net *NetNew(int host, DWORD serial, const Code *c)
{
    Net *n = (Net *)calloc(1, sizeof(Net));
    BYTE key[32];
    int i;
    if (!n)
        return NULL;
    for (i = 0; i < NSTREAM; i++)
        n->s[i].s = INVALID_SOCKET;
    for (i = 0; i < NSVC; i++)
        n->ls[i] = INVALID_SOCKET;
    for (i = 0; i < NCARD; i++)
        n->up.s[i] = INVALID_SOCKET;
    n->up.h = n->u = INVALID_SOCKET;
    n->host = host;
    n->serial = serial;
    n->code = *c;
    n->now = n->t0 = n->tries0 = n->firstAt = Us();
    n->guess = 1000;
    for (i = 0; i < NTRY && n->u == INVALID_SOCKET; i++)
        n->u = UdpOpen(NET_BIND, (WORD)(NET_PORT + i));
    if (n->u == INVALID_SOCKET)
        n->u = UdpOpen(NET_BIND, 0);
    if (n->u == INVALID_SOCKET || !Random(n->cookie, 32) || !Random(n->np, 16) || (host && !Random(&n->code.secret, 8))) {
        Log("Net: no socket or no random numbers (error %d)", WSAGetLastError());
        NetFree(n);
        return NULL;
    }
    if (host) {
        n->code.kind = 1;
        n->code.secret &= ((ULONGLONG)1 << 35) - 1;
    }
    Stretch(n->code.secret, key);
    SubKey(key, 3, n->kHand);
    SubKey(key, 4, n->kLink);
    SubKey(key, 5, n->kTag);
    SecureZeroMemory(key, sizeof(key));
    n->ncard = Cards(n->card, NCARD);
    n->up.port = PortOf(n->u);
    n->now = n->t0 = n->tries0 = Us();
    Lookups(n);
    if (host)
        UpStart(n);
    return n;
}

static void NetEnd(Net *n)
{
    LONGLONG t0 = n->now = Us();
    int i, busy = 1;
    if (n->sure && n->now - n->heard < MS(T_SILENT)) {
        while (busy && n->sure && n->now - t0 < MS(700)) {
            Pass(n, 1);
            for (busy = i = 0; i < NSTREAM; i++)
                busy |= n->s[i].used && (n->s[i].segHead != n->s[i].segTail || n->s[i].outNext != n->s[i].outEnd);
            busy |= n->now - t0 < MS(60);
        }
        for (i = 0; i < 3 && n->sure; i++) {
            Pkt p;
            PktBegin(n, &p);
            p.b[p.n++] = F_BYE;
            PktSend(n, &p, &n->peer, 0, NULL, NULL);
            Sleep(15);
        }
    }
    if (n->sure)
        LinkEnd(n, "ended here");
    n->have = n->sure = 0;
    for (i = 0; i < NSVC; i++)
        Shut(&n->ls[i]);
    if (n->up.state == UP_SEARCH || n->up.state == UP_DESC || n->up.state == UP_EXTERN) {
        UpClose(&n->up);
        n->up.state = UP_NONE;
    }
    t0 = n->now = Us();
    while (n->up.state != UP_NONE && n->up.state != UP_OFF && n->now - t0 < MS(4500)) {
        fd_set r, w, x;
        struct timeval tv = { 0, 50000 };
        if (n->up.state == UP_ON)
            UpDelete(n);
        FD_ZERO(&r);
        FD_ZERO(&w);
        FD_ZERO(&x);
        FD_SET(n->u, &r);
        if (n->up.h != INVALID_SOCKET) {
            FD_SET(n->up.h, &r);
            FD_SET(n->up.h, &x);
            if (n->up.sent < n->up.reqLen)
                FD_SET(n->up.h, &w);
        }
        select(0, &r, &w, &x, &tv);
        n->now = Us();
        UdpIn(n);
        UpPass(n, &r, &w, &x);
    }
    NetFree(n);
}

static void Broken(DWORD serial)
{
    Lock();
    if (s_want.serial == serial) {
        s_want.mode = WANT_NONE;
        s_info.state = NI_FAILED;
        s_info.text = X_BROKEN;
        s_info.ping = -1;
        s_info.code[0] = 0;
    }
    Unlock();
}

static DWORD WINAPI Worker(LPVOID arg)
{
    WSADATA wd;
    int ok = WSAStartup(MAKEWORD(2, 2), &wd) == 0;
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    for (;;) {
        Net *volatile n = NULL;
        DWORD serial;
        int mode;
        Code c;
        Lock();
        serial = s_want.serial;
        mode = s_want.mode;
        c = s_want.code;
        if (mode == WANT_NONE)
            s_running = 0;
        Unlock();
        if (mode == WANT_NONE)
            break;
        __try {
            n = ok ? NetNew(mode == WANT_HOST, serial, &c) : NULL;
            if (!n)
                Broken(serial);
            else {
                while (Wanted(n)) {
                    Pass(n, 0);
                    Show(n);
                }
                NetEnd(n);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log("Net: exception %08X", GetExceptionCode());
            Broken(serial);
            __try {
                if (n)
                    NetFree(n);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }
    if (ok)
        WSACleanup();
    return 0;
}

/* main thread */
static void Start(void)                      /* under the lock */
{
    HANDLE t;
    if (s_running || s_want.mode == WANT_NONE)
        return;
    t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) {
        s_running = 1;
        CloseHandle(t);
    }
}

static void Want(int mode, const Code *c, int state, int text)
{
    Lock();
    s_want.serial++;
    s_want.mode = mode;
    s_want.answers = 0;
    memset(&s_want.answer, 0, sizeof(s_want.answer));
    if (c)
        s_want.code = *c;
    else
        memset(&s_want.code, 0, sizeof(s_want.code));
    s_info.state = state;
    s_info.host = mode == WANT_HOST;
    s_info.text = text;
    s_info.ping = -1;
    s_info.code[0] = 0;
    s_here[0] = 0;
    memcpy(s_port, k_none, sizeof(s_port));
    Start();
    Unlock();
}

void Net_Invite(void) { Want(WANT_HOST, NULL, NI_WORKING, X_WORK); }
void Net_Stop(void) { Want(WANT_NONE, NULL, NI_OFF, X_NONE); }

int Net_IsCode(const wchar_t *text)
{
    Code c;
    return CodeRead(text, &c);
}

void Net_Join(const wchar_t *code)
{
    Code c;
    if (CodeRead(code, &c) == 1)
        Want(WANT_MATE, &c, NI_LINKING, X_FIND);
    else
        Want(WANT_NONE, NULL, NI_FAILED, X_BADCODE);
}

void Net_Accept(const wchar_t *answer)
{
    Code c;
    CodeRead(answer, &c);
    Lock();
    if (s_want.mode == WANT_HOST) {
        s_want.answer = c;
        s_want.answers++;
    }
    Unlock();
}

void Net_Info(NetInfo *i)
{
    int text;
    memset(i, 0, sizeof(*i));
    Lock();
    i->state = s_info.state;
    i->host = s_info.host;
    i->ping = s_info.ping;
    text = s_info.text;
    lstrcpynW(i->code, s_info.code, NEL(i->code));
    Unlock();
    lstrcpynW(i->text, k_text[text][g_de != 0], NEL(i->text));
}

const char *Net_Address(void)
{
    static char t[16];
    int on;
    Lock();
    on = s_info.state == NI_LINKED && !s_info.host && s_here[0];
    if (on)
        strcpy(t, s_here);
    Unlock();
    return on ? t : NULL;
}

int Net_Port(int port)
{
    int i, r = port;
    Lock();
    for (i = 0; i < NSVC; i++)
        if (NET_SVC(i) == port && s_port[i])
            r = s_port[i];
    Unlock();
    return r;
}

void Net_Frame(void)
{
    Lock();
    Start();
    Unlock();
}
