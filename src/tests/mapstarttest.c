#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdarg.h>
#include "../mapstart.c"

/* what other files of the project provide */
int g_de;
static char g_lastLog[2000];
static int g_fail, g_pass, g_okN, g_skipN, g_verbose = 1;
void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnprintf(g_lastLog, sizeof(g_lastLog) - 1, fmt, a);
    va_end(a);
    if (g_verbose)
        printf("    log: %s\n", g_lastLog);
}
static int g_msgs;
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { g_msgs++; }
BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what)
{
    if (memcmp((void *)va, expect, n) != 0) { g_skipN++; return FALSE; }
    memcpy((void *)va, repl, m);
    g_okN++;
    return TRUE;
}
static BOOL Rel(BYTE op, DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    BYTE c[5];
    c[0] = op;
    *(DWORD *)(c + 1) = (DWORD)target - (va + 5);
    return PatchCode(va, expect, n, c, 5, what);
}
BOOL PatchCall(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { return Rel(0xE8, va, t, e, n, w); }
BOOL Cheat_JmpPatch(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { return Rel(0xE9, va, t, e, n, w); }

static int f_pyReady, f_execs, f_execRes = 1, f_modRes = 1;
static char f_execSrc[200], f_mods[200], f_imports[200];
int Py_Ready(void) { return f_pyReady; }
int Py_Exec(const char *src, const char *what, char *err, int cap)
{
    f_execs++;
    strncpy(f_execSrc, src, sizeof(f_execSrc) - 1);
    if (!f_execRes) strcpy(err, "SyntaxError: test");
    return f_execRes;
}
int Py_ModuleLoading(const char *name, const char *src, char *err, int cap)
{
    strcat(strcat(f_mods, name), strstr(src, "clientimports") ? "=c " : strstr(src, "serverimports") ? "=s " : "=? ");
    if (!f_modRes) strcpy(err, "test error");
    return f_modRes;
}

static void Check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (ok) g_pass++; else g_fail++;
}

/* image */
static BYTE g_space[0xC20000];
static int LoadImageFile(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n, size, old, lo = (DWORD)g_space, hi = lo + sizeof(g_space);
    BYTE *b;
    IMAGE_NT_HEADERS *nt;
    IMAGE_SECTION_HEADER *s;
    int i;
    if (f == INVALID_HANDLE_VALUE) { printf("cannot open %s\n", path); return 0; }
    size = GetFileSize(f, NULL);
    b = (BYTE *)VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE);
    if (!b || !ReadFile(f, b, size, &n, NULL) || n != size) { printf("cannot read %s\n", path); return 0; }
    CloseHandle(f);
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (nt->OptionalHeader.ImageBase != 0x400000 || lo > 0x401000) { printf("image base\n"); return 0; }
    VirtualProtect(g_space, sizeof(g_space), PAGE_EXECUTE_READWRITE, &old);
    s = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        DWORD va = 0x400000 + s[i].VirtualAddress, len = min(s[i].SizeOfRawData, s[i].Misc.VirtualSize);
        if (va < lo || va + len > hi)
            continue;
        memcpy((void *)va, b + s[i].PointerToRawData, len);
    }
    VirtualFree(b, 0, MEM_RELEASE);
    return 1;
}

