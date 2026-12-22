/* second half of settingstest.c: code hooks, view distances, "help allies", main() */

/* view distances on fake memory */
#pragma warning(disable: 4731)
static DWORD s_arg;
static int s_loads, s_relods, s_shadows;
static float s_mapScale;
static void __stdcall FakeLoad(DWORD world)
{
    int i;
    s_arg = world;
    s_loads++;
    for (i = 0; i < NLOD; i++)
        RDF(k_lod[i].va) = (float)(i + 1) * s_mapScale;
    RDF(VA_WIRES) = RDF(0x00E0168C);
}
static void __stdcall FakeRelod(DWORD world)
{
    s_arg = world;
    s_relods++;
    RDF(VA_WIRES) = RDF(0x00E0168C);
}
static void __stdcall FakeShadow(DWORD world)
{
    s_arg = world;
    s_shadows++;
    if (RDB(VA_SHNEW)) {
        RDF(VA_SHSMALL) = 17.0f;
        RDF(VA_SHLARGE) = 14.0f;
        RDB(VA_SHNEW) = 0;
    }
}
static void Jmp(DWORD at, void *to)
{
    RDB(at) = 0xE9;
    RD(at + 1) = (DWORD)to - (at + 5);
}
static DWORD s_regs;                    /* 1 = ebx/esi/edi/ebp survived the call */
static void CallSite(DWORD at, DWORD world)
{
    static DWORD s_at, s_world;
    s_at = at;
    s_world = world;
    s_regs = 0;
    __asm {
        push ebx
        push esi
        push edi
        push ebp
        mov ebp, s_world
        mov ebx, 0x11111111
        mov esi, 0x22222222
        mov edi, 0x33333333
        call dword ptr [s_at]
        cmp ebx, 0x11111111
        jne bad
        cmp esi, 0x22222222
        jne bad
        cmp edi, 0x33333333
        jne bad
        cmp ebp, s_world
        jne bad
        mov s_regs, 1
    bad:
        pop ebp
        pop edi
        pop esi
        pop ebx
    }
}
static void RenderFrame(void)
{
    if (RDB(VA_RESHADOW) || RDB(VA_SHNEW))
        CallSite(0x00B2B173, (DWORD)f_world);
    if (RDB(VA_RELOD))
        CallSite(0x00B2B182, (DWORD)f_world);
}
static void Frames(int n, int inMission)
{
    while (n--) {
        Settings_Frame(inMission);
        RenderFrame();
    }
}
static void LoadMap(float scale)
{
    InterlockedIncrement((LONG *)0x00EA9E30);
    s_mapScale = scale;
    RDF(VA_FAR) = 2500.0f;
    RDB(VA_SHNEW) = 1;
    CallSite(0x00B25800, (DWORD)f_world);
    InterlockedDecrement((LONG *)0x00EA9E30);
}
static int Near(float a, float b) { return a > b * 0.9999f && a < b * 1.0001f; }

