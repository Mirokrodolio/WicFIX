/* co-op: cutscenes in step */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "cheatmod.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define RDFL(a) (*(volatile float *)(DWORD)(a))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define G_VISUAL    0x00E14724      /* 3D world of the player: +0x2F4 film player */
#define G_NOW       0x00E17CE4
#define G_START     0x00E1ED9C
#define G_SOUNDS    0x00E1E204      /* sound system */
#define G_TIME      0x00E17CFC      /* clock object: +0x1C stopped, +0x20 speed */
#define G_FRAMEFN   0x00E1F2A0
#define FN_FRAME    0x00AAFDD0
#define F_VOICE     0x04
#define F_VOICE_ALL 0x0C            /* one sound for all pages, if +0x20 */
#define F_FILM      0x30
#define F_COUNT     0x48
#define F_PAGE      0x5C
#define MAXFRAME    0.1

#ifndef FILM_CLOCK
static double Clock(void)
{
    static double s_f;
    LARGE_INTEGER t;
    if (s_f == 0.0) {
        QueryPerformanceFrequency(&t);
        s_f = (double)t.QuadPart;
    }
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / s_f;
}
#define FILM_CLOCK() Clock()
#else
double FILM_CLOCK(void);
#endif

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }
static int s_have, s_errs;

static DWORD Film(void)
{
    DWORD w = RD(G_VISUAL), f, m;
    if (!PtrOk(w) || !PtrOk(f = RD(w + 0x2F4)) || !PtrOk(m = RD(f + F_FILM)) || !RD(m) || RDI(f + F_COUNT) < 2)
        return 0;
    return f;
}

static DWORD Voice(DWORD f)
{
    DWORD v = RD(f + (RDB(f + 0x20) ? F_VOICE_ALL : F_VOICE));
    return PtrOk(v) && PtrOk(RD(G_SOUNDS)) && RDFL(v + 0x24) >= 0.0f ? v : 0;
}

static double Heard(DWORD v)                 /* seconds */
{
    DWORD g = RD(G_SOUNDS);
    return ((float(__fastcall *)(DWORD, DWORD, DWORD))RD(RD(g) + 0x30))(g, 0, v);
}

static void Move(DWORD v, double to)
{
    DWORD g = RD(G_SOUNDS);
    ((void(__fastcall *)(DWORD, DWORD, DWORD, float))RD(RD(g) + 0x34))(g, 0, v, (float)to);
    RDFL(v + 0x3C) = (float)to;
}

static double Shown(void) { return (double)RDFL(G_NOW) - RDFL(G_START); }

static void Fault(const char *what, DWORD code)
{
    if (s_errs++ < 5)
        Log("Coop: exception %08X, %s of a film", code, what);
}