/* enter patched code with given registers, leave it at landing pads */
static DWORD in_[8], out_r[8], k_esp, k_pad;     /* eax ecx edx ebx ebp esi edi flags */
static DWORD k_va;
static __declspec(naked) void Landed(void)
{
    __asm {
        pop k_pad
        pushfd
        pop dword ptr [out_r + 28]
        mov dword ptr [out_r], eax
        mov dword ptr [out_r + 4], ecx
        mov dword ptr [out_r + 8], edx
        mov dword ptr [out_r + 12], ebx
        mov dword ptr [out_r + 16], ebp
        mov dword ptr [out_r + 20], esi
        mov dword ptr [out_r + 24], edi
        mov eax, esp
        mov esp, k_esp
        sub eax, esp                    /* 0 = stack balanced */
        pop edi
        pop esi
        pop ebx
        pop ebp
        ret
    }
}
static __declspec(naked) int Enter_(void)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov k_esp, esp
        push dword ptr [in_ + 28]
        popfd
        mov eax, dword ptr [in_]
        mov ecx, dword ptr [in_ + 4]
        mov edx, dword ptr [in_ + 8]
        mov ebx, dword ptr [in_ + 12]
        mov ebp, dword ptr [in_ + 16]
        mov esi, dword ptr [in_ + 20]
        mov edi, dword ptr [in_ + 24]
        jmp dword ptr [k_va]
    }
}
static void Pad(DWORD va)
{
    *(BYTE *)va = 0xE8;
    *(DWORD *)(va + 1) = (DWORD)Landed - (va + 5);
}
static DWORD Enter(DWORD va)
{
    int d;
    k_va = va;
    k_pad = 0;
    d = Enter_();
    if (d != 0) { printf("  FAIL stack off by %d at %08lX\n", d, k_pad - 5); g_fail++; }
    return k_pad - 5;
}
static void Jmp(DWORD va, void *t)
{
    *(BYTE *)va = 0xE9;
    *(DWORD *)(va + 1) = (DWORD)t - (va + 5);
}

/* fake game */
static BYTE f_app[0x1200], f_gui[0x2000], f_camp[0x100], f_item[0x40], f_player[0x13000], f_game[0x140000], f_conn[0x200];
static DWORD f_idle[4], f_wrap[4], f_sp[0xD00], f_mi[0xC00], f_teamS[4], f_teamC[4];
static char f_map[100];
static int f_exists = 1, f_handled[32], f_nHandled, f_paused, f_left, f_timer, f_eventOnHandle, f_btnOff;
static const char *f_importFail;

static void __fastcall F_StrSet(DWORD str, DWORD edx, const char *s) { strcpy(f_map, s); *(DWORD *)str = (DWORD)f_map; }
static char __cdecl F_Exists(const char *p) { return (char)(f_exists && strncmp(p, "maps/", 5) == 0); }
static void *__cdecl F_Import(const char *n)
{
    strcat(strcat(f_imports, n), " ");
    return f_importFail && strstr(f_importFail, n) ? NULL : (void *)1;
}
static __declspec(naked) void F_SetEvent(void) { __asm { mov dword ptr [edx + 8], eax } __asm { ret } }
static int f_nested = 1, f_nestedLost;
static void __cdecl HandleC(DWORD app)
{
    if (f_nHandled < 32) f_handled[f_nHandled++] = RDI(app + APP_EVENT);
    if (RD(app + APP_EVENT) == EV_PLAY) {
        WRD(app + APP_EVENT, 14);
        if (f_nested) {
            int custom = Map_IsCustom();
            WRD(app + APP_MODE, 0);
            Map_Frame();
            if (Map_IsCustom() != custom) f_nestedLost++;
        }
        WRD(app + APP_MODE, (DWORD)f_wrap);
        f_sp[0] = RD(app + APP_TYPE) == 5 ? VT_HOSTMODE : VT_SPMODE;
        *((BYTE *)f_sp + SP_LOADING) = 1;
        f_sp[0x3298 / 4] = RD(app + APP_ENTRY);
        WRD(G_MISSION, (DWORD)f_mi);
        WRD(G_PLAYERINFO, (DWORD)f_mi);
        f_mi[0x29B8 / 4] = RD(app + APP_MAP);
        f_conn[0x110] = 0;
    }
}
static __declspec(naked) void F_Handle(void)
{
    __asm { pushad }
    __asm { push eax }
    __asm { call HandleC }
    __asm { add esp, 4 }
    __asm { popad }
    __asm { mov al, 1 }
    __asm { ret }
}
/* 0x98BD80: edi = table, (node, mpFlag), ret 8 */
static DWORD f_teamArg[2];
static __declspec(naked) void F_Teams(void)
{
    __asm {
        mov eax, dword ptr [esp + 4]
        mov f_teamArg, eax
        mov eax, dword ptr [esp + 8]
        mov f_teamArg + 4, eax
        mov dword ptr [edi], 1
        mov dword ptr [edi + 4], 2
        ret 8
    }
}
static char __fastcall F_Pause(DWORD self, DWORD edx, DWORD p, int on) { f_paused = on ? 1 : 2; return 1; }
static void __fastcall F_Leave(DWORD self, DWORD edx, DWORD p) { f_left = p == (DWORD)f_player; }
static void __cdecl F_Timer(void) { f_timer++; }
static char __cdecl F_Zero(void) { return 0; }
static void __fastcall F_Disable(DWORD self, DWORD edx, int off) { f_btnOff = off; }