static void TestGfx(void)
{
    static DWORD list[4], arr[2];
    static BYTE layer[2][0x200];
    const DWORD l0 = (DWORD)layer[0] + 0x174, l1 = (DWORD)layer[1] + 0x174;
    int i;
    list[0] = 2;
    list[3] = (DWORD)arr;
    for (i = 0; i < 2; i++) {
        arr[i] = (DWORD)layer[i];
        RDF(layer[i] + 0x14C) = 46.0f;
    }
    RDF(l0) = 120.0f;
    RDF(l1) = 240.0f;
    RD(VA_GRASS) = (DWORD)list;

    /* everything at 100 % */
    LoadMap(1.0f);
    CHECK(s_loads == 1 && s_arg == (DWORD)f_world && s_regs, "load hook: argument and registers");
    Frames(5, 1);
    CHECK(RDF(0x00E015D8) == 1.0f && s_relods == 0 && s_shadows == 1 && RDF(VA_FAR) == 2500.0f && RDF(l1) == 240.0f,
          "original: relods %d shadows %d", s_relods, s_shadows);

    Act(S_PRESET, UO_SET, 2);
    CHECK(Cfg_GetInt("ViewObjects", 0) == 200 && Cfg_GetInt("ViewHorizon", 0) == 150, "preset in the ini");
    CHECK(!wcscmp(GetRow(PG_GFX, S_PRESET)->value, L"Viel") && !wcscmp(GetRow(PG_GFX, S_FAR)->value, L"1,5x"), "texts");
    Frames(6, 1);
    CHECK(Near(RDF(0x00E015D8), 2.0f) && s_relods == 1 && s_shadows == 2 && s_regs, "2x: %f relods %d shadows %d",
          RDF(0x00E015D8), s_relods, s_shadows);
    for (i = 0; i < NLOD; i++)
        CHECK(Near(RDF(k_lod[i].va), 2.0f * (i + 1)), "value %08lX", k_lod[i].va);
    CHECK(Near(RDF(VA_SHSMALL), 34.0f) && Near(RDF(VA_SHLARGE), 28.0f), "shadows 2x");
    CHECK(Near(RDF(VA_FAR), 3750.0f) && Near(RDF(l0), 240.0f) && Near(RDF(l1), 480.0f), "horizon, grass");
    CHECK(!RDB(VA_RELOD) && !RDB(VA_RESHADOW), "flags cleared");

    LoadMap(10.0f);
    RDF(l0) = 240.0f;
    RDF(l1) = 100.0f;
    CHECK(Near(RDF(0x00E015D8), 20.0f) && Near(RDF(VA_WIRES), RDF(0x00E0168C)), "multiplied before the models are made");
    Frames(6, 1);
    CHECK(Near(RDF(0x00E015D8), 20.0f) && Near(RDF(VA_FAR), 3750.0f) && Near(RDF(VA_SHSMALL), 34.0f), "second map");
    CHECK(Near(RDF(l0), 480.0f) && Near(RDF(l1), 200.0f), "grass of the second map");

    RDF(VA_FAR) = 3500.0f;
    Settings_Frame(1);
    CHECK(Near(RDF(VA_FAR), 5250.0f), "far plane of the map");
    f_world[0x2CC] = 1;
    RDF(VA_FAR) = 4000.0f;
    Settings_Frame(1);
    CHECK(RDF(VA_FAR) == 4000.0f, "special view");
    f_world[0x2CC] = 0;
    RDF(VA_FAR) = 5250.0f;
    Settings_Frame(1);
    CHECK(Near(RDF(VA_FAR), 5250.0f), "special view over: no doubling");

    /* internet game: all original, then back */
    RD(G_MASSGATE) = 1;
    Frames(6, 0);
    CHECK(Near(RDF(0x00E015D8), 10.0f) && Near(RDF(VA_FAR), 3500.0f) && Near(RDF(VA_SHSMALL), 17.0f) && Near(RDF(l1), 100.0f),
          "internet game original");
    RD(G_MASSGATE) = 0;
    Frames(6, 0);
    CHECK(Near(RDF(0x00E015D8), 20.0f) && Near(RDF(VA_SHSMALL), 34.0f), "back after the internet game");

    Act(S_UNIT, UO_STEP, 1);
    CHECK(g_mul[GR_UNIT] == 300 && !wcscmp(GetRow(PG_GFX, S_PRESET)->value, L"gemischt") &&
          GetRow(PG_GFX, S_PRESET)->pos == 2, "own mix");
    Act(S_PRESET, UO_STEP, -1);
    CHECK(g_mul[GR_UNIT] == 200, "step down from a mix: to the preset below");
    Act(S_PRESET, UO_SET, 0);
    Frames(6, 1);
    CHECK(RDF(0x00E015D8) == 10.0f && RDF(VA_FAR) == 3500.0f && RDF(VA_SHSMALL) == 17.0f && RDF(l0) == 240.0f, "original again");

    InterlockedIncrement((LONG *)0x00EA9E30);
    Act(S_FAR, UO_SET, 3);
    Settings_Frame(0);
    CHECK(RDF(VA_FAR) == 3500.0f, "hands off while loading");
    InterlockedDecrement((LONG *)0x00EA9E30);
    Act(S_FAR, UO_SET, 0);

    RD(VA_GRASS) = 0x10;
    Settings_Frame(1);
    CHECK(g_gfxErr && (GetRow(PG_GFX, S_OBJ)->flags & URF_NA) && (GetRow(PG_GFX, S_FAR)->flags & URF_NA), "bad pointer: rows grey");
}

