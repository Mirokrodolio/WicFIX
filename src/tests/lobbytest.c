/* Test of colobby.c: several copies of lobbypeer.dll talk to each other over 127.0.0.1, then damaged messages */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../ui.h"
#include "../coop.h"
#include "../coview.h"
#include "../mission.h"
#include "lobbypeer.h"
#pragma comment(lib, "ws2_32.lib")
/* row ids as in colobby.c */
enum { R_NAME, R_OPEN, R_SEARCH, R_ADDR, R_JOIN, R_MANUAL, R_ME, R_MATE, R_MYIP, R_MAP, R_DIFF, R_ANY, R_ORDERS, R_BRIEF, R_UNITS, R_TANKS, R_START, R_CLOSE,
       R_READY, R_BRANCH, R_AGAIN, R_ALONE, R_GIVETANKS, R_GIVEPOINTS, R_STATE, R_CHEATS, R_INVITE, R_CODE, R_ANSWER, R_CAMPAIGN, R_FILMS, R_FOUND = 100, R_CHEAT0 = 200 };
typedef struct Copy {
    Peer *p;
    void (*frame)(void);
    int (*rows)(UiRow *);
    void (*act)(int, int, int, const wchar_t *);
    void (*lang)(int); void (*view)(CoView *); void (*doit)(int, int); void (*text)(int, const wchar_t *);
    const wchar_t *(*line)(void); const wchar_t *(*cover)(void); void (*follow)(int); int (*briefed)(DWORD);
    void (*late)(void);
    int (*ip)(const char *, char *);
    void (*clean)(wchar_t *, int);
    DWORD (*allowed)(void);
    int (*cheats)(BYTE *);
    int (*end)(int, int);
    int (*set)(int, const char *, const wchar_t **);
    void (*filmEnd)(void); void (*filmOld)(void);
} Copy;
static unsigned short T_Port(void)
{
    char v[8];
    return GetEnvironmentVariableA("LOBBY_PART", v, sizeof(v)) ? (unsigned short)(48520 + (v[0] - '0') * 10) : 48520;
}
#define LOBBY_PORT T_Port()
#define FIND_PORT  ((unsigned short)(T_Port() + 1))
static int t_part;                           /* 0 = 1 to 3, one after the other */
static Copy A, B, C;
static int g_ok, g_bad;
static UiRow r_[UI_MAXROWS];
static char t_dir[MAX_PATH];

static void Check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (ok) g_ok++; else g_bad++;
}

static void Load(Copy *c, const char *name, const char *ver)
{
    char dll[MAX_PATH], ini[MAX_PATH];
    HMODULE m;
    sprintf(dll, "%s%s.dll", t_dir, name);
    sprintf(ini, "%s%s_%d.ini", t_dir, name, t_part);
    DeleteFileA(ini);
    m = LoadLibraryA(dll);
    if (!m) { printf("cannot load %s\n", dll); exit(2); }
    c->frame = (void (*)(void))GetProcAddress(m, "PeerFrame");
    c->rows = (int (*)(UiRow *))GetProcAddress(m, "PeerRows");
    c->act = (void (*)(int, int, int, const wchar_t *))GetProcAddress(m, "PeerAct");
    c->lang = (void (*)(int))GetProcAddress(m, "PeerLang");
    c->view = (void (*)(CoView *))GetProcAddress(m, "PeerView");
    c->doit = (void (*)(int, int))GetProcAddress(m, "PeerDo");
    c->text = (void (*)(int, const wchar_t *))GetProcAddress(m, "PeerText");
    c->line = (const wchar_t *(*)(void))GetProcAddress(m, "PeerLine");
    c->cover = (const wchar_t *(*)(void))GetProcAddress(m, "PeerCover");
    c->follow = (void (*)(int))GetProcAddress(m, "PeerFollow");
    c->briefed = (int (*)(DWORD))GetProcAddress(m, "PeerBriefed");
    c->late = (void (*)(void))GetProcAddress(m, "PeerJoinTimeout");
    c->ip = (int (*)(const char *, char *))GetProcAddress(m, "PeerIp");
    c->clean = (void (*)(wchar_t *, int))GetProcAddress(m, "PeerClean");
    c->allowed = (DWORD (*)(void))GetProcAddress(m, "PeerAllowed");
    c->cheats = (int (*)(BYTE *))GetProcAddress(m, "PeerCheats");
    c->end = (int (*)(int, int))GetProcAddress(m, "PeerEnd");
    c->set = (int (*)(int, const char *, const wchar_t **))GetProcAddress(m, "PeerSet");
    c->filmEnd = (void (*)(void))GetProcAddress(m, "PeerFilmEnd");
    c->filmOld = (void (*)(void))GetProcAddress(m, "PeerFilmOld");
    c->p = ((Peer *(*)(const char *, const char *))GetProcAddress(m, "PeerInit"))(ini, ver);
}

static const UiRow *Find(Copy *c, int id)
{
    int i, n = c->rows(r_);
    for (i = 0; i < n; i++)
        if (r_[i].id == id && r_[i].kind != UR_NOTE && r_[i].kind != UR_HEAD)
            return &r_[i];
    return NULL;
}
static int Shows(Copy *c, const wchar_t *text)
{
    int i, n = c->rows(r_);
    wchar_t t[300];
    for (i = 0; i < n; i++) {
        _snwprintf(t, 299, L"%s%s|%s", r_[i].label, r_[i].kind == UR_NOTE ? r_[i].desc : L"", r_[i].value);
        t[299] = 0;
        if (wcsstr(t, text))
            return 1;
    }
    return 0;
}
static void Frames(int ms)
{
    DWORD t0 = GetTickCount();
    do {
        A.frame(); B.frame(); if (C.frame) C.frame();
        Sleep(15);
    } while (GetTickCount() - t0 < (DWORD)ms);
}
#define UNTIL(cond, ms) do { DWORD t0_ = GetTickCount(); while (!(cond) && GetTickCount() - t0_ < (ms)) Frames(20); } while (0)
static int Linked(Copy *c) { const UiRow *r = Find(c, R_MATE); return r && wcscmp(r->value, L"noch nicht da") != 0; }

static void Pages(Copy *c, const char *what)
{
    int de, i, n, bad = 0;
    for (de = 0; de < 2; de++) {
        c->lang(de);
        n = c->rows(r_);
        for (i = 0; i < n; i++)
            if (lstrlenW(r_[i].label) >= 71 || lstrlenW(r_[i].value) >= 63 || lstrlenW(r_[i].desc) >= 199) {
                bad++;
                printf("    cut: %ls\n", r_[i].label);
            }
        if (n < 3 || n >= UI_MAXROWS)
            bad++;
    }
    Check(!bad, what);
}