static void World(void)
{
    *(DWORD *)G_APP = (DWORD)f_app;
    WRD(f_app + APP_GUI, (DWORD)f_gui);
    WRD(f_app + APP_CAMP, (DWORD)f_camp);
    WRD(f_app + APP_MODE, (DWORD)f_idle);
    WRD(f_app + APP_DIFF, 2);
    f_idle[0] = VT_IDLE;
    f_wrap[0] = VT_PLAYSTATE;
    f_wrap[2] = (DWORD)f_sp;
    f_sp[0] = VT_SPMODE;
    *(DWORD *)f_player = VT_PLAYER;
    *(DWORD *)(f_game + 8) = VT_IGAME;
    f_game[0xC + 0] = 1;                            /* game + 0xC */
    WRD(f_game + GAME_CONN0, (DWORD)f_conn);
    WRD(G_GAME, (DWORD)f_game);
    WRD(G_GAMEHANDLER, (DWORD)f_game + 8);
    WRD(G_PLAYER, (DWORD)f_player);
    WRD(G_TEAMS, (DWORD)f_teamS);
    WRD(G_CLTEAMS, (DWORD)f_teamC);
    WRD(G_SAVELOAD, 0);
    WRD(G_MASSGATE, 0);
}

/* One frame of the game */
static void Frame(DWORD ev)
{
    Map_Frame();
    WRD(f_app + APP_EVENT, ev);
    in_[0] = in_[3] = (DWORD)f_app;
    if (Enter(0x00B35872) != 0x00B35877) { printf("  FAIL pump did not come back\n"); g_fail++; }
}
static void ThreadDone(void) { *((BYTE *)f_sp + SP_LOADING) = 0; f_gui[0xE1C + 0x506] = 1; f_gui[0xE1C + 0x78] = 1; f_pyReady = 1; }

static DWORD LoadingHook(void)
{
    in_[3] = (DWORD)f_gui + 0xE1C;
    return Enter(0x00B564CA);
}
/* what the loading thread does with our hooks */
static int Thread(DWORD *brief)
{
    int n;
    f_mods[0] = f_imports[0] = 0;
    f_pyReady = 0;
    in_[4] = (DWORD)f_mi; in_[7] = 0x246;
    *brief = Enter(0x00B4155A);
    f_mi[0x234 / 4] = 1;
    f_teamS[0] = 1; f_teamS[1] = 2;
    __asm {
        push edi
        push esi
        lea edi, f_teamC
        lea esi, f_mi
        push 0
        push 77
        call Stub_Teams
        pop esi
        pop edi
    }
    n = Hook_ImportClient("client") != NULL;
    n += Hook_ImportServer("server") != NULL;
    return n;
}

