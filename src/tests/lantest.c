/* Test harness for the "LAN game against bots" gate (cheats.c, WicFix 1.8) outside the game */
#include "../cheats.c"

char g_dir[MAX_PATH], g_ini[MAX_PATH];
int g_de, g_noLaa;
static char s_log[1 << 16];

void Log(const char *fmt, ...)
{
    char line[512];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(line, sizeof(line) - 1, fmt, a);
    line[sizeof(line) - 1] = 0;
    va_end(a);
    printf("  log: %s\n", line);
    if (strlen(s_log) + strlen(line) + 2 < sizeof(s_log)) {
        strcat(s_log, line);
        strcat(s_log, "\n");
    }
}
BOOL WriteMem(void *dst, const void *src, SIZE_T n) { (void)dst; (void)src; (void)n; return FALSE; }
BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what) { return FALSE; }
BOOL PatchJmp(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return FALSE; }
BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return FALSE; }
void __stdcall Ov_Hook9(void *r, void *d) { (void)r; (void)d; }
void __stdcall Ov_Hook10(void *r, void *s) { (void)r; (void)s; }
BOOL Ov_MenuRect(RECT *p, int *w, int *h) { (void)p; (void)w; (void)h; return FALSE; }
BOOL Ov_ScreenSize(int *w, int *h) { (void)w; (void)h; return FALSE; }
void Ui_Hit(int x, int y, UiHit *h) { (void)x; (void)y; memset(h, 0, sizeof(*h)); }
float Ui_TrackFrac(int row, int x) { (void)row; (void)x; return 0.0f; }
float Ui_ScrollFrac(int y) { (void)y; return 0.0f; }
void Ui_EnsureVisible(int row) { (void)row; }
void Ui_ScrollTo(float frac) { (void)frac; }
int ModSave_HideOverlay(void) { return 0; }
#include "partstubs.h"

/* test module items */
static int a_state, a_sets, a_ticks, a_resets, b_state, b_sets, b_ticks, b_resets, c_runs, d_runs;
static void A_Set(int v) { a_state = v; a_sets++; }
static void A_Tick(DWORD g, DWORD p) { (void)g; (void)p; a_ticks++; }
static void A_Reset(void) { a_resets++; }
static void B_Set(int v) { b_state = v; b_sets++; }
static void B_Tick(DWORD g, DWORD p) { (void)g; (void)p; b_ticks++; }
static void B_Reset(void) { b_resets++; }
static void C_Act(DWORD g, DWORD p) { (void)g; (void)p; c_runs++; }
static void D_Act(DWORD g, DWORD p) { (void)g; (void)p; d_runs++; }
static const CheatItem k_lt[4] = {
    { "LtMpok", { L"MP ok", L"MP ok" }, CG_GAME, CK_TOGGLE, NULL, 0, NULL, A_Set, A_Tick, NULL, A_Reset, CF_MPOK },
    { "LtSpOnly", { L"SP only", L"SP only" }, CG_GAME, CK_TOGGLE, NULL, 0, NULL, B_Set, B_Tick, NULL, B_Reset, 0,
      "LtSpKey", 0x44 },
    { NULL, { L"SP action", L"SP action" }, CG_GAME, CK_ACTION, NULL, 0, NULL, NULL, NULL, C_Act, NULL, 0 },
    { NULL, { L"MP action", L"MP action" }, CG_GAME, CK_ACTION, NULL, 0, NULL, NULL, NULL, D_Act, NULL, CF_MPOK },
};
int ModLimits_Items(const CheatItem **i) { *i = k_lt; return 4; }
int ModDamage_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModUnits_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModSupport_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModCamera_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModUnitBoost_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModVision_Items(const CheatItem **i) { *i = NULL; return 0; }
DWORD ModVision_Lights(void) { return ~0u; }
int ModTa_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModSave_Items(const CheatItem **i) { *i = NULL; return 0; }
enum { E_A = C_COUNT, E_B, E_C, E_D, E_N };