static SOCKET Raw(void)
{
    struct sockaddr_in a;
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(LOBBY_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) { closesocket(s); return INVALID_SOCKET; }
    return s;
}
static int Closed(SOCKET s, int ms)
{
    DWORD tv = 200, t0 = GetTickCount();
    char b[500];
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&tv, sizeof(tv));
    while (GetTickCount() - t0 < (DWORD)ms) {
        int n = recv(s, b, sizeof(b), 0);
        if (n == 0 || (n < 0 && WSAGetLastError() != WSAETIMEDOUT))
            return 1;
    }
    return 0;
}
static int Msg(BYTE *b, int type, int len, const void *d)
{
    *(DWORD *)b = 0x4F434657; *(WORD *)(b + 4) = (WORD)type; *(WORD *)(b + 6) = (WORD)len;
    memcpy(b + 8, d, len);
    return 8 + len;
}

/* one mission of the lobby, both in it */
static void PlayOne(int hosts, int joins)
{
    A.p->ci.loading = 0; A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = A.p->ci.lobby = 1; A.p->inMenu = 0;
    UNTIL(B.p->joins == joins, 3000);
    Check(A.p->hosts == hosts && B.p->joins == joins && !strcmp(B.p->expect, A.p->hosted), "both are in the same mission");
    B.p->mateRuns = 1; B.p->ended = 0; A.p->ci.hold = A.p->ci.waiting = 0; Frames(200);
}
static void Back(int won, int go, int mateFirst)
{
    B.p->ended = 1;
    if (mateFirst) { B.p->mateRuns = 0; B.p->inMenu = 1; Frames(300); }
    A.end(won, go);
    A.p->ci.running = A.p->ci.lobby = 0; Frames(200);
    if (!mateFirst) { B.p->mateRuns = 0; B.p->inMenu = 1; }
}
static void Campaign(void)
{
    int h = A.p->hosts, j = B.p->joins, k;
    while (!Shows(&A, L"Berlin, an der Mauer")) A.act(R_MAP, UO_STEP, 1, NULL);
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    A.p->inMenu = B.p->inMenu = 1; A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    PlayOne(++h, ++j);
    k = A.end(1, 0); Check(k == 11 && wcsstr(A.p->msg, L"Weiter: F") && !B.line(), "won: the host is told what comes next");
    Check(!A.cover() && !B.cover(), "nothing covers the last screen");
    Back(1, 1, 0);
    UNTIL(B.cover(), 1000); Check(B.cover() && !A.cover(), "partner in the main menu: dark screen, the host is still on his way");
    Frames(2500); Check(A.p->hosts == h, "Continue: waits until the host is in the main menu");
    A.p->inMenu = 1; Frames(30); Check(A.cover() && !wcscmp(A.cover(), L"Seattle, Hafen und Kingdome") && B.cover() && !wcscmp(A.cover(), B.cover()), "both in the main menu: dark screen with the name of the next mission");
    UNTIL(A.p->hosts == h + 1, 4000);
    A.p->ci.loading = 1; A.p->inMenu = 0; Frames(400); B.follow(20000);
    Check(!A.cover() && B.cover() && !wcscmp(B.cover(), L"Seattle, Hafen und Kingdome") && B.line(), "the host loads: his partner still sees it, with what is going on");
    Check(A.p->hosts == h + 1 && !strcmp(A.p->hosted, "seattle2"), "then the next mission of the campaign starts by itself");
    PlayOne(++h, ++j); Check(!A.cover() && !B.cover(), "in the mission: gone");
    A.p->hostCover = B.p->mateCover = 1; Check(A.cover() && B.cover() && !wcscmp(A.cover(), L"Seattle, Hafen und Kingdome") && !wcscmp(B.cover(), A.cover()), "loaded, waiting for the briefing: dark screen at both");
    A.p->hostCover = B.p->mateCover = 0;
    B.p->briefed = 0; Frames(200); k = A.briefed(4711); B.p->briefed = 4710; Frames(200); k = k == 0 && A.briefed(4711) == 0; B.p->briefed = 4711; UNTIL(A.briefed(4711) == 1, 1500);
    Check(k && A.briefed(4711) == 1, "the host hears when his partner has finished the briefing, not from the one before"); B.p->briefed = 0;
    Back(0, 2, 1);
    Check(!Find(&B, R_AGAIN) && (Find(&B, R_READY)->flags & URF_ON) && B.p->joins == j, "lost, partner already in the menu: ready, does not go back into the old one");
    A.p->inMenu = 1; UNTIL(A.p->hosts == h + 1, 4000);
    Check(A.p->hosts == h + 1 && !strcmp(A.p->hosted, "seattle2"), "Restart: the same mission again");
    PlayOne(++h, ++j);
    Back(1, 0, 0); A.p->inMenu = 1; Frames(2500); B.follow(5000); Frames(30);
    Check(!A.cover() && !B.cover(), "the host goes to the main menu: the dark screen of the partner lifts");
    Check(A.p->hosts == h && Shows(&A, L"I-90") && !(Find(&A, R_START)->flags & URF_NA), "main menu: nothing starts, the next one two can play is proposed, partner is ready");
    A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    PlayOne(++h, ++j);
    B.p->mateRuns = 0; B.p->inMenu = 1; A.p->ci.running = A.p->ci.lobby = 0; A.p->inMenu = 1; Frames(1500);
    Check(A.p->hosts == h && Shows(&A, L"I-90"), "left in the middle: the same mission stays selected, nothing starts");
    B.p->ended = 0; Frames(200); Check(!B.cover(), "... and no dark screen");
    while (!Shows(&A, L"Space Needle")) A.act(R_MAP, UO_STEP, 1, NULL);
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    PlayOne(++h, ++j);
    k = A.end(1, 0); Check(k == 10, "last mission: nothing comes after it");
    Back(1, 0, 0); A.p->inMenu = 1; Frames(300);
    B.p->ended = 0;
}

