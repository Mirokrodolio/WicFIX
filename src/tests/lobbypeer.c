/* One WicFix of the lobby test as a DLL */
#define LOBBY_TEST
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
unsigned short T_Port(void)
{
    char v[8];
    return GetEnvironmentVariableA("LOBBY_PART", v, sizeof(v)) ? (unsigned short)(48520 + (v[0] - '0') * 10) : 48520;
}
#define LOBBY_PORT T_Port()
#define FIND_PORT  ((unsigned short)(T_Port() + 1))
#include "../mapstart.h"
#undef COOP_PORT
#define COOP_PORT  (T_Port() + 2)
#include "../colobby.c"
#include <stdarg.h>
#include "lobbypeer.h"

int g_de = 1;
char g_ini[MAX_PATH];
static Peer p;
static const UiPage *f_page;
static wchar_t f_input[80];

void Log(const char *fmt, ...)
{
    char b[400];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(b, sizeof(b) - 1, fmt, a);
    b[sizeof(b) - 1] = 0;
    va_end(a);
    if (strlen(p.log) + strlen(b) + 2 < sizeof(p.log))
        strcat(strcat(p.log, b), "\n");
}
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { va_list a; va_start(a, fmt); _vsnwprintf(p.msg, 199, fmt, a); va_end(a); }
void Menu_PageAct(int page, int id, int op, int v) { if (page == PG_COOP) f_page->act(id, op, v); }
void Menu_SetInput(const wchar_t *t) { lstrcpynW(f_input, t, 80); }
void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...) { va_list a; va_start(a, fmt); _vsnwprintf(p.msg, 199, fmt, a); va_end(a); }
void Menu_AddPage(const UiPage *pg) { f_page = pg; }
void Menu_Close(void) { p.closed++; }
const wchar_t *Menu_InputText(void) { return f_input; }
const char *Wf_Version(void) { return p.version; }
int Clip_Set(const char *t) { lstrcpynA(p.clip, t, sizeof(p.clip)); return 1; }
/* mapstart.c: the table is the real one, the rest is played */
int Map_InMenu(void) { return p.inMenu; }
int Map_LanPending(void) { return 0; }
int Map_HostLan(const char *folder, int diff, const wchar_t **why)
{
    if (p.refuseHost) { *why = L"geht nicht"; return 0; }
    strcpy(p.hosted, folder); p.hostDiff = diff; p.hosts++; p.inMenu = 0;
    return 1;
}
int Map_JoinLan(const char *ip, const wchar_t **why) { (void)why; strcpy(p.joined, ip); p.joins++; p.inMenu = 0; return 1; }
/* comovie.c: PeerFilmEnd = the last film is over or skipped */
int Movie_Count(const char *f) { (void)f; return p.hasFilms; }
int Movie_Play(const char *f) { if (!p.hasFilms || p.filmOn || !p.inMenu) return 0; strcpy(p.film, f); p.movies++; p.filmOn = 1; p.inMenu = 0; return 1; }
int Movie_Running(void) { return p.filmOn; }
__declspec(dllexport) void PeerFilmEnd(void) { p.filmOn = 0; p.inMenu = 1; }
__declspec(dllexport) void PeerFilmOld(void) { s_filmAt -= 700000; }
/* coop.c, costory.c */
void Coop_Info(CoopInfo *ci) { *ci = p.ci; }
void Coop_SetHost(int on) { p.ci.on = on; }
void Coop_Give(int t, int n) { p.tanks += t; p.points += n; }
void Coop_LobbySession(const CoopRules *r) { p.rules = *r; p.sessions++; }
void Coop_OwnSession(const CoopRules *r) { p.rules = *r; p.rules.tanks = p.rules.brief = 0; p.rules.anywhere = 1; p.sessions++; p.ownSessions++; }
int Coop_Running(void) { return p.ci.running; }
/* mission.c, costory.c: an own mission */
int Wm_HostLan(const WmMission *m, const wchar_t **why)
{
    if (!Map_HostLan(m->map, m->difficulty, why)) return 0;
    p.ownHosts++; p.ownMode = m->mode;
    return 1;
}
int Wm_Check(const WmMission *m, wchar_t *t, int cap) { (void)m; if (p.badMission) lstrcpynW(t, L"kaputt", cap); return !p.badMission; }
void Mate_ExpectOwn(int team) { p.mateOwn = team; }
void Coop_LobbyCancel(void) { p.sessions--; }
void Coop_StartAlone(void) { p.alone++; }
const wchar_t *Coop_Line(void) { return NULL; }
void Mate_Expect(const char *f, int side, DWORD role, int rules, const wchar_t *name) { lstrcpynW(p.name, name, 24); strcpy(p.expect, f); p.mateOwn = 0; p.side = side; p.role = role; p.mateRules = rules; }
void Mate_Cancel(void) { p.expect[0] = 0; }
int Mate_Running(void) { return p.mateRuns; }
DWORD Brief_Answer(void) { return p.briefed; }
int Coop_Cover(void) { return p.hostCover; }
int Mate_Cover(void) { return p.mateCover; }
__declspec(dllexport) int PeerBriefed(DWORD no) { return Lobby_MateBriefed(no); }
int End_Mate(void) { return p.ended; }                /* coend.c */
/* cheats.c: number 5 does not work in this game */
const char *Cheat_McId(int k) { static char t[8]; sprintf(t, "C%02d", k); return t; }
int Cheat_McMax(int k) { return k == 5 ? 0 : 4; }
int Cheat_McLabel(int k, wchar_t *o, int cap) { (void)cap; swprintf(o, cap, L"Cheat %d", k); return k != 5; }
void Cheat_MateWant(BYTE *v) { memcpy(v, p.want, MC_COUNT); }
__declspec(dllexport) DWORD PeerAllowed(void) { return Lobby_Allowed(); }
__declspec(dllexport) int PeerCheats(BYTE *v) { return Lobby_PartnerCheats(v); }
const wchar_t *Mate_Line(void) { return NULL; }

