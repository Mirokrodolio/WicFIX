/* settings.c + the 2.0 parts of wicfix.c without the game */
#include "../wicfix.c"
#include "../settings.c"

static int s_bad, s_n;
#define CHECK(c, ...) do { s_n++; if (!(c)) { s_bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static BYTE g_space[0xBF0000];
static BYTE f_world[0x1000], f_player[0x12000], f_info[0x3000], f_rend[0x100], f_terr[0x600];

static const UiPage *s_pg[PG_COUNT];
static int s_dirty, s_toasts, s_custom, s_pyReady, s_pyRuns;
static wchar_t s_toast[200];
static char s_pySrc[4096];
static DWORD s_game;
void Cheats_Install(void) { }
void Menu_AddPage(const UiPage *pg) { s_pg[pg->id] = pg; }
void Menu_SetDirty(void) { s_dirty++; }
static int s_fpsShown;
void Menu_ShowFps(int on) { s_fpsShown = on; }
void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...)
{
    va_list ap;
    (void)ms; (void)warn;
    va_start(ap, fmt);
    _vsnwprintf(s_toast, 199, fmt, ap);
    va_end(ap);
    s_toasts++;
}
DWORD Cheat_SpGame(void) { return s_game; }
DWORD Cheat_Player(void) { return s_game ? RD(G_PLAYER) : 0; }
int Py_Ready(void) { return s_pyReady; }
int Py_Exec(const char *src, const char *what, char *err, int cap)
{
    (void)what; (void)cap;
    err[0] = 0;
    s_pyRuns++;
    lstrcpynA(s_pySrc, src, sizeof(s_pySrc));
    return 1;
}
int Py_EvalInt(const char *expr, int def) { (void)expr; (void)def; return 2; }
int Map_IsCustom(void) { return s_custom; }
int Map_Current(char *folder, int cap) { lstrcpynA(folder, "russia2", cap); return 1; }

/* files */
static char s_dir[MAX_PATH];
static void PutFile(const char *path, const char *text)
{
    DWORD n;
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(h, text, (DWORD)strlen(text), &n, NULL);
    CloseHandle(h);
}
static char *GetFile(const char *path)
{
    static char b[400000];
    DWORD n = 0;
    HANDLE h = CreateFileA(path, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL);
    b[0] = 0;
    if (h == INVALID_HANDLE_VALUE)
        return b;
    if (!ReadFile(h, b, sizeof(b) - 1, &n, NULL))
        n = 0;
    b[n] = 0;
    CloseHandle(h);
    return b;
}
static int CountFiles(const char *mask, int del)
{
    char p[MAX_PATH], q[MAX_PATH], *s;
    WIN32_FIND_DATAA fd;
    HANDLE f;
    int n = 0;
    sprintf(p, "%s%s", s_dir, mask);
    f = FindFirstFileA(p, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    do
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            n++;
            if (del) {
                lstrcpyA(q, p);
                s = strrchr(q, '\\');
                lstrcpyA(s + 1, fd.cFileName);
                DeleteFileA(q);
            }
        }
    while (FindNextFileA(f, &fd));
    FindClose(f);
    return n;
}

static UiRow s_rows[UI_MAXROWS];
static UiRow *GetRow(int page, int id)
{
    int i, n = s_pg[page]->rows(s_rows, UI_MAXROWS);
    for (i = 0; i < n; i++)
        if (s_rows[i].id == id)
            return &s_rows[i];
    return NULL;
}

static void TestIni(void)
{
    static const char k[] = "; head\r\n[WicFix]\r\n; limit\r\nMaxFps=0\r\n\r\n; click\r\nNoClickToContinue=0\r\n\r\n[Cheats]\r\n; c\r\nMaxFps=7\r\n";
    char *t;
    PutFile(g_ini, k);
    Cfg_SetInt("MaxFps", 144);
    Cfg_SetInt("ViewObjects", 150);
    Cfg_SetStr("Language", "de");
    t = GetFile(g_ini);
    CHECK(strstr(t, "; limit\r\nMaxFps=144\r\n\r\n; click\r\nNoClickToContinue=0\r\n"), "comments lost:\n%s", t);
    CHECK(strstr(t, "[Cheats]\r\n; c\r\nMaxFps=7"), "other section changed");
    CHECK(strstr(t, "ViewObjects=150") && strstr(t, "ViewObjects=150") < strstr(t, "[Cheats]"), "new key not in [WicFix]");
    CHECK(Cfg_GetInt("ViewObjects", 1) == 150 && Cfg_GetInt("Nope", 42) == 42 && Wf_IniWritable(), "read back");
    SetFileAttributesA(g_ini, FILE_ATTRIBUTE_READONLY);
    Cfg_SetInt("MaxFps", 60);
    CHECK(!Wf_IniWritable(), "read-only ini not noticed");
    SetFileAttributesA(g_ini, FILE_ATTRIBUTE_NORMAL);
    Cfg_SetInt("MaxFps", 0);
    CHECK(Wf_IniWritable(), "ini writable again");
}

