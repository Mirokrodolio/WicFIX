/* Test harness */
#include "../wicfix.c"
#include <shlobj.h>
void Cheats_Install(void) { }

static int Same(const char *a, const char *b)
{
    HANDLE h1 = CreateFileA(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    HANDLE h2 = CreateFileA(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    static char x[16384], y[16384];
    DWORD n1 = 0, n2 = 0;
    if (h1 == INVALID_HANDLE_VALUE || h2 == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h1, x, sizeof(x), &n1, NULL); ReadFile(h2, y, sizeof(y), &n2, NULL);
    CloseHandle(h1); CloseHandle(h2);
    return n1 == n2 && n1 > 100 && !memcmp(x, y, n1);
}

/* 1 if the file exists and contains s */
static int FileHas(const char *path, const char *s)
{
    static char x[8192];
    DWORD n = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ReadFile(h, x, sizeof(x) - 1, &n, NULL);
    CloseHandle(h);
    x[n] = 0;
    return strstr(x, s) != NULL;
}

static void PrintEngineCfg(const char *what, const char *exp)
{
    printf("RESULT %s: MaxFps=%d SkipIntro=%d KeepMouseSpeed=%d ShowFps=%d NoClickToContinue=%d WarnNoLaa=%d "
           "ExtraSwitches='%s' (exp %s)\n", what, cfg.maxFps, cfg.skipIntro, cfg.keepMouseSpeed, cfg.showFps,
           cfg.noClickToContinue, cfg.warnNoLaa, g_extraSw, exp);
}

static int EngineTests(void)
{
    static const char *const maxIn[4] = { "5", "5000", "-3", "144" };
    char path[MAX_PATH], base[MAX_PATH], game[MAX_PATH], docs[MAX_PATH], buf[1100], user[400];
    LONGLONG next = 0, d[6];
    LARGE_INTEGER t0, t1, t;
    MEMORYSTATUSEX ms;
    int i, n, de;

    DeleteFileA(g_ini);
    ReadEngineOptions();
    PrintEngineCfg("no ini", "0 1 0 0 0 1 ''");
    for (de = 0; de < 2; de++) {
        g_de = de;
        DeleteFileA(g_ini);
        WriteDefaultIni();
        ReadEngineOptions();
        PrintEngineCfg(de ? "default wicfix_de.ini" : "default wicfix.ini", "0 1 0 0 0 1 ''");
    }
    g_de = 0;
    for (i = 0; i < 4; i++) {
        WritePrivateProfileStringA("WicFix", "MaxFps", maxIn[i], g_ini);
        ReadEngineOptions();
        printf("RESULT MaxFps=%s -> %d (exp %s)\n", maxIn[i], cfg.maxFps, i == 0 ? "30" : i == 1 ? "1000" : i == 2 ? "0" : "144");
    }
    WritePrivateProfileStringA("WicFix", "ExtraSwitches", "  -nointro   -dx10\t ", g_ini);
    ReadEngineOptions();
    printf("RESULT ExtraSwitches trimmed: '%s' (exp '-nointro   -dx10')\n", g_extraSw);
    DeleteFileA(g_ini);

    /* FPS pacing (period 1000 ticks) */
    d[0] = FpsPace(5000, 1000, &next);
    d[1] = FpsPace(5400, 1000, &next);
    d[2] = FpsPace(7300, 1000, &next);
    d[3] = FpsPace(7500, 1000, &next);
    d[4] = FpsPace(20000, 1000, &next);
    d[5] = FpsPace(20100, 1000, &next);
    printf("RESULT FpsPace deadlines %lld %lld %lld %lld %lld %lld next %lld (exp 0 6000 0 8000 0 21000 next 22000)\n",
           d[0], d[1], d[2], d[3], d[4], d[5], next);
    next = 0;
    FpsPace(0x7FFF0000, 1000, &next);
    d[0] = FpsPace(0x7FFF0000 + 1999, 1000, &next);
    d[1] = FpsPace(0x7FFF0000 + 3001, 1000, &next);   /* 1001 late: resync */
    printf("RESULT FpsPace one frame late %lld / more %lld next-now %lld (exp 0 0 1000)\n", d[0], d[1],
           next - (0x7FFF0000 + 3001));
    printf("RESULT FpsLimitFor off %d, 1/30 %d, 1/15 %d, setmaxfps 999 %d, 0.25 s %d, 0.0001 %d (exp 144 30 15 144 10 144)\n",
           FpsLimitFor(144, -1.0f), FpsLimitFor(144, 1.0f / 30), FpsLimitFor(144, 1.0f / 15), FpsLimitFor(144, 1.0f / 999),
           FpsLimitFor(144, 0.25f), FpsLimitFor(144, 0.0001f));
    printf("RESULT FpsLimitFor MaxFps 30 with game step 1/60: %d (exp 30)\n", FpsLimitFor(30, 1.0f / 60));

    /* real waiting: 100 frames at 100 fps = 99 waits of 10 ms */
    FpsInit();
    FpsSetLimit(100);
    QueryPerformanceCounter(&t0);
    for (i = 0; i < 100; i++) {
        LONGLONG due;
        QueryPerformanceCounter(&t);
        due = FpsPace(t.QuadPart, g_fpsPeriod, &g_fpsNext);
        if (due)
            FpsWaitUntil(due);
    }
    QueryPerformanceCounter(&t1);
    n = (int)((t1.QuadPart - t0.QuadPart) * 1000 / g_qpcFreq);
    printf("RESULT paced 100 frames at 100 fps (%s): 980..1100 ms %d (exp 1) [%d ms]\n",
           g_fpsTimer ? "high-resolution timer" : "Sleep(1)", n >= 980 && n <= 1100, n);

    MergeCmdLine(buf, sizeof(buf), "-nointro", "-dx10");
    printf("RESULT merge '%s'", buf);
    MergeCmdLine(buf, sizeof(buf), "", "-dx10");
    printf(" '%s'", buf);
    MergeCmdLine(buf, sizeof(buf), "-nointro", "");
    printf(" '%s' (exp '-nointro -dx10' '-dx10' '-nointro')\n", buf);
    for (i = 0; i < 300; i++)
        user[i] = (char)('a' + i % 26);
    user[0] = '-';
    user[300] = 0;
    n = MergeCmdLine(buf, sizeof(buf), "-nointro -showfps", user);
    printf("RESULT long line: length %d, first 255 start with ours %d, cut inside the user part %d (exp 318 1 1)\n", n,
           !strncmp(buf, "-nointro -showfps -bc", 21), buf[254] == user[254 - 18]);
    n = MergeCmdLine(buf, 32, "-nointro", "-dx10 -showfps -noclicktocontinue");
    printf("RESULT small buffer: '%s' %d (exp '-nointro -dx10 -showfps -noclic' 31)\n", buf, n);

    /* exe names */
    printf("RESULT game exe names %d%d%d%d %d%d%d%d (exp 1111 0000)\n", IsGameExeName("E:\\GOG\\WiC\\WIC.EXE"),
           IsGameExeName("C:\\x y\\wic_online.exe"), IsGameExeName("wic_ds.exe"), IsGameExeName("D:wic.exe"),
           IsGameExeName("C:\\x\\mywic.exe"), IsGameExeName("C:\\wic.exe\\GalaxyClient.exe"),
           IsGameExeName("C:\\x\\wic.exe.bak"), IsGameExeName(""));

    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);
    g_host = HOST_WIC;
    cfg.warnNoLaa = 1;
    CheckLaa();
    printf("RESULT LAA flag %d, limit %u MB, hint %d", (Nt(g_base)->FileHeader.Characteristics & 0x20) != 0,
           (DWORD)(ms.ullTotalVirtual >> 20), g_noLaa);
    cfg.warnNoLaa = 0;
    CheckLaa();
    printf(", WarnNoLaa=0 hint %d", g_noLaa);
    cfg.warnNoLaa = 1;
    g_host = HOST_WIC_ONLINE;
    CheckLaa();
    printf(", wic_online hint %d (exp 0 2047 1 0 0)\n", g_noLaa);
    g_host = HOST_NONE;

    _snprintf(base, MAX_PATH, "%slogtest", g_dir);
    _snprintf(game, MAX_PATH, "%s\\game\\", base);
    _snprintf(docs, MAX_PATH, "%s\\prof\\Documents\\World in Conflict", base);
    CreateDirectoryA(base, NULL);
    CreateDirectoryA(game, NULL);
    _snprintf(path, MAX_PATH, "%s\\prof", base); CreateDirectoryA(path, NULL);
    SetEnvironmentVariableA("USERPROFILE", path);
    SetEnvironmentVariableA("OneDrive", NULL);
    _snprintf(path, MAX_PATH, "%s\\prof\\Documents", base); CreateDirectoryA(path, NULL);
    CreateDirectoryA(docs, NULL);
    lstrcpynA(g_dir, game, MAX_PATH);
    cfg.log = 1;

    g_log = INVALID_HANDLE_VALUE;
    OpenLog();
    Log("hello");
    if (g_log != INVALID_HANDLE_VALUE) CloseHandle(g_log);
    _snprintf(path, MAX_PATH, "%swicfix.log", game);
    printf("RESULT writable game folder: log there %d, same dir %d, fallback note %d (exp 1 1 0)\n",
           FileHas(path, "hello"), !strcmp(g_logDir, g_dir), FileHas(path, "Log file:"));

    SetFileAttributesA(path, FILE_ATTRIBUTE_READONLY);
    g_log = INVALID_HANDLE_VALUE;
    OpenLog();
    Log("hello2");
    if (g_log != INVALID_HANDLE_VALUE) CloseHandle(g_log);
    lstrcpynA(buf, docs, MAX_PATH);
    lstrcatA(buf, "\\wicfix.log");
    printf("RESULT read-only game folder: log in Documents %d, first line names it %d, error 5 %d, log dir %d (exp 1 1 1 1)\n",
           FileHas(buf, "hello2"), FileHas(buf, "Log file: ") && FileHas(buf, "World in Conflict\\wicfix.log (wicfix.log in the game folder"),
           FileHas(buf, "error 5)"), !_strnicmp(g_logDir, docs, lstrlenA(docs)));
    DeleteFileA(buf);
    RemoveDirectoryA(docs);
    g_log = INVALID_HANDLE_VALUE;
    OpenLog();
    printf("RESULT no Documents\\World in Conflict: log %d, folder created %d (exp 0 0)\n",
           g_log != INVALID_HANDLE_VALUE, IsDir(docs));
    if (g_log != INVALID_HANDLE_VALUE) CloseHandle(g_log);

    /* unsupported exe */
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
    g_log = INVALID_HANDLE_VALUE;
    ReportUnsupportedExe("C:\\Games\\World in Conflict\\GalaxyClient.exe");
    printf("RESULT unsupported: other program log %d", g_log != INVALID_HANDLE_VALUE);
    ReportUnsupportedExe("C:\\Games\\World in Conflict\\WIC.exe");
    if (g_log != INVALID_HANDLE_VALUE) CloseHandle(g_log);
    _snprintf(buf, sizeof(buf), "WicFix " WICFIX_VER ": unsupported game exe (TimeDateStamp %08X, EP %X, SizeOfImage %X) - WicFix "
              "inactive, please report", Nt(g_base)->FileHeader.TimeDateStamp,
              Nt(g_base)->OptionalHeader.AddressOfEntryPoint, Nt(g_base)->OptionalHeader.SizeOfImage);
    printf(", wic.exe log line %d (exp 0 1)\n", FileHas(path, buf));

    DeleteFileA(path);
    RemoveDirectoryA(game);
    _snprintf(path, MAX_PATH, "%s\\prof\\Documents", base); RemoveDirectoryA(path);
    _snprintf(path, MAX_PATH, "%s\\prof", base); RemoveDirectoryA(path);
    RemoveDirectoryA(base);
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    return 0;
}

int main(int argc, char **argv)
{
    char buf[MAX_PATH];
    InitializeCriticalSection(&g_cs);
    g_t0 = GetTickCount();
    g_log = GetStdHandle(STD_OUTPUT_HANDLE);
    g_base = (BYTE *)GetModuleHandleA(NULL);
    g_self = GetModuleHandleA(NULL);
    GetCurrentDirectoryA(MAX_PATH, g_dir);
    lstrcatA(g_dir, "\\");
    _snprintf(g_ini, MAX_PATH, "%stest.ini", g_dir);
    if (argc >= 3 && !strcmp(argv[1], "docs")) {
        WritePrivateProfileStringA("WicFix", "DocumentsFolder", argv[2], g_ini);
        SetupDocumentsFolder();
        buf[0] = 0; SHGetFolderPathA(NULL, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, NULL, 0, buf);
        printf("RESULT personal = '%s'\n", buf);
        buf[0] = 0; SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, buf);
        printf("RESULT localappdata = '%s'\n", buf);
        return 0;
    }
    if (argc >= 4 && !strcmp(argv[1], "ini")) {
        g_de = atoi(argv[2]);
        DeleteFileA(g_ini);
        WriteDefaultIni();
        printf("RESULT ini(de=%d) identical to %s: %s\n", g_de, argv[3], Same(g_ini, argv[3]) ? "YES" : "NO");
        WriteDefaultIni();   /* must not overwrite */
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "lang")) {
        DeleteFileA(g_ini);
        if (argc >= 4)
            WritePrivateProfileStringA("WicFix", "Language", argv[3], g_ini);
        _snprintf(g_dir, MAX_PATH, "%s\\", argv[2]);
        ReadLanguage();
        printf("RESULT lang %s [%s] = %s (%s)\n", argv[2], argc >= 4 ? argv[3] : "auto",
               g_de ? "German" : "English", g_langFrom);
        return 0;
    }
    if (argc >= 2 && !strcmp(argv[1], "engine"))      /* 1.8 engine options */
        return EngineTests();
    printf("usage\n");
    return 1;
}