__declspec(dllexport) Peer *PeerInit(const char *ini, const char *ver)
{
    strcpy(g_ini, ini);
    strcpy(p.version, ver);
    p.inMenu = 1;
    p.ci.have = p.ci.same = 1;
    p.ci.map = -1;
    p.ci.free = 9;
    Lobby_Install(1);
    return &p;
}
__declspec(dllexport) int PeerEnd(int won, int go) { int next = Lobby_Next(1); Lobby_Ended(won); if (go) Lobby_Go(go); return Lobby_Next(0) * 10 + next; }
__declspec(dllexport) int PeerSet(int kind, const char *map, const wchar_t **why)
{
    static WmMission m;
    memset(&m, 0, sizeof(m));
    lstrcpynA(m.map, map ? map : "", sizeof(m.map));
    m.mode = kind == 1 ? WM_SURVIVAL : WM_STORY;
    m.team = kind == 1 ? 1 : 3;
    m.waves = kind == 1 ? 10 : 0;
    m.difficulty = 1;
    strcpy(m.name, "Br\xC3\xBC" "cke halten");
    return Lobby_SetMission(kind ? &m : NULL, why);
}
__declspec(dllexport) void PeerFrame(void) { Lobby_Frame(1); }
__declspec(dllexport) int PeerRows(UiRow *o) { memset(o, 0, UI_MAXROWS * sizeof(UiRow)); return f_page->rows(o, UI_MAXROWS); }
__declspec(dllexport) void PeerAct(int id, int op, int v, const wchar_t *text) { lstrcpynW(f_input, text ? text : L"", 80); f_page->act(id, op, v); }
/* what the full screen pages use (coview.inc) */
__declspec(dllexport) void PeerView(CoView *v) { Lobby_View(v); }
__declspec(dllexport) void PeerDo(int what, int v) { Lobby_Do(what, v); }
__declspec(dllexport) void PeerText(int what, const wchar_t *t) { Lobby_Text(what, t); }
__declspec(dllexport) void PeerLang(int de) { g_de = de; }
__declspec(dllexport) const wchar_t *PeerLine(void) { return Lobby_Line(); }
__declspec(dllexport) const wchar_t *PeerCover(void) { return Lobby_Cover(); }
__declspec(dllexport) void PeerFollow(int ms) { if (s_followAt) s_followAt -= ms; }
__declspec(dllexport) void PeerJoinTimeout(void) { s_joinAt -= 60000; s_goAt -= 60000; }
__declspec(dllexport) int PeerIp(const char *t, char *out) { return ParseIp(t, out); }
__declspec(dllexport) void PeerClean(wchar_t *s, int cap) { CleanW(s, cap); }
