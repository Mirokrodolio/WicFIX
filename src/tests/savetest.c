/* Test harness for mod_save.c (quicksave / quickload, 1.8) outside the game */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdarg.h>
#include "../mod_save.c"

int g_de;
BYTE g_cheatActive;
static DWORD f_fakeGame;
static wchar_t s_msg[256];
static int s_logs;

void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("  log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
    s_logs++;
}
static int s_bad, s_menu;
#define CHK(name, cond) do { int ok_ = (cond) != 0; s_bad += !ok_; printf("RESULT %s: %s (exp ok)\n", name, ok_ ? "ok" : "FAIL"); } while (0)
int Menu_IsOpen(void) { return s_menu; }
DWORD Cheat_SpGame(void) { return f_fakeGame; }
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...)
{
    va_list a;
    (void)ms;
    va_start(a, fmt);
    _vsnwprintf(s_msg, 255, fmt, a);
    s_msg[255] = 0;
    va_end(a);
}

/* fake memory */
static BYTE g_space[0xB80000];
static const DWORD k_codePages[] = { 0x00401000, 0x0074B000, 0x00786000, 0x00990000, 0x00BB9000 };
static BYTE *f_p, *f_h, *f_ui, *f_sess, *f_node, *f_mapinfo, *f_cfg;
static DWORD f_game;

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
    return 1;
}

static void Put(DWORD va, const BYTE *b, SIZE_T n) { memcpy((void *)va, b, n); }
#define W32(a, v) (*(DWORD *)(DWORD)(a) = (DWORD)(v))
#define B8(a) (*(BYTE *)(DWORD)(a))

/* fake save list */
enum { WRITE_OK, WRITE_NONE, WRITE_SMALL, WRITE_STALE };
#define NSLOT 10
static const wchar_t *const k_slotName[NSLOT] = { L"Quicksave 1", L"Quicksave 2", L"Schnellspeicherung 1", L"Schnellspeicherung 2",
    L"WicFix Autosave 1", L"WicFix Autosave 2", L"WicFix Autosave 3",
    L"WicFix Auto-Speicherung 1", L"WicFix Auto-Speicherung 2", L"WicFix Auto-Speicherung 3" };
static struct { int present; BYTE entry[0x40]; char path[MAX_PATH]; } g_slot[NSLOT];
static char t_dir[MAX_PATH];
static int g_fileNo;

static int SlotOf(const wchar_t *name)
{
    int i;
    for (i = 0; i < NSLOT; i++)
        if (name && !wcscmp(name, k_slotName[i]))
            return i;
    return -1;
}

static DWORD __cdecl FakeFind(const wchar_t *name)
{
    int i = SlotOf(name);
    return i >= 0 && g_slot[i].present ? (DWORD)g_slot[i].entry : 0;
}

/* 0x990CB0 stand-in: eax = mgr, push name, ret 4, keeps ebx/esi/edi/ebp */
static __declspec(naked) void T_Find(void)
{
    __asm {
        push ecx
        push edx
        push dword ptr [esp + 12]
        call FakeFind
        add esp, 4
        pop edx
        pop ecx
        ret 4
    }
}

