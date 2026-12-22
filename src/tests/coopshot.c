/* The page "Koop" for the picture tool (framedump.c) */
#define Map_InMenu Shot_InMenu
#include "../colobby.c"
int Shot_InMenu(void) { return 1; }
static CoopInfo f_ci;
int g_coopShotRun;
int Coop_Install(int tickOk) { (void)tickOk; f_ci.same = 1; Lobby_Install(1); return 1; }
int Coop_Running(void) { return 0; }
void Coop_Frame(int mainMenu) { (void)mainMenu; }
void Coop_Tick(DWORD game, DWORD p) { (void)game; (void)p; }
void Coop_Info(CoopInfo *ci) { *ci = f_ci; }
void Coop_SetHost(int on) { f_ci.on = on; }
void Coop_Give(int t, int n) { (void)t; (void)n; }
void Coop_LobbySession(const CoopRules *r) { (void)r; }
void Coop_LobbyCancel(void) { }
void Coop_StartAlone(void) { }
const wchar_t *Coop_Line(void) { return NULL; }
void Mate_Expect(const char *f, int side, DWORD role, int rules, const wchar_t *n) { (void)f; (void)side; (void)role; (void)rules; (void)n; }
void Mate_Cancel(void) { }
int Mate_Running(void) { return 0; }
int End_Mate(void) { return 0; }
const wchar_t *Mate_Line(void) { return s_mode == L_MATE && g_coopShotRun ? TR(L"The host has paused", L"Der Host hat pausiert") : NULL; }

void CoopShot(int step)
{
    memset(&s_sh, 0, sizeof(s_sh));
    memset(&f_ci, 0, sizeof(f_ci));
    f_ci.have = f_ci.same = 1;
    f_ci.map = Map_Find("seattle2");
    f_ci.free = 9;
    s_cheat = step >= 3 ? 2 : 0;
    s_pick = 1u << MC_GOD | 1u << MC_HEAL | 1u << MC_DROP | 1u << MC_NOCD | 1u << MC_ZOOM;
    s_map = LobbyMap("seattle2");
    s_mode = step == 1 ? L_SEARCH : step == 2 || step == 3 ? L_HOST : step == 4 ? L_MATE : L_OFF;
    lstrcpyW(s_name, step == 4 ? L"Mitspieler" : L"Parker");
    if (step == 1) {
        s_sh.nfound = 1;
        strcpy(s_sh.found[0].ip, "192.168.1.2");
        lstrcpynA(s_sh.found[0].ver, Wf_Version(), VERLEN);
        lstrcpyW(s_sh.found[0].name, L"Parker");
    }
    if (step >= 2 && step <= 4) {
        Publish(HS_LOBBY, 1);
        strcpy(s_sh.mine, "192.168.1.2");
        lstrcpyW(s_sh.st.name, L"Parker");
        lstrcpyW(s_sh.other, L"Mitspieler");
        s_sh.linked = step != 2;
        s_sh.rd.ready = step != 2;
    }
    if (step >= 5) {
        f_ci.running = f_ci.lobby = 1;
        s_mode = L_HOST;
        f_ci.hold = f_ci.waiting = step == 5;
        f_ci.mates = f_ci.ready = f_ci.setUp = step == 6;
        lstrcpyW(f_ci.name, L"Mitspieler");
    }
}