static void TestHelp(void)
{
    char p[MAX_PATH];
    s_game = 0x1234;
    s_pyReady = 1;
    s_pyRuns = 0;
    Settings_MissionStarted();
    Settings_Frame(1);
    CHECK(s_pyRuns == 1 && strstr(s_pySrc, "_wf_help(1)\n"), "patch at the mission start (%d)", s_pyRuns);
    Act(S_HELP, UO_RUN, 0);
    CHECK(s_pyRuns == 2 && strstr(s_pySrc, "_wf_help(0)\n") && Cfg_GetInt("HelpAllies", 1) == 0, "off at once");
    Act(S_HELP, UO_RUN, 0);
    s_custom = 1;
    s_pyRuns = 0;
    Settings_MissionStarted();
    Settings_Frame(1);
    CHECK(s_pyRuns == 0, "never in custom missions");
    s_custom = 0;
    f_player[0x11418] = 1;
    Settings_MissionStarted();
    Settings_Frame(1);
    CHECK(s_pyRuns == 0, "never in multiplayer");
    f_player[0x11418] = 0;
    s_game = 0x5678;
    Settings_Frame(1);
    CHECK(s_pyRuns == 1, "loaded save");
    sprintf(p, "%shelp_src.py", s_dir);
    PutFile(p, s_pySrc);
}

/* code hooks of wicfix.c */
static int s_gauge;
static int __stdcall FakeGauge(void) { return s_gauge; }
static int Brief(void)                  /* 1 = button shown, 2 = not shown */
{
    int r;
    __asm {
        push ebx
        push esi
        push edi
        mov edx, FakeGauge
        mov eax, 0x00B550F2
        call eax
        mov r, eax
        pop edi
        pop esi
        pop ebx
    }
    return r;
}
static void Put(DWORD va, const char *hex)
{
    unsigned v;
    while (sscanf(hex, "%2x", &v) == 1) {
        RDB(va++) = (BYTE)v;
        if (!hex[2])
            break;
        hex += 3;
    }
}
static void FakeCode(void)
{
    static const DWORD k_pg[] = { 0x00B16000, 0x00B17000, 0x00B19000, 0x00B25000, 0x00B2B000, 0x00B2E000, 0x00B2F000, 0x00B31000,
                                  0x00B32000, 0x00B35000, 0x00B55000 };
    DWORD old;
    int i;
    for (i = 0; i < (int)(sizeof(k_pg) / 4); i++)
        VirtualProtect((void *)k_pg[i], 0x1000, PAGE_EXECUTE_READWRITE, &old);
    Put(0x00B25800, "55 E8 8A 3B FF FF C3");                  /* push ebp / call / ret */
    Put(0x00B2B173, "55 E8 77 CE FE FF C3");
    Put(0x00B2B182, "55 E8 88 B9 FE FF C3");
    Jmp(0x00B19390, (void *)FakeLoad);
    Jmp(0x00B16B10, (void *)FakeRelod);
    Jmp(0x00B17FF0, (void *)FakeShadow);
    Put(0x00B550F2, "FF D2 85 C0 75 0C B8 01 00 00 00 C3");   /* 0xB550F8 (show): return 1 */
    Put(0x00B55104, "B8 02 00 00 00 C3");
    Put(0x00B31C76, "74 05");
    Put(0x00B2E101, "8B 0D B4 4F E1 00");
    Put(0x00B32AC0, "A1 64 E6 E1 00 C3");                     /* the game's function: returns [0xE1E664] */
    Put(0x00B2F2CC, "6A 00 E8 6D 66 00 00 C3");               /* push app / call EX_App::Update / ret */
    Put(0x00B35940, "B0 01 C2 04 00");
}
static DWORD RunFrames(int n)           /* ms for n rounds of the main loop's call */
{
    DWORD t = GetTickCount();
    while (n--)
        ((void(__cdecl *)(void))0x00B2F2CC)();
    return GetTickCount() - t;
}

