/*
 * WicFix - fixes and extras for World in Conflict 1.0.1.1 (GOG Complete Edition).
 * Loaded as version.dll from the game folder. LGPL-3.0, see LICENSE.
 *
 * Several crash fixes are ported from WIC-Client by Nukem9 and Tenerefis
 * (LGPL-3.0, github.com/Nukem9/WIC-Client). They are marked with "Nukem9".
 */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "wicfix.h"
#include "heapguard.h"
#include "settings.h"
#include "settings_int.h"

#define WICFIX_VER "2.3.4"   /* log header */

/* version.dll forwarding */
#define NFWD 17
static FARPROC g_fwd[NFWD];
static const char *g_fwdNames[NFWD] = {
    "GetFileVersionInfoA", "GetFileVersionInfoByHandle", "GetFileVersionInfoExA", "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA", "GetFileVersionInfoSizeExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW", "VerFindFileA", "VerFindFileW", "VerInstallFileA", "VerInstallFileW",
    "VerLanguageNameA", "VerLanguageNameW", "VerQueryValueA", "VerQueryValueW"
};

#define FWD(i, name) __declspec(naked) void fwd_##name(void) { __asm { jmp dword ptr [g_fwd + (i) * 4] } }
FWD(0, GetFileVersionInfoA)
FWD(1, GetFileVersionInfoByHandle)
FWD(2, GetFileVersionInfoExA)
FWD(3, GetFileVersionInfoExW)
FWD(4, GetFileVersionInfoSizeA)
FWD(5, GetFileVersionInfoSizeExA)
FWD(6, GetFileVersionInfoSizeExW)
FWD(7, GetFileVersionInfoSizeW)
FWD(8, GetFileVersionInfoW)
FWD(9, VerFindFileA)
FWD(10, VerFindFileW)
FWD(11, VerInstallFileA)
FWD(12, VerInstallFileW)
FWD(13, VerLanguageNameA)
FWD(14, VerLanguageNameW)
FWD(15, VerQueryValueA)
FWD(16, VerQueryValueW)

/* config + log */
char g_dir[MAX_PATH];
char g_ini[MAX_PATH];
int g_de;                         /* 1 = German menu texts (wicfix.h) */
int g_noLaa;                      /* 1 = warn in game */
static HANDLE g_log = INVALID_HANDLE_VALUE;
static HANDLE g_dbg = INVALID_HANDLE_VALUE;
static char g_logDir[MAX_PATH];
static CRITICAL_SECTION g_cs;
static DWORD g_t0;
static LONG g_dbgBytes;

static struct {
    int enabled, maxCpus, pinCcd, noThreadPinning, ioThreads, timerFix, crashFixes, noMAdHoc, ignoreAltTab, log;
    int debugLog, memLog, moreCrashFixes, noErrorReport, fastShaderCache, blockAltEnter, keepDx10, memoryGuard;
    int maxFps, skipIntro, keepMouseSpeed, showFps, noClickToContinue, warnNoLaa;   /* 1.8 */
    int waitForClick, keepLogs;                                                     /* 2.0 */
} cfg;
static char g_extraSw[256];   /* [WicFix] ExtraSwitches */

/* h = the variable, not its value */
static void WriteLine(HANDLE *h, char *buf, int len, int cap)
{
    DWORD n;
    if (len < 0 || len > cap - 3)
        len = (int)strlen(buf);
    while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        len--;
    buf[len++] = '\r';
    buf[len++] = '\n';
    EnterCriticalSection(&g_cs);
    if (*h != INVALID_HANDLE_VALUE)
        WriteFile(*h, buf, (DWORD)len, &n, NULL);
    LeaveCriticalSection(&g_cs);
}

void Log(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    int len, pre;
    if (g_log == INVALID_HANDLE_VALUE)
        return;
    pre = _snprintf(buf, 16, "[%6.1fs] ", (GetTickCount() - g_t0) / 1000.0);
    if (pre < 0 || pre > 15)
        pre = 0;
    va_start(ap, fmt);
    len = _vsnprintf(buf + pre, sizeof(buf) - 3 - pre, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 3] = 0;
    WriteLine(&g_log, buf, len < 0 ? -1 : len + pre, (int)sizeof(buf));
}

static int CfgInt(const char *key, int def)
{
    return (int)GetPrivateProfileIntA("WicFix", key, def, g_ini);
}

/* writing wicfix.ini from the menu */
static int g_iniBad;

int Cfg_GetInt(const char *key, int def) { return CfgInt(key, def); }

void Cfg_SetStr(const char *key, const char *v)
{
    g_iniBad = !WritePrivateProfileStringA("WicFix", key, v, g_ini);
    if (g_iniBad)
        Log("wicfix.ini: %s=%s could not be written (error %u)", key, v, GetLastError());
}

void Cfg_SetInt(const char *key, int v)
{
    char b[16];
    _snprintf(b, sizeof(b), "%d", v);
    b[sizeof(b) - 1] = 0;
    Cfg_SetStr(key, b);
}

int Wf_IniWritable(void) { return !g_iniBad; }

static const char *g_langFrom = "wicfix.ini";

static int IsGermanName(const char *s)
{
    return !_strnicmp(s, "german", 6) || !_strnicmp(s, "deutsch", 7) ||
           ((s[0] == 'd' || s[0] == 'D') && (s[1] == 'e' || s[1] == 'E') && (s[2] == 0 || s[2] == '-' || s[2] == '_'));
}

/* Language of the installed game */
static int GogGameLanguage(void)
{
    char path[MAX_PATH], buf[4097], val[32];
    WIN32_FIND_DATAA fd;
    HANDLE f, h;
    DWORD n;
    char *p;
    int i, res = -1;
    _snprintf(path, MAX_PATH, "%sgoggame-*.info", g_dir);
    path[MAX_PATH - 1] = 0;
    f = FindFirstFileA(path, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return -1;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        _snprintf(path, MAX_PATH, "%s%s", g_dir, fd.cFileName);
        path[MAX_PATH - 1] = 0;
        h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        n = 0;
        if (!ReadFile(h, buf, sizeof(buf) - 1, &n, NULL))
            n = 0;
        CloseHandle(h);
        buf[n] = 0;
        p = strstr(buf, "\"language\"");
        if (!p)
            continue;
        p += 10;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        if (*p++ != ':')
            continue;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        if (*p++ != '"')
            continue;
        for (i = 0; i < (int)sizeof(val) - 1 && p[i] && p[i] != '"'; i++)
            val[i] = p[i];
        val[i] = 0;
        if (!val[0])
            continue;
        res = IsGermanName(val);
        break;
    } while (FindNextFileA(f, &fd));
    FindClose(f);
    return res;
}

/* [WicFix] Language = auto | en | de. auto */
static void ReadLanguage(void)
{
    char s[16];
    int gog;
    GetPrivateProfileStringA("WicFix", "Language", "auto", s, sizeof(s), g_ini);
    if (!_stricmp(s, "de") || !_stricmp(s, "german") || !_stricmp(s, "deutsch"))
        g_de = 1;
    else if (!_stricmp(s, "en") || !_stricmp(s, "english"))
        g_de = 0;
    else if ((gog = GogGameLanguage()) >= 0) {
        g_de = gog;
        g_langFrom = "game language";
    } else {
        g_de = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN;
        g_langFrom = "Windows language";
    }
}

/* 1.8 engine options (own function for the tests) */
static void ReadEngineOptions(void)
{
    char *b;
    int len;
    cfg.maxFps            = CfgInt("MaxFps", 0);
    cfg.skipIntro         = CfgInt("SkipIntro", 1);
    cfg.keepMouseSpeed    = CfgInt("KeepMouseSpeed", 0);
    cfg.showFps           = CfgInt("ShowFps", 0);
    cfg.noClickToContinue = CfgInt("NoClickToContinue", 0);
    cfg.warnNoLaa         = CfgInt("WarnNoLaa", 1);
    cfg.waitForClick      = CfgInt("WaitForClick", 1);
    if (cfg.maxFps < 0) cfg.maxFps = 0;
    if (cfg.maxFps && cfg.maxFps < 30) cfg.maxFps = 30;
    if (cfg.maxFps > 1000) cfg.maxFps = 1000;

    GetPrivateProfileStringA("WicFix", "ExtraSwitches", "", g_extraSw, sizeof(g_extraSw), g_ini);
    for (b = g_extraSw; *b == ' ' || *b == '\t'; b++)
        ;
    len = lstrlenA(b);
    while (len > 0 && (b[len - 1] == ' ' || b[len - 1] == '\t'))
        len--;
    memmove(g_extraSw, b, len);
    g_extraSw[len] = 0;
}