/* host, every server tick */
void Film_Tick(void)
{
    static DWORD s_since, s_next;
    DWORD f, v, mate[15], now = GetTickCount();
    char c[64];
    int i, n;
    if (!s_have || s_errs >= 5)
        return;
    __try {
        f = Film();
        if (!f) {
            s_since = 0;
            return;
        }
        if (!s_since) {
            s_since = now | 1;
            s_next = now;
        }
        if ((LONG)(now - s_next) < 0)
            return;
        s_next = now + ((LONG)(now - s_since) < 1500 ? 100 : 400);
        n = Coop_MatePlayers(mate, NEL(mate));
        if (!n)
            return;
        v = Voice(f);
        sprintf(c, "wf!film %d %ld %ld", RDI(f + F_PAGE), (long)(Shown() * 10000.0), v ? (long)(Heard(v) * 10000.0) : -1L);
        for (i = 0; i < n; i++)
            Story_Now(mate[i], c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("position", GetExceptionCode());
    }
}

/* partner */
typedef struct Est { double v[4]; int n, odd; } Est;
static Est s_pic, s_snd;
static double s_heardAt, s_movedAt, s_begin, s_first, s_moved, s_off;
static int s_page, s_seen, s_moves;

static double Best(const Est *e)
{
    double m = e->v[0];
    int i;
    for (i = 1; i < e->n; i++)
        if (e->v[i] < m)
            m = e->v[i];
    return m;
}

static void Add(Est *e, double v)
{
    if (e->n && v > Best(e) + 0.3) {
        if (++e->odd < 2)
            return;
        e->n = 0;
    }
    e->odd = 0;
    if (e->n == NEL(e->v)) {
        memmove(e->v, e->v + 1, sizeof(e->v) - sizeof(e->v[0]));
        e->n--;
    }
    e->v[e->n++] = v;
}

static void Forget(void) { s_pic.n = s_pic.odd = s_snd.n = s_snd.odd = 0; }

static void Report(void)
{
    if (s_seen)
        Log("Coop: film like the host: %d positions, at the beginning %.0f ms behind him, sound moved %d times (%.0f ms), at the end %.0f ms",
            s_seen, s_first * 1000.0, s_moves, s_moved * 1000.0, s_off * 1000.0);
    s_seen = s_moves = 0;
    s_moved = s_first = s_off = 0.0;
    Forget();
}

static int Runs(void)
{
    DWORD t = RD(G_TIME);
    return PtrOk(t) && !RDB(t + 0x1C) && fabs(RDFL(t + 0x20) - 1.0f) < 0.01f;
}

void Film_Sample(const char *c)
{
    int page;
    long pic, snd;
    double t = FILM_CLOCK();
    DWORD f, v;
    if (!s_have || s_errs >= 5 || sscanf(c, "%d %ld %ld", &page, &pic, &snd) != 3)
        return;
    __try {
        f = Film();
        if (!f || RDI(f + F_PAGE) != page || !Runs())
            return;
        if (!s_seen || s_page != page) {
            Forget();
            s_page = page;
            s_begin = t;
        }
        s_seen++;
        s_heardAt = t;
        Add(&s_pic, t - pic / 10000.0);
        if (snd < 0 || !(v = Voice(f)))
            return;
        Add(&s_snd, t - snd / 10000.0);
        if (s_snd.n >= 3 && s_moves < 3 && t - s_begin > 0.35 && (!s_moves || t - s_movedAt > 1.5)) {
            double to = t - Best(&s_snd), by = to - Heard(v);
            if (fabs(by) > 0.04 && to > 0.0) {
                Move(v, to);
                s_moves++;
                s_moved += by;
                s_movedAt = t;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("message", GetExceptionCode());
    }
}

static double __cdecl Frame(double dt)       /* instead of 0xAAFDD0 */
{
    double r = ((double(__cdecl *)(double))FN_FRAME)(dt), t, err;
    DWORD f;
    if (!s_seen || s_errs >= 5 || !Mate_Running())
        return r;
    __try {
        f = Film();
        if (!f || RDI(f + F_PAGE) != s_page)
            return r;
        if (!Runs()) {
            Forget();
            return r;
        }
        t = FILM_CLOCK();
        if (!s_pic.n || t - s_heardAt > 1.5)
            return r;
        err = t - Best(&s_pic) - Shown() - dt;
        if (s_first == 0.0)
            s_first = err;
        s_off = err;
        r = fabs(err) < 0.1 ? dt + 0.2 * err : dt + err;
        return r < 0.0 ? 0.0 : r > MAXFRAME ? MAXFRAME : r;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("clock", GetExceptionCode());
        return r;
    }
}

void Film_MateFrame(void)
{
    if (!s_have)
        return;
    __try {
        if (RD(G_FRAMEFN) == FN_FRAME)
            WRD(G_FRAMEFN, Frame);
        if (s_seen && !Film())
            Report();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("frame", GetExceptionCode());
    }
}

void Film_MateEnd(void) { Report(); }

int Film_Install(void)
{
    static const struct { DWORD va; BYTE n, b[16]; const char *what; } k_sig[] = {
        { FN_FRAME, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0xA1,0x24,0x47,0xE1,0x00,0x83 }, "clock" },
        { 0x00AB011C, 10, { 0xC7,0x05,0xA0,0xF2,0xE1,0x00,0xD0,0xFD,0xAA,0x00 }, "clock, place" },
        { 0x00AB3D90, 16, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x6C,0x53,0x8B,0x5D,0x08,0x8B,0x43,0x30 }, "film player" },
        { 0x00AB3DE7, 8, { 0xF3,0x0F,0x11,0x0D,0x9C,0xED,0xE1,0x00 }, "beginning of the film" },
        { 0x00759F40, 12, { 0x8B,0x44,0x24,0x04,0x8B,0x00,0x8B,0x50,0x04,0x33,0xC9,0x85 }, "position of a sound" },
        { 0x0075A120, 12, { 0x8B,0x44,0x24,0x04,0x56,0x57,0x8B,0x38,0x33,0xF6,0x39,0x77 }, "move a sound" },
    };
    int i;
    s_have = 1;
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: films together: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            s_have = 0;
        }
    if (s_have)
        Log("  [ok] Coop: films together");
    return s_have;
}