static void TableTests(void)
{
    int i, j, bad = 0, sp = 0;
    const MapInfo *m;
    float a[4];
    for (i = 0; i < Map_Count(); i++) {
        m = Map_Get(i);
        Map_Area(i, a);
        if (!m->name[0][0] || !m->name[1][0] || m->sizeX < 500 || m->sizeZ < 500 || m->sizeX > 1536 || m->sizeZ > 1536 ||
            a[0] < 0 || a[2] > 1536 || a[3] > 1536 || a[2] - a[0] < m->sizeX - 1 || a[2] - a[0] > m->sizeX + 1 ||
            a[3] - a[1] < m->sizeZ - 1 || a[3] - a[1] > m->sizeZ + 1 || Map_Find(m->folder) != i ||
            (k_maps[i].west != TEAM_US && k_maps[i].west != TEAM_NATO) || (Map_AiSlots(i, 0) & Map_AiSlots(i, 1)) ||
            ((Map_AiSlots(i, 0) | Map_AiSlots(i, 1)) & 1) || (!m->spData && (Map_AiSlots(i, 0) | Map_AiSlots(i, 1)))) {
            printf("  bad row %s\n", m->folder);
            bad++;
        }
        for (j = 0; j < i; j++)
            if (!wcscmp(m->name[0], Map_Get(j)->name[0]) || !wcscmp(m->name[1], Map_Get(j)->name[1])) {
                printf("  same name %s/%s\n", m->folder, Map_Get(j)->folder);
                bad++;
            }
        sp += m->spData;
    }
    Check(!bad, "table rows");
    Check(Map_Count() == 29 && sp == 21, "29 maps, 21 with campaign data");
    Check(Map_Find("SEATTLE2") >= 0 && Map_Find("nope") == -1 && Map_Find(NULL) == -1 && !Map_Get(-1) && !Map_Get(29), "Map_Find / Map_Get");
    Check(Map_Get(Map_Find("seattle3"))->name[1][14] == L'B' && wcschr(Map_Get(Map_Find("seattle3"))->name[1], 0xFC) != NULL, "umlauts");
}

static void StandIns(void)
{
    Jmp(0x004017D0, (void *)F_StrSet);
    Jmp(0x00401F10, (void *)F_Exists);
    Jmp(0x004A6D40, (void *)F_Import);
    Jmp(0x00B42D00, (void *)F_SetEvent);
    Jmp(0x00B34740, (void *)F_Handle);
    Jmp(0x0098BD80, (void *)F_Teams);
    Jmp(0x0074F840, (void *)F_Pause);
    Jmp(0x007502E0, (void *)F_Leave);
    Jmp(0x0092CB80, (void *)F_Timer);
    Jmp(RD(VT_IGAME + 0x180), (void *)F_Zero);      /* asked by the real 0x74D590 (restart) */
    Pad(0x00B35877);
    Pad(0x00B41562); Pad(0x00B41569);
    Pad(0x00B564D1); Pad(0x00B56763);
    Pad(0x0089CABC); Pad(0x0089CAD1);
}

static DWORD EscSave(DWORD cmp)
{
    static DWORD vt[16], btn[2], menu[16];
    vt[8] = (DWORD)F_Disable;
    btn[0] = (DWORD)vt;
    menu[9] = (DWORD)btn;
    f_btnOff = 0;
    in_[0] = cmp; in_[5] = (DWORD)menu;
    return Enter(0x0089CAB5);
}