static void LoadConfig(HMODULE self)
{
    char *slash;
    GetModuleFileNameA(self, g_dir, MAX_PATH);
    slash = strrchr(g_dir, '\\');
    if (slash)
        slash[1] = 0;
    _snprintf(g_ini, MAX_PATH, "%swicfix.ini", g_dir);

    cfg.enabled         = CfgInt("Enabled", 1);
    cfg.maxCpus         = CfgInt("MaxCpus", 16);
    cfg.pinCcd          = CfgInt("PinToCacheCcd", 1);
    cfg.noThreadPinning = CfgInt("NoThreadPinning", 1);
    cfg.ioThreads       = CfgInt("IoThreads", 4);
    cfg.timerFix        = CfgInt("TimerFix", 1);
    cfg.crashFixes      = CfgInt("CrashFixes", 1);
    cfg.noMAdHoc        = CfgInt("DisableMAdHoc", 1);
    cfg.ignoreAltTab    = CfgInt("IgnoreAltTab", 0);
    cfg.log             = CfgInt("Log", 1);
    cfg.debugLog        = CfgInt("GameDebugLog", 0);
    cfg.memLog          = CfgInt("MemoryLog", 0);
    cfg.moreCrashFixes  = CfgInt("CrashFixes2", 1);
    cfg.memoryGuard     = CfgInt("MemoryGuard", 1);
    cfg.noErrorReport   = CfgInt("NoErrorReport", 1);
    cfg.fastShaderCache = CfgInt("FastShaderCache", 1);
    cfg.blockAltEnter   = CfgInt("BlockAltEnter", 1);
    cfg.keepDx10        = CfgInt("KeepDX10Setting", 1);
    cfg.keepLogs        = CfgInt("KeepLogs", 5);
    ReadEngineOptions();
    ReadLanguage();

    if (cfg.maxCpus < 1) cfg.maxCpus = 1;
    if (cfg.maxCpus > 16) cfg.maxCpus = 16;
    if (cfg.ioThreads < 1) cfg.ioThreads = 1;
    if (cfg.ioThreads > 32) cfg.ioThreads = 32;
    if (cfg.keepLogs < 0) cfg.keepLogs = 0;
    if (cfg.keepLogs > 50) cfg.keepLogs = 50;
}

static int IsDir(const char *path)
{
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

/* Folder for the logs when the game folder is not writable */
static int LogFallbackDir(char *out, int cap)
{
    static const char *const k_try[3][2] = { { "USERPROFILE", "Documents" }, { "OneDrive", "Documents" },
                                             { "OneDrive", "Dokumente" } };
    char base[MAX_PATH];
    int i;
    for (i = 0; i < 3; i++) {
        DWORD n = GetEnvironmentVariableA(k_try[i][0], base, MAX_PATH);
        if (!n || n >= MAX_PATH)
            continue;
        _snprintf(out, cap, "%s\\%s\\World in Conflict", base, k_try[i][1]);
        out[cap - 1] = 0;
        if (lstrlenA(out) < cap - 2 && IsDir(out)) {
            lstrcatA(out, "\\");
            return 1;
        }
    }
    out[0] = 0;
    return 0;
}

int Wf_LogFallback(char *out, int cap) { return LogFallbackDir(out, cap); }

/* old logs: <log folder>\WicFix-Logs\wicfix_2026-12-20_15-30-12.log */
#define KEEP_DEBUGLOGS 2

int Wf_IsOldLog(const char *name, const char *prefix)
{
    static const char k_pat[] = "_dddd-dd-dd_dd-dd-dd";
    int i, n = lstrlenA(prefix);
    if (_strnicmp(name, prefix, n))
        return 0;
    for (i = 0; k_pat[i]; i++) {
        char c = name[n + i];
        if (k_pat[i] == 'd' ? (c < '0' || c > '9') : c != k_pat[i])
            return 0;
    }
    n += i;
    if (name[n] == '_' && name[n + 1] >= '2' && name[n + 1] <= '9')
        n += 2;
    return !_stricmp(name + n, ".log");
}

/* Deletes the oldest logs until `keep` are left */
static void PruneLogs(const char *dir, const char *prefix, int keep)
{
    char path[MAX_PATH], oldest[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE f;
    int pass, n;
    for (pass = 0; pass < 200; pass++) {
        _snprintf(path, MAX_PATH, "%s" WF_OLDLOGS "\\%s_*.log", dir, prefix);
        path[MAX_PATH - 1] = 0;
        f = FindFirstFileA(path, &fd);
        if (f == INVALID_HANDLE_VALUE)
            return;
        n = 0;
        oldest[0] = 0;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !Wf_IsOldLog(fd.cFileName, prefix))
                continue;
            n++;
            if (!oldest[0] || _stricmp(fd.cFileName, oldest) < 0)
                lstrcpynA(oldest, fd.cFileName, MAX_PATH);
        } while (FindNextFileA(f, &fd));
        FindClose(f);
        if (n <= keep)
            return;
        _snprintf(path, MAX_PATH, "%s" WF_OLDLOGS "\\%s", dir, oldest);
        path[MAX_PATH - 1] = 0;
        if (!DeleteFileA(path))
            return;   /* locked or protected */
    }
}

/* Moves <dir>\<prefix>.log into the folder for old logs before it is overwritten */
static void RotateLog(const char *dir, const char *prefix, int keep)
{
    char src[MAX_PATH], dst[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA a;
    FILETIME lt;
    SYSTEMTIME st;
    int i;
    _snprintf(src, MAX_PATH, "%s%s.log", dir, prefix);
    src[MAX_PATH - 1] = 0;
    if (keep > 0 && GetFileAttributesExA(src, GetFileExInfoStandard, &a) && (a.nFileSizeLow || a.nFileSizeHigh) &&
        FileTimeToLocalFileTime(&a.ftLastWriteTime, &lt) && FileTimeToSystemTime(&lt, &st)) {
        _snprintf(dst, MAX_PATH, "%s" WF_OLDLOGS, dir);
        dst[MAX_PATH - 1] = 0;
        CreateDirectoryA(dst, NULL);
        for (i = 1; i < 10; i++) {
            char no[4] = "";
            if (i > 1)
                _snprintf(no, sizeof(no), "_%d", i);
            _snprintf(dst, MAX_PATH, "%s" WF_OLDLOGS "\\%s_%04d-%02d-%02d_%02d-%02d-%02d%s.log", dir, prefix, st.wYear,
                      st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, no);
            dst[MAX_PATH - 1] = 0;
            if (MoveFileA(src, dst) || GetLastError() != ERROR_ALREADY_EXISTS)
                break;
        }
    }
    PruneLogs(dir, prefix, keep);
}

static void RenameOldLogs(const char *dir)
{
    char a[MAX_PATH], b[MAX_PATH];
    _snprintf(a, MAX_PATH, "%s" WF_OLDLOGS_1, dir);
    _snprintf(b, MAX_PATH, "%s" WF_OLDLOGS, dir);
    a[MAX_PATH - 1] = b[MAX_PATH - 1] = 0;
    MoveFileA(a, b);
}

static char g_logPath[MAX_PATH];
static int g_second;

static void OpenLog(void)
{
    char path[MAX_PATH], dir[MAX_PATH];
    DWORD err;
    if (!cfg.log)
        return;
    lstrcpynA(g_logDir, g_dir, MAX_PATH);
    RenameOldLogs(g_dir);
    RotateLog(g_dir, "wicfix", cfg.keepLogs);
    _snprintf(path, MAX_PATH, "%swicfix.log", g_dir);
    path[MAX_PATH - 1] = 0;
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_log != INVALID_HANDLE_VALUE) {
        lstrcpynA(g_logPath, path, MAX_PATH);
        return;
    }
    err = GetLastError();   /* 5 = access denied */
    if (err == ERROR_SHARING_VIOLATION) {
        _snprintf(path, MAX_PATH, "%swicfix2.log", g_dir);
        path[MAX_PATH - 1] = 0;
        g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_log != INVALID_HANDLE_VALUE) {
            g_second = 1;
            lstrcpynA(g_logPath, path, MAX_PATH);
            Log("Log file: wicfix2.log, wicfix.log belongs to another copy of the game that is running");
            return;
        }
    }
    if (!LogFallbackDir(dir, MAX_PATH))
        return;
    RenameOldLogs(dir);
    RotateLog(dir, "wicfix", cfg.keepLogs);
    _snprintf(path, MAX_PATH, "%swicfix.log", dir);
    path[MAX_PATH - 1] = 0;
    g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_log == INVALID_HANDLE_VALUE)
        return;
    lstrcpynA(g_logDir, dir, MAX_PATH);
    lstrcpynA(g_logPath, path, MAX_PATH);
    Log("Log file: %s (wicfix.log in the game folder %s cannot be written, error %u)", path, g_dir, err);
}

