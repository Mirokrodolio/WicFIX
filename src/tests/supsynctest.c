/* Test harness for mod_support.c's fill pass outside the game */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdarg.h>
#include "../mod_support.c"

int g_de;
BYTE g_cheatActive;
static char s_log[1 << 15];
static int s_longLine;   /* longest log text */

void Log(const char *fmt, ...)
{
    char line[1024];
    int n;
    va_list a;
    va_start(a, fmt);
    n = _vsnprintf(line, sizeof(line) - 1, fmt, a);
    line[sizeof(line) - 1] = 0;
    va_end(a);
    if (n < 0 || n > s_longLine)
        s_longLine = n < 0 ? 9999 : n;
    printf("  log: %s\n", line);
    if (strlen(s_log) + strlen(line) + 2 < sizeof(s_log)) {
        strcat(s_log, line);
        strcat(s_log, "\n");
    }
}
DWORD Cheat_SpGame(void) { return 0; }
DWORD Cheat_Player(void) { return 0; }
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    (void)va; (void)target; (void)expect; (void)n; (void)what;
    return FALSE;
}
static int s_msgs;
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { (void)ms; (void)fmt; s_msgs++; }

/* fake memory */
static BYTE g_space[0xB80000];
static const DWORD k_codePages[] = { 0x0092F000, 0x00715000, 0x008D3000 };
#define W32(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))

static BYTE *f_p, *f_game;
static BYTE f_gp[0x200], f_h[0x300], f_mission[0x274 * 2], f_mgr[0x20], f_node[0x20];
#define NENT 600
static BYTE f_ent[NENT][0x40];   /* menu entries */
static int s_nEnt;
#define MAXDEF 96
static BYTE f_def[MAXDEF][0x200];
static DWORD f_defArr[MAXDEF], f_srv[MAXDEF][2], f_srvArr[MAXDEF];
static int s_nDef;
static int s_adds, s_removes, s_readies;

static void __stdcall FakeSetCat(DWORD h, int cat)
{
    W32(h + 0x44, cat);
}

/* 0x8D4470 behind 0x92FF90 */
static char __fastcall FakeAdd(DWORD self, DWORD edx, DWORD hash)
{
    DWORD h = RD(self + 0x1106C), d = FindDef(hash), e;
    int s;
    s_adds++;
    if (!d)
        return 0;
    for (s = 0; s < TA_SLOTS && RD(h + 0x1F8 + s * 4); s++)
        ;
    if (s < TA_SLOTS && s_nEnt < NENT) {
        e = (DWORD)f_ent[s_nEnt++];
        memset((void *)e, 0, 0x40);
        W32(e, hash);
        W32(e + 4, RD(d + 0x64));
        W32(h + 0x1F8 + s * 4, e);
    }
    FakeSetCat(h, 0);
    return 1;
}

/* 0x8D43D0 behind 0x92FF70: first slot with the hash */
static char __fastcall FakeRemove(DWORD self, DWORD edx, DWORD hash)
{
    DWORD h = RD(self + 0x1106C), e;
    int s;
    s_removes++;
    for (s = 0; s < TA_SLOTS; s++) {
        e = RD(h + 0x1F8 + s * 4);
        if (e && RD(e) == hash) {
            W32(h + 0x1F8 + s * 4, 0);
            break;
        }
    }
    FakeSetCat(h, 0);
    return 1;
}

/* 0x715680: eax = hash, [esp+4] = EXG_Support*, ret 4, al = ok */
static __declspec(naked) void FakeReady(void)
{
    __asm {
        inc dword ptr [s_readies]
        mov al, 1
        ret 4
    }
}

static void JmpAt(DWORD va, void *to)
{
    BYTE *b = (BYTE *)va;
    b[0] = 0xE9;
    *(DWORD *)(b + 1) = (DWORD)to - (va + 5);
}