/* fake memory */
/* The test exe is linked at /BASE:0x300000 (no ASLR) */
static BYTE g_space[0xB80000];
static BYTE f_game[0x52600], f_p[0x13000], f_info[0x3000], f_fac[0x100], f_gm[2][0x20];
static BYTE f_gp[16][0x200], f_ai[16][0x40], f_mi[0x100];
static int s_gmIdx;
#define W32(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define B8(a) (*(volatile BYTE *)(DWORD)(a))
#define F32(a) (*(volatile float *)(DWORD)(a))
#define GAME ((DWORD)f_game)
#define P ((DWORD)f_p)

static char __fastcall FakeHonors(DWORD self, DWORD edx, float delta)
{
    (void)edx;
    F32(self + 0x14) += delta;
    return 1;
}

static void ClearSlots(void)
{
    memset(f_gp, 0, sizeof(f_gp));
    memset(f_ai, 0, sizeof(f_ai));
    memset(f_game + 0x1007C, 0, 16 * 4);
    memset(f_info, 0, sizeof(f_info));
    memset(f_fac + 0x50, 0, 16 * 4);
}

static void Slot(int i, DWORD iplayer, int type)
{
    W32(f_gp[i], VT_EXG_PLAYER);
    W32(f_gp[i] + 0x1C, iplayer);
    W32(GAME + 0x1007C + i * 4, (DWORD)f_gp[i]);
    B8(f_info + i * 0x274) = 1;
    W32(f_info + i * 0x274 + 4, type);
}

static void Bot(int i)
{
    W32(f_ai[i], VT_AIPLAYER);
    Slot(i, (DWORD)f_ai[i], 1);
}

/* a running match */
static void World(int sp, int bots)
{
    int i;
    ClearSlots();
    W32(G_GAME, GAME);
    W32(GAME, VT_EXG_GAME);
    B8(GAME + 0xC) = (BYTE)sp;
    W32(G_GAMEHANDLER, GAME + 8);
    W32(GAME + 0x5256C, (DWORD)f_gm[s_gmIdx]);
    W32(f_gm[s_gmIdx] + 0x10, 1);
    W32(G_PLAYER, P);
    W32(P, VT_EXP_PLAYER);
    B8(P + P_MP) = (BYTE)!sp;
    W32(P + 8, (DWORD)f_info);
    B8(P + 0xC) = 0;
    W32(G_PLAYERINFO, (DWORD)f_info);
    W32(G_CLIENTFAC, sp ? 0 : (DWORD)f_fac);
    W32(f_fac, VT_CLIENTFAC);
    B8(G_MGSERVER) = 0;
    W32(G_MGMSG, 0);
    Slot(0, P, 0);
    for (i = 1; i <= bots; i++)
        Bot(i);
}

static void NextMatch(void)
{
    W32(f_gm[s_gmIdx] + 0x10, 2);
    Input_Update((DWORD)f_mi);
    s_gmIdx ^= 1;
    W32(GAME + 0x5256C, (DWORD)f_gm[s_gmIdx]);
    W32(f_gm[s_gmIdx] + 0x10, 1);
}

static void Entries(void)
{
    int i;
    memset(g_ent, 0, sizeof(g_ent));
    for (i = 0; i < C_COUNT; i++) {
        g_ent[i].it = &k_core[i];
        g_ent[i].core = i;
        g_ent[i].have = 1;
        g_ent[i].normal = i == C_SPEED ? SPEED_NORMAL : 0;
        g_ent[i].value = g_ent[i].normal;
        g_coreEnt[i] = i;
    }
    for (i = 0; i < 4; i++) {
        g_ent[C_COUNT + i].it = &k_lt[i];
        g_ent[C_COUNT + i].core = -1;
        g_ent[C_COUNT + i].have = 1;
    }
    g_nEnt = E_N;
    g_ent[E_A].value = 1;
    A_Set(1);
    g_ent[E_B].value = 1;
    B_Set(1);
    g_ent[E_B].key = 0x44;
    lstrcpyW(g_ent[E_B].keyName, L"F10");
    CORE(C_GOD).value = 1;
    CORE(C_STATUS).value = 1;
}