/* First start without wicfix.ini */
static HMODULE g_self;

static void WriteDefaultIni(void)
{
    const char *t;
    HRSRC r;
    HGLOBAL g;
    HANDLE h;
    DWORD n, size;
    if (GetFileAttributesA(g_ini) != INVALID_FILE_ATTRIBUTES)
        return;
    r = FindResourceA(g_self, g_de ? "INI_DE" : "INI_EN", MAKEINTRESOURCEA(10));   /* RT_RCDATA */
    g = r ? LoadResource(g_self, r) : NULL;
    t = g ? (const char *)LockResource(g) : NULL;
    size = r ? SizeofResource(g_self, r) : 0;
    if (!t || !size) {
        Log("Note: default wicfix.ini missing in the DLL, the defaults are used");
        return;
    }
    h = CreateFileA(g_ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        Log("Note: wicfix.ini could not be created (error %u), the defaults are used", GetLastError());
        return;
    }
    if (!WriteFile(h, t, size, &n, NULL) || n != size)
        Log("Note: writing wicfix.ini failed (error %u)", GetLastError());
    else
        Log("wicfix.ini created with the default settings (%s comments)", g_de ? "German" : "English");
    CloseHandle(h);
}

/* diagnostics: game's MC_Debug messages -> wicdebug.log */
typedef struct { void **vtbl; unsigned char brief; unsigned char pad[3]; } DebugListener;

/* MC_DebugListener vtable (thiscall): ~dtor(flags), DebugMessage(msg), Destroy(), Commit() */
static void *__fastcall L_Dtor(DebugListener *self, void *edx, unsigned flags) { (void)edx; (void)flags; return self; }
static void __fastcall L_Destroy(DebugListener *self, void *edx) { (void)self; (void)edx; }
static void __fastcall L_Commit(DebugListener *self, void *edx) { (void)self; (void)edx; }
static void __fastcall L_Message(DebugListener *self, void *edx, const char *msg)
{
    char buf[1024];
    int len;
    (void)self;
    (void)edx;
    if (!msg || g_dbg == INVALID_HANDLE_VALUE || g_dbgBytes > 32 * 1024 * 1024)
        return;
    len = _snprintf(buf, sizeof(buf) - 3, "[%6.1fs] %s", (GetTickCount() - g_t0) / 1000.0, msg);
    buf[sizeof(buf) - 3] = 0;
    if (len < 0 || len > (int)sizeof(buf) - 3)
        len = (int)strlen(buf);
    InterlockedExchangeAdd(&g_dbgBytes, len + 2);
    WriteLine(&g_dbg, buf, len, (int)sizeof(buf));
    if (strncmp(msg, "Unhandled exception", 19) == 0)
        HeapGuard_Frame();
}
static void *g_listenerVtbl[4] = { (void *)L_Dtor, (void *)L_Message, (void *)L_Destroy, (void *)L_Commit };
static DebugListener g_listener = { g_listenerVtbl, 0, { 0, 0, 0 } };

typedef unsigned char(__fastcall *ParseCmdLine_t)(const char *cmd, void *edx);

/* Replaces the call to the command-line parser in WinMain (0xB2EF85) */
static unsigned char __fastcall hk_ParseCmdLine(const char *cmd, void *edx)
{
    (void)edx;
    if (g_dbg != INVALID_HANDLE_VALUE) {
        unsigned char ok;
        __asm {
            lea ecx, g_listener
            mov eax, 0x00A01780
            call eax
            mov ok, al
        }
        Log("Game messages go to wicdebug.log (listener %s)", ok ? "active" : "refused");
    }
    Log("Command line: '%s'", cmd ? cmd : "");
    return ((ParseCmdLine_t)0x00B2F6A0)(cmd, NULL);
}

static void OpenDebugLog(void)
{
    char path[MAX_PATH];
    if (!g_second)
        RotateLog(g_logDir[0] ? g_logDir : g_dir, "wicdebug", cfg.keepLogs < KEEP_DEBUGLOGS ? cfg.keepLogs : KEEP_DEBUGLOGS);
    _snprintf(path, MAX_PATH, g_second ? "%swicdebug2.log" : "%swicdebug.log", g_logDir[0] ? g_logDir : g_dir);   /* next to wicfix.log */
    path[MAX_PATH - 1] = 0;
    g_dbg = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

static DWORD WINAPI MemThread(LPVOID arg)
{
    MEMORYSTATUSEX ms;
    DWORDLONG lastUsed = 0, peak = 0;
    DWORD lastLog = 0;
    (void)arg;
    for (;;) {
        ms.dwLength = sizeof(ms);
        if (cfg.memLog && GlobalMemoryStatusEx(&ms)) {
            DWORDLONG used = (ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20;
            DWORD now = GetTickCount();
            if (used > peak)
                peak = used;
            if (used > lastUsed + 32 || used + 32 < lastUsed || now - lastLog > 30000) {
                Log("Address space: %u MB of %u MB used (peak %u MB)", (DWORD)used,
                    (DWORD)(ms.ullTotalVirtual >> 20), (DWORD)peak);
                lastUsed = used;
                lastLog = now;
            }
        }
        Sleep(2000);
    }
}

static void StartMemThread(void)
{
    static int started;
    HANDLE t;
    if (started)
        return;
    t = CreateThread(NULL, 64 * 1024, MemThread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (t) {
        CloseHandle(t);
        started = 1;
    }
}

/* host detection */
enum { HOST_NONE, HOST_WIC, HOST_WIC_ONLINE, HOST_WIC_DS };
static int g_host;
static BYTE *g_base;

static IMAGE_NT_HEADERS *Nt(BYTE *base)
{
    return (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
}

static int DetectHost(void)
{
    static const char build[] = "henrik.davidsson/MSV-BUILD-04 at 10:51:42 on Jun 10 2009.";
    IMAGE_NT_HEADERS *nt;
    g_base = (BYTE *)GetModuleHandleA(NULL);
    nt = Nt(g_base);
    if ((DWORD)g_base != 0x400000)
        return HOST_NONE;
    if (nt->FileHeader.TimeDateStamp == 0x4A2F7509 && nt->OptionalHeader.AddressOfEntryPoint == 0x154303 &&
        nt->OptionalHeader.SizeOfImage == 0xB18000 && memcmp((void *)0x00D2738C, build, sizeof(build) - 1) == 0)
        return HOST_WIC;
    if (nt->FileHeader.TimeDateStamp == 0x4A2F7762)
        return HOST_WIC_ONLINE;
    if (nt->FileHeader.TimeDateStamp == 0x4A2F759F)
        return HOST_WIC_DS;
    return HOST_NONE;
}

static int IsGameExeName(const char *path)
{
    const char *p, *name = path;
    for (p = path; *p; p++)
        if (*p == '\\' || *p == '/' || *p == ':')
            name = p + 1;
    return !_stricmp(name, "wic.exe") || !_stricmp(name, "wic_online.exe") || !_stricmp(name, "wic_ds.exe");
}

/* HOST_NONE: another version of the game */
static void ReportUnsupportedExe(const char *exe)
{
    IMAGE_NT_HEADERS *nt;
    if (!IsGameExeName(exe))
        return;
    nt = Nt(g_base);
    OpenLog();
    Log("WicFix " WICFIX_VER ": unsupported game exe (TimeDateStamp %08X, EP %X, SizeOfImage %X) - "
        "WicFix inactive, please report", nt->FileHeader.TimeDateStamp, nt->OptionalHeader.AddressOfEntryPoint, nt->OptionalHeader.SizeOfImage);
}

/* Large address aware: header flag 0x20 of the running exe */
static void CheckLaa(void)
{
    MEMORYSTATUSEX ms;
    DWORD mb = 0;
    int laa = (Nt(g_base)->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms))
        mb = (DWORD)(ms.ullTotalVirtual >> 20);
    Log("Address space limit: %u MB (LAA flag %s)", mb, laa ? "yes" : "no");
    if (laa && mb && mb <= 2048)
        Log("  Note: the exe has the LAA flag, but Windows gives it only 2 GB (32-bit Windows without /3GB)");
    g_noLaa = !laa && g_host == HOST_WIC && cfg.warnNoLaa;
    if (!laa && g_host == HOST_WIC)
        Log("  wic.exe has no 4 GB patch (LAA): big maps can run out of memory. Run WicFix-Setup.%s",
            g_noLaa ? " Hint in game: on (WarnNoLaa=1)" : "");
}

/* patch helpers */
static int g_ok, g_skipped;

BOOL WriteMem(void *dst, const void *src, SIZE_T n)
{
    DWORD old;
    if (!VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old))
        return FALSE;
    memcpy(dst, src, n);
    VirtualProtect(dst, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
    return TRUE;
}

BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what)
{
    if (memcmp((void *)va, expect, n) != 0) {
        Log("  [skipped] %s: bytes at %08X do not match", what, va);
        g_skipped++;
        return FALSE;
    }
    if (!WriteMem((void *)va, repl, m)) {
        Log("  [ERROR] %s: writing at %08X failed", what, va);
        g_skipped++;
        return FALSE;
    }
    Log("  [ok] %s", what);
    g_ok++;
    return TRUE;
}

BOOL PatchJmp(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    BYTE j[5];
    j[0] = 0xE9;
    *(DWORD *)(j + 1) = (DWORD)target - (va + 5);
    return PatchCode(va, expect, n, j, 5, what);
}

BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    BYTE c[5];
    c[0] = 0xE8;
    *(DWORD *)(c + 1) = (DWORD)target - (va + 5);
    return PatchCode(va, expect, n, c, 5, what);
}

static void **FindIat(BYTE *base, const char *dll, const char *func)
{
    IMAGE_NT_HEADERS *nt = Nt(base);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp;
    if (!dir->VirtualAddress)
        return NULL;
    for (imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress); imp->Name; imp++) {
        IMAGE_THUNK_DATA *names, *iat;
        if (_stricmp((char *)(base + imp->Name), dll) != 0 || !imp->OriginalFirstThunk)
            continue;
        names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
        iat = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            IMAGE_IMPORT_BY_NAME *ibn;
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
                continue;
            ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, func) == 0)
                return (void **)&iat->u1.Function;
        }
    }
    return NULL;
}