static int MapRegions(void)
{
    DWORD lo = (DWORD)g_space, hi = lo + sizeof(g_space), old;
    int i;
    if (lo > 0x00401000 || hi < 0x00E40000) {
        printf("  fake memory at %08lX-%08lX does not cover 0x401000-0xE40000 (exe not at 0x300000?)\n", lo, hi);
        return 0;
    }
    for (i = 0; i < (int)(sizeof(k_codePages) / sizeof(k_codePages[0])); i++)
        if (!VirtualProtect((void *)k_codePages[i], 0x1000, PAGE_EXECUTE_READWRITE, &old)) {
            printf("  cannot make 0x%08lX executable (error %lu)\n", k_codePages[i], GetLastError());
            return 0;
        }
    JmpAt(MS_FN_ADD, (void *)FakeAdd);
    JmpAt(MS_FN_REMOVE, (void *)FakeRemove);
    JmpAt(MS_FN_READY, (void *)FakeReady);
    JmpAt(MS_SETCAT, (void *)FakeSetCat);
    W32(MS_VT_EXP_PLAYER + 0x394, MS_FN_ADD);
    W32(MS_VT_EXP_PLAYER + 0x398, MS_FN_REMOVE);
    return 1;
}

static const char *const k_rowLoc[] = {
    "InGame_TA_TacticalNuke", "InGame_TA_CarpetBombing", "InGame_TA_DaisyCutter", "InGame_TA_NapalmStrike",
    "InGame_TA_HeavyArtillery", "InGame_TA_AirStrike", "InGame_TA_TankKiller", "InGame_TA_PrecisionArtillery",
    "InGame_TA_LightArtillery", "InGame_TA_HeavyAirSupport", "InGame_TA_LaserBomb", "InGame_TA_AirToAir",
    "InGame_TA_ChemicalStrike", "InGame_TA_AirborneInfantry", "InGame_TA_AerialRecon", "InGame_TA_AirDropTank",
    "InGame_TA_AirDropTransport", "InGame_TA_RepairBridge", "InGame_TA_PhosphorusBomb",
};
/* US MP default menu: hash, loc key row, MP category */
static const struct { DWORD hash; int row, cat; } k_mpUs[] = {
    { 0x1D3E0477, 14, 0 }, { 0x2A640597, 13, 0 }, { 0x2861054E, 16, 0 }, { 0x22DC04ED, 15, 0 }, { 0x3AFF068F, 17, 0 },
    { 0x301505F3, 3, 1 },  { 0x2497052B, 6, 1 },  { 0x308A0604, 10, 1 }, { 0x35460642, 11, 1 }, { 0x1D19047B, 12, 1 },
    { 0x4337071E, 9, 1 },  { 0x76BE096C, 8, 2 },  { 0x2971056A, 5, 2 },  { 0x77080971, 4, 2 },  { 0x1F2104C0, 7, 2 },
    { 0x290C0579, 2, 2 },  { 0x34760625, 1, 2 },  { 0x2E8F05C0, 0, 2 },
};

static void AddDef(DWORD hash, int row)
{
    BYTE *d;
    int i;
    for (i = 0; i < s_nDef; i++)
        if (*(DWORD *)(f_def[i] + 4) == hash)
            return;
    if (s_nDef >= MAXDEF)
        return;
    d = f_def[s_nDef];
    memset(d, 0, 0x200);
    W32(d + 4, hash);
    W32(d + 0x64, k_rowLoc[row]);
    if (row == 17)
        d[0x1D8] = 1;                 /* bridge repairer */
    else
        W32(d + 0x08, f_node);
    f_defArr[s_nDef] = (DWORD)d;
    f_srv[s_nDef][0] = hash;          /* EXG_Support entry: +0 hash */
    f_srvArr[s_nDef] = (DWORD)f_srv[s_nDef];
    s_nDef++;
}

static void BuildDefs(void)
{
    int t, f, k, i;
    W32(f_node + 0x14, 1);
    for (t = 0; t < NTYPES; t++)
        for (f = 0; f < F_COUNT; f++)
            for (k = 0; k < 3 && k_types[t].h[f][k]; k++)
                AddDef(k_types[t].h[f][k], t);
    for (i = 0; i < (int)(sizeof(k_mpUs) / sizeof(k_mpUs[0])); i++)
        AddDef(k_mpUs[i].hash, k_mpUs[i].row);
    W32(f_mgr + 8, s_nDef);
    W32(f_mgr + 0x14, f_defArr);
    W32(MS_DEFS, f_mgr);
}

/* a def the game data lacks: FindDef no longer finds the hash */
static void HideDef(DWORD hash, int hide)
{
    int i;
    for (i = 0; i < s_nDef; i++)
        if (*(DWORD *)(f_def[i] + 4) == (hide ? hash : ~hash)) {
            W32(f_def[i] + 4, ~*(DWORD *)(f_def[i] + 4));
            return;
        }
}