static int s_bad;
static void Res(const char *what, const char *got, const char *exp)
{
    if (strcmp(got, exp))
        s_bad++;
    printf("RESULT %s: %s (exp %s)\n", what, got, exp);
}
static char s_got[256];
static const char *G(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnprintf(s_got, sizeof(s_got) - 1, fmt, a);
    s_got[sizeof(s_got) - 1] = 0;
    va_end(a);
    return s_got;
}
static int LogHas(const char *s) { return strstr(s_log, s) != NULL; }
static int IniVal(const char *key) { return (int)GetPrivateProfileIntA("Cheats", key, -1, g_ini); }

static const wchar_t *MenuValue(int id, DWORD *flags)
{
    static UiRow r;
    memset(&r, 0, sizeof(r));
    EntryRow(id, &r, 0);
    *flags = r.flags;
    return r.value;
}
static const wchar_t *TitleValue(void)
{
    const UiFrame *f = Menu_Frame();
    return f && f->open ? f->sub : L"?";
}
static const wchar_t *FirstLine(void)
{
    const UiFrame *f = Menu_Frame();
    return f ? f->toast : L"?";
}

static void Frame(void) { Input_Update((DWORD)f_mi); }

int main(int argc, char **argv)
{
    DWORD fl = 0, lo = (DWORD)g_space, hi = lo + sizeof(g_space);
    char ini[MAX_PATH];
    int t;
    (void)argc;
    (void)argv;
    if (lo > 0x00D00000 || hi < 0x00E40000) {
        printf("RESULT lantest fake memory: %08lX-%08lX (exp covers D00000-E40000; link with /BASE:0x300000)\n", lo, hi);
        return 1;
    }
    GetFullPathNameA("lantest.ini", MAX_PATH, ini, NULL);
    lstrcpyA(g_ini, ini);
    DeleteFileA(g_ini);
    WritePrivateProfileStringA("Cheats", "LanBots", "1", g_ini);
    LoadGlobals();
    W32(VT_EXP_PLAYER + 0x38, (DWORD)FakeHonors);   /* EXP_Player::ChangeHonors */
    Entries();
    Res("ini LanBots=1 read", G("%d", g_lanBots), "1");

    /* 1. SP mission */
    World(1, 3);
    Frame();
    Res("SP: active lan sp-item-set-calls", G("%d %d %d", g_inMission, g_lanMode, b_sets), "1 0 1");
    Res("SP: Cheat_SpGame/Player", G("%d %d", Cheat_SpGame() == GAME, Cheat_Player() == P), "1 1");
    Res("SP: SP-only item selectable, god flag", G("%d %d", Selectable(E_B), g_godOn), "1 1");
    CheatTick(GAME);
    Res("SP: ticks A B", G("%d %d", a_ticks, b_ticks), "1 1");
    g_menuOpen = 1;
    Res("SP: menu title", G("%S", TitleValue()), "Cheats and settings");
    g_menuOpen = 0;
    W32(G_GAME, 0);   /* mission left */
    Frame();
    Res("SP left: active resets A B", G("%d %d %d", g_inMission, a_resets, b_resets), "0 1 1");

    s_log[0] = 0;
    World(0, 3);
    Frame();
    Res("LAN 3 bots: active lan cheatActive god", G("%d %d %d %d", g_inMission, g_lanMode, g_cheatActive, g_godOn), "1 1 1 1");
    Res("LAN 3 bots: log line", G("%d", LogHas("LAN bot game: cheats ready (3 bots, 0 humans)")), "1");
    Res("LAN 3 bots: Cheat_SpGame/Player", G("%d %d", Cheat_SpGame() == GAME, Cheat_Player() == P), "1 1");
    Res("LAN 3 bots: B forced off (state sets forced value ini)",
        G("%d %d %d %d %d", b_state, b_sets, g_ent[E_B].forced, g_ent[E_B].value, IniVal("LtSpOnly")), "0 2 1 1 -1");
    Res("LAN 3 bots: A untouched (state sets)", G("%d %d", a_state, a_sets), "1 1");
    Res("LAN 3 bots: selectable A B C D", G("%d %d %d %d", Selectable(E_A), Selectable(E_B), Selectable(E_C),
        Selectable(E_D)), "1 0 0 1");
    CheatTick(GAME);
    Res("LAN 3 bots: ticks A B", G("%d %d", a_ticks, b_ticks), "2 1");
    Res("LAN 3 bots: hint", G("%S", FirstLine()), "WicFix (LAN vs bots): End opens the menu (2 cheats on)");
    g_menuOpen = 1;
    Res("LAN 3 bots: menu title", G("%S", TitleValue()), "LAN against bots");
    {
        const wchar_t *v = MenuValue(E_B, &fl);
        Res("LAN 3 bots: B in the menu", G("%S %d", v, (fl & URF_NA) != 0), "OFF 1");
        v = MenuValue(E_A, &fl);
        Res("LAN 3 bots: A in the menu", G("%S %d", v, (fl & URF_NA) != 0), "ON 0");
    }
    g_menuOpen = 0;
    HotKey(&g_ent[E_B], GAME);
    Res("LAN 3 bots: B hotkey (value state msg)", G("%d %d %S", g_ent[E_B].value, b_state, g_msg), "1 0 SP only: single player only");
    RunAction(&g_ent[E_C], GAME);
    RunAction(&g_ent[E_D], GAME);
    Res("LAN 3 bots: actions C D", G("%d %d", c_runs, d_runs), "0 1");
    Res("LAN 3 bots: status count (B not counted)", G("%d", ActiveCount()), "2");

    F32(P + 0x14) = 20.0f;
    F32(P + 0x18) = 50.0f;
    CORE(C_TA).value = 1;
    F32(G_NOW) = 10.0f;
    CheatTick(GAME);   /* first second: wait */
    F32(G_NOW) = 12.0f;
    CheatTick(GAME);
    Res("LAN 3 bots: TA held (points cap)", G("%.0f %.0f", F32(P + 0x14), F32(P + 0x18)), "999 -1");

    s_log[0] = 0;
    t = a_resets;
    W32(f_fac + 0x50 + 2 * 4, 0x12345678);
    W32(f_ai[4], 0x00D755F4);
    Slot(4, (DWORD)f_ai[4], 0);
    Frame();
    Res("human joined: active lan cheatActive god speed", G("%d %d %d %d %.1f", g_inMission, g_lanMode, g_cheatActive,
        g_godOn, g_speedEff), "0 0 0 0 1.0");
    Res("human joined: latch, orange msg", G("%d %d %d", g_lanLatch, g_msgWarn == M_WARN,
        wcsstr(g_msg, L"another player") != NULL), "1 1 1");
    Res("human joined: A reset, B restored (state forced)", G("%d %d %d", a_resets - t, b_state, g_ent[E_B].forced), "1 1 0");
    Res("human joined: TA given back (points cap)", G("%.0f %.0f", F32(P + 0x14), F32(P + 0x18)), "20 50");
    Res("human joined: Cheat_SpGame", G("%d", Cheat_SpGame()), "0");
    W32(f_fac + 0x50 + 2 * 4, 0);
    W32(GAME + 0x1007C + 4 * 4, 0);
    t = a_ticks;
    Frame();
    CheatTick(GAME);
    Res("human left: still off (active latch Cheat_SpGame new-ticks-A)", G("%d %d %d %d", g_inMission, g_lanLatch,
        Cheat_SpGame() != 0, a_ticks - t), "0 1 0 0");
    /* next match: open again */
    NextMatch();
    Res("match over: latch cleared", G("%d", g_lanLatch), "0");
    Frame();
    Res("next match, bots only: active lan B forced", G("%d %d %d %d", g_inMission, g_lanMode, b_state,
        g_ent[E_B].forced), "1 1 0 1");
    CORE(C_TA).value = 0;

    t = a_resets;
    W32(f_gm[s_gmIdx] + 0x10, 2);
    Frame();
    Res("LAN match over: active lan A-reset B (state forced) latch", G("%d %d %d %d %d %d", g_inMission, g_lanMode,
        a_resets - t, b_state, g_ent[E_B].forced, g_lanLatch), "0 0 1 1 0 0");
    W32(f_gm[s_gmIdx] + 0x10, 1);

    /* 5. Massgate: trackable server flag, then */
    NextMatch();
    B8(G_MGSERVER) = 1;
    Frame();
    Res("Massgate server flag: active latch", G("%d %d", g_inMission, g_lanLatch), "0 1");
    B8(G_MGSERVER) = 0;
    NextMatch();
    W32(G_MGMSG, 0x00ABCDEF);
    Frame();
    Res("Massgate login: active", G("%d", g_inMission), "0");
    W32(G_MGMSG, 0);
    NextMatch();
    Frame();
    Res("Massgate gone, next match: active", G("%d", g_inMission), "1");

    W32(f_fac + 0x50 + 15 * 4, 0x11111111);
    Frame();
    Res("client slot used: active latch", G("%d %d", g_inMission, g_lanLatch), "0 1");
    W32(f_fac + 0x50 + 15 * 4, 0);
    NextMatch();
    Frame();

    /* 7. unknown vtables */
    W32(f_gp[2], 0x00D00000);
    Frame();
    Res("unknown EXG_Player vtable: active latch", G("%d %d", g_inMission, g_lanLatch), "0 0");
    W32(f_gp[2], VT_EXG_PLAYER);
    Frame();
    Res("vtable fixed: active", G("%d", g_inMission), "1");
    W32(f_ai[3], 0x00D00004);
    Frame();
    Res("unknown player interface: active latch", G("%d %d", g_inMission, g_lanLatch), "0 1");
    W32(f_ai[3], VT_AIPLAYER);
    NextMatch();
    Frame();
    Res("next match: active", G("%d", g_inMission), "1");
    W32(f_info + 1 * 0x274 + 4, 0);
    Frame();
    Res("bot with type 0: active latch", G("%d %d", g_inMission, g_lanLatch), "0 1");
    NextMatch();
    World(0, 0);
    Frame();
    Res("host alone (no bots): active latch", G("%d %d", g_inMission, g_lanLatch), "0 0");
    World(0, 2);
    B8(P + 0xC) = 1;
    Frame();
    Res("own slot mismatch: active", G("%d", g_inMission), "0");
    B8(P + 0xC) = 0;
    Frame();
    Res("own slot fixed, 2 bots: active", G("%d", g_inMission), "1");
    /* a player being removed (+0x112) does not count */
    W32(f_ai[5], 0x00D00008);
    Slot(5, (DWORD)f_ai[5], 0);
    B8(f_gp[5] + 0x112) = 1;
    Frame();
    Res("player being removed ignored: active", G("%d", g_inMission), "1");
    W32(G_CLIENTFAC, 0);
    Frame();
    Res("no client factory: active latch", G("%d %d", g_inMission, g_lanLatch), "0 0");
    W32(G_CLIENTFAC, (DWORD)f_fac);
    Frame();
    Res("client factory back: active", G("%d", g_inMission), "1");

    WritePrivateProfileStringA("Cheats", "LanBots", "0", g_ini);
    LoadGlobals();
    Frame();
    Res("LanBots=0: lanBots active Cheat_SpGame B", G("%d %d %d %d", g_lanBots, g_inMission, Cheat_SpGame() != 0,
        b_state), "0 0 0 1");
    World(1, 0);
    Frame();
    Res("LanBots=0, SP mission: active lan", G("%d %d", g_inMission, g_lanMode), "1 0");
    Res("ini untouched by the LAN gate", G("%d", IniVal("LtSpOnly")), "-1");
    Res("lantest mismatches", G("%d", s_bad), "0");
    DeleteFileA(g_ini);
    return s_bad != 0;
}