/* the films before a mission (comovie.c is played) */
static int Says(Copy *c, const wchar_t *t) { const wchar_t *l = c->line(); return l && wcsstr(l, t) != NULL; }
static void Films(void)
{
    int h = A.p->hosts, j = B.p->joins, m;
    CoView v, u;
    A.p->hasFilms = B.p->hasFilms = 2; A.p->inMenu = B.p->inMenu = 1;
    while (!Shows(&A, L"Berlin, an der Mauer")) A.act(R_MAP, UO_STEP, 1, NULL);
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA) && Shows(&B, L"Berlin, an der Mauer"), 2000);
    Check((Find(&A, R_FILMS)->flags & URF_ON) && Shows(&B, L"Filme vor der Mission|AN"), "films: on, both see it");
    A.act(R_START, UO_RUN, 0, NULL); UNTIL(B.p->filmOn, 2000);
    Check(A.p->filmOn && B.p->filmOn && !strcmp(A.p->film, "berlin1") && !strcmp(B.p->film, "berlin1") && A.p->hosts == h && A.p->closed, "start: the films run at both, nothing is loaded yet");
    Check(Says(&A, L"Esc \x00FC" L"berspringt") && Says(&B, L"Esc \x00FC" L"berspringt") && !A.cover() && !B.cover(), "both are told how to skip, nothing covers the film");
    B.view(&u); Check(u.state == LS_FILM, "page of the partner: the host is at the film");
    /* the partner is through first */
    B.filmEnd(); UNTIL(Says(&A, L"J\x00F6rg der Lange ist mit dem Film fertig"), 2000);
    Check(Says(&A, L"J\x00F6rg der Lange ist mit dem Film fertig") && Says(&B, L"Parker sieht noch den Film") && A.p->hosts == h, "partner through: both know, still nothing is loaded");
    Check(B.cover() && !wcscmp(B.cover(), L"Berlin, an der Mauer") && !A.cover(), "... he waits at the dark screen with the name");
    A.filmEnd(); Frames(300); Check(A.p->hosts == h && A.cover() && !wcscmp(A.cover(), L"Berlin, an der Mauer"), "the host too: dark screen, a moment of rest");
    UNTIL(A.p->hosts == h + 1, 3000); Check(A.p->hosts == h + 1 && !strcmp(A.p->hosted, "berlin1"), "both through: the mission is loaded");
    A.p->ci.loading = 1; Frames(1500); Check(B.cover() && A.p->movies == 1 && B.p->movies == 1, "the films run once"); PlayOne(++h, ++j); Check(!A.line() && !B.line() && !A.cover() && !B.cover(), "in the mission nothing is left of it");
    Back(1, 1, 0); A.p->inMenu = 1; UNTIL(B.p->movies == 2, 5000);
    Check(A.p->movies == 2 && B.p->movies == 2 && !strcmp(A.p->film, "seattle2") && !strcmp(B.p->film, "seattle2") && A.p->hosts == h, "Continue: the films of the next mission by themselves");
    A.filmEnd(); UNTIL(Says(&B, L"Parker ist mit dem Film fertig"), 2000); Frames(1200); m = A.cover() != NULL; Frames(1200);
    Check(m && Says(&B, L"Parker ist mit dem Film fertig") && Says(&A, L"J\x00F6rg der Lange sieht noch den Film") && A.p->hosts == h && !A.cover(), "host through first: dark for a moment, then the lobby again; his partner is told");
    A.view(&v); Check(v.state == LS_FILM && v.inMenu && v.ready && lstrlenW(A.line()) < 95, "page of the host: he can start without waiting");
    A.act(R_START, UO_RUN, 0, NULL); UNTIL(A.p->hosts == h + 1, 1500); Check(A.p->hosts == h + 1 && !strcmp(A.p->hosted, "seattle2"), "... and does");
    A.p->ci.loading = 0; A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = A.p->ci.lobby = 1; A.p->inMenu = 0; Frames(600);
    Check(B.p->joins == j && B.p->filmOn, "the partner is left at his film"); B.filmEnd(); PlayOne(++h, ++j);
    /* lost, again: without films */
    Back(0, 2, 0); A.p->inMenu = 1; UNTIL(A.p->hosts == h + 1, 5000); Check(A.p->hosts == h + 1 && A.p->movies == 2, "Restart: without the films"); PlayOne(++h, ++j);
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0; m = A.p->movies;
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); UNTIL(B.p->filmOn, 2000);
    Check(A.p->movies == m + 1, "started by hand: with the films again");
    B.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(!Linked(&A), 3000); Frames(200); A.p->msg[0] = 0; A.view(&v); m = v.state == LS_FILM; A.filmEnd(); Frames(1200); A.view(&v);
    Check(m && v.state == LS_LOBBY && A.p->hosts == h && wcsstr(A.p->msg, L"nicht mehr da") && !A.cover() && !A.line(), "partner gone: the host sees his film to the end and is back in the lobby");
    B.filmEnd(); B.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); B.act(R_JOIN, UO_RUN, 0, NULL); UNTIL(Linked(&A) && Find(&B, R_READY), 5000);
    /* one who never gets through */
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); UNTIL(B.p->filmOn, 2000);
    A.filmEnd(); Frames(1200); m = A.p->hosts; A.filmOld(); UNTIL(A.p->hosts == h + 1, 1000); Check(m == h && A.p->hosts == h + 1, "after five minutes the host does not wait any longer"); B.filmEnd(); PlayOne(++h, ++j);
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0;
    B.p->hasFilms = 0; B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); Frames(300);
    A.filmEnd(); UNTIL(A.p->hosts == h + 1, 3000); Check(A.p->hosts == h + 1, "nothing to see at the partner: nobody waits for him"); PlayOne(++h, ++j); B.p->hasFilms = 2;
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0;
    /* switched off */
    m = A.p->movies; A.doit(LA_FILMS, 0); UNTIL(Shows(&B, L"Filme vor der Mission|AUS"), 2000); A.view(&v); B.view(&u);
    Check(!(Find(&A, R_FILMS)->flags & URF_ON) && Shows(&B, L"Filme vor der Mission|AUS") && !v.films && !u.films, "films switched off: both see it");
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); Frames(100);
    Check(A.p->movies == m && A.p->hosts == h + 1, "... then it loads at once"); PlayOne(++h, ++j);
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0; A.doit(LA_FILMS, 1); A.p->hasFilms = B.p->hasFilms = 0;
}

/* survival and an own mission instead of the campaign */
/* the full screen lobby shows it, too */
static int Sees(Copy *c, const wchar_t *title, const wchar_t *sub, int side)
{
    CoView v;
    c->view(&v);
    return !wcscmp(v.special, title) && !wcscmp(v.specialSub, sub) && v.side == side && (v.kind != 0) == (title[0] != 0) && (!title[0] || (v.anywhere && !v.tanks && !v.brief && v.map < 0));
}