static void TestRotation(void)
{
    char p[MAX_PATH], q[MAX_PATH];
    SYSTEMTIME st = { 2026, 12, 0, 1, 10, 0, 0, 0 };
    FILETIME lt, ft;
    HANDLE h;
    int i;
    CHECK(Wf_IsOldLog("wicfix_2026-12-20_15-30-12.log", "wicfix"), "name 1");
    CHECK(Wf_IsOldLog("wicfix_2026-12-20_15-30-12_3.LOG", "wicfix"), "name 2");
    CHECK(!Wf_IsOldLog("wicfix.log", "wicfix") && !Wf_IsOldLog("wicfix_old.log", "wicfix") &&
          !Wf_IsOldLog("wicfix_2026-12-20_15-30-12.txt", "wicfix") && !Wf_IsOldLog("wicfix_2026-12-20_15-30-12.log.bak", "wicfix") &&
          !Wf_IsOldLog("wicdebug_2026-12-20_15-30-12.log", "wicfix"), "foreign names");
    cfg.log = 1;
    cfg.keepLogs = 3;
    sprintf(p, "%swicfix.log", g_dir);
    for (i = 0; i < 6; i++) {
        g_log = INVALID_HANDLE_VALUE;
        OpenLog();
        Log("session %d", i);
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
        st.wMinute = (WORD)(i == 5 ? 4 : i);
        SystemTimeToFileTime(&st, &lt);
        LocalFileTimeToFileTime(&lt, &ft);
        h = CreateFileA(p, FILE_WRITE_ATTRIBUTES, 7, NULL, OPEN_EXISTING, 0, NULL);
        SetFileTime(h, NULL, NULL, &ft);
        CloseHandle(h);
    }
    CHECK(CountFiles(WF_OLDLOGS "\\*.*", 0) == 3, "3 of 5 old logs kept, found %d", CountFiles(WF_OLDLOGS "\\*.*", 0));
    sprintf(q, "%s" WF_OLDLOGS "\\wicfix_2026-12-01_10-04-00.log", g_dir);
    CHECK(strstr(GetFile(q), "session 4") != NULL, "newest old log is session 4");
    CHECK(strstr(GetFile(p), "session 5") != NULL && !strstr(GetFile(p), "session 4"), "current log is session 5");
    OpenLog();
    CloseHandle(g_log);
    g_log = INVALID_HANDLE_VALUE;
    sprintf(q, "%s" WF_OLDLOGS "\\wicfix_2026-12-01_10-04-00_2.log", g_dir);
    CHECK(strstr(GetFile(q), "session 5") != NULL, "same second: _2");
    sprintf(q, "%s" WF_OLDLOGS "\\meins.log", g_dir);
    PutFile(q, "x");
    cfg.keepLogs = 0;
    OpenLog();
    CloseHandle(g_log);
    g_log = INVALID_HANDLE_VALUE;
    CHECK(CountFiles(WF_OLDLOGS "\\*.*", 0) == 1, "keep none: only the foreign file is left (%d)", CountFiles(WF_OLDLOGS "\\*.*", 0));
    DeleteFileA(q);
    {
        HANDLE first;
        int old;
        cfg.keepLogs = 5;
        OpenLog();
        Log("first copy");
        first = g_log;
        old = CountFiles(WF_OLDLOGS "\\*.*", 0);
        g_log = INVALID_HANDLE_VALUE;
        OpenLog();
        Log("second copy");
        OpenDebugLog();
        sprintf(q, "%swicfix2.log", g_dir);
        CHECK(g_second && strstr(GetFile(q), "second copy") && !strstr(GetFile(q), "first copy"), "second copy: wicfix2.log");
        CHECK(strstr(GetFile(p), "first copy") && !strstr(GetFile(p), "second copy"), "second copy: first log untouched");
        CHECK(CountFiles(WF_OLDLOGS "\\*.*", 0) == old, "second copy: old logs untouched");
        CloseHandle(g_log);
        CloseHandle(first);
        DeleteFileA(q);
        sprintf(q, "%swicdebug2.log", g_dir);
        CHECK(g_dbg != INVALID_HANDLE_VALUE && GetFileAttributesA(q) != INVALID_FILE_ATTRIBUTES, "second copy: wicdebug2.log");
        CloseHandle(g_dbg);
        g_dbg = g_log = INVALID_HANDLE_VALUE;
        DeleteFileA(q);
        DeleteFileA(p);
        g_second = 0;
    }
    cfg.keepLogs = 5;
    OpenLog();
    Log("before");
    Wf_Set(WL_LOG, 0);
    Log("hidden");
    CHECK(g_log == INVALID_HANDLE_VALUE && !Wf_Get(WL_LOG), "log closed");
    Wf_Set(WL_LOG, 1);
    Log("after");
    CHECK(strstr(GetFile(p), "before") && strstr(GetFile(p), "after") && !strstr(GetFile(p), "hidden"), "log off/on");
}