/* Points the game's import of dll!func at repl */
static BOOL PatchIat(const char *dll, const char *func, void *repl, void **orig, const char *what)
{
    void **slot = FindIat(g_base, dll, func);
    void *val = repl;
    if (!slot) {
        Log("  [skipped] %s: import %s!%s not found", what, dll, func);
        g_skipped++;
        return FALSE;
    }
    if (orig)
        *orig = *slot;
    if (!WriteMem(slot, &val, sizeof(val))) {
        Log("  [ERROR] %s: writing the import table failed", what);
        g_skipped++;
        return FALSE;
    }
    Log("  [ok] %s (IAT %08X)", what, (DWORD)slot);
    g_ok++;
    return TRUE;
}

static int PopCount(DWORD_PTR m)
{
    int c = 0;
    for (; m; m &= m - 1)
        c++;
    return c;
}

static DWORD_PTR KeepLowestBits(DWORD_PTR m, int n)
{
    DWORD_PTR r = 0, bit;
    for (bit = 1; bit && n > 0; bit <<= 1) {
        if (m & bit) {
            r |= bit;
            n--;
        }
    }
    return r;
}

/* CPU count / affinity */
static DWORD g_cpuReport;
static DWORD_PTR g_maskReport;

static void WINAPI My_GetSystemInfo(LPSYSTEM_INFO si)
{
    GetSystemInfo(si);
    if (si->dwNumberOfProcessors > g_cpuReport) {
        si->dwNumberOfProcessors = g_cpuReport;
        si->dwActiveProcessorMask = g_maskReport;
    }
}

static DWORD_PTR WINAPI My_SetThreadAffinityMask(HANDLE thread, DWORD_PTR mask)
{
    DWORD_PTR proc, sys;
    (void)thread;
    (void)mask;
    if (GetProcessAffinityMask(GetCurrentProcess(), &proc, &sys) && proc)
        return proc;
    return 1;
}