static void Own(void)
{
    const wchar_t *why = NULL;
    int h = A.p->hosts, j = B.p->joins, k;
    A.p->inMenu = B.p->inMenu = 1;
    A.p->badMission = 1; k = A.set(1, "do_studio", &why); A.p->badMission = 0;
    Check(!k && why && !wcscmp(why, L"kaputt"), "a mission that is wrong is refused, with the reason");
    Check(!B.set(1, "do_studio", &why) && wcsstr(why, L"fremden Lobby"), "the partner cannot choose");
    Check(A.set(1, "do_studio", &why), "host: survival chosen");
    UNTIL(Shows(&B, L"\x00DC" L"berleben, 10 Wellen"), 2000);
    Check(Shows(&B, L"\x00DC" L"berleben, 10 Wellen") && Shows(&B, L"Schwierigkeit|Normal") && Shows(&A, L"\x00DC" L"berleben, 10 Wellen") && !Find(&A, R_TANKS) && !Find(&A, R_MAP), "both see what is played");
    Check(Sees(&A, L"\x00DC" L"berleben, 10 Wellen", L"Karte: Filmstudios in Hollywood", 1) && Sees(&B, L"\x00DC" L"berleben, 10 Wellen", L"Karte: Filmstudios in Hollywood", 1), "the new lobby as well");
    Pages(&A, "page of the host, survival"); A.lang(1); Pages(&B, "page of the partner, survival"); B.lang(1);
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    Check(A.p->ownHosts == 1 && A.p->ownSessions == 1 && A.p->ownMode == WM_SURVIVAL && !strcmp(A.p->hosted, "do_studio") && A.p->rules.anywhere && !A.p->rules.tanks, "started with its own script and session");
    PlayOne(++h, ++j);
    Check(B.p->mateOwn == 1 && B.p->side == 1, "partner: expects an own mission, west");
    Check(!A.set(0, NULL, &why) && wcsstr(why, L"noch eine Mission"), "nothing else can be chosen while it runs");
    k = A.end(1, 0); Check(k == 10, "won: 'again' is offered, 'continue' is not");
    Back(1, 2, 0); A.p->inMenu = 1;
    UNTIL(A.cover() && B.cover(), 1500); Check(A.cover() && B.cover() && !wcscmp(A.cover(), L"\x00DC" L"berleben, 10 Wellen") && !wcscmp(A.cover(), B.cover()), "again: dark screen with its name at both");
    UNTIL(A.p->hosts == h + 1, 4000); Check(A.p->hosts == h + 1 && A.p->ownHosts == 2, "again: the same one starts by itself");
    PlayOne(++h, ++j);
    B.p->ended = 2;
    A.end(0, 2); A.p->ci.running = A.p->ci.lobby = 0; Frames(200); B.p->mateRuns = 0; B.p->inMenu = A.p->inMenu = 1;
    UNTIL(A.p->hosts == h + 1, 4000); Check(A.p->hosts == h + 1 && (Find(&B, R_READY)->flags & URF_ON), "restart in the middle: again, the partner is still ready");
    PlayOne(++h, ++j);
    Back(0, 0, 0); A.p->inMenu = 1; Frames(2500);
    Check(A.p->hosts == h && Shows(&A, L"\x00DC" L"berleben, 10 Wellen"), "main menu: nothing starts, survival stays chosen");
    Check(A.set(2, "seattle2", &why), "host: an own mission chosen");
    UNTIL(Shows(&B, L"Br\x00FC" L"cke halten"), 2000); Check(Shows(&B, L"Br\x00FC" L"cke halten") && Shows(&A, L"Br\x00FC" L"cke halten"), "its title is shown");
    { CoView v; A.view(&v); Check(v.kind == 2 && v.side == 3 && !strcmp(v.mapFolder, "seattle2") && Sees(&B, v.special, v.specialSub, 3), "new lobby: title, map and side at both"); }
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    PlayOne(++h, ++j); Check(A.p->ownMode == WM_STORY && B.p->mateOwn == 2 && B.p->side == 3, "own mission for the Soviet side: partner knows it");
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0;
    A.doit(LA_CAMPAIGN, 0); UNTIL(!Shows(&B, L"Br\x00FC" L"cke"), 2000);
    Check(Find(&A, R_MAP) && !Shows(&B, L"Br\x00FC" L"cke"), "back to the campaign");
    { CoView v; A.view(&v); Check(!v.kind && !v.special[0] && v.map >= 0 && Sees(&B, L"", L"", 0), "in the new lobby, too"); }
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000); k = A.p->ownHosts; A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    PlayOne(++h, ++j); Check(k == 4 && A.p->ownHosts == k && !B.p->mateOwn, "a campaign mission after it: nothing of the own one is left");
    Back(0, 0, 0); A.p->inMenu = 1; Frames(300); B.p->ended = 0;
}

/* the two find together without the checks of part 1 */
static void Together(void)
{
    A.act(R_NAME, UO_TEXT, 0, L"Parker"); B.act(R_NAME, UO_TEXT, 0, L"J\x00F6rg der Lange");
    A.act(R_OPEN, UO_RUN, 0, NULL); B.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); B.act(R_JOIN, UO_RUN, 0, NULL);
    UNTIL(Linked(&A) && Find(&B, R_READY), 5000);
    Check(Linked(&A) && Find(&B, R_READY), "host and partner in one lobby");
}