static void BuildWorld(void)
{
    DWORD sup;
    f_p = (BYTE *)VirtualAlloc(NULL, 0x12000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    f_game = (BYTE *)VirtualAlloc(NULL, 0x11000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    W32(f_p, MS_VT_EXP_PLAYER);
    f_p[0xC] = 0;                                       /* player id 0 = mission record 0 */
    W32(f_p + 8, f_mission);
    W32(f_p + 0x1106C, f_h);
    W32(f_h, MS_VT_TAHANDLER);
    W32(f_mission + 4, 0);                              /* HUMAN */
    W32(f_mission + 0x260, 0x2DE50521);                 /* SINGLEPLAYER_ROLE */
    W32(f_game + 0x1007C, f_gp);
    W32(f_gp + 0x1C, f_p);
    f_gp[0x110] = 1;
    sup = (DWORD)f_gp + 0x20;
    W32(sup, MS_VT_EXG_SUPPORT);
    W32(sup + 0x20, f_gp);
    W32(sup + 0x38, s_nDef);
    W32(sup + 0x44, f_srvArr);
}

/* new mission: empty menu, the player's team, both options as given */
static void Fresh(int team, int tabs)
{
    memset(f_h + 0x1F8, 0, TA_SLOTS * 4);
    W32(f_h + 0x44, 0);
    W32(f_h + 0x48, -1);
    W32(f_mission + 0x234, team);
    g_tabShow = (BYTE)tabs;
    Sup_Reset();
    Sup_Set(1);
    s_log[0] = 0;
    s_adds = s_removes = s_readies = s_msgs = 0;
}

static void Run(void)
{
    Sync((DWORD)f_game, (DWORD)f_p);
}

static int Used(void)
{
    int s, n = 0;
    for (s = 0; s < TA_SLOTS; s++)
        if (RD(f_h + 0x1F8 + s * 4))
            n++;
    return n;
}

static int InCat(int cat)
{
    int s, n = 0;
    DWORD e;
    for (s = 0; s < TA_SLOTS; s++)
        if ((e = RD(f_h + 0x1F8 + s * 4)) != 0 && RDI(e + 0x14) == cat)
            n++;
    return n;
}

static int Count(DWORD hash)
{
    int s, n = 0;
    DWORD e;
    for (s = 0; s < TA_SLOTS; s++)
        if ((e = RD(f_h + 0x1F8 + s * 4)) != 0 && RD(e) == hash)
            n++;
    return n;
}

static DWORD EntOf(DWORD hash)
{
    int s;
    DWORD e;
    for (s = 0; s < TA_SLOTS; s++)
        if ((e = RD(f_h + 0x1F8 + s * 4)) != 0 && RD(e) == hash)
            return e;
    return 0;
}

static int Logged(const char *s) { return strstr(s_log, s) != NULL; }

/* the mission's script adds a TA */
static void MissionAdd(DWORD hash, int cat)
{
    DWORD e;
    FakeAdd((DWORD)f_p, 0, hash);
    if (cat && (e = EntOf(hash)) != 0)
        W32(e + 0x14, cat);
}

/* an entry the mission made that no k_types row knows */
static void RawEnt(DWORD hash, int cat)
{
    int s;
    DWORD e;
    for (s = 0; s < TA_SLOTS && RD(f_h + 0x1F8 + s * 4); s++)
        ;
    if (s >= TA_SLOTS || s_nEnt >= NENT)
        return;
    e = (DWORD)f_ent[s_nEnt++];
    memset((void *)e, 0, 0x40);
    W32(e, hash);
    W32(e + 0x14, cat);
    W32(f_h + 0x1F8 + s * 4, e);
}

int main(void)
{
    int i;
    if (!MapRegions()) {
        printf("RESULT supsynctest: fake memory not available, SKIPPED (exp run)\n");
        return 1;
    }
    BuildDefs();
    BuildWorld();
    printf("RESULT setup: defs %d rows %d (exp 84 19)\n", s_nDef, NTYPES);

    /* usfarmland5 at the start */
    Fresh(3, 1);
    Run();
    printf("RESULT usfarmland5 start: used %d mine %d tabs %d/%d/%d readies %d (exp 19 19 5/6/8 19)\n",
           Used(), g_nMine, InCat(0), InCat(1), InCat(2), s_readies);
    printf("RESULT usfarmland5 USSR defs: BMP %d UAZ %d bridge %d phosphorus %d US tank %d SP tank 1 s %d (exp 1 1 1 1 0 0)\n",
           Count(0x2DAE0592), Count(0x8DEC09E1), Count(0xAED60B22), Count(0xB2940B56), Count(0x710908DB),
           Count(0x83B70980));
    printf("RESULT usfarmland5 log: side-from-team %d unlocked-19 %d airdrop-named %d left-out %d not-offered %d "
           "phosphorus-note %d toast %d (exp 1 1 1 0 1 0 1)\n",
           Logged("side USSR (from the player's team 3"), Logged("19 unlocked (19 of 30 slots used, tabs on)"),
           Logged("airdrop tank, airdrop transport, bridge repair, phosphorus bomb"), Logged("left out"),
           Logged("not offered on purpose"), Logged("phosphorus bomb: USSR only"), s_msgs);
    s_log[0] = 0;
    s_adds = 0;
    Run();
    printf("RESULT usfarmland5 next sync: adds %d log %d (exp 0 0)\n", s_adds, (int)strlen(s_log));

    MissionAdd(0x90810A2A, 0);
    MissionAdd(0x0BE00DFF, 0);
    s_log[0] = 0;
    s_readies = 0;
    Run();
    printf("RESULT mission adds its own: used %d mine %d tabs %d/%d/%d para %d light %d light tab %d readies %d "
           "side-log %d (exp 19 17 5/6/8 1 1 2 2 0)\n",
           Used(), g_nMine, InCat(0), InCat(1), InCat(2), Count(0x90810A2A), Count(0x0BE00DFF),
           RDI(EntOf(0x0BE00DFF) + 0x14), s_readies, Logged("side"));
    Sup_Set(0);
    Run();
    printf("RESULT switched off: used %d mine %d para %d light %d (exp 2 0 1 1)\n",
           Used(), g_nMine, Count(0x90810A2A), Count(0x0BE00DFF));

    Fresh(1, 1);
    Run();
    printf("RESULT US tabs on: used %d tabs %d/%d/%d Sheridan %d HUMWEE %d bridge %d phosphorus %d (exp 18 5/6/7 1 1 1 0)\n",
           Used(), InCat(0), InCat(1), InCat(2), Count(0x710908DB), Count(0x7A7C093C), Count(0x98E40A7D),
           Count(0xB2940B56));
    printf("RESULT US log: side-from-team %d phosphorus-note %d left-out %d (exp 1 1 0)\n",
           Logged("side US (from the player's team 1"), Logged("phosphorus bomb: USSR only"), Logged("left out"));

    Fresh(1, 0);
    Run();
    printf("RESULT US tabs off: used %d tab0 %d mine %d Sheridan %d nuke %d recon %d (exp 10 10 10 0 1 0)\n",
           Used(), InCat(0), g_nMine, Count(0x710908DB), Count(0x98990A38), Count(0x677D0865));
    printf("RESULT US tabs off log: unlocked-10 %d left-8-tabs-off %d names %d (exp 1 1 1)\n",
           Logged("10 unlocked (10 of 30 slots used, tabs off)"), Logged("8 left out (tabs off"),
           Logged("airdrop tank, airdrop transport, bridge repair"));

    /* SP def missing: MP fallback (Light_Tank_US) */
    HideDef(0x710908DB, 1);
    Fresh(1, 1);
    Run();
    printf("RESULT MP fallback: MP tank %d SP tank %d used %d (exp 1 0 18)\n", Count(0x22DC04ED), Count(0x710908DB), Used());
    HideDef(0x710908DB, 0);

    HideDef(0x98E40A7D, 1);
    HideDef(0x3AFF068F, 1);
    Fresh(1, 1);
    Run();
    printf("RESULT no bridge def: used %d log-no-def %d (exp 17 1)\n",
           Used(), Logged("1 left out (no usable def: missing, dummy, role-forbidden or no server entry): bridge repair"));
    HideDef(0x98E40A7D, 0);
    HideDef(0x3AFF068F, 0);

    /* NATO: from the team */
    Fresh(2, 1);
    Run();
    printf("RESULT NATO team: AMX30 %d LandRover %d used %d side %d (exp 1 1 18 1)\n",
           Count(0x83640965), Count(0x8D9909C6), Used(), Logged("side NATO (from the player's team 2"));
    Fresh(1, 1);
    MissionAdd(0x78EC08EF, 0);
    Run();
    printf("RESULT NATO vote in a US-team mission: AMX30 %d Sheridan %d side-mission %d side-team %d (exp 1 0 1 0)\n",
           Count(0x83640965), Count(0x710908DB), Logged("side NATO (from the mission's tactical aid)"),
           Logged("from the player's team"));

    Fresh(1, 1);
    for (i = 0; i < (int)(sizeof(k_mpUs) / sizeof(k_mpUs[0])); i++)
        MissionAdd(k_mpUs[i].hash, k_mpUs[i].cat);
    s_adds = 0;
    Run();
    printf("RESULT seattle3 tabs on: used %d adds %d unlocked-log %d left-out %d (exp 18 0 0 0)\n",
           Used(), s_adds, Logged("unlocked"), Logged("left out"));
    Fresh(1, 0);
    for (i = 0; i < (int)(sizeof(k_mpUs) / sizeof(k_mpUs[0])); i++)
        MissionAdd(k_mpUs[i].hash, k_mpUs[i].cat);
    Run();
    printf("RESULT seattle3 tabs off: used %d tab0 %d mine %d log %d %d (exp 23 10 5 1 1)\n",
           Used(), InCat(0), g_nMine,
           Logged("5 unlocked (23 of 30 slots used, tabs off): nuke, carpet bombing, BLU-82B/fuel-air bomb, napalm, heavy artillery"),
           Logged("8 left out (tabs off"));

    Fresh(1, 1);
    for (i = 0; i < 20; i++)
        RawEnt(0x50000000 + i, i < 6 ? 0 : i < 13 ? 1 : 2);
    Run();
    printf("RESULT TA_CAP: used %d mine %d tabs %d/%d/%d log %d %d (exp 26 6 8/8/10 1 1)\n",
           Used(), g_nMine, InCat(0), InCat(1), InCat(2),
           Logged("6 unlocked (26 of 30 slots used, tabs on)"), Logged("12 left out (slot limit"));

    /* the partner of a co-op mission */
    {
        DWORD hh[30], first;
        int cc[30], n = 0, r;
        Fresh(1, 1);
        for (i = 0; i < (int)(sizeof(k_mpUs) / sizeof(k_mpUs[0])); i++)
            MissionAdd(k_mpUs[i].hash, k_mpUs[i].cat);
        hh[0] = k_mpUs[0].hash; hh[1] = k_mpUs[5].hash; hh[2] = k_mpUs[9].hash;
        cc[0] = 0; cc[1] = 1; cc[2] = 1;
        for (i = 0; i < s_nDef && n < 2; i++)
            if (!Count(RD(f_defArr[i] + 4))) {
                hh[3 + n] = RD(f_defArr[i] + 4);
                cc[3 + n++] = 2;
            }
        s_adds = s_removes = 0;
        first = EntOf(hh[1]);
        r = Aids_MateSet((DWORD)f_p, hh, cc, 3 + n);
        printf("RESULT partner's aids: %d of %d, used %d adds %d removes %d kept %d tabs %d/%d/%d mode %d shown %d (exp 5 of 5, 5 2 15 1 1/2/2 2 0)\n",
               r, 3 + n, Used(), s_adds, s_removes, EntOf(hh[1]) == first, InCat(0), InCat(1), InCat(2), g_mateTabs, RDI(f_h + 0x44));
        W32(f_h + 0x44, 1);
        r = Aids_MateSet((DWORD)f_p, hh, cc, 3 + n);
        printf("RESULT the same again: %d adds %d removes %d shown %d (exp 5 2 15 1)\n", r, s_adds, s_removes, RDI(f_h + 0x44));
        hh[3] = 0x12345678; cc[0] = cc[1] = cc[2] = cc[3] = 0;
        r = Aids_MateSet((DWORD)f_p, hh, cc, 4);
        printf("RESULT one tab, one unknown: %d used %d cat0 %d mode %d shown %d (exp 3 3 3 1 0)\n", r, Used(), InCat(0), g_mateTabs, RDI(f_h + 0x44));
        r = Aids_MateSet((DWORD)f_p, hh, cc, 0);
        printf("RESULT none: %d used %d mode %d (exp 0 0 1)\n", r, Used(), g_mateTabs);
        Aids_MateEnd();
        printf("RESULT over: mode %d ready %d (exp 0 0)\n", g_mateTabs, Aids_MateReady());
    }

    printf("RESULT log lines fit the game's 512-byte log buffer: %d (exp 1)\n", s_longLine <= 498);
    return 0;
}