static DWORD_PTR BiggestL3Mask(DWORD *sizeOut, int *countOut)
{
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *buf, *p;
    DWORD len = 0, i, n, best = 0;
    DWORD_PTR mask = 0;
    int count = 0;
    GetLogicalProcessorInformation(NULL, &len);
    if (!len)
        return 0;
    buf = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION *)HeapAlloc(GetProcessHeap(), 0, len);
    if (!buf)
        return 0;
    if (GetLogicalProcessorInformation(buf, &len)) {
        n = len / sizeof(*buf);
        for (i = 0, p = buf; i < n; i++, p++) {
            if (p->Relationship == RelationCache && p->Cache.Level == 3) {
                count++;
                if (p->Cache.Size > best || (p->Cache.Size == best && p->ProcessorMask < mask)) {
                    best = p->Cache.Size;
                    mask = p->ProcessorMask;
                }
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
    *sizeOut = best;
    *countOut = count;
    return mask;
}

static void SetupCpu(void)
{
    SYSTEM_INFO si;
    DWORD_PTR proc = 0, sys = 0, use;
    GetSystemInfo(&si);
    GetProcessAffinityMask(GetCurrentProcess(), &proc, &sys);
    Log("CPU: Windows reports %u logical processors, process mask %08X", si.dwNumberOfProcessors, (DWORD)proc);
    use = proc ? proc : si.dwActiveProcessorMask;

    if (cfg.pinCcd && PopCount(use) > cfg.maxCpus) {
        DWORD l3 = 0;
        int nl3 = 0;
        DWORD_PTR ccd = BiggestL3Mask(&l3, &nl3) & use;
        if (ccd) {
            DWORD_PTR m = KeepLowestBits(ccd, cfg.maxCpus);
            if (SetProcessAffinityMask(GetCurrentProcess(), m)) {
                use = m;
                Log("  [ok] game runs on CPU mask %08X (L3 %u MB, %d L3 groups)", (DWORD)m, l3 >> 20, nl3);
            } else {
                Log("  [ERROR] SetProcessAffinityMask(%08X) failed: %u", (DWORD)m, GetLastError());
            }
        }
    }

    g_cpuReport = (DWORD)PopCount(use);
    if (g_cpuReport > (DWORD)cfg.maxCpus)
        g_cpuReport = (DWORD)cfg.maxCpus;
    if (g_cpuReport < 1)
        g_cpuReport = 1;
    g_maskReport = KeepLowestBits(use, (int)g_cpuReport);
    Log("  game sees %u processors (actual: %u)", g_cpuReport, si.dwNumberOfProcessors);
}

/* Documents folder ([WicFix] DocumentsFolder) */
typedef HRESULT(WINAPI *SHGetFolderPathA_t)(HWND, int, HANDLE, DWORD, LPSTR);
static SHGetFolderPathA_t g_realGetFolder;
static char g_docDir[MAX_PATH];

static HRESULT WINAPI My_SHGetFolderPathA(HWND hwnd, int csidl, HANDLE token, DWORD flags, LPSTR path)
{
    int id = csidl & 0xFF;   /* without CSIDL_FLAG_* */
    if (g_docDir[0] && path && (id == 0x05 || id == 0x0C)) {
        lstrcpynA(path, g_docDir, MAX_PATH);
        return S_OK;
    }
    if (!g_realGetFolder)
        return E_FAIL;
    return g_realGetFolder(hwnd, csidl, token, flags, path);
}

static void SetupDocumentsFolder(void)
{
    char raw[MAX_PATH], tmp[MAX_PATH], full[MAX_PATH], test[MAX_PATH + 32], *p, *b;
    void *orig = NULL;
    DWORD n;
    int len, skip;
    HANDLE h;

    GetPrivateProfileStringA("WicFix", "DocumentsFolder", "", raw, sizeof(raw), g_ini);
    for (b = raw; *b == ' ' || *b == '\t' || *b == '"'; b++)
        ;
    len = lstrlenA(b);
    while (len > 0 && (b[len - 1] == ' ' || b[len - 1] == '\t' || b[len - 1] == '"'))
        b[--len] = 0;
    if (!len)
        return;

    n = ExpandEnvironmentStringsA(b, tmp, MAX_PATH);
    if (!n || n > MAX_PATH) {
        Log("  [ERROR] DocumentsFolder: path too long - the game uses the Windows Documents folder");
        return;
    }
    if (!(((tmp[0] | 0x20) >= 'a' && (tmp[0] | 0x20) <= 'z' && tmp[1] == ':') || (tmp[0] == '\\' && tmp[1] == '\\'))) {
        /* relative: next to the game */
        _snprintf(raw, MAX_PATH, "%s%s", g_dir, tmp);
        raw[MAX_PATH - 1] = 0;
        lstrcpynA(tmp, raw, MAX_PATH);
    }
    n = GetFullPathNameA(tmp, MAX_PATH, full, NULL);
    if (!n || n >= MAX_PATH) {
        Log("  [ERROR] DocumentsFolder: invalid path '%s' - the game uses the Windows Documents folder", tmp);
        return;
    }
    len = lstrlenA(full);
    while (len > 3 && (full[len - 1] == '\\' || full[len - 1] == '/'))
        full[--len] = 0;
    if (len > 150) {
        Log("  [ERROR] DocumentsFolder: path too long (%d characters, at most 150) - the game uses the Windows Documents folder", len);
        return;
    }

    skip = full[1] == ':' ? 3 : 2;
    if (full[0] == '\\' && full[1] == '\\') {
        p = strchr(full + 2, '\\');
        p = p ? strchr(p + 1, '\\') : NULL;
        skip = p ? (int)(p - full) + 1 : len;
    }
    for (p = full + skip; *p; p++)
        if (*p == '\\') {
            *p = 0;
            CreateDirectoryA(full, NULL);
            *p = '\\';
        }
    CreateDirectoryA(full, NULL);
    if (!IsDir(full)) {
        Log("  [ERROR] DocumentsFolder '%s' cannot be created (error %u) - the game uses the Windows Documents folder",
            full, GetLastError());
        return;
    }
    _snprintf(test, sizeof(test), "%s\\wicfix_write_test.tmp", full);
    test[sizeof(test) - 1] = 0;
    h = CreateFileA(test, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        Log("  [ERROR] DocumentsFolder '%s' is not writable (error %u) - the game uses the Windows Documents folder",
            full, GetLastError());
        return;
    }
    CloseHandle(h);
    n = GetLongPathNameA(full, tmp, MAX_PATH);
    if (n && n < MAX_PATH && n <= 150)
        lstrcpynA(full, tmp, MAX_PATH);

    lstrcpynA(g_docDir, full, MAX_PATH);
    if (!PatchIat("SHELL32.dll", "SHGetFolderPathA", (void *)My_SHGetFolderPathA, &orig,
                  "Documents folder redirected (SHGetFolderPathA)")) {
        g_docDir[0] = 0;
        return;
    }
    g_realGetFolder = (SHGetFolderPathA_t)orig;
    Log("  game data folder: %s\\World in Conflict", g_docDir);
    if (g_realGetFolder && g_realGetFolder(NULL, 0x05, NULL, 0, tmp) == S_OK) {
        _snprintf(raw, MAX_PATH, "%s\\World in Conflict", tmp);
        raw[MAX_PATH - 1] = 0;
        _snprintf(test, sizeof(test), "%s\\World in Conflict", g_docDir);
        test[sizeof(test) - 1] = 0;
        if (_stricmp(raw, test) && IsDir(raw) && !IsDir(test))
            Log("  Note: '%s' does not exist yet. To keep profile, saves and settings, copy '%s' there "
                "(game closed).", test, raw);
    }
}

/* code hooks (wic.exe 1.0.1.1 only) */
static LONGLONG g_qpcFirst;

/* Replacement for MI_Time::GetQPC(u64 *aReturnTime), __cdecl, returns bool in AL */
static unsigned char __cdecl hk_GetQPC(unsigned __int64 *out)
{
    LARGE_INTEGER c;
    LONGLONG d;
    QueryPerformanceCounter(&c);
    d = c.QuadPart - g_qpcFirst;
    if (d < 1)
        d = 1;
    *out = (unsigned __int64)d;
    return 1;
}

static DWORD k_ShooterValid = 0x006FEAA4, k_ShooterInvalid = 0x006FEC55;
static DWORD k_AgentValid = 0x0070FAFB, k_AgentInvalid = 0x0070FB1A;
static DWORD k_PosTracer = 0x00A02800, k_CaiSkip = 0x00807D6B;

/* EXG_Shooter::ParasiteUpdate: target pointer can be non-null but dead -> validate it (Nukem9). */
static __declspec(naked) void hk_Shooter(void)
{
    __asm {
        jz shooter_invalid
        push ecx
        push 1
        mov eax, [ecx]
        call dword ptr [eax + 0x10]
        test al, al
        pop ecx
        jz shooter_invalid
        jmp dword ptr [k_ShooterValid]
    shooter_invalid:
        jmp dword ptr [k_ShooterInvalid]
    }
}

/* WICG_AgentContainer::GetUnitsInRangeXZ: only unit ids (<512) may reach EXCO_LOSSet (Nukem9). */
static __declspec(naked) void hk_Agent(void)
{
    __asm {
        movzx eax, word ptr [eax + 0xC0]
        lea edx, [ebp + edx * 4]
        cmp eax, 512
        jge agent_invalid
        jmp dword ptr [k_AgentValid]
    agent_invalid:
        jmp dword ptr [k_AgentInvalid]
    }
}

/* EX_CAI_Platoon::AssesSituation: after logging "no groups", skip the null dereference (Nukem9). */
static __declspec(naked) void hk_Cai(void)
{
    __asm {
        call dword ptr [k_PosTracer]
        add esp, 0x10
        jmp dword ptr [k_CaiSkip]
    }
}

/* MF_File::ExtractExtension (edx = path, result in eax, ecx/edx free): the original scans backwards from the
   end and, for a name without '.', '/' or '\\', keeps reading before the start of the string (Nukem9).
   Same result with a forward scan. */
static const char *ExtractExtensionC(const char *p)
{
    const char *dot = NULL;
    if (!p)
        return (const char *)0x00CF2D5C;
    for (; *p; p++) {
        if (*p == '/' || *p == '\\')
            dot = NULL;
        else if (*p == '.')
            dot = p;
    }
    return dot ? dot + 1 : p;
}

static __declspec(naked) void hk_ExtractExtension(void)
{
    __asm {
        push edx
        call ExtractExtensionC
        add esp, 4
        ret
    }
}

/* EX3D_Render::QueryModes (DX10): only take the configured adapter if it has at least one output (device+0 = number of outputs); otherwise the next line reads its empty output list (Nukem9). */
static DWORD k_QmNext = 0x00B092BB, k_QmMatch = 0x00B0930F;
static __declspec(naked) void hk_QueryModes(void)
{
    __asm {
        cmp dword ptr [esi + 0x18], edx
        jne qm_next
        cmp dword ptr [esi], 0
        je qm_next
        jmp dword ptr [k_QmMatch]
    qm_next:
        jmp dword ptr [k_QmNext]
    }
}

/* Console command SwitchFullscreen (bound to Alt+Enter / Alt+Return by the game) */
static unsigned char __cdecl hk_SwitchFullscreen(char *out)
{
    const char *msg = TR("WicFix: fullscreen switch blocked.", "WicFix: Vollbild-Umschaltung gesperrt.");   /* < 45 bytes */
    if (out)
        lstrcpynA(out, msg, 45);
    Log("Alt+Enter: switch to exclusive fullscreen blocked (borderless mode stays)");
    return 1;
}

static int g_blockAltEnter;                 /* BlockAltEnter now (menu) */
static DWORD k_SwitchFsOrig = 0x00B32AC5;
static __declspec(naked) void SwitchFsStub(void)
{
    __asm {
        cmp g_blockAltEnter, 0
        je fs_original
        jmp hk_SwitchFullscreen
    fs_original:
        mov eax, 0x00E1E664
        mov eax, [eax]
        jmp dword ptr [k_SwitchFsOrig]
    }
}

/* after the briefing ([WicFix] WaitForClick / NoClickToContinue) */
/* Single player loading screen */
static int g_briefWait;

static int __cdecl BriefWait(void)
{
    if (!g_briefWait)
        return 0;
    __try {
        DWORD p = *(volatile DWORD *)0x00E30B00;                          /* local player */
        if (!p || *(volatile BYTE *)(p + 0x11418) || *(volatile DWORD *)0x00E30D40)   /* multiplayer / Massgate */
            return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    Log("Briefing: the mission starts with a click");
    return 1;
}

static DWORD k_BriefShow = 0x00B550F8, k_BriefHide = 0x00B55104;
static __declspec(naked) void hk_BriefButton(void)
{
    __asm {
        call edx                 /* GetState of the gauge: 0 = no voice-over */
        test eax, eax
        jz brief_show
        call BriefWait
        test eax, eax
        jnz brief_show
        jmp dword ptr [k_BriefHide]
    brief_show:
        jmp dword ptr [k_BriefShow]
    }
}

/* frame limiter ([WicFix] MaxFps) */
/* The game has no real frame cap */
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
typedef HANDLE(WINAPI *CreateWaitableTimerExW_t)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
typedef unsigned char(__stdcall *AppUpdate_t)(void *app);

static LONGLONG g_qpcFreq;
static LONGLONG g_fpsPeriod;
static LONGLONG g_fpsNext;                  /* when the current frame may end; 0 = resync */
static LONGLONG g_fpsSpin;
static HANDLE g_fpsTimer;
static int g_fpsLimit;                      /* limit in use */
static DWORD g_fpsStepBits = 0xFFFFFFFF;    /* last MI_Time+0x14 seen (float bits) */
static LONGLONG g_fpsStatT0;
static DWORD g_fpsFrames, g_fpsWaited, g_fpsStatSecs = 30;

/* One pacing step. *next = when the current frame may end (0 = unknown) */
static LONGLONG FpsPace(LONGLONG now, LONGLONG period, LONGLONG *next)
{
    LONGLONG due = *next;
    if (!due || now - due > period) {
        *next = now + period;
        return 0;
    }
    *next = due + period;               /* keep the cadence */
    return now < due ? due : 0;
}

/* Limit to use */
static int FpsLimitFor(int maxFps, float step)
{
    int n;
    if (!(step >= 0.001f))
        return maxFps;
    n = step >= 0.1f ? 10 : (int)(1.0f / step + 0.5f);
    return n < maxFps ? n : maxFps;
}

static void FpsSetLimit(int n)
{
    g_fpsLimit = n;
    g_fpsPeriod = (g_qpcFreq + n / 2) / n;
    g_fpsNext = 0;
}

static void FpsWaitUntil(LONGLONG due)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    if (due - t.QuadPart > g_fpsSpin) {
        if (g_fpsTimer) {
            LARGE_INTEGER rel;
            rel.QuadPart = -((due - t.QuadPart - g_fpsSpin) * 10000000 / g_qpcFreq);
            if (SetWaitableTimer(g_fpsTimer, &rel, 0, NULL, NULL, FALSE))
                WaitForSingleObject(g_fpsTimer, 1000);
        } else {
            do {
                Sleep(1);
                QueryPerformanceCounter(&t);
            } while (due - t.QuadPart > g_fpsSpin);
        }
    }
    do {
        YieldProcessor();
        QueryPerformanceCounter(&t);
    } while (t.QuadPart < due);
}

static void FpsLimit(void)
{
    LARGE_INTEGER now;
    LONGLONG due;
    DWORD mt, bits;
    if (!cfg.maxFps) {
        g_fpsNext = 0;
        return;
    }
    if (*(volatile BYTE *)0x00E1EE27) {   /* app states 0xE/0x10 */
        g_fpsNext = 0;
        return;
    }
    __try {
        mt = *(volatile DWORD *)0x00E17CFC;                /* MI_Time* */
        bits = mt ? *(volatile DWORD *)(mt + 0x14) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        bits = 0;
    }
    if (bits != g_fpsStepBits) {
        float step;
        int n;
        g_fpsStepBits = bits;
        memcpy(&step, &bits, sizeof(step));
        n = FpsLimitFor(cfg.maxFps, step);
        if (n != g_fpsLimit) {
            if (n < cfg.maxFps)
                Log("FPS limiter: %d fps - the game's own MaxFPS option / battery mode sets a time step of %.1f ms, "
                    "more frames would make the game run too fast", n, step * 1000.0f);
            else
                Log("FPS limiter: %d fps (MaxFps)", n);
            FpsSetLimit(n);
        }
    }
    QueryPerformanceCounter(&now);
    due = FpsPace(now.QuadPart, g_fpsPeriod, &g_fpsNext);
    g_fpsFrames++;
    if (due) {
        g_fpsWaited++;
        FpsWaitUntil(due);
    }
    if (!g_fpsStatT0) {
        g_fpsStatT0 = now.QuadPart;
    } else if (now.QuadPart - g_fpsStatT0 >= g_fpsStatSecs * g_qpcFreq) {
        LONGLONG dt = now.QuadPart - g_fpsStatT0;
        DWORD fps10 = (DWORD)((LONGLONG)g_fpsFrames * 10 * g_qpcFreq / dt);
        Log("FPS limiter: %u.%u fps on average over %u s (limit %d), waited in %u%% of the frames", fps10 / 10,
            fps10 % 10, (DWORD)(dt / g_qpcFreq), g_fpsLimit, g_fpsFrames ? g_fpsWaited * 100 / g_fpsFrames : 0);
        g_fpsStatT0 = now.QuadPart;
        g_fpsFrames = g_fpsWaited = 0;
        g_fpsStatSecs = 600;
    }
}

/* Replaces the call of EX_App::Update in WinMain's loop (0xB2F2CE) */
static unsigned char __stdcall hk_AppUpdate(void *app)
{
    unsigned char r = ((AppUpdate_t)0x00B35940)(app);
    FpsLimit();
    HeapGuard_Frame();
    return r;
}

/* QPC frequency and the timer; 0 = no performance counter */
static int FpsInit(void)
{
    CreateWaitableTimerExW_t cwt;
    LARGE_INTEGER f;
    if (!QueryPerformanceFrequency(&f) || f.QuadPart < 1000)
        return 0;
    g_qpcFreq = f.QuadPart;
    cwt = (CreateWaitableTimerExW_t)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateWaitableTimerExW");
    g_fpsTimer = cwt ? cwt(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS) : NULL;
    g_fpsSpin = g_qpcFreq / (g_fpsTimer ? 1000 : 500);
    return 1;
}

static int g_fpsHooked;

static void InstallFpsLimiter(void)
{
    static const BYTE e[] = { 0xE8, 0x6D, 0x66, 0x00, 0x00 };   /* call 0xB35940 EX_App::Update */
    char what[128];
    if (!FpsInit()) {
        Log("  [skipped] FPS limiter: no performance counter");
        g_skipped++;
        return;
    }
    if (cfg.maxFps) {
        FpsSetLimit(cfg.maxFps);
        _snprintf(what, sizeof(what), "FPS limiter: at most %d frames per second (MaxFps, %s)", cfg.maxFps,
                  g_fpsTimer ? "high-resolution timer" : "Sleep(1), no high-resolution timer in this Windows");
        what[sizeof(what) - 1] = 0;
    } else
        lstrcpynA(what, "FPS limiter: off (MaxFps=0), can be switched on in the menu", sizeof(what));
    g_fpsHooked = PatchCall(0x00B2F2CE, (void *)hk_AppUpdate, e, sizeof(e), what);
    if (!g_fpsHooked && g_fpsTimer) {
        CloseHandle(g_fpsTimer);
        g_fpsTimer = NULL;
    }
}

/* extra start switches ([WicFix] ExtraSwitches) */
typedef unsigned char(__cdecl *CmdParse_t)(const char *line);
static char g_cmdLine[1024];

/* out = "<extra> <cmd>"; returns its length */
static int MergeCmdLine(char *out, int cap, const char *extra, const char *cmd)
{
    _snprintf(out, cap, "%s%s%s", extra, extra[0] && cmd[0] ? " " : "", cmd);
    out[cap - 1] = 0;
    return lstrlenA(out);
}

static unsigned char CmdParse(const char *cmd, const char *from)
{
    int n;
    if (!cmd)
        return ((CmdParse_t)0x009FA880)(cmd);
    n = MergeCmdLine(g_cmdLine, sizeof(g_cmdLine), g_extraSw, cmd);
    Log("Command line (%s + ExtraSwitches): '%.255s'%s", from, g_cmdLine,
        n > 255 ? " - the game keeps only these first 255 characters" : "");
    return ((CmdParse_t)0x009FA880)(g_cmdLine);
}

static unsigned char __cdecl hk_CmdParseArgs(const char *cmd) { return CmdParse(cmd, "start arguments"); }
static unsigned char __cdecl hk_CmdParseFile(const char *cmd) { return CmdParse(cmd, "wiccmdline.txt"); }

/* switches of the menu (settings.c) */
/* Small patches that can be switched while the game runs */
typedef struct { DWORD va; BYTE n; BYTE org[6], rep[6]; const char *on; int ok; } Switch;
enum { SW_ALTTAB, SW_NOCLICK, SW_COUNT };
static Switch g_sw[SW_COUNT] = {
    { 0x00B2E101, 6, { 0x8B, 0x0D, 0xB4, 0x4F, 0xE1, 0x00 }, { 0xE9, 0x1E, 0x01, 0x00, 0x00, 0x00 }, "Alt-Tab is ignored", 0 },
    /* after " Finished loading " */
    { 0x00B31C76, 2, { 0x74, 0x05 }, { 0x90, 0x90 }, "missions start without 'click to continue'", 0 },
};
static int g_altEnterHooked, g_briefHooked;

static void InstallSwitches(void)
{
    int on[SW_COUNT], i;
    on[SW_ALTTAB] = cfg.ignoreAltTab;
    on[SW_NOCLICK] = cfg.noClickToContinue;
    for (i = 0; i < SW_COUNT; i++) {
        Switch *w = &g_sw[i];
        if (on[i])
            w->ok = PatchCode(w->va, w->org, w->n, w->rep, w->n, w->on);
        else
            w->ok = !memcmp((void *)w->va, w->org, w->n);
    }
}

static int SwitchIs(int i) { return g_sw[i].ok && !memcmp((void *)g_sw[i].va, g_sw[i].rep, g_sw[i].n); }

static void SwitchSet(int i, int on)
{
    Switch *w = &g_sw[i];
    if (!w->ok || SwitchIs(i) == (on != 0))
        return;
    if (!SwitchIs(i) && memcmp((void *)w->va, w->org, w->n)) {
        w->ok = 0;
        Log("  [skipped] %s: bytes at %08X do not match", w->on, w->va);
        return;
    }
    if (!WriteMem((void *)w->va, on ? w->rep : w->org, w->n))
        Log("  [ERROR] %s: writing at %08X failed", w->on, w->va);
}

const char *Wf_Version(void) { return WICFIX_VER; }
void Wf_Counts(int *ok, int *skipped) { *ok = g_ok; *skipped = g_skipped; }
const char *Wf_LogDir(void) { return g_logDir[0] ? g_logDir : g_dir; }

int Wf_Can(int opt)
{
    switch (opt) {
    case WL_MAXFPS:   return g_fpsHooked;
    case WL_ALTENTER: return g_altEnterHooked;
    case WL_ALTTAB:   return g_sw[SW_ALTTAB].ok;
    case WL_BRIEF:    return g_briefHooked && g_sw[SW_NOCLICK].ok;
    }
    return 1;
}

int Wf_Get(int opt)
{
    switch (opt) {
    case WL_MAXFPS:   return cfg.maxFps;
    case WL_SHOWFPS:  return cfg.showFps != 0;
    case WL_ALTENTER: return g_blockAltEnter;
    case WL_ALTTAB:   return SwitchIs(SW_ALTTAB);
    case WL_LOG:      return cfg.log != 0;
    case WL_MEMLOG:   return cfg.memLog != 0;
    case WL_BRIEF:    return cfg.noClickToContinue ? WBR_ATONCE : cfg.waitForClick ? WBR_WAIT : WBR_ORIGINAL;
    case WL_KEEPLOGS: return cfg.keepLogs;
    }
    return 0;
}

/* Log on/off from the menu */
static void SetLog(int on)
{
    HANDLE h;
    if (on == (cfg.log != 0))
        return;
    if (!on) {
        Log("Log switched off in the menu");
        cfg.log = 0;
        EnterCriticalSection(&g_cs);
        h = g_log;
        g_log = INVALID_HANDLE_VALUE;
        LeaveCriticalSection(&g_cs);
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        return;
    }
    cfg.log = 1;
    if (g_logPath[0]) {
        h = CreateFileA(g_logPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE)
            SetFilePointer(h, 0, NULL, FILE_END);
        g_log = h;
    } else
        OpenLog();
    Log("WicFix " WICFIX_VER ": log switched on in the menu (%d fixes active, %d skipped)", g_ok, g_skipped);
}

void Wf_Set(int opt, int v)
{
    switch (opt) {
    case WL_MAXFPS:
        if (!g_fpsHooked)
            return;
        cfg.maxFps = v < 1 ? 0 : v < 30 ? 30 : v > 1000 ? 1000 : v;
        g_fpsLimit = 0;
        g_fpsStepBits = 0xFFFFFFFF;
        g_fpsNext = g_fpsStatT0 = 0;
        g_fpsFrames = g_fpsWaited = 0;
        g_fpsStatSecs = 30;
        break;
    case WL_SHOWFPS:
        cfg.showFps = v != 0;
        break;
    case WL_ALTENTER:
        cfg.blockAltEnter = g_blockAltEnter = v != 0;
        break;
    case WL_ALTTAB:
        cfg.ignoreAltTab = v != 0;
        SwitchSet(SW_ALTTAB, v);
        break;
    case WL_LOG:
        SetLog(v != 0);
        break;
    case WL_MEMLOG:
        cfg.memLog = v != 0;
        if (v)
            StartMemThread();
        break;
    case WL_BRIEF:
        cfg.noClickToContinue = v == WBR_ATONCE;
        cfg.waitForClick = v == WBR_WAIT;
        g_briefWait = cfg.waitForClick;
        SwitchSet(SW_NOCLICK, cfg.noClickToContinue);
        break;
    case WL_KEEPLOGS:
        cfg.keepLogs = v < 0 ? 0 : v > 50 ? 50 : v;
        break;
    }
}

static void ApplyWicCodeFixes(void)
{
    if (cfg.memoryGuard)
        HeapGuard_Install();
    if (cfg.ioThreads) {
        static const BYTE e[] = { 0x6A, 0xFF };
        BYTE r[2];
        r[0] = 0x6A;
        r[1] = (BYTE)cfg.ioThreads;
        PatchCode(0x00B6E7D2, e, sizeof(e), r, sizeof(r), "network threads limited (MSB_IoCore)");
    }
    if (cfg.timerFix) {
        static const BYTE e[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x6A, 0xFF };
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        g_qpcFirst = c.QuadPart - 1;
        PatchJmp(0x009FF990, (void *)hk_GetQPC, e, sizeof(e), "timer fix (MI_Time::GetQPC)");
    }
    if (cfg.crashFixes) {
        static const BYTE eUaf[] = { 0xE8, 0x2E, 0x61, 0x5D, 0x00 };
        static const BYTE rUaf[] = { 0x90, 0x90, 0x90, 0x90, 0x90 };
        static const BYTE eSht[] = { 0x0F, 0x84, 0xB1, 0x01, 0x00, 0x00 };
        static const BYTE eAgt[] = { 0x0F, 0xB7, 0x80, 0xC0, 0x00, 0x00, 0x00, 0x8D, 0x54, 0x95, 0x00 };
        static const BYTE eCai[] = { 0xE8, 0xC7, 0xAA, 0x1F, 0x00, 0x83, 0xC4, 0x10 };
        PatchCode(0x004287BD, eUaf, sizeof(eUaf), rUaf, sizeof(rUaf), "crash fix: MC_Str use-after-free");
        PatchJmp(0x006FEA9E, (void *)hk_Shooter, eSht, sizeof(eSht), "crash fix: EXG_Shooter dead target");
        PatchJmp(0x0070FAF0, (void *)hk_Agent, eAgt, sizeof(eAgt), "crash fix: WICG_AgentContainer line of sight");
        PatchJmp(0x00807D34, (void *)hk_Cai, eCai, sizeof(eCai), "crash fix: EX_CAI_Platoon null pointer");
    }
    if (cfg.moreCrashFixes) {
        static const BYTE eExt[] = { 0x85, 0xD2, 0x75, 0x06, 0xB8 };
        static const BYTE eQm[] = { 0x39, 0x56, 0x18, 0x74, 0x54 };
        PatchJmp(0x009FCBB0, (void *)hk_ExtractExtension, eExt, sizeof(eExt),
                 "crash fix: file name without extension (MF_File::ExtractExtension)");
        PatchJmp(0x00B092B6, (void *)hk_QueryModes, eQm, sizeof(eQm),
                 "crash fix: DX10 graphics adapter without display output (QueryModes)");
    }
    if (cfg.noErrorReport) {
        static const BYTE e[] = { 0x64, 0xA1, 0x00, 0x00, 0x00, 0x00 };
        static const BYTE r[] = { 0xC3 };
        PatchCode(0x009FEB10, e, sizeof(e), r, sizeof(r), "no Windows error report after a crash (ReportFault)");
    }
    if (cfg.fastShaderCache) {
        static const BYTE e[] = { 0x8B, 0x4C, 0x24, 0x14, 0x6A };
        static const BYTE r[] = { 0xE9, 0xCA, 0x00, 0x00, 0x00 };   /* jmp 0xA8024B */
        PatchCode(0x00A8017C, e, sizeof(e), r, sizeof(r), "faster loading: shader cache without source compare");
    }
    {
        static const BYTE e[] = { 0xA1, 0x64, 0xE6, 0xE1, 0x00 };
        g_blockAltEnter = cfg.blockAltEnter != 0;
        g_altEnterHooked = PatchJmp(0x00B32AC0, (void *)SwitchFsStub, e, sizeof(e),
                                    g_blockAltEnter ? "Alt+Enter blocked (no exclusive fullscreen)"
                                                    : "Alt+Enter allowed (BlockAltEnter=0), can be blocked in the menu");
    }
    if (cfg.noMAdHoc) {
        static const BYTE e[] = { 0x68, 0x00, 0x98, 0xD2, 0x00, 0xFF, 0xD6 };
        static const BYTE r[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x31, 0xC0 };
        PatchCode(0x009D999A, e, sizeof(e), r, sizeof(r), "MAdHoc.dll is not loaded");
    }
    InstallSwitches();
    if (cfg.keepDx10) {
        /* options save */
        static const BYTE gog[] = { 0xB9, 0x00, 0x00, 0x00, 0x00, 0x90 };   /* mov ecx,0 / nop */
        static const BYTE org[] = { 0x8B, 0x8F, 0xFC, 0x02, 0x00, 0x00 };   /* mov ecx,[edi+0x2FC] */
        if (memcmp((void *)0x0099A99E, org, sizeof(org)) == 0)
            Log("  [ok] DX10 checkbox is saved (this exe was not changed there)");
        else
            PatchCode(0x0099A99E, gog, sizeof(gog), org, sizeof(org), "DX10 checkbox is saved again (Game Options.txt)");
    }

    /* 1.8 engine options */
    InstallFpsLimiter();
    if (cfg.skipIntro) {
        static const BYTE e[] = { 0x0F, 0x84, 0x9E, 0x00, 0x00, 0x00 };
        static const BYTE r[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
        PatchCode(0x00B3416B, e, sizeof(e), r, sizeof(r), "intro videos skipped (as -nointro)");
    }
    if (cfg.keepMouseSpeed) {
        /* SetMouseSpeed 0x98C180 */
        static const BYTE e[] = { 0x51, 0x80, 0x3D, 0xBB, 0xF2, 0xE1, 0x00, 0x00 };   /* push ecx / cmp [0xE1F2BB],0 */
        static const BYTE r[] = { 0xB0, 0x01, 0xC3 };                                 /* mov al,1 / ret */
        PatchCode(0x0098C180, e, sizeof(e), r, sizeof(r), "Windows mouse pointer speed is kept (SetMouseSpeed)");
    }
    {
        static const BYTE e[] = { 0xFF, 0xD2, 0x85, 0xC0, 0x75, 0x0C };   /* call edx / test eax,eax / jne 0xB55104 */
        g_briefWait = cfg.waitForClick && !cfg.noClickToContinue;
        g_briefHooked = PatchJmp(0x00B550F2, (void *)hk_BriefButton, e, sizeof(e),
                                 g_briefWait ? "missions wait for a click after the briefing (WaitForClick)"
                                             : "after the briefing: as set, can be changed in the menu");
    }
    if (g_extraSw[0]) {
        static const BYTE e1[] = { 0xE8, 0x88, 0xB1, 0xEC, 0xFF };   /* call 0x9FA880 (start arguments) */
        static const BYTE e2[] = { 0xE8, 0x49, 0xB1, 0xEC, 0xFF };   /* call 0x9FA880 (wiccmdline.txt) */
        Log("  ExtraSwitches: '%s'", g_extraSw);
        PatchCall(0x00B2F6F3, (void *)hk_CmdParseArgs, e1, sizeof(e1), "ExtraSwitches added to the start arguments");
        PatchCall(0x00B2F732, (void *)hk_CmdParseFile, e2, sizeof(e2), "ExtraSwitches added to wiccmdline.txt");
    }
}

/* entry point hook: runs after all imports are resolved, before CRT */
static DWORD g_entry;
static BYTE g_entryOrig[5];

static void __cdecl OnEntry(void)
{
    WriteMem((void *)g_entry, g_entryOrig, sizeof(g_entryOrig));
    Log("Applying fixes:");

    SetupCpu();
    PatchIat("KERNEL32.dll", "GetSystemInfo", (void *)My_GetSystemInfo, NULL, "processor count limited (GetSystemInfo)");
    if (cfg.noThreadPinning)
        PatchIat("KERNEL32.dll", "SetThreadAffinityMask", (void *)My_SetThreadAffinityMask, NULL,
                 "pinning to CPU 0-1 removed (SetThreadAffinityMask)");
    SetupDocumentsFolder();
    if (g_host == HOST_WIC) {
        ApplyWicCodeFixes();
        Cheats_Install();
    } else
        Log("  (wic_online.exe / wic_ds.exe: processor and folder fixes only)");

    Log("Done: %d fixes active, %d skipped.", g_ok, g_skipped);

    if (g_host == HOST_WIC && cfg.debugLog) {
        static const BYTE e[] = { 0xE8, 0x16, 0x07, 0x00, 0x00 };   /* call 0xB2F6A0 */
        OpenDebugLog();
        if (g_dbg != INVALID_HANDLE_VALUE &&
            !PatchCall(0x00B2EF85, (void *)hk_ParseCmdLine, e, sizeof(e), "diagnostics: write the game's messages")) {
            CloseHandle(g_dbg);
            g_dbg = INVALID_HANDLE_VALUE;
        }
    }
    if (cfg.memLog)
        StartMemThread();
}

static __declspec(naked) void EntryStub(void)
{
    __asm {
        pushad
        pushfd
        call OnEntry
        popfd
        popad
        jmp dword ptr [g_entry]
    }
}

static void InstallEntryHook(void)
{
    BYTE j[5];
    g_entry = (DWORD)(g_base + Nt(g_base)->OptionalHeader.AddressOfEntryPoint);
    memcpy(g_entryOrig, (void *)g_entry, sizeof(g_entryOrig));
    j[0] = 0xE9;
    *(DWORD *)(j + 1) = (DWORD)EntryStub - (g_entry + 5);
    if (!WriteMem((void *)g_entry, j, sizeof(j)))
        Log("ERROR: the entry point could not be redirected, WicFix inactive.");
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t sysPath[MAX_PATH];
        char probe[MAX_PATH];
        HMODULE real;
        int i;
        UINT len;

        DisableThreadLibraryCalls(inst);
        g_self = inst;
        InitializeCriticalSection(&g_cs);
        g_t0 = GetTickCount();

        len = GetSystemDirectoryW(sysPath, MAX_PATH);
        if (len == 0 || len > MAX_PATH - 14)
            return FALSE;
        lstrcatW(sysPath, L"\\version.dll");
        real = LoadLibraryW(sysPath);
        if (!real)
            return FALSE;
        for (i = 0; i < NFWD; i++)
            g_fwd[i] = GetProcAddress(real, g_fwdNames[i]);

        /* 2. config, log, host check */
        LoadConfig(inst);
        g_host = DetectHost();
        if (g_host == HOST_NONE) {
            DWORD n = GetModuleFileNameA(NULL, probe, MAX_PATH);
            if (n && n < MAX_PATH)
                ReportUnsupportedExe(probe);
            return TRUE;
        }
        OpenLog();
        Log("WicFix " WICFIX_VER " - World in Conflict 1.0.1.1 (%s), menu language %s (%s)",
            g_host == HOST_WIC ? "wic.exe" : g_host == HOST_WIC_ONLINE ? "wic_online.exe" : "wic_ds.exe",
            g_de ? "German" : "English", g_langFrom);
        CheckLaa();
        WriteDefaultIni();
        for (i = 0; i < NFWD; i++)
            if (!g_fwd[i])
                Log("Note: version.dll!%s is missing in the system", g_fwdNames[i]);

        if (!cfg.enabled) {
            Log("Enabled=0 in wicfix.ini: no changes.");
            return TRUE;
        }
        _snprintf(probe, MAX_PATH, "%swic_cl_hook.dll", g_dir);
        if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES) {
            Log("wic_cl_hook.dll (Nukem9 client fix) found: WicFix stays inactive to avoid double patches.");
            return TRUE;
        }
        InstallEntryHook();
    }
    return TRUE;
}