static void Invitation(void)
{
    const UiRow *r;
    wchar_t code[64], w[80];
    char ip[32], *q;
    int i, k, on = 1;
    SOCKET ls, c = INVALID_SOCKET, s;
    struct sockaddr_in a;
    char x[4096], y[4096];
    A.act(R_NAME, UO_TEXT, 0, L"Parker"); B.act(R_NAME, UO_TEXT, 0, L"J\x00F6rg der Lange");
    A.act(R_OPEN, UO_RUN, 0, NULL); Frames(100);
    Check(Find(&A, R_INVITE) && !Find(&A, R_CODE), "host: Invite is offered"); Pages(&A, "... texts fit");
    A.act(R_INVITE, UO_RUN, 0, NULL); UNTIL(Find(&A, R_CODE), 6000);
    r = Find(&A, R_CODE); lstrcpynW(code, r ? r->value : L"", 64);
    Check(lstrlenW(code) == 19 && Find(&A, R_ANSWER), "a code of 16 signs"); Pages(&A, "... texts fit");
    A.act(R_CODE, UO_RUN, 0, NULL); sprintf(ip, "%.31S", code);
    Check(!strcmp(A.p->clip, ip), "a click copies it");
    A.act(R_ANSWER, UO_TEXT, 0, L"(keine)ABCD-EFGH-JKMN"); UNTIL(Shows(&A, L"geh\x00F6rt nicht"), 1000);
    Check(Shows(&A, L"geh\x00F6rt nicht") && Find(&A, R_CODE), "a wrong answer: said, the code stays");
    B.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); lstrcpyW(w, L"127.0.0.1"); lstrcatW(w, code); w[lstrlenW(w) - 1] = w[lstrlenW(w) - 1] == L'7' ? L'8' : L'7';
    B.p->msg[0] = 0; B.act(R_ADDR, UO_TEXT, 0, w);
    Check(wcsstr(B.p->msg, L"Code stimmt nicht") && !wcscmp(Find(&B, R_ADDR)->value, L"127.0.0.1"), "partner: typing error is noticed");
    lstrcpyW(w, L"127.0.0.1"); lstrcatW(w, code); B.act(R_ADDR, UO_TEXT, 0, w);
    r = Find(&B, R_ADDR); Check(r && !wcscmp(r->value, code), "pasted behind the old address: the code counts"); Pages(&B, "... texts fit");
    lstrcpyW(w, code); lstrcatW(w, code); B.act(R_ADDR, UO_TEXT, 0, w); r = Find(&B, R_ADDR); Check(r && !wcscmp(r->value, code), "... and behind the same code");
    B.act(R_JOIN, UO_RUN, 0, NULL); Frames(20); Check(Find(&B, R_CLOSE) && !Find(&B, R_JOIN), "partner: looking for the way"); Pages(&B, "... texts fit");
    UNTIL(Linked(&A) && Find(&B, R_READY), 6000);
    Check(Linked(&A) && Shows(&A, L"J\x00F6rg der Lange") && Shows(&B, L"Parker") && !Find(&A, R_CODE), "both are in the lobby"); Pages(&A, "... texts fit"); Pages(&B, "... texts fit");
    Frames(2500); Check(Linked(&A) && Find(&B, R_READY), "... and stay there");
    /* the game */
    ls = socket(AF_INET, SOCK_STREAM, 0); memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons((WORD)(LOBBY_PORT + 2));
    setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&on, sizeof(on));
    Check(bind(ls, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(ls, 4) == 0, "the host's game gets its usual port, though both are on one PC");
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    A.act(R_START, UO_RUN, 0, NULL); Frames(60); PlayOne(1, 1);
    strcpy(ip, B.p->joined); q = strchr(ip, ':');
    Check(!strncmp(ip, "127.77.", 7) && q && strlen(ip) - strlen(q) < 16, "the partner's game is sent to an address on his own PC");
    if (q) *q++ = 0;
    a.sin_addr.s_addr = inet_addr(ip); a.sin_port = htons((WORD)(q ? atoi(q) : 0));
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0) c = accept(ls, NULL, NULL);
    for (k = c != INVALID_SOCKET, i = 0; k && i < 100; i++) {
        int n, m, j, ms = 3000;
        for (j = 0; j < (int)sizeof(x); j++) x[j] = (char)(i * 31 + j * 7);
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms)); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&ms, sizeof(ms));
        send(s, x, sizeof(x), 0); for (n = 0; n < (int)sizeof(y) && (m = recv(c, y + n, sizeof(y) - n, 0)) > 0; ) n += m;
        k = n == sizeof(x) && !memcmp(x, y, sizeof(x));
        send(c, y, 1000, 0); for (n = 0; n < 1000 && (m = recv(s, y + n, 1000 - n, 0)) > 0; ) n += m;
        k &= n == 1000 && !memcmp(x, y, 1000);
        if (i % 20 == 0) Frames(20);
    }
    Check(k, "... and talks to the host's game there");
    closesocket(s); closesocket(c); closesocket(ls);
    Back(1, 0, 0); A.p->inMenu = 1; Frames(500);
    Check(Linked(&A) && Find(&B, R_READY), "after the mission both are still in the lobby");
    B.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(!Linked(&A), 3000);
    Check(!Linked(&A) && Find(&A, R_CODE) && !wcscmp(Find(&A, R_CODE)->value, code) && Find(&B, R_JOIN), "partner leaves: the host sees his code again");
    B.act(R_JOIN, UO_RUN, 0, NULL); UNTIL(Linked(&A) && Find(&B, R_READY), 6000);
    Check(Linked(&A) && Find(&B, R_READY), "... with which he comes back");
    A.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(Shows(&B, L"Einladung beendet"), 3000);
    Check(Shows(&B, L"Einladung beendet") && Find(&B, R_JOIN), "host closes: the partner is told"); Pages(&B, "... texts fit");
    B.act(R_CLOSE, UO_RUN, 0, NULL); Frames(100);
    Check(Find(&B, R_OPEN) && Find(&A, R_OPEN) && !Find(&A, R_CODE), "both back at the start");
    A.act(R_OPEN, UO_RUN, 0, NULL); B.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); B.act(R_JOIN, UO_RUN, 0, NULL); UNTIL(Linked(&A), 5000);
    Check(Linked(&A) && Find(&A, R_CODE) == NULL, "an address still works as before");
    {
        static CoView v, u;
        A.act(R_CLOSE, UO_RUN, 0, NULL); B.act(R_CLOSE, UO_RUN, 0, NULL); Frames(200);
        A.doit(LA_OPEN, 0); Frames(100); A.view(&v);
        Check(v.mode == LV_HOST && !v.linked && v.nmaps == 20 && !v.err[0], "page: the lobby is open");
        A.act(R_INVITE, UO_RUN, 0, NULL); UNTIL(Find(&A, R_CODE), 6000); r = Find(&A, R_CODE); lstrcpynW(w, r ? r->value : L"", 64);
        B.doit(LA_SEARCH, 1); Frames(50); B.view(&u); Check(u.mode == LV_SEARCH, "page: it searches by itself");
        B.doit(LA_SEARCH, 0); B.text(LT_JOIN, w); B.view(&u); Check(u.mode == LV_OFF && !wcscmp(u.typed, w), "page: the code stands in the field");
        B.doit(LA_JOIN, 0); B.view(&u); Check(u.mode == LV_MATE && !u.linked && !u.ip[0], "page: looking for the way");
        B.doit(LA_SEARCH, 1); B.view(&u); Check(u.mode == LV_MATE, "... and no search gets in between");
        UNTIL((B.view(&u), u.linked), 6000); A.view(&v);
        Check(u.linked && v.linked && !wcscmp(u.other, L"Parker") && !wcsncmp(v.other, L"J\x00F6rg", 4), "page: both see each other");
        B.doit(LA_READY, 1); A.doit(LA_MAP, 3); A.doit(LA_DIFF, 2); UNTIL((B.view(&u), A.view(&v), u.map == 3 && u.diff == 2 && v.ready), 3000);
        Check(u.map == 3 && u.diff == 2 && v.ready && !strcmp(u.mapFolder, v.folder[3]), "page: mission, difficulty and ready arrive");
        B.doit(LA_CLOSE, 0); B.view(&u); Check(u.mode == LV_OFF, "page: partner has left"); UNTIL((A.view(&v), !v.linked), 3000);
        Check(!v.linked && v.mode == LV_HOST, "page: the host's lobby stays"); A.doit(LA_CLOSE, 0); A.view(&v); Check(v.mode == LV_OFF, "page: closed");
        sprintf(ip, "%.9S", w); Check(!strstr(A.p->log, ip) && !strstr(B.p->log, ip), "page: no code in the log");
    }
    sprintf(ip, "%.9S", code);
    Check(!strstr(A.p->log, "exception") && !strstr(B.p->log, "exception") && !strstr(A.p->log, ip) && !strstr(B.p->log, ip), "log: no exception, and never the code");
}