static void TestHooks(void)
{
    char msg[64] = "";
    DWORD t;
    int r;
    s_gauge = 0;
    CHECK(Brief() == 1, "no voice-over: button as in the game");
    s_gauge = 1;
    Wf_Set(WL_BRIEF, WBR_WAIT);
    CHECK(Brief() == 1, "wait: button shown");
    f_player[0x11418] = 1;
    CHECK(Brief() == 2, "multiplayer: as in the game");
    f_player[0x11418] = 0;
    RD(G_MASSGATE) = 1;
    CHECK(Brief() == 2, "internet: as in the game");
    RD(G_MASSGATE) = 0;
    Wf_Set(WL_BRIEF, WBR_ORIGINAL);
    CHECK(Brief() == 2, "original: starts by itself");
    Wf_Set(WL_BRIEF, WBR_WAIT);
    RD(0x00E1E664) = 0x77;
    r = ((int(__cdecl *)(char *))0x00B32AC0)(msg);
    CHECK((r & 0xFF) == 1 && strstr(msg, "WicFix"), "Alt+Enter blocked: %d '%s'", r, msg);
    Wf_Set(WL_ALTENTER, 0);
    msg[0] = 0;
    r = ((int(__cdecl *)(char *))0x00B32AC0)(msg);
    CHECK(r == 0x77 && !msg[0], "Alt+Enter allowed: the game's own function, %X", r);
    Wf_Set(WL_ALTENTER, 1);
    Wf_Set(WL_MAXFPS, 0);
    t = RunFrames(2000);
    CHECK(t < 100, "no limit: %lu ms for 2000 frames", t);
    Wf_Set(WL_MAXFPS, 100);
    t = RunFrames(50);
    CHECK(t > 440 && t < 600, "limit 100: %lu ms for 50 frames (exp about 490)", t);
    Wf_Set(WL_MAXFPS, 0);
}

int main(void)
{
    DWORD lo = (DWORD)g_space, hi = lo + sizeof(g_space);
    if (lo > 0x00B16000 || hi < 0x00EA9E40) {
        printf("FAIL fake memory %08lX-%08lX (link with /BASE:0x300000)\n", lo, hi);
        return 1;
    }
    InitializeCriticalSection(&g_cs);
    g_t0 = GetTickCount();
    g_host = HOST_WIC;
    g_base = (BYTE *)GetModuleHandleA(NULL);
    GetFullPathNameA("settingstest_dir", MAX_PATH, s_dir, NULL);
    CreateDirectoryA(s_dir, NULL);
    lstrcatA(s_dir, "\\");
    CountFiles("*.*", 1);
    CountFiles(WF_OLDLOGS "\\*.*", 1);
    lstrcpyA(g_dir, s_dir);
    sprintf(g_ini, "%swicfix.ini", s_dir);

    RD(G_WORLD) = (DWORD)f_world;
    RD(G_PLAYER) = (DWORD)f_player;
    RD(f_player + 8) = (DWORD)f_info;
    RD(f_info + 0x234) = 2;
    RD(f_world + 0x40) = (DWORD)f_terr;
    RD(G_RENDERER) = (DWORD)f_rend;
    RD(f_rend + 0x14) = 3840;
    RD(f_rend + 0x18) = 2160;
    RD(G_RENDTYPE) = 2;

    TestIni();
    TestRotation();
    FakeCode();
    cfg.waitForClick = cfg.blockAltEnter = 1;
    InstallSwitches();
    InstallFpsLimiter();
    {
        static const BYTE e1[] = { 0xA1, 0x64, 0xE6, 0xE1, 0x00 }, e2[] = { 0xFF, 0xD2, 0x85, 0xC0, 0x75, 0x0C };
        g_blockAltEnter = g_briefWait = 1;
        g_altEnterHooked = PatchJmp(0x00B32AC0, (void *)SwitchFsStub, e1, sizeof(e1), "alt+enter");
        g_briefHooked = PatchJmp(0x00B550F2, (void *)hk_BriefButton, e2, sizeof(e2), "briefing");
    }
    PutFile(g_ini, "[WicFix]\r\n");
    Settings_Install();
    CHECK(g_gfxOk && g_shOk && g_help && s_pg[PG_INFO] && s_pg[PG_GFX] && g_skipped == 0, "install: %d skipped", g_skipped);
    TestHooks();
    TestReport();
    TestRows();
    TestHelp();
    TestGfx();
    if (g_log != INVALID_HANDLE_VALUE)
        CloseHandle(g_log);
    g_log = INVALID_HANDLE_VALUE;
    printf("settingstest: %d checks, %d failed\n", s_n, s_bad);
    return s_bad != 0;
}