static void Scrub(const char *in, const char *exp)
{
    Buf b = { 0 };
    ScrubAdd(&b, in, strlen(in));
    CHECK(b.p && !strcmp(b.p, exp), "scrub '%s'\n   -> '%s'\n  exp '%s'", in, b.p ? b.p : "", exp);
    BufFree(&b);
}

static void MakeDirs(const char *base, int make)
{
    static const char *const k[] = { "Users", "Users\\Geheimname", "Users\\Geheimname\\Documents",
                                     "Users\\Geheimname\\Documents\\World in Conflict",
                                     "Users\\Geheimname\\Documents\\World in Conflict\\Debug" };
    char p[MAX_PATH];
    int i;
    for (i = 0; i < 5; i++) {
        sprintf(p, "%s%s", base, k[make ? i : 4 - i]);
        if (make)
            CreateDirectoryA(p, NULL);
        else
            RemoveDirectoryA(p);
    }
}

static void TestReport(void)
{
    char path[MAX_PATH], prof[MAX_PATH], b[2000], *t, hex[33];
    Md5 m;
    Md5Init(&m);
    Md5Add(&m, (const BYTE *)"abc", 3);
    Md5End(&m, hex);
    CHECK(!strcmp(hex, "900150983cd24fb0d6963f7d28e17f72"), "md5 abc %s", hex);
    Md5Init(&m);
    Md5Add(&m, (const BYTE *)"12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80);
    Md5End(&m, hex);
    CHECK(!strcmp(hex, "57edf4a22be3c955ac49da2e2107b67a"), "md5 80 digits %s", hex);

    g_de = 1;
    SetEnvironmentVariableA("USERPROFILE", "C:\\Users\\M\xFC" "ller");
    SetEnvironmentVariableA("USERNAME", "Jochen");
    SetEnvironmentVariableA("COMPUTERNAME", "BUERO-7");
    FindSecrets();
    Scrub("Log file: C:\\Users\\M\xFC" "ller\\Documents\\World in Conflict\\wicfix.log",
          "Log file: <Benutzer>\\Documents\\World in Conflict\\wicfix.log");
    Scrub("c:/users/m\xFC" "ller/x \"C:\\USERS\\M\xFC" "ller\"", "<Benutzer>/x \"<Benutzer>\"");
    Scrub("utf8 C:\\Users\\M\xC3\xBC" "ller\\a", "utf8 <Benutzer>\\a");
    Scrub("D:\\Users\\Anna\\Spiele und C:\\Users\\Public\\x", "D:\\Users\\<Benutzer>\\Spiele und C:\\Users\\Public\\x");
    Scrub("Z:\\home\\anna\\wic /home/anna/wic", "Z:\\home\\<Benutzer>\\wic /home/<Benutzer>/wic");
    Scrub("jochen JOCHEN Jochens XJochen Jochen.", "<Benutzer> <Benutzer> Jochens XJochen <Benutzer>.");
    Scrub("C:\\Users\\M\xFC" "llerin\\a", "C:\\Users\\<Benutzer>\\a");
    Scrub("E:\\OneDrive - Firma GmbH\\Spiel on BUERO-7", "E:\\OneDrive - <...>\\Spiel on <PC>");
    Scrub("nothing here", "nothing here");
    Scrub("Lobby: partner connected from 192.168.1.20", "Lobby: partner connected from <Adresse>");
    Scrub("HostAddress=10.0.0.7\r\n", "HostAddress=<Adresse>\r\n");
    Scrub("World in Conflict 1.0.1.1 on 127.0.0.1, driver 31.0.15.5186, WicFix 2.2.0, 1.2.3.4.5", "World in Conflict 1.0.1.1 on 127.0.0.1, driver 31.0.15.5186, WicFix 2.2.0, 1.2.3.4.5");
    Scrub("Client ('Miau') accepted on slot '7'.", "Client ('<Spieler>') accepted on slot '7'.");

    MakeDirs(s_dir, 1);
    sprintf(prof, "%sUsers\\Geheimname", s_dir);
    sprintf(b, "%s\\Documents\\World in Conflict\\Debug\\boom.txt", prof);
    PutFile(b, "Access violation\r\nMinidump: C:\\Users\\Geheimname\\Documents\\x.dmp\r\n");
    SetEnvironmentVariableA("USERPROFILE", prof);
    SetEnvironmentVariableA("USERNAME", "Geheimname");
    sprintf(b, "[WicFix]\r\nDocumentsFolder=%s\\Spiele\r\n", prof);
    PutFile(g_ini, b);
    Log("path %s\\a and Geheimname", prof);
    sprintf(b, "%s" WF_OLDLOGS, s_dir);
    CreateDirectoryA(b, NULL);
    sprintf(b, "%s" WF_OLDLOGS "\\wicfix_2026-11-01_10-00-00.log", s_dir);
    PutFile(b, "old old log\r\n");
    sprintf(b, "%s" WF_OLDLOGS "\\wicfix_2026-12-01_10-00-00.log", s_dir);
    PutFile(b, "log before the crash\r\n");
    CHECK(WriteReport(path, sizeof(path)), "report written");
    t = GetFile(path);
    CHECK(strstr(t, "WicFix " WICFIX_VER " report") && strstr(t, "Fixes: ") && strstr(t, "Windows: ") && strstr(t, "md5 "), "report head");
    CHECK(strstr(t, "DocumentsFolder=<Benutzer>\\Spiele") != NULL, "ini in the report");
    CHECK(strstr(t, "path <Benutzer>\\a and <Benutzer>") != NULL, "log in the report");
    CHECK(strstr(t, "log before the crash") && !strstr(t, "old old log"), "newest old log in the report");
    CHECK(strstr(t, "Access violation") != NULL, "crash text in the report");
    printf("---- head of the report ----\n%.900s\n----\n", t);
    _strlwr(t);
    CHECK(!strstr(t, "geheimname") && !strstr(t, "buero-7"), "private data left in the report");
    DeleteFileA(path);
    sprintf(b, "%s\\Documents\\World in Conflict\\Debug\\boom.txt", prof);
    DeleteFileA(b);
    MakeDirs(s_dir, 0);
}

static void TestRows(void)
{
    static const int k_p[] = { PG_GFX, PG_ENGINE, PG_LOG, PG_INFO };
    int i, j, n, total = 0;
    UiRow *r;
    for (g_de = 0; g_de < 2; g_de++)
        for (i = 0; i < 4; i++) {
            n = s_pg[k_p[i]]->rows(s_rows, UI_MAXROWS);
            total += n;
            for (j = 0; j < n; j++) {
                r = &s_rows[j];
                CHECK(r->label[0] && lstrlenW(r->label) < 71, "label");
                CHECK(r->id < 0 || (r->desc[0] && lstrlenW(r->desc) < 199), "desc of %ls: %d characters", r->label, lstrlenW(r->desc));
                CHECK(lstrlenW(r->risk) < 119, "risk");
                CHECK(r->kind == UR_HEAD || r->kind == UR_TOGGLE || r->value[0], "value of %ls", r->label);
                CHECK(r->kind != UR_SLIDER || (r->pos >= 0 && r->pos < r->n), "pos of %ls", r->label);
                CHECK(!(r->flags & URF_NA), "%ls is grey", r->label);
            }
        }
    printf("rows: %d in both languages\n", total);
    g_de = 1;

    /* frame limit */
    Act(S_FPS, UO_SET, 6);
    r = GetRow(PG_ENGINE, S_FPS);
    CHECK(r->pos == 6 && r->n == 9 && !wcscmp(r->value, L"144") && Cfg_GetInt("MaxFps", 0) == 144 && cfg.maxFps == 144, "fps 144");
    Act(S_FPS, UO_STEP, 1);
    Act(S_FPS, UO_STEP, 1);
    Act(S_FPS, UO_STEP, 1);
    CHECK(cfg.maxFps == 240, "fps 240, is %d", cfg.maxFps);
    Wf_Set(WL_MAXFPS, 100);
    r = GetRow(PG_ENGINE, S_FPS);
    CHECK(r->pos == 4 && !wcscmp(r->value, L"100"), "fps 100: pos %d value %ls", r->pos, r->value);
    Act(S_FPS, UO_STEP, -1);
    CHECK(cfg.maxFps == 90, "from 100 down to 90, is %d", cfg.maxFps);
    Wf_Set(WL_MAXFPS, 100);
    Act(S_FPS, UO_STEP, 1);
    CHECK(cfg.maxFps == 120, "from 100 up to 120, is %d", cfg.maxFps);
    Act(S_FPS, UO_SET, 0);
    r = GetRow(PG_ENGINE, S_FPS);
    CHECK(!wcscmp(r->value, L"aus") && !(r->flags & URF_ON), "fps off");

    /* briefing */
    CHECK(Wf_Get(WL_BRIEF) == WBR_WAIT && g_briefWait, "default: wait for a click");
    Act(S_BRIEF, UO_STEP, -1);
    CHECK(Wf_Get(WL_BRIEF) == WBR_ATONCE && RDB(0x00B31C76) == 0x90 && !g_briefWait && Cfg_GetInt("NoClickToContinue", 0) == 1 &&
          Cfg_GetInt("WaitForClick", 1) == 0, "start at once");
    Act(S_BRIEF, UO_SET, WBR_ORIGINAL);
    CHECK(RDB(0x00B31C76) == 0x74 && !g_briefWait && Cfg_GetInt("NoClickToContinue", 1) == 0, "original");
    Act(S_BRIEF, UO_SET, WBR_WAIT);
    CHECK(g_briefWait && Cfg_GetInt("WaitForClick", 0) == 1, "wait");

    /* switches that work at once */
    Act(S_ALTTAB, UO_RUN, 0);
    CHECK(RDB(0x00B2E101) == 0xE9 && Wf_Get(WL_ALTTAB), "alt+tab on");
    Act(S_ALTTAB, UO_SET, 0);
    CHECK(RDB(0x00B2E101) == 0x8B && RDB(0x00B2E102) == 0x0D && RDB(0x00B2E106) == 0x00, "alt+tab original bytes");
    Act(S_SHOWFPS, UO_RUN, 0);
    CHECK(s_fpsShown == 1 && RDB(0x00E1E6A4) == 0 && Cfg_GetInt("ShowFps", 0) == 1 && (GetRow(PG_ENGINE, S_SHOWFPS)->flags & URF_ON),
          "show fps: our number, not the game's display");
    Act(S_SHOWFPS, UO_RUN, 0);
    CHECK(s_fpsShown == 0 && !(GetRow(PG_ENGINE, S_SHOWFPS)->flags & URF_ON), "show fps off");

    /* next start */
    s_dirty = 0;
    Act(S_INTRO, UO_RUN, 0);
    Act(S_INTRO, UO_RUN, 0);
    Act(S_INTRO, UO_RUN, 0);
    Act(S_MOUSE, UO_SET, 1);
    Act(S_MOUSE, UO_SET, 1);
    CHECK(s_dirty == 2 && Cfg_GetInt("SkipIntro", 1) == 0 && Cfg_GetInt("KeepMouseSpeed", 0) == 1, "restart settings (%d)", s_dirty);

    /* delete old logs: second press */
    s_toasts = 0;
    Act(S_DELETE, UO_RUN, 0);
    CHECK((GetRow(PG_LOG, S_DELETE)->flags & URF_ARMED) && OldLogs(0, &g_oldKb) == 2, "armed, nothing deleted yet");
    Act(S_DELETE, UO_RUN, 0);
    CHECK(!OldLogs(0, &g_oldKb) && s_toasts == 1 && !(GetRow(PG_LOG, S_DELETE)->flags & URF_ARMED), "deleted");
    CHECK(GetFileAttributesA(g_logPath) != INVALID_FILE_ATTRIBUTES, "current log still there");

    /* info */
    Settings_Frame(0);
    CHECK(!wcscmp(GetRow(PG_INFO, S_GFX)->value, L"DirectX 10, 3840 x 2160"), "graphics: %ls", GetRow(PG_INFO, S_GFX)->value);
    CHECK(!wcscmp(GetRow(PG_INFO, S_MISSION)->value, L"russia2, NATO"), "mission: %ls", GetRow(PG_INFO, S_MISSION)->value);
    r = GetRow(PG_INFO, S_RAM);
    CHECK(r->bar > 0 && r->bar < 1, "memory bar");
    printf("info: %ls", GetRow(PG_INFO, S_RAM)->value);
    printf(" | %ls", GetRow(PG_INFO, S_VER)->value);
    Wf_Counts(&i, &j);
    printf(" | %d fixes, %d skipped\n", i, j);
}
#include "settingstest_gfx.inc"