static void Flow(void)
{
    const wchar_t *why;
    char cur[32];
    DWORD br;
    int i;
    World();
    StandIns();
    printf("idle game: nothing changes\n");
    WRB(f_camp + 0x45, 0);
    for (i = 0; i < 3; i++) Frame(0);
    Check(f_nHandled == 3 && !f_handled[2] && !f_camp[0x45], "pump passes through");
    Check(Thread(&br) == 2 && br == 0x00B41569 && !strcmp(f_imports, "client server ") && !f_mods[0] && f_teamC[0] == 1 && f_teamC[1] == 2,
          "hooks pass through without our session");
    Check(f_teamArg[0] == 77 && f_teamArg[1] == 0, "team call gets its arguments");
    in_[4] = (DWORD)f_mi; in_[7] = 0x202; f_mi[0x2A28 / 4] = 0x1234;
    Check(Enter(0x00B4155A) == 0x00B41562 && out_r[1] == 0x1234, "multiplayer loading screen as before");
    f_gui[0xE1C + 0x506] = 0;
    Check(LoadingHook() == 0x00B564D1 && (out_r[7] & 0x40), "loading screen: not complete");
    f_gui[0xE1C + 0x506] = 1;
    Check(LoadingHook() == 0x00B564D1 && !(out_r[7] & 0x40), "loading screen: complete, waits for a key");
    Check(EscSave(0) == 0x0089CABC && !f_btnOff && EscSave(1) == 0x0089CAD1 && !f_btnOff, "Esc menu as before");
    Check(!Map_IsCustom() && !Map_Current(cur, sizeof(cur)), "no custom mission");

    printf("refusals\n");
    why = NULL; Check(!Map_Start("nope", 1, 0, "x", &why) && why, "unknown map");
    f_exists = 0; why = NULL; Check(!Map_Start("seattle2", 1, 0, "x", &why) && why, "map not installed"); f_exists = 1;
    WRD(f_app + APP_CAMP, 0); why = NULL; Check(!Map_Start("seattle2", 1, 0, "x", &why) && why, "no profile"); WRD(f_app + APP_CAMP, (DWORD)f_camp);
    WRD(f_app + APP_MODE, (DWORD)f_teamS); f_teamS[0] = 0x1234; Check(!Map_Start("seattle2", 1, 0, "x", NULL), "other state (film)"); WRD(f_app + APP_MODE, (DWORD)f_idle);

    printf("start from the main menu\n");
    f_nHandled = 0; f_importFail = NULL;
    Check(Map_Start("Seattle2", 0, 0, "boot()", &why) && !why, "accepted");
    Check(!Map_Start("seattle1", 0, 0, "x", &why) && why, "second start refused");
    Frame(0);
    Check(!f_nestedLost && s_st == S_LOADING && !g_msgs, "input frame inside SetPlayState: the start is not given up");
    Check(f_nHandled == 1 && f_handled[0] == EV_PLAY && !strcmp(f_map, "maps/seattle2/seattle2.ice"), "event 6 reaches HandleEvent in the same frame");
    Check(RD(f_app + APP_TYPE) == 1 && RD(f_app + APP_DIFF) == 0 && !RD(f_app + APP_ENTRY) && f_camp[0x45] == 1 && Map_IsCustom(), "session fields");
    Frame(14);
    Check(f_execs == 0 && Thread(&br) == 2 && br == 0x00B41562, "loading: map pictures, scripts");
    Check(!strcmp(f_mods, "client=c server=s ") && !strcmp(f_imports, "client server "), "both modules replaced");
    Check(f_teamC[0] == 1 && f_teamC[1] == 3 && f_teamS[0] == 1 && f_teamS[1] == 3 && f_mi[0x234 / 4] == 1, "sides US/USSR");
    Frame(0);
    Check(f_execs == 0, "boot waits for the loading thread");
    ThreadDone();
    Check(LoadingHook() == 0x00B564D1, "screen stays until the boot source ran");
    Map_Frame();
    Check(f_execs == 1 && !strcmp(f_execSrc, "boot()"), "boot source ran once");
    Check(LoadingHook() == 0x00B56763 && out_r[3] == (DWORD)f_gui + 0xE1C && LoadingHook() == 0x00B564D1, "loading screen closes once");
    f_conn[0x110] = 1;
    for (i = 0; i < 3; i++) Frame(0);
    Check(f_execs == 1 && Map_Current(cur, sizeof(cur)) && !strcmp(cur, "seattle2"), "running, Map_Current");
    Check(EscSave(1) == 0x0089CAD1 && f_btnOff == 1 && EscSave(0) == 0x0089CABC, "Esc menu: Save off");

    printf("Continue button of the end screen, restart, leave\n");
    f_camp[0x45] = 0; Map_Frame();
    Check(f_camp[0x45] == 1, "end screen leads to the menu");
    *((BYTE *)f_sp + SP_LOADING) = 1; f_conn[0x110] = 0; f_gui[0xE1C + 0x506] = 0;
    Frame(14);
    Check(s_st == S_LOADING && Thread(&br) == 2 && br == 0x00B41562, "restart seen");
    ThreadDone(); Map_Frame();
    Check(f_execs == 2 && LoadingHook() == 0x00B56763, "boot again after a restart");
    f_conn[0x110] = 1; Frame(0);
    Frame(EV_PLAY);
    Check(!f_nestedLost && s_st != S_IDLE && s_noSave && Map_IsCustom(), "restart of our mission: input frame inside SetPlayState");
    Check(Thread(&br) == 2 && br == 0x00B41562 && !strcmp(f_mods, "client=c server=s "), "and again our modules, not the campaign's");
    ThreadDone(); Map_Frame();
    Check(f_execs == 3 && LoadingHook() == 0x00B56763, "boot after the game's own restart");
    Map_Leave(); Frame(0);
    Check(!f_left, "leave waits until the mission runs");
    f_conn[0x110] = 1; Frame(0);
    Check(f_left && f_paused == 2 && f_timer == 1, "leave calls");
    Frame(0); Check(f_timer == 1, "only once");
    WRD(f_app + APP_MODE, (DWORD)f_idle); Map_Frame();
    Check(!Map_IsCustom() && RD(f_app + APP_DIFF) == 2 && s_st == S_IDLE && !s_noSave, "back in the menu, difficulty restored");

    printf("out of a running campaign mission\n");
    WRD(f_app + APP_MODE, (DWORD)f_wrap); WRD(f_app + APP_ENTRY, (DWORD)f_item); strcpy(f_map, "maps/russia2/russia2.ice");
    f_conn[0x110] = 0; why = NULL;
    Check(!Map_Start("berlin1", 2, 2, "x", &why) && why, "refused before the briefing is clicked");
    f_conn[0x110] = 1; f_nHandled = 0;
    Check(Map_Start("berlin1", 9, 1, "two()", &why), "accepted");
    Check(f_game[GAME_RESTART] == 1, "real restart request of the game set its flag");
    Frame(0); Check(s_st == S_ASK_RESTART, "waits for the game");
    Frame(EV_RESTART); Check(s_st == S_ASK_RESTART, "event 7 is waited for");
    Frame(EV_PLAY);
    Check(!strcmp(f_map, "maps/berlin1/berlin1.ice") && !RD(f_app + APP_ENTRY) && RD(f_app + APP_DIFF) == 2 && Map_IsCustom(), "map swapped before event 6");
    f_modRes = 0;
    Check(Thread(&br) == 2 && !strcmp(f_imports, "clientimports serverimports "), "fallback modules");
    Check(f_teamC[0] == 2 && f_teamC[1] == 3 && f_mi[0x234 / 4] == 2, "berlin1, player NATO");
    f_importFail = "clientimports serverimports";
    Check(Thread(&br) == 0, "no own script -> loading fails, campaign script never runs");
    WRD(f_app + APP_MODE, (DWORD)f_idle); WRD(f_app + APP_EVENT, EV_PLAY); g_msgs = 0; Map_Frame();
    Check(s_st == S_LOADING && !g_msgs, "menu with an event pending: wait");
    WRD(f_app + APP_EVENT, 0); Map_Frame();
    Check(s_st == S_IDLE && g_msgs == 1, "loading failure reported");
    f_modRes = 1; f_importFail = NULL;

    printf("player on the Soviet side, script error, interpreter missing, save loading\n");
    WRD(f_app + APP_EVENT, 0);
    Check(Map_Start("europe1", 1, 2, "bad", &why), "accepted");
    Frame(0); Thread(&br);
    Check(f_teamC[0] == 3 && f_teamC[1] == 2 && f_mi[0x234 / 4] == 3, "europe1, player USSR against NATO");
    { static DWORD sl[8]; sl[4] = 5; WRD(G_SAVELOAD, (DWORD)sl); Thread(&br);
      Check(br == 0x00B41569 && !f_mods[0] && f_teamC[0] == 1, "a loading save is left alone"); WRD(G_SAVELOAD, 0); }
    Thread(&br);
    f_execRes = 0; g_msgs = 0; ThreadDone(); Map_Frame();
    Check(g_msgs == 1 && s_st == S_RUN, "script error is shown"); f_execRes = 1;
    *((BYTE *)f_sp + SP_LOADING) = 1; Frame(14); s_bootPending = 0; s_srv = 0;
    ThreadDone(); f_pyReady = 0; Map_Frame(); s_loadedAt -= 6000; Map_Frame();
    Check(s_st == S_RUN && s_leave, "no interpreter: leaves instead of hanging");
    strcpy(f_map, "maps/russia3/russia3.ice"); Map_Frame();
    Check(s_st == S_IDLE, "other session detected");

    printf("timeout\n");
    WRD(f_app + APP_ENTRY, (DWORD)f_item); f_conn[0x110] = 1; WRD(f_app + APP_EVENT, 0);
    f_game[GAME_RESTART] = 0;
    Check(Map_Start("norway1", 1, 0, NULL, &why), "accepted");
    s_t0 -= 11000; Map_Frame();
    Check(s_st == S_IDLE && f_game[GAME_RESTART] == 0, "restart request taken back");
    WRD(G_APP, 1); Map_Frame(); Check(!Map_Start("norway1", 1, 0, NULL, &why) && why, "bad pointers: refused, no crash");
}