static void SetAge(int i, int seconds)
{
    FILETIME ft;
    ULONGLONG t;
    HANDLE f = CreateFileA(g_slot[i].path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    GetSystemTimeAsFileTime(&ft);
    t = (((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime) - (ULONGLONG)seconds * 10000000ULL;
    ft.dwLowDateTime = (DWORD)t;
    ft.dwHighDateTime = (DWORD)(t >> 32);
    SetFileTime(f, NULL, NULL, &ft);
    CloseHandle(f);
}

static int FileThere(int i) { return GetFileAttributesA(g_slot[i].path) != INVALID_FILE_ATTRIBUTES; }

static void DropSlot(int i)   /* as 0x990E40: entry and file gone */
{
    if (g_slot[i].present)
        DeleteFileA(g_slot[i].path);
    g_slot[i].present = 0;
}

/* as Save 0x9927E0 + 0x992640 */
static void MakeSlot(int i, int mode)
{
    HANDLE f;
    DropSlot(i);
    sprintf(g_slot[i].path, "%s\\qs_test_%d.tmp", t_dir, ++g_fileNo);
    memset(g_slot[i].entry, 0, sizeof(g_slot[i].entry));
    W32(g_slot[i].entry + 8, k_slotName[i]);
    W32(g_slot[i].entry + E_PATH, g_slot[i].path);
    g_slot[i].present = 1;
    if (mode == WRITE_NONE)
        return;
    f = CreateFileA(g_slot[i].path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    SetFilePointer(f, mode == WRITE_SMALL ? 0xE05E : 0x30000, NULL, FILE_BEGIN);
    SetEndOfFile(f);
    CloseHandle(f);
    if (mode == WRITE_STALE)
        SetAge(i, 3600);
}

static void ClearSlots(void)
{
    int i;
    for (i = 0; i < NSLOT; i++)
        DropSlot(i);
}

static void Setup(void)
{
    static const BYTE kReset[] = { 0xC6, 0x47, 0x21, 0x00, 0xC6, 0x47, 0x20, 0x00, 0xC3 };   /* h+0x21 = h+0x20 = 0 */
    static const BYTE kPrintf[] = { 0x8B, 0x4C, 0x24, 0x08, 0x89, 0x08, 0xC3 };            /* [eax] = name pointer */
    static const BYTE kReq[] = { 0xC6, 0x81, 0x96, 0x20, 0x13, 0x00, 0x01, 0xC3 };          /* the game's own 0x74BD40 */
    static const BYTE kCfgFind[] = { 0x8B, 0xC1, 0xC2, 0x08, 0x00 };                       /* return the node, ret 8 */
    static const BYTE kCfgVal[] = { 0x8B, 0x41, 0x08, 0xC3 };                               /* return [node+8] */
    BYTE kFind[7] = { 0xB8, 0, 0, 0, 0, 0xFF, 0xE0 };                                      /* mov eax, T_Find; jmp eax */
    *(DWORD *)(kFind + 1) = (DWORD)T_Find;
    Put(FN_SAVERESET, kReset, sizeof(kReset));
    Put(FN_STRPRINTF, kPrintf, sizeof(kPrintf));
    Put(FN_FINDSAVE, kFind, sizeof(kFind));
    Put(FN_REQLOAD, kReq, sizeof(kReq));
    Put(FN_CFGFIND, kCfgFind, sizeof(kCfgFind));
    Put(FN_CFGVALUE, kCfgVal, sizeof(kCfgVal));
    W32(VT_IGAME + 0x19C, FN_REQLOAD);

    f_p = (BYTE *)VirtualAlloc(NULL, 0x13000, MEM_COMMIT, PAGE_READWRITE);
    f_h = (BYTE *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    f_ui = (BYTE *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    f_sess = (BYTE *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    f_node = (BYTE *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    f_mapinfo = (BYTE *)VirtualAlloc(NULL, 0x3000, MEM_COMMIT, PAGE_READWRITE);
    f_cfg = (BYTE *)VirtualAlloc(NULL, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    f_game = (DWORD)VirtualAlloc(NULL, 0x133000, MEM_COMMIT, PAGE_READWRITE);
    f_fakeGame = f_game;

    W32(f_p, VT_EXP_PLAYER);
    W32(G_PLAYER, f_p);
    W32(f_p + P_GAMEMODE, VT_GAMEMODE);
    W32(f_p + P_GAMEMODE + 0x10, 1);
    W32(f_p + P_UI, f_ui);
    W32(f_p + P_SAVE, f_h);
    W32(f_p + P_SESSION, f_sess);
    W32(f_h, VT_SAVEHANDLER);
    W32(f_ui, VT_UIHANDLER);
    W32(f_ui + UI_HUDPTR, f_sess);      /* as in the game: the HUD byte is session+0 */
    f_sess[0] = 1;                      /* HUD shown */
    W32(G_APP, (DWORD)f_sess - 0x6B8);  /* session = EX_App+0x6B8 */
    W32(f_game + 8, VT_IGAME);
    W32(G_GAMEHANDLER, f_game + 8);
    lstrcpynA((char *)f_node + 0x100, "tutorial_map", 64);
    W32(f_node + 8, f_node + 0x100);
    lstrcpynA((char *)f_mapinfo + 0x2000, "usfarmland1", 64);
    W32(f_mapinfo + 0x29B8, f_mapinfo + 0x2000);
    W32(f_cfg + 0x1C, f_node);
    W32(G_CONFIG, f_cfg);
    W32(G_MAPINFO, f_mapinfo);
    W32(G_SAVEMGR, f_cfg + 0x800);     /* any non-null manager */
    GetCurrentDirectoryA(sizeof(t_dir), t_dir);
}

static void Tick(void) { Save_Tick(f_game, (DWORD)f_p); }
static void SaveKey(void) { s_msg[0] = 0; Save_Action(f_game, (DWORD)f_p); }
static void LoadKey(void) { s_msg[0] = 0; Load_Action(f_game, (DWORD)f_p); }
static void NoGap(void) { if (s_lastReq) s_lastReq -= SAVE_GAP_MS + 1; }
/* UpdateSave 0xBBA850 in two frames */
static void GameThumb(void) { if (B8(f_h + SH_REQ)) { B8(f_h + SH_REQ) = 0; B8(f_h + SH_SHOT) = 1; } }
static void GameSave(int mode)
{
    if (!B8(f_h + SH_SHOT))
        return;
    MakeSlot(SlotOf((const wchar_t *)RD(f_h + SH_NAME)), mode);
    B8(f_h + SH_SHOT) = 0;
    B8(f_h + SH_REQ) = 0;
    f_sess[0] = B8(f_h + SH_HUD);
}
/* a whole quicksave: key, 3 ticks, thumbnail frame, save frame, tick */
static void FullSave(int mode)
{
    int i;
    NoGap();
    SaveKey();
    for (i = 0; i < 3; i++)
        Tick();
    GameThumb();
    Tick();
    GameSave(mode);
    s_msg[0] = 0;
    Tick();
}

static void Gate(const char *name, DWORD va, BYTE on, const char *exp)
{
    BYTE old = B8(va);
    B8(va) = on;
    SaveKey();
    printf("RESULT gate %s: phase=%d hud=%d msg='%ls' (exp 0 1 '%s')\n", name, s_phase, f_sess[0], s_msg, exp);
    B8(va) = old;
}

static void SaveTests(void)
{
    int i, req[4];

    Gate("esc menu", (DWORD)f_ui + UI_ESCMENU, 1, "Close the game menu first");
    Gate("popup", (DWORD)f_ui + UI_POPUP, 1, "Close the game menu first");
    Gate("cutscene", (DWORD)f_p + P_CINEMA, 1, "Not possible during a cutscene");
    Gate("replay", G_REPLAY, 1, "Not possible in a replay");
    Gate("mission over", (DWORD)f_p + P_GAMEMODE + 0x10, 2, "Not possible now: the mission is over");
    Gate("game saving", (DWORD)f_h + SH_REQ, 1, "Still saving, try again in a moment");
    Gate("load pending", f_game + GAME_LOADREQ, 1, "A saved game is being loaded");
    lstrcpynA((char *)f_mapinfo + 0x2000, "tutorial_map", 64);
    SaveKey();
    printf("RESULT gate tutorial: phase=%d msg='%ls' (exp 0 'Not possible in the tutorial')\n", s_phase, s_msg);
    lstrcpynA((char *)f_mapinfo + 0x2000, "usfarmland1", 64);

    Tick();
    SaveKey();
    printf("RESULT armed: phase=%d hud=%d hudSaved=%d req=%d hideOverlay=%d msg='%ls' (exp 1 0 1 0 1 '')\n",
           s_phase, f_sess[0], B8(f_h + SH_HUD), B8(f_h + SH_REQ), ModSave_HideOverlay(), s_msg);
    for (i = 0; i < 3; i++) {
        Tick();
        req[i] = B8(f_h + SH_REQ);
    }
    printf("RESULT ticks: req after 1/2/3 = %d %d %d, phase=%d hideOverlay=%d name='%ls' (exp 0 0 1, 2 0 'Quicksave 1')\n",
           req[0], req[1], req[2], s_phase, ModSave_HideOverlay(), (const wchar_t *)RD(f_h + SH_NAME));
    GameThumb();
    Tick();
    printf("RESULT thumbnail frame: phase=%d (exp 2)\n", s_phase);
    GameSave(WRITE_OK);
    Tick();
    printf("RESULT saved: phase=%d hud=%d msg='%ls' slot1 file=%d (exp 0 1 'Quicksave 1 saved' 1)\n", s_phase, f_sess[0], s_msg, FileThere(0));

    SaveKey();
    printf("RESULT save within 2 s: phase=%d msg='%ls' (exp 0 'Still saving, try again in a moment')\n", s_phase, s_msg);

    FullSave(WRITE_OK);
    printf("RESULT second save: name='%ls' msg='%ls' slots=%d%d (exp 'Quicksave 2' 'Quicksave 2 saved' 11)\n",
           (const wchar_t *)RD(f_h + SH_NAME), s_msg, FileThere(0), FileThere(1));
    SetAge(0, 120);
    SetAge(1, 60);
    {
        char keep[MAX_PATH];
        lstrcpynA(keep, g_slot[1].path, MAX_PATH);
        FullSave(WRITE_OK);
        printf("RESULT third save (slot 1 older): name='%ls' msg='%ls' slot2 kept=%d (exp 'Quicksave 1' 'Quicksave 1 saved' 1)\n",
               (const wchar_t *)RD(f_h + SH_NAME), s_msg, g_slot[1].present && !strcmp(keep, g_slot[1].path) && FileThere(1));
    }
    SetAge(0, 10);
    SetAge(1, 60);
    FullSave(WRITE_OK);
    printf("RESULT fourth save (slot 2 older): name='%ls' msg='%ls' (exp 'Quicksave 2' 'Quicksave 2 saved')\n",
           (const wchar_t *)RD(f_h + SH_NAME), s_msg);

    /* failed write */
    SetAge(0, 100);
    SetAge(1, 50);
    FullSave(WRITE_NONE);
    printf("RESULT failed write: phase=%d hud=%d msg='%ls' slot1 entry=%d file=%d, slot2 file=%d (exp 0 1 "
           "'Quicksave failed (see wicfix.log), the previous quicksave is kept' 1 0, 1)\n",
           s_phase, f_sess[0], s_msg, g_slot[0].present, FileThere(0), FileThere(1));
    FullSave(WRITE_OK);
    printf("RESULT save after a failed write: name='%ls' msg='%ls' slot2 file=%d (exp 'Quicksave 1' 'Quicksave 1 saved' 1)\n",
           (const wchar_t *)RD(f_h + SH_NAME), s_msg, FileThere(1));
    SetAge(0, 10);
    SetAge(1, 50);
    FullSave(WRITE_SMALL);
    printf("RESULT cut-off file: name='%ls' msg='%ls' (exp 'Quicksave 2' 'Quicksave failed (see wicfix.log), the previous quicksave is kept')\n",
           (const wchar_t *)RD(f_h + SH_NAME), s_msg);
    FullSave(WRITE_STALE);
    printf("RESULT file older than the request: name='%ls' msg='%ls' (exp 'Quicksave 2' 'Quicksave failed (see wicfix.log), the previous quicksave is kept')\n",
           (const wchar_t *)RD(f_h + SH_NAME), s_msg);
    ClearSlots();
    FullSave(WRITE_NONE);
    printf("RESULT failed write, no other quicksave: msg='%ls' (exp 'Quicksave failed (see wicfix.log)')\n", s_msg);

    NoGap();
    SaveKey();
    s_t0 -= ARM_TIMEOUT_MS + 100;
    s_lastTick = GetTickCount();
    Tick();
    printf("RESULT paused while armed: phase=%d hud=%d req=%d msg='%ls' (exp 0 1 0 'Quicksave cancelled')\n",
           s_phase, f_sess[0], B8(f_h + SH_REQ), s_msg);

    SaveKey();
    B8(f_ui + UI_ESCMENU) = 1;
    Tick();
    B8(f_ui + UI_ESCMENU) = 0;
    printf("RESULT menu while armed: phase=%d hud=%d msg='%ls' (exp 0 1 'Quicksave cancelled')\n", s_phase, f_sess[0], s_msg);

    f_sess[0] = 0;
    FullSave(WRITE_OK);
    printf("RESULT HUD was off: phase=%d hud=%d msg='%ls' (exp 0 0 'Quicksave 1 saved')\n", s_phase, f_sess[0], s_msg);
    f_sess[0] = 1;

    /* mission ends while armed */
    NoGap();
    SaveKey();
    Save_Reset();
    printf("RESULT mission end while armed: phase=%d hud=%d (exp 0 1)\n", s_phase, f_sess[0]);

    Tick();
    NoGap();
    SetAge(0, 10);
    MakeSlot(1, WRITE_OK);
    SetAge(1, 60);
    SaveKey();
    for (i = 0; i < 3; i++)
        Tick();
    GameThumb();
    s_msg[0] = 0;
    Save_Reset();
    printf("RESULT mission end after the request: phase=%d shot=%d req=%d hud=%d msg='%ls' (exp 0 0 0 1 'Quicksave cancelled')\n",
           s_phase, B8(f_h + SH_SHOT), B8(f_h + SH_REQ), f_sess[0], s_msg);
    GameSave(WRITE_OK);
    printf("RESULT ... the game writes nothing: slot2 file=%d hud=%d (exp 1 1)\n", FileThere(1), f_sess[0]);

    Tick();
    NoGap();
    SaveKey();
    for (i = 0; i < 3; i++)
        Tick();
    GameThumb();
    B8(f_p + P_CINEMA) = 1;
    Tick();
    B8(f_p + P_CINEMA) = 0;
    printf("RESULT cutscene after the request: phase=%d shot=%d hud=%d msg='%ls' (exp 0 0 1 'Quicksave cancelled')\n",
           s_phase, B8(f_h + SH_SHOT), f_sess[0], s_msg);
    NoGap();
    SaveKey();
    for (i = 0; i < 3; i++)
        Tick();
    GameThumb();
    B8(f_p + P_GAMEMODE + 0x10) = 2;
    Tick();
    B8(f_p + P_GAMEMODE + 0x10) = 1;
    printf("RESULT mission over after the request (tick): phase=%d shot=%d hud=%d msg='%ls' (exp 0 0 1 'Quicksave cancelled')\n",
           s_phase, B8(f_h + SH_SHOT), f_sess[0], s_msg);

    /* native pause while armed (no ticks) */
    NoGap();
    SaveKey();
    i = ModSave_HideOverlay();
    s_t0 -= HIDE_MAX_MS + 10;
    printf("RESULT armed, overlay: hide at once=%d, after 0.5 s=%d phase=%d hud=%d (exp 1 0 1 0)\n", i, ModSave_HideOverlay(), s_phase, f_sess[0]);
    s_t0 -= ARM_TIMEOUT_MS;
    i = ModSave_HideOverlay();
    printf("RESULT armed 2 s without a tick (overlay): hide=%d phase=%d hud=%d msg='%ls' (exp 0 0 1 'Quicksave cancelled')\n",
           i, s_phase, f_sess[0], s_msg);
    SaveKey();
    B8(f_p + P_PAUSED) = 1;
    s_msg[0] = 0;
    i = ModSave_HideOverlay();
    B8(f_p + P_PAUSED) = 0;
    printf("RESULT armed, then paused (overlay): hide=%d phase=%d hud=%d msg='%ls' (exp 0 0 1 'Quicksave cancelled')\n",
           i, s_phase, f_sess[0], s_msg);
    SaveKey();
    s_t0 -= ARM_TIMEOUT_MS + 100;
    SaveKey();
    printf("RESULT key after 2 s without a tick: phase=%d hudSaved=%d hud=%d (exp 1 1 0)\n", s_phase, s_hudOld, f_sess[0]);
    Save_Reset();

    g_de = 1;
    NoGap();
    SaveKey();
    printf("RESULT no tick: phase=%d req=%d hud=%d name='%ls' msg='%ls' (exp 2 1 0 'Schnellspeicherung 1' 'Speichere ...')\n",
           s_phase, B8(f_h + SH_REQ), f_sess[0], (const wchar_t *)RD(f_h + SH_NAME), s_msg);
    LoadKey();
    printf("RESULT load while saving: msg='%ls' (exp 'Es wird noch gespeichert, gleich nochmal versuchen')\n", s_msg);
    GameThumb();
    GameSave(WRITE_OK);
    NoGap();
    SaveKey();
    printf("RESULT save after untracked end: phase=%d name='%ls' msg='%ls' (exp 2 'Schnellspeicherung 2' 'Speichere ...')\n",
           s_phase, (const wchar_t *)RD(f_h + SH_NAME), s_msg);
    GameThumb();
    GameSave(WRITE_OK);
    Tick();
    printf("RESULT German slots: msg='%ls' files=%d%d (exp 'Schnellspeicherung 2 gespeichert' 11)\n", s_msg, FileThere(2), FileThere(3));
    g_de = 0;
}

/* one server tick after ms of play (the clock of the game moves by gameMs) */
static void AutoTick(DWORD ms, float gameMs)
{
    Tick();
    s_autoPrev = GetTickCount() - ms;
    RDF(G_NOW) += gameMs / 1000.0f;
    Auto_Tick(f_game, (DWORD)f_p);
}
static void AutoDue(void) { NoGap(); s_autoMs = k_autoMin[s_autoSel] * 60000; s_autoHold = 0; s_msg[0] = 0; }
static const wchar_t *Name(void) { return (const wchar_t *)RD(f_h + SH_NAME); }
/* due -> 3 ticks -> thumbnail -> written -> checked */
static void AutoSave(int mode)
{
    int i;
    AutoDue();
    AutoTick(16, 16);
    for (i = 0; i < 3; i++)
        Tick();
    GameThumb();
    Tick();
    GameSave(mode);
    s_msg[0] = 0;
    Tick();
}

static void AutoTests(void)
{
    int i, n;
    s_haveSave = TRUE;
    ClearSlots();
    Save_Reset();
    RDF(G_NOW) = 1000.0f;
    AutoDue();
    AutoTick(16, 16);
    CHK("auto off: nothing happens", !s_phase && !s_msg[0]);

    Auto_Set(1);
    Auto_Tick(f_game, (DWORD)f_p);
    for (i = 0; i < 10; i++)
        AutoTick(100, 100);
    n = (int)s_autoMs;
    CHK("auto: time played counts", n >= 1000 && n < 1100);
    AutoTick(100, 0.01f);
    CHK("auto: the tactical pause does not count", (int)s_autoMs == n);
    AutoTick(100, 10);
    CHK("auto: slow motion 0.1x counts", (int)s_autoMs >= n + 100);
    s_autoMs = 0;
    AutoTick(60000, 60000);
    CHK("auto: a gap (loading) counts half a second at most", s_autoMs == 500);
    s_autoMs = 299000; s_autoHold = 0;
    AutoTick(16, 16);
    CHK("auto: not before its time", !s_phase);

    AutoDue();
    AutoTick(16, 16);
    CHK("auto due: armed, HUD hidden, no word, its own name", s_phase == 1 && !f_sess[0] && !s_msg[0] && !wcscmp(s_name, L"WicFix Autosave 1") && s_autoMs == 0);
    for (i = 0; i < 3; i++)
        Tick();
    CHK("auto: handed to the game", s_phase == 2 && B8(f_h + SH_REQ) && !wcscmp(Name(), L"WicFix Autosave 1"));
    GameThumb(); Tick(); GameSave(WRITE_OK); Tick();
    CHK("auto: written, message, HUD back", !s_phase && f_sess[0] == 1 && FileThere(4) && !wcscmp(s_msg, L"WicFix Autosave 1 saved"));

    AutoSave(WRITE_OK);
    AutoSave(WRITE_OK);
    CHK("auto: three slots in turn", FileThere(4) && FileThere(5) && FileThere(6) && !wcscmp(Name(), L"WicFix Autosave 3"));
    SetAge(4, 10); SetAge(5, 30); SetAge(6, 20);
    AutoSave(WRITE_OK);
    CHK("auto: the oldest is replaced", !wcscmp(Name(), L"WicFix Autosave 2") && FileThere(4) && FileThere(6));
    SetAge(4, 30); SetAge(5, 20); SetAge(6, 10);
    AutoSave(WRITE_NONE);
    CHK("auto: a failed write is told", !wcscmp(s_msg, L"Automatic saving failed (see wicfix.log)") && FileThere(5) && FileThere(6));
    AutoSave(WRITE_OK);
    CHK("auto: the lost slot comes first", !wcscmp(Name(), L"WicFix Autosave 1") && FileThere(4));
    CHK("auto: no quicksave was touched", !FileThere(0) && !FileThere(1));

    {
        static const struct { const char *name; int at; BYTE on; } g[] = {
            { "cutscene", 0, 1 }, { "Esc menu", 1, 1 }, { "popup", 2, 1 }, { "mission over", 3, 2 }, { "WicFix menu", 4, 1 } };
        for (i = 0; i < 5; i++) {
            BYTE *b = i == 0 ? f_p + P_CINEMA : i == 1 ? f_ui + UI_ESCMENU : i == 2 ? f_ui + UI_POPUP : i == 3 ? f_p + P_GAMEMODE + 0x10 : NULL, old = b ? *b : 0;
            char t[80];
            if (b) *b = g[i].on; else s_menu = 1;
            AutoDue();
            AutoTick(16, 16);
            n = !s_phase && f_sess[0] == 1 && !s_msg[0] && !B8(f_h + SH_REQ) && s_autoHold;
            if (b) *b = old; else s_menu = 0;
            s_autoHold = 0;
            AutoTick(16, 16);
            sprintf(t, "auto waits: %s", g[i].name);
            CHK(t, n && s_phase == 1);
            Auto_Reset();
            Auto_Tick(f_game, (DWORD)f_p);
        }
    }
    lstrcpynA((char *)f_mapinfo + 0x2000, "tutorial_map", 64);
    AutoDue(); AutoTick(16, 16);
    CHK("auto: never in the tutorial", !s_phase);
    lstrcpynA((char *)f_mapinfo + 0x2000, "usfarmland1", 64);
    B8(f_p + P_MP) = 1;
    AutoDue(); AutoTick(16, 16);
    CHK("auto: never in multiplayer", !s_phase);
    B8(f_p + P_MP) = 0;

    AutoDue(); AutoTick(16, 16);
    B8(f_p + P_CINEMA) = 1;
    Tick();
    B8(f_p + P_CINEMA) = 0;
    CHK("auto: cutscene while armed", !s_phase && f_sess[0] == 1 && !s_msg[0] && s_autoMs == 300000);
    AutoTick(16, 16);
    CHK("auto: not again at once", !s_phase);
    s_autoHold = GetTickCount() - 1;
    AutoTick(16, 16);
    CHK("auto: again later", s_phase == 1);
    s_msg[0] = 0;
    Auto_Reset();
    CHK("auto: mission end while armed", !s_phase && f_sess[0] == 1 && !s_msg[0] && !s_autoMs && !s_autoPrev);

    Tick(); Auto_Tick(f_game, (DWORD)f_p);
    AutoDue(); AutoTick(16, 16);
    SaveKey();
    CHK("quicksave while the automatic one runs: refused", s_phase == 1 && s_auto && !wcscmp(s_msg, L"Still saving, try again in a moment"));
    Auto_Reset(); Tick(); Auto_Tick(f_game, (DWORD)f_p);
    NoGap(); SaveKey();
    CHK("quicksave keeps its own name", s_phase == 1 && !s_auto && !wcscmp(s_name, L"Quicksave 1"));
    s_autoMs = 300000; s_autoHold = 0;
    s_autoPrev = GetTickCount() - 16; RDF(G_NOW) += 0.016f;
    Auto_Tick(f_game, (DWORD)f_p);
    CHK("auto waits for the quicksave", s_phase == 1 && !s_auto && !wcscmp(s_name, L"Quicksave 1"));
    Auto_Reset();
    g_de = 1;
    Tick(); Auto_Tick(f_game, (DWORD)f_p);
    AutoSave(WRITE_OK);
    CHK("auto: German name", !wcscmp(s_msg, L"WicFix Auto-Speicherung 1 gespeichert") && FileThere(7));
    g_de = 0;
    Auto_Set(3);
    CHK("auto: 15 minutes, starts anew", k_autoMin[s_autoSel] == 15 && !s_autoMs);
    Auto_Set(9);
    CHK("auto: a value that does not exist is off", !s_autoSel);

    /* quickload: only the quicksaves */
    LoadKey();
    CHK("quickload leaves the automatic saves alone", !B8(f_game + GAME_LOADREQ) && !wcscmp(s_msg, L"No quicksave yet"));
    Auto_Reset();
    ClearSlots();
}

static void LoadTests(void)
{
    ClearSlots();
    LoadKey();
    printf("RESULT load without quicksave: flag=%d msg='%ls' (exp 0 'No quicksave yet')\n", B8(f_game + GAME_LOADREQ), s_msg);
    MakeSlot(0, WRITE_SMALL);
    LoadKey();
    printf("RESULT load, only a damaged quicksave: flag=%d msg='%ls' (exp 0 'The quicksave file is missing or damaged')\n",
           B8(f_game + GAME_LOADREQ), s_msg);
    MakeSlot(0, WRITE_OK);
    MakeSlot(1, WRITE_OK);
    SetAge(0, 50);
    SetAge(1, 20);
    B8(f_p + P_GAMEMODE + 0x10) = 2;
    LoadKey();
    B8(f_p + P_GAMEMODE + 0x10) = 1;
    printf("RESULT load newest (slot 2): entry ok=%d flag=%d msg='%ls' (exp 1 1 'Loading Quicksave 2 ...')\n",
           RD(f_sess + S_LOADENTRY) == (DWORD)g_slot[1].entry, B8(f_game + GAME_LOADREQ), s_msg);
    B8(f_game + GAME_LOADREQ) = 0;
    LoadKey();
    printf("RESULT load again: msg='%ls' (exp 'A saved game is being loaded')\n", s_msg);
    SaveKey();
    printf("RESULT save after load: phase=%d msg='%ls' (exp 0 'A saved game is being loaded')\n", s_phase, s_msg);
    Save_Reset();
    SetAge(0, 5);
    W32(f_sess + S_LOADENTRY, 0);
    LoadKey();
    printf("RESULT load after mission restart, slot 1 newer: entry ok=%d flag=%d msg='%ls' (exp 1 1 'Loading Quicksave 1 ...')\n",
           RD(f_sess + S_LOADENTRY) == (DWORD)g_slot[0].entry, B8(f_game + GAME_LOADREQ), s_msg);
    B8(f_game + GAME_LOADREQ) = 0;
    Save_Reset();
    MakeSlot(3, WRITE_OK);
    MakeSlot(1, WRITE_SMALL);
    LoadKey();
    printf("RESULT load, German slot newest: entry ok=%d msg='%ls' (exp 1 'Loading Schnellspeicherung 2 ...')\n",
           RD(f_sess + S_LOADENTRY) == (DWORD)g_slot[3].entry, s_msg);
    B8(f_game + GAME_LOADREQ) = 0;
    Save_Reset();
}

int main(void)
{
    const CheatItem *it;
    int n = ModSave_Items(&it);

    printf("RESULT items=%d save key=%s 0x%02X flags=%lu tick=%d | load key=%s 0x%02X flags=%lu tick=%d group=%d/%d"
           " (exp 3 save key=QuickSaveKey 0x57 flags=4 tick=1 | load key=QuickLoadKey 0x58 flags=5 tick=0 group=%d/%d)\n",
           n, it[0].keyIni, it[0].keyDef, it[0].flags, it[0].tick != NULL, it[1].keyIni, it[1].keyDef, it[1].flags,
           it[1].tick != NULL, it[0].group, it[1].group, CG_GAME, CG_GAME);
    printf("RESULT install without the game: save=%d load=%d (exp 0 0)\n", it[0].install(), it[1].install());
    f_fakeGame = 0;
    Save_Action(0, 0);
    printf("RESULT no mission: msg='%ls' (exp 'Only possible during a single-player mission')\n", s_msg);

    if (!MapRegions()) {
        printf("RESULT fake memory: FAILED (exp ok)\n");
        return 1;
    }
    printf("RESULT fake memory: ok (exp ok)\n");
    Setup();
    printf("RESULT install with stubs: save=%d load=%d (exp 0 0, stub bytes differ from the game)\n", it[0].install(), it[1].install());
    SaveTests();
    LoadTests();
    AutoTests();
    ClearSlots();
    printf("RESULT log lines=%d (exp > 0)\n", s_logs);
    printf("RESULT savetest checks failed: %d (exp 0)\n", s_bad);
    return s_bad != 0;
}