int main(int argc, char **argv)
{
    WSADATA wd;
    char t[32];
    wchar_t w[24];
    int i, k, n;
    const UiRow *r;
    BYTE b[600], d[300];
    SOCKET s;
    setvbuf(stdout, NULL, _IONBF, 0);
    GetModuleFileNameA(NULL, t_dir, MAX_PATH);
    strcpy(strrchr(t_dir, '\\') + 1, "lobby\\");
    if (argc > 2) {
        t_part = atoi(argv[2]);
        SetEnvironmentVariableA("LOBBY_PART", argv[2]);
    }
    WSAStartup(MAKEWORD(2, 2), &wd);
    {
        struct sockaddr_in a;
        BOOL one = TRUE;
        SOCKET q = socket(AF_INET, SOCK_STREAM, 0);
        memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(LOBBY_PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
        setsockopt(q, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&one, sizeof(one));
        if (bind(q, (struct sockaddr *)&a, sizeof(a)) != 0) {
            printf("FAIL port %d is in use (error %d)\n", LOBBY_PORT, WSAGetLastError());
            return 3;
        }
        closesocket(q);
    }
    Load(&A, "peer1", "2.2.0-x");
    Load(&B, "peer2", "2.2.0-x");

    if (t_part == 4) {
        Invitation();
        goto end;
    }
    if (t_part == 5) {
        Together();
        Films();
        goto end;
    }
    if (t_part > 1) {
        Together();
        if (t_part == 2) goto campaign;
        goto door;
    }
    printf("texts from outside\n");
    Check(A.ip("192.168.1.2", t) && !strcmp(t, "192.168.1.2") && A.ip(" 010.0.0.1 ", t) && !strcmp(t, "10.0.0.1"), "addresses");
    Check(!A.ip("", t) && !A.ip("1.2.3", t) && !A.ip("1.2.3.4.5", t) && !A.ip("1.2.3.256", t) && !A.ip("a.b.c.d", t) && !A.ip("224.0.0.1", t) &&
          !A.ip("0.0.0.0", t) && !A.ip("1.2.3.4x", t) && !A.ip("99999.1.1.1", t), "no addresses");
    memcpy(w, L"A\x0001\x202E" L"B\xD800" L"C\n", 14); for (i = 7; i < 24; i++) w[i] = L'x'; A.clean(w, 24);
    Check(!wcsncmp(w, L"ABC", 3) && lstrlenW(w) == 19 && w[23] == 0, "names are cleaned and end");

    printf("nothing open\n");
    Pages(&A, "page without lobby");
    A.act(R_NAME, UO_TEXT, 0, L"Parker"); B.act(R_NAME, UO_TEXT, 0, L"J\x00F6rg der Lange mit dem viel zu langen Namen");
    Check(!wcscmp(Find(&A, R_NAME)->value, L"Parker") && lstrlenW(Find(&B, R_NAME)->value) == 23, "names, too long ones are cut");
    B.act(R_ADDR, UO_TEXT, 0, L"hallo"); Check(wcsstr(B.p->msg, L"192.168.1.2") && (Find(&B, R_JOIN)->flags & URF_NA), "no address: told");

    printf("search and join\n");
    B.act(R_SEARCH, UO_RUN, 0, NULL); Frames(300);
    Check(Shows(&B, L"Ich suche"), "searching"); Pages(&B, "page while searching"); B.lang(1);
    A.act(R_OPEN, UO_RUN, 0, NULL); Frames(100);
    Check(Shows(&A, L"Parker (du)|Host") && Shows(&A, L"noch nicht da") && (Find(&A, R_START)->flags & URF_NA), "host waits, start not possible");
    Pages(&A, "page of the host"); A.lang(1);
    UNTIL(Find(&B, R_FOUND), 4000);
    r = Find(&B, R_FOUND);
    Check(r && !wcscmp(r->label, L"Parker  (127.0.0.1)") && !(r->flags & URF_NA), "found with its name");
    B.act(R_FOUND, UO_RUN, 0, NULL);
    UNTIL(Linked(&A), 4000);
    Check(Linked(&A) && Shows(&A, L"J\x00F6rg der Lange") && Shows(&A, L"noch nicht bereit") && (Find(&A, R_START)->flags & URF_NA), "host sees him, not ready");
    UNTIL(Find(&B, R_READY), 3000);
    Check(Shows(&B, L"Parker|Host") && Shows(&B, L"Seattle, Hafen und Kingdome") && Shows(&B, L"Schwierigkeit|Normal"), "partner sees the host's choice");
    Check(Shows(&A, L"Einheiten des Mitspielers|Wie der Host") && Shows(&B, L"Deine Einheiten|Wie der Host") && !Find(&B, R_BRANCH), "like the host is the normal rule: no branch to choose");
    Pages(&B, "page of the partner"); B.lang(1);
    A.act(R_DIFF, UO_SET, 3, NULL); A.act(R_UNITS, UO_SET, 1, NULL);
    UNTIL(Shows(&B, L"Schwierigkeit|Sehr schwer"), 2000);
    Check(Shows(&B, L"Schwierigkeit|Sehr schwer") && Shows(&A, L"Sehr schwer") && Linked(&A) && Find(&A, R_DIFF)->n == 4, "very hard arrives, nobody hangs up");
    UNTIL(Find(&B, R_BRANCH), 2000);
    Check(Find(&B, R_BRANCH) && !Shows(&B, L"Deine Einheiten|") && Shows(&A, L"Einheiten des Mitspielers|Eigene Truppengattung"), "own branch: he chooses it");
    Pages(&A, "page of the host, own branch"); A.lang(1); Pages(&B, "page of the partner, own branch"); B.lang(1);
    A.act(R_START, UO_RUN, 0, NULL); Frames(100); Check(!A.p->hosts, "start without ready: nothing");
    A.act(R_MAP, UO_STEP, -1, NULL); A.act(R_DIFF, UO_SET, 2, NULL); A.act(R_ANY, UO_SET, 0, NULL); A.act(R_TANKS, UO_STEP, 1, NULL);
    UNTIL(Shows(&B, L"Berlin, an der Mauer"), 2000);
    Check(Shows(&B, L"Berlin, an der Mauer") && Shows(&B, L"Schwierigkeit|Schwer") && Shows(&B, L"Absetzen \x00FC" L"berall|AUS"), "changes arrive");
    for (i = k = 0; i < 40; i++) { A.act(R_MAP, UO_STEP, 1, NULL); k += Shows(&A, L"I-90") + Shows(&A, L"Weizenfelder"); }
    Check(k == 4 && Find(&A, R_MAP)->n == 20, "20 missions, also the two where a commander makes room");
    Check(!B.allowed() && Shows(&B, L"Cheats f\x00FCr dich|keine") && Shows(&A, L"Mitspieler darf cheaten|Nein"), "no cheats for the partner: the normal rule");
    A.act(R_CHEATS, UO_SET, 1, NULL); UNTIL(B.allowed(), 2000);
    Check(B.allowed() == ((1u << MC_COUNT) - 1 & ~(1u << 5)) && Shows(&B, L"Cheats f\x00FCr dich|17 erlaubt"), "all: all that work in this game");
    A.act(R_CHEATS, UO_STEP, 1, NULL); A.act(R_CHEAT0 + 2, UO_SET, 1, NULL); A.act(R_CHEAT0 + 13, UO_RUN, 0, NULL); A.act(R_CHEAT0 + 5, UO_SET, 1, NULL);
    A.act(R_CHEAT0 + 9, UO_SET, 1, NULL); A.act(R_CHEAT0 + 9, UO_SET, 0, NULL);
    UNTIL(B.allowed() == (1u << 2 | 1u << 13), 2000);
    { char l[100], ini[MAX_PATH]; sprintf(ini, "%speer1_%d.ini", t_dir, t_part); GetPrivateProfileStringA("Coop", "PartnerCheatList", "", l, 100, ini);
      Check(B.allowed() == (1u << 2 | 1u << 13) && Find(&A, R_CHEAT0 + 2) && !Find(&A, R_CHEAT0 + 5) && !strcmp(l, "C02,C05,C13"), "his own selection, kept in the ini"); }
    Pages(&A, "page of the host with the list of cheats"); A.lang(1); Pages(&B, "page of the partner with cheats"); B.lang(1);
    { BYTE v[MC_COUNT]; memset(B.p->want, 3, MC_COUNT); Frames(300); Check(!A.cheats(v), "not in the mission: nothing counts"); }
    B.act(R_READY, UO_SET, 1, NULL); B.act(R_BRANCH, UO_STEP, 1, NULL);
    UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    Check(Shows(&A, L"|Bereit") && !(Find(&A, R_START)->flags & URF_NA), "ready");

    printf("one mission from start to end\n");
    while (!Shows(&A, L"Berlin, an der Mauer")) A.act(R_MAP, UO_STEP, 1, NULL);
    A.p->refuseHost = 1; A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    Check(!wcscmp(A.p->msg, L"geht nicht") && !A.p->hosts && !A.p->sessions && !(Find(&A, R_START)->flags & URF_NA), "start refused by the game: told, lobby stays");
    A.p->refuseHost = 0; A.act(R_START, UO_RUN, 0, NULL); Frames(60);
    Check(A.p->hosts == 1 && !strcmp(A.p->hosted, "berlin1") && A.p->hostDiff == 2 && A.p->sessions == 1 && !A.p->rules.anywhere && A.p->rules.orders && A.p->rules.tanks == 4 && A.p->rules.own && A.p->closed, "the game hosts it with the rules");
    A.p->ci.loading = 1; A.p->ci.lobby = 1; A.p->ci.map = 0;
    UNTIL(B.line(), 2000);
    Check(B.line() && wcsstr(B.line(), L"Der Host l\x00E4" L"dt die Mission") && !B.p->joins, "partner: waits, does not join yet");
    Frames(1500); Check(!B.p->joins, "still not");
    A.p->ci.loading = 0; A.p->ci.running = A.p->ci.hold = 1; Frames(300); Check(!B.p->joins, "running but not loaded: not yet");
    Pages(&A, "page while the mission waits"); A.lang(1);
    A.act(R_ALONE, UO_RUN, 0, NULL); Check(A.p->alone == 1, "button: start alone");
    A.p->ci.waiting = 1;
    UNTIL(B.p->joins, 3000);
    Check(B.p->joins == 1 && !strcmp(B.p->joined, "127.0.0.1") && !strcmp(B.p->expect, "berlin1") && B.p->side == 3 && B.p->role == 0x0E0002CB && !B.p->mateRules && !wcsncmp(B.p->name, L"J\x00F6rg der", 8), "loaded: he joins, side and branch right");
    B.p->mateRuns = 1; A.p->ci.hold = A.p->ci.waiting = 0; A.p->ci.mates = A.p->ci.ready = A.p->ci.setUp = 1; lstrcpyW(A.p->ci.name, L"J");
    Frames(1300); Check(B.p->joins == 1 && !B.line(), "joins only once");
    {
        BYTE v[MC_COUNT];
        int sum;
        UNTIL(A.cheats(v), 2000);
        for (i = sum = 0; i < MC_COUNT; i++) sum += v[i];
        Check(A.cheats(v) && sum == 6 && v[2] == 3 && v[13] == 3, "in the mission: his switches reach the host, only the allowed ones");
        B.p->want[2] = 1; UNTIL(A.cheats(v) && v[2] == 1, 2000); Check(v[2] == 1, "a change, too");
        Check(Find(&A, R_CHEATS) && Find(&A, R_CHEAT0 + 2), "the host can change it while the mission runs");
        A.act(R_CHEATS, UO_SET, 0, NULL); Check(!A.cheats(v), "taken back: counts at once"); UNTIL(!B.allowed(), 2000); Check(!B.allowed(), "and he is told");
        A.act(R_CHEATS, UO_SET, 2, NULL); UNTIL(B.allowed(), 2000);
    }
    A.act(R_GIVETANKS, UO_RUN, 0, NULL); A.act(R_GIVEPOINTS, UO_RUN, 0, NULL); Check(A.p->tanks == 3 && A.p->points == 1000, "help buttons");
    B.p->mateRuns = 0; B.p->inMenu = 1; Frames(300);
    Check(B.p->joins == 1 && Find(&B, R_AGAIN), "he fell out: may join again"); Pages(&B, "page of a partner who fell out"); B.lang(1);
    B.act(R_AGAIN, UO_RUN, 0, NULL); Frames(300); Check(B.p->joins == 2, "and does");
    B.late(); B.p->inMenu = 1; Frames(100); Check(wcsstr(B.p->msg, L"nicht geklappt") && Find(&B, R_AGAIN), "joining did not work: told");
    B.act(R_AGAIN, UO_RUN, 0, NULL); Frames(100); B.p->mateRuns = 1; Frames(100);
    A.p->ci.running = A.p->ci.mates = A.p->ci.ready = A.p->ci.setUp = A.p->ci.lobby = 0; A.p->inMenu = 1; A.p->sessions = 0;
    Frames(300); B.p->mateRuns = 0; B.p->inMenu = 1; Frames(1500);
    Check(Shows(&A, L"noch nicht bereit") && !(Find(&B, R_READY)->flags & URF_ON) && B.p->joins == 3, "mission over: both back in the lobby, not ready");

    printf("a start that never gets anywhere, then a second mission\n");
    A.act(R_UNITS, UO_SET, 0, NULL); A.act(R_DIFF, UO_STEP, 1, NULL); A.act(R_ANY, UO_SET, 1, NULL); UNTIL(!Find(&B, R_BRANCH), 2000);
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    A.act(R_START, UO_RUN, 0, NULL); Frames(60); A.p->inMenu = 1; A.late(); Frames(100);
    Check(wcsstr(A.p->msg, L"konnte nicht gestartet") && !A.p->sessions && Find(&A, R_START), "told, lobby is back");
    A.act(R_START, UO_RUN, 0, NULL); Frames(60); A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = 1;
    B.p->inMenu = 0; Frames(600); Check(B.p->joins == 3 && wcsstr(B.line(), L"Geh ins Hauptmen"), "partner is not in the menu: told");
    B.p->inMenu = 1; UNTIL(B.p->joins == 4, 2000); Check(B.p->joins == 4, "then he joins");
    Check(B.p->mateRules == (CR_ANYWHERE | CR_SAME) && !A.p->rules.own && A.p->hostDiff == 3, "second mission: like the host, very hard");
    A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = 0; A.p->inMenu = B.p->inMenu = 1; Frames(200);

    Frames(1200); B.late(); Frames(100); Check(!(Find(&B, R_READY)->flags & URF_ON) && !Find(&B, R_AGAIN), "host gave up while he joined: back in the lobby");
    B.act(R_READY, UO_SET, 1, NULL); UNTIL(!(Find(&A, R_START)->flags & URF_NA), 2000);
    A.act(R_START, UO_RUN, 0, NULL); Frames(60); A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = 1;
    UNTIL(B.p->joins == 5, 2000); B.p->mateRuns = 1; Frames(100); B.p->mateRuns = 0; B.p->inMenu = 1; Frames(200);
    k = Find(&B, R_AGAIN) != NULL;
    A.p->ci.running = A.p->ci.hold = A.p->ci.waiting = 0; A.p->inMenu = 1; Frames(1400);
    Check(k && !Find(&B, R_AGAIN) && !(Find(&B, R_READY)->flags & URF_ON), "partner back before the host: ready only after a new click");

    if (t_part == 1)
        goto end;
campaign:
    printf("played to the end: how it goes on\n");
    Campaign();
    Own();
    if (!t_part)
        Films();
    if (t_part == 2)
        goto end;
door:

    printf("others at the door\n");
    Load(&C, "peer3", "2.2.0-x");
    C.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); C.act(R_JOIN, UO_RUN, 0, NULL);
    UNTIL(Shows(&C, L"schon zwei Spieler"), 4000); Check(Shows(&C, L"schon zwei Spieler") && Linked(&A), "third player: full, the two are not disturbed");
    Pages(&C, "page with an error"); C.lang(1);
    C.act(R_CLOSE, UO_RUN, 0, NULL);
    B.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(!Linked(&A), 2000); Check(!Linked(&A) && Find(&B, R_OPEN), "partner leaves");
    strcpy(C.p->version, "2.1.0"); C.act(R_JOIN, UO_RUN, 0, NULL);
    UNTIL(Shows(&C, L"dieselbe Version"), 4000);
    Check(Shows(&C, L"Der andere PC hat WicFix 2.2.0-x, hier ist 2.1.0") && Shows(&A, L"Der andere PC hat WicFix 2.1.0") && !Linked(&A), "other version: both are told");
    C.act(R_CLOSE, UO_RUN, 0, NULL); C.act(R_SEARCH, UO_RUN, 0, NULL); UNTIL(Find(&C, R_FOUND), 3000);
    r = Find(&C, R_FOUND); Check(r && (r->flags & URF_NA) && !wcscmp(r->value, L"Andere Version"), "also in the search");
    C.act(R_SEARCH, UO_RUN, 0, NULL); strcpy(C.p->version, "2.2.0-x");
    C.act(R_OPEN, UO_RUN, 0, NULL); Frames(300); Check(Shows(&C, L"schon belegt"), "second lobby on one PC: told"); C.act(R_CLOSE, UO_RUN, 0, NULL);

    printf("host closes and opens again\n");
    B.act(R_ADDR, UO_TEXT, 0, L"127.0.0.1"); B.act(R_JOIN, UO_RUN, 0, NULL); UNTIL(Linked(&A), 4000);
    A.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(Shows(&B, L"Verbindung zum Host ist weg"), 3000); Check(Shows(&B, L"Verbindung zum Host ist weg"), "partner is told");
    A.act(R_OPEN, UO_RUN, 0, NULL); UNTIL(Linked(&A), 9000); Check(Linked(&A), "and comes back by himself");
    B.act(R_CLOSE, UO_RUN, 0, NULL); UNTIL(!Linked(&A), 2000);

    printf("damaged messages\n");
    srand(4711);
    s = Raw(); send(s, "GET / HTTP/1.1\r\n\r\n", 18, 0); Check(Closed(s, 2000), "a browser: hung up"); closesocket(s);
    s = Raw(); memset(d, 0, sizeof(d)); n = Msg(b, 1, 200, d); send(s, (char *)b, n, 0); Check(Closed(s, 2000), "wrong size: hung up"); closesocket(s);
    s = Raw(); n = Msg(b, 9, 0, d); send(s, (char *)b, n, 0); Check(Closed(s, 2000), "unknown kind: hung up"); closesocket(s);
    s = Raw(); n = Msg(b, 1, 73, d); b[0] = 'W'; send(s, (char *)b, 5, 0); Check(Closed(s, 7000), "silent for five seconds: hung up"); closesocket(s);
    for (i = k = 0; i < 300; i++) {
        static const int k_len[6] = { 0, 73, 178, 72, 25, 0 };
        s = Raw();
        if (s == INVALID_SOCKET) { Sleep(20); continue; }
        if (i & 1) {
            memset(d, 0, sizeof(d)); d[0] = 3; strcpy((char *)d + 1, "2.2.0-x");
            n = Msg(b, 1, 73, d); send(s, (char *)b, n, 0);
        }
        for (n = 0; n < 6; n++) {
            int type = 1 + rand() % 5, q;
            for (q = 0; q < 300; q++) d[q] = (BYTE)rand();
            q = Msg(b, type, k_len[type], d);
            if (rand() % 4 == 0) q -= rand() % q;
            if (send(s, (char *)b, q, 0) < 0) break;
        }
        if (i % 10 == 0) { A.frame(); A.rows(r_); }
        k++;
        closesocket(s);
        Sleep(2);
    }
    Check(k > 200 && !strstr(A.p->log, "exception"), "300 connections full of nonsense");
    Frames(500);
    B.act(R_JOIN, UO_RUN, 0, NULL); UNTIL(Shows(&A, L"J\x00F6rg der Lange"), 9000); Check(Shows(&A, L"J\x00F6rg der Lange"), "the lobby still works");
    A.act(R_CLOSE, UO_RUN, 0, NULL); B.act(R_CLOSE, UO_RUN, 0, NULL);
    {
        SOCKET ls = socket(AF_INET, SOCK_STREAM, 0), c;
        struct sockaddr_in a;
        fd_set fs;
        struct timeval tv = { 4, 0 };
        memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = htons(LOBBY_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        k = bind(ls, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(ls, 4) == 0;
        n = B.p->joins;
        B.act(R_JOIN, UO_RUN, 0, NULL); B.act(R_READY, UO_SET, 1, NULL);
        for (i = 0; k && i < 9; i++) {
            FD_ZERO(&fs); FD_SET(ls, &fs);
            if (select(0, &fs, NULL, NULL, &tv) <= 0) { k = 0; break; }
            c = accept(ls, NULL, NULL);
            memset(d, 0, sizeof(d)); strcpy((char *)d, i == 0 ? "..\\..\\windows" : i == 1 ? "usdesert2" : i == 2 ? "do_studio" : i == 4 ? "..\\x" : i == 5 ? "nomap" : "seattle2");
            d[32] = i == 3 ? 4 : i == 6 ? 3 : 1; d[37] = 2; d[38] = 1;
            if (i > 3) { d[95] = i == 7 ? 3 : 1; d[96] = i == 8 ? 0 : 1; }
            send(c, (char *)b, Msg(b, 2, 178, d), 0);
            if (!Closed(c, 3000)) k = 0;
            closesocket(c);
            Frames(50);
        }
        closesocket(ls);
        Check(k && B.p->joins == n, "a host with a map that is none or a wrong number: partner hangs up, nothing is started");
        B.act(R_CLOSE, UO_RUN, 0, NULL);
    }
end:
    if (g_bad) printf("---- log 1\n%s---- log 2\n%s", A.p->log, B.p->log);
    printf("%d ok, %d failed\n", g_ok, g_bad);
    return g_bad != 0;
}