/* records of the campaign: 3 commanders on places 2, 5, 9 */
static void Commanders(void)
{
    int i;
    for (i = 1; i < 16; i++) {
        f_mi[(i * 0x274 + 4) / 4] = i == 2 || i == 5 || i == 9;
        f_mi[(i * 0x274 + 0x234) / 4] = i == 2 || i == 5 || i == 9 ? 3 : 0;
    }
}
static int Left(void)
{
    int i, n = 0;
    for (i = 1; i < 16; i++) n += f_mi[(i * 0x274 + 4) / 4] == 1 || f_mi[(i * 0x274 + 0x234) / 4] != 0;
    return n;
}

static void LanFlow(void)
{
    const wchar_t *why = NULL;
    char cur[32];
    DWORD br;
    printf("own mission as a LAN game\n");
    World();
    WRD(f_app + APP_ENTRY, 0); WRD(f_app + APP_EVENT, 0); WRD(f_app + APP_TYPE, 1);
    f_execs = f_left = f_nHandled = 0; f_execRes = f_modRes = 1; f_importFail = NULL; f_conn[0x110] = 0;
    Map_Frame();
    Check(!Map_HostLan("do_studio", 1, &why) && why, "a multiplayer map is no campaign mission");
    why = NULL;
    Check(Map_HostOwn("do_studio", 1, 2, "lan()", &why) && !why, "but an own mission can use it");
    Frame(0);
    Check(f_nHandled == 1 && f_handled[0] == EV_PLAY && !strcmp(f_map, "maps/do_studio/do_studio.ice") && RD(f_app + APP_TYPE) == 5 && RD(f_app + APP_DIFF) == 1 && s_st == S_LOADING && Map_IsCustom(),
          "hosted, and it is ours");
    Check(!Map_BootDone(), "the server has to wait for the script");
    Commanders();
    Check(Thread(&br) == 2 && !strcmp(f_mods, "client=c server=s "), "loading: both modules replaced");
    Check(f_teamC[0] == 3 && f_teamC[1] == 1 && f_teamS[0] == 3 && f_mi[0x234 / 4] == 3, "sides: host on the Soviet one");
    Check(!Left(), "no commanders, all places free");
    WRD(G_PLAYERINFO, (DWORD)f_gui); Commanders(); Thread(&br); WRD(G_PLAYERINFO, (DWORD)f_mi);
    Check(f_mi[0x234 / 4] == 3 && !Left(), "... also while the game does not know the records of the host yet");
    ThreadDone(); Map_Frame();
    Check(f_execs == 1 && !strcmp(f_execSrc, "lan()") && Map_BootDone(), "boot source ran once");
    Check(LoadingHook() == 0x00B56763, "loading screen closes");
    f_conn[0x110] = 1; f_camp[0x45] = 0; Frame(0);
    Check(!f_camp[0x45] && Map_Current(cur, sizeof(cur)) && !strcmp(cur, "do_studio"), "runs, nothing of the single player menu is touched");
    why = NULL;
    Check(!Map_Start("berlin1", 1, 0, "x", &why) && why && wcsstr(why, L"for two"), "a single player start in the middle: refused");
    Map_Leave(); Frame(0); Check(f_left, "leave");
    WRD(f_app + APP_MODE, (DWORD)f_idle); WRD(f_app + APP_EVENT, 0); Map_Frame(); Map_Frame();
    Check(!Map_IsCustom() && s_st == S_IDLE && Map_BootDone() && RD(f_app + APP_DIFF) == 2, "back in the menu, difficulty of the campaign restored");

    Check(Map_HostLan("seattle2", 3, &why), "then a campaign mission for two");
    Frame(0); Commanders();
    Check(RD(f_app + APP_TYPE) == 5 && !Map_IsCustom() && Map_BootDone() && Thread(&br) == 2 && !f_mods[0] && Left() == 3 && f_teamC[0] == 1 && f_teamC[1] == 2, "everything as the game has it");
    WRD(f_app + APP_MODE, (DWORD)f_wrap); Map_Frame();
    f_left = f_paused = f_timer = 0; f_camp[0x45] = 0; f_conn[0x110] = 0;
    Map_LeaveCoop(); Frame(0); Check(!f_left, "restart asked, but no co-op mission runs: nothing");
    Map_CoopLock(1); Map_LeaveCoop(); Frame(0); Check(!f_left, "it still loads: waits");
    f_conn[0x110] = 1; WRD(f_app + APP_EVENT, 0); Frame(0);
    Check(f_left && f_paused == 2 && f_timer == 1 && f_camp[0x45] == 1, "then the host leaves like with \"Exit to main menu\"");
    f_left = 0; Frame(0); Check(!f_left, "once");
    Map_LeaveCoop(); Map_CoopLock(0); Frame(0); Check(!f_left, "ended by itself before: nothing left to do");
    WRD(f_app + APP_MODE, (DWORD)f_idle); WRD(f_app + APP_EVENT, 0); Map_Frame();
    Check(RD(f_app + APP_DIFF) == 2, "and the difficulty is back again");

    printf("partner of an own mission\n");
    Check(Map_OwnSide(Map_Find("berlin1"), 1) == 2 && Map_OwnSide(Map_Find("seattle2"), 1) == 1 && Map_OwnSide(Map_Find("seattle2"), 2) == 3 && !Map_OwnSide(-1, 1), "his side");
    Map_MateOwn(Map_Find("berlin1"), 2); Commanders();
    Check(Thread(&br) == 2 && !strcmp(f_mods, "client=c ") && f_teamC[0] == 3 && f_teamC[1] == 2 && !Left(), "plain client script, sides of the mission, no commanders");
    Map_MateOwn(-1, 0); Commanders();
    Check(Thread(&br) == 2 && !f_mods[0] && Left() == 3 && f_teamC[0] == 1 && f_teamC[1] == 2, "over: as the game has it");
}

static void Bytes(const char *exe)
{
    BYTE save;
    int i, n;
    static const DWORD tgt[H_COUNT] = { 0x00B34740, 0x0098BD80, 0x004A6D40, 0x004A6D40 };
    printf("bytes of %s\n", exe);
    for (i = 0; i < 4; i++)
        Check(k_hook[i].va + 5 + *(DWORD *)(k_hook[i].va + 1) == tgt[i], "old call target");
    Check(!strcmp((char *)RD(0x00BBD007), "server") && !strcmp((char *)RD(0x00925921), "client"), "import names");
    save = *(BYTE *)0x00B42D05;
    *(BYTE *)0x00B42D05 = 0x90;
    Check(!Map_Install() && g_okN == 0 && !Map_Start("seattle2", 1, 0, "x", NULL), "one wrong byte: nothing patched, start refused");
    *(BYTE *)0x00B42D05 = save;
    n = Map_Install();
    Check(n == 1 && g_okN == H_COUNT && g_skipN == 0, "all bytes match, all hooks in");
}

int main(int argc, char **argv)
{
    TableTests();
    if (argc >= 3 && !strcmp(argv[1], "all")) {
        if (!LoadImageFile(argv[2]))
            return 2;
        Bytes(argv[2]);
        Flow();
        LanFlow();
    }
    printf("%d ok, %d failed\n", g_pass, g_fail);
    return g_fail != 0;
}
