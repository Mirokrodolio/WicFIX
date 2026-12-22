#include <stdio.h>
#include <stdarg.h>
#include "../coop.c"

/* what other files of the project provide */
int g_de = 1;
char g_ini[MAX_PATH];
static char g_logAll[60000];
static int g_fail, g_pass, g_okN, g_skipN;
void Log(const char *fmt, ...)
{
    char b[600];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(b, sizeof(b) - 1, fmt, a);
    b[sizeof(b) - 1] = 0;
    va_end(a);
    printf("    log: %s\n", b);
    if (strlen(g_logAll) + strlen(b) + 2 < sizeof(g_logAll))
        strcat(strcat(g_logAll, b), "\n");
}
static int g_msgs;
static wchar_t g_msg[300];
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnwprintf(g_msg, 299, fmt, a);
    va_end(a);
    g_msgs++;
}
BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what)
{
    if (memcmp((void *)va, expect, n) != 0) { g_skipN++; return FALSE; }
    memcpy((void *)va, repl, m);
    g_okN++;
    return TRUE;
}
static BOOL Rel(BYTE op, DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    BYTE c[16];
    SIZE_T i;
    c[0] = op;
    *(DWORD *)(c + 1) = (DWORD)target - (va + 5);
    for (i = 5; i < n; i++) c[i] = 0x90;
    return PatchCode(va, expect, n, c, n, what);
}
BOOL PatchCall(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { return Rel(0xE8, va, t, e, n, w); }
BOOL Cheat_JmpPatch(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { return Rel(0xE9, va, t, e, n, w); }
static char f_src[8000];
static int f_execs, f_execRes = 1, f_evalRes = 3;
int Py_Ready(void) { return 1; }
int Py_Exec(const char *src, const char *what, char *err, int cap)
{
    f_execs++;
    strncpy(f_src, src, sizeof(f_src) - 1);
    if (!f_execRes) strcpy(err, "SyntaxError: test");
    return f_execRes;
}
int Py_EvalInt(const char *e, int def) { return strcmp(e, "_wfcoop_r") ? def : f_evalRes; }
int Py_ModuleLoading(const char *name, const char *src, char *err, int cap) { return 0; }
/* colobby.c and mod_limits.c have their own tests */
static int f_lobbyHave = -1, f_lobbyFrames, f_dz;
void Lobby_Install(int have) { f_lobbyHave = have; }
void Lobby_Frame(int mainMenu) { f_lobbyFrames++; }
int Dz_CoopInstall(void) { return 1; }
void Dz_Coop(int on) { f_dz = on; }
static int f_allOn, f_noLim, f_free, f_aidPts = -1, f_uSet, f_uAll, f_uAnew, f_uMp, f_uTick, f_uEnd, f_aN, f_aC[30], f_aEnd;
static DWORD f_aH[30];
static int MpNow(void);
int Units_AllOn(void) { return f_allOn; }
int Units_NoLimit(void) { return f_noLim; }
int Units_MateReady(void) { return 1; }
void Units_MateSet(DWORD p, int all, int anew) { f_uSet++; f_uAll = all; f_uAnew = anew; f_uMp = MpNow(); }
void Units_MateTick(DWORD p) { f_uTick++; f_uMp = MpNow(); }
void Units_MateEnd(void) { f_uEnd++; }
int Aids_MateReady(void) { return 1; }
int Aids_MateSet(DWORD p, const DWORD *hash, const int *cat, int n) { f_aN = n; memcpy(f_aH, hash, n * 4); memcpy(f_aC, cat, n * 4); return n; }
void Aids_MateEnd(void) { f_aEnd++; }
static int f_mcOn; static BYTE f_mc[MC_COUNT]; static char f_told[300]; static int f_healed, f_vets, f_boostOff;
static int f_briefed; static DWORD f_briefNo;
int Lobby_MateBriefed(DWORD no) { f_briefNo = no; return f_briefed; }
int Lobby_PartnerCheats(BYTE *v) { memcpy(v, f_mc, MC_COUNT); return f_mcOn; }
const char *Cheat_McId(int k) { static char t[8]; sprintf(t, "c%d", k); return t; }
int Cheat_McMax(int k) { return k == MC_DAMAGE ? 5 : k == MC_TAKEN || (k >= MC_RANGE && k <= MC_SPEED) ? 4 : 2; }
int Cheat_TaValue(void) { return 777; }
void Partner_Core(int a, int b, int c) { sprintf(f_told, "core %d%d%d", a, b, c); }
void Partner_Damage(int a, int b, int c) { sprintf(f_told + strlen(f_told), " damage %d %d %d", a, b, c); }
void Partner_Ta(int a) { sprintf(f_told + strlen(f_told), " ta %d", a); }
void Partner_Boost(DWORD g, DWORD p, int a, int b, int c, int d) { sprintf(f_told + strlen(f_told), " boost %d %d %d %d", a, b, c, d); }
void Partner_BoostOff(void) { f_boostOff++; }
void Partner_Vet(DWORD g, DWORD p) { f_vets++; }
int Partner_Heal(DWORD g, DWORD p) { return ++f_healed; }
int Cheat_FreeOrders(void) { return f_free; }
static int f_freeHook, f_freeSlot[16], f_toldFree;
int Cheat_MateFree(int slot, int on) { f_freeSlot[slot] = on; return f_freeHook; }
void Cheat_MateToldFree(int on) { f_toldFree = on; }
int Cheat_AidPoints(void) { return f_aidPts; }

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

static DWORD in_[8], out_r[8], k_esp, k_pad, k_va;   /* eax ecx edx ebx ebp esi edi flags */
static DWORD in_a[6];
static DWORD out_s[8];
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
        mov esi, esp
        mov edi, offset out_s
        mov ecx, 8
        cld
        rep movsd
        mov eax, esp
        mov esp, k_esp
        sub eax, esp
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
        push dword ptr [in_a + 20]
        push dword ptr [in_a + 16]
        push dword ptr [in_a + 12]
        push dword ptr [in_a + 8]
        push dword ptr [in_a + 4]
        push dword ptr [in_a]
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
static int out_d;                       /* bytes taken from */
static DWORD Enter(DWORD va)
{
    k_va = va;
    k_pad = 0;
    out_d = Enter_() + 24;
    return k_pad - 5;
}
static void Jmp(DWORD va, void *t)
{
    *(BYTE *)va = 0xE9;
    *(DWORD *)(va + 1) = (DWORD)t - (va + 5);
}

/* fake game */
static BYTE f_mode[0x3400], f_game[0x132200], f_host[0x13000], f_gp[16][0x240], f_ip[16][0x40], f_set[0x400], f_lobby[0x200], f_bots[0x200], f_cam[0x40];
static DWORD f_teams[4], f_initArg, f_pyArg[3], f_pyEax, f_plArg[4], f_plEax, f_readArg[3], f_spEax, f_spCalls, f_inits;
static char f_aiFile[] = "commanderai/singleplayerais/seattle2/seattle2_ussr_armor.ice";
#define REC(i) (f_mode + HM_INFO + (i) * PI_SIZE)
static int MpNow(void) { return f_host[0x11418]; }

/* 0xB41366, behind the replaced first instruction */
static int f_full = 6;
static void __cdecl LoadC(DWORD mode, int settings)
{
    int i;
    f_inits++;
    for (i = 0; i < 16; i++) {
        BYTE *r = REC(i);
        *(int *)(r + PI_TYPE) = !settings && i >= 1 && i <= f_full;
        *(DWORD *)(r + PI_AI) = !settings && i >= 1 && i <= f_full ? (DWORD)f_aiFile : 0;
        *(int *)(r + PI_TEAM) = i == 0 || i == 6 ? 1 : i < 6 ? 3 : 0;
    }
}
static __declspec(naked) void F_Load(void)
{
    __asm {
        add esp, 0x400
        push 0
        push dword ptr [esp + 8]
        call LoadC
        add esp, 8
        mov ecx, 0x11111111
        mov edx, 0x22222222
        mov al, 1
        ret 0x14
    }
}
static __declspec(naked) void F_Init(void) { __asm { mov eax, [esp + 4] } __asm { mov f_initArg, eax } __asm { mov al, 1 } __asm { ret 4 } }
static const char k_srv[] = "server script", k_sps[] = "single player script";
static __declspec(naked) void F_SrvScript(void) { __asm { mov eax, offset k_srv } __asm { ret } }
static __declspec(naked) void F_SpScript(void)
{
    __asm { mov f_spEax, eax } __asm { inc f_spCalls } __asm { mov ecx, 0x33 } __asm { mov edx, 0x44 } __asm { mov eax, offset k_sps } __asm { ret }
}
static __declspec(naked) void F_Python(void)
{
    __asm { mov f_pyEax, eax } __asm { mov eax, [esp + 4] } __asm { mov f_pyArg, eax } __asm { mov eax, [esp + 8] } __asm { mov f_pyArg + 4, eax }
    __asm { mov eax, [esp + 12] } __asm { mov f_pyArg + 8, eax } __asm { mov al, 1 } __asm { ret 12 }
}
static __declspec(naked) void F_Player(void)
{
    __asm { mov f_plEax, eax } __asm { mov eax, [esp + 4] } __asm { mov f_plArg, eax } __asm { mov eax, [esp + 8] } __asm { mov f_plArg + 4, eax }
    __asm { mov eax, [esp + 12] } __asm { mov f_plArg + 8, eax } __asm { mov eax, [esp + 16] } __asm { mov f_plArg + 12, eax } __asm { mov al, 1 } __asm { ret 16 }
}
static __declspec(naked) void F_Read(void)
{
    __asm { mov eax, [esp + 4] } __asm { mov f_readArg, eax } __asm { mov eax, [esp + 8] } __asm { mov f_readArg + 4, eax }
    __asm { mov eax, [esp + 12] } __asm { mov f_readArg + 8, eax } __asm { mov al, 1 } __asm { ret 12 }
}
static DWORD f_side[2];
static __declspec(naked) void F_Sides(void)
{
    __asm { mov eax, [esp + 4] } __asm { mov f_side, eax } __asm { mov eax, [esp + 8] } __asm { mov f_side + 4, eax } __asm { mov al, 1 } __asm { ret 8 }
}
/* both calls 0x98BD80 of InitMission, as a LAN host makes them (flag 1) */
static int Sides(void)
{
    int a;
    in_a[0] = 0x111; in_a[1] = 1;
    if (Enter(0x00B41458) != 0x00B4145D || out_d != 8 || f_side[0] != 0x111) { printf("  FAIL sides 1\n"); g_fail++; }
    a = f_side[1];
    in_a[0] = 0x111; in_a[1] = 1;
    if (Enter(0x00B41486) != 0x00B4148B || out_d != 8 || f_side[0] != 0x111) { printf("  FAIL sides 2\n"); g_fail++; }
    return a * 10 + f_side[1];
}
static int f_order, f_sound, f_points;
static char __fastcall F_Points(DWORD self, DWORD edx, int n) { f_points += n; *(int *)(self + IP_AP) += n; return 1; }
static char __fastcall F_Order(DWORD self, DWORD edx, int on) { f_order += on; return 1; }
static char __fastcall F_Sound(DWORD self, DWORD edx) { f_sound++; return 1; }

static int ReadPlayersArg(DWORD info)
{
    in_[1] = 0; in_a[0] = info; in_a[1] = 0x111; in_a[2] = 0x222;
    if (Enter(0x00987E13) != 0x00987E18 || out_d != 12) { printf("  FAIL reading players: %08lX %d\n", k_pad - 5, out_d); g_fail++; }
    return f_readArg[2];
}

/* the game's own code of EX_MultiPlayerHostMode::InitGame, 0xB3F30F .. 0xB3F3E3 */
static DWORD HostStart(const char *path)
{
    *(DWORD *)(f_mode + 0x30D4) = (DWORD)path;
    *(DWORD *)(f_mode + 0x32A8) = (DWORD)f_lobby;
    *(DWORD *)(f_mode + HM_INFO + MI_SETTINGS) = (DWORD)f_set;
    *(DWORD *)f_set = 8;
    memset(f_pyArg, 0xEE, sizeof(f_pyArg));
    f_initArg = 0xEE;
    f_spCalls = 0;
    memset(in_, 0, sizeof(in_));
    memset(in_a, 0, sizeof(in_a));
    in_[3] = (DWORD)f_mode;
    return Enter(0x00B3F30F);
}
static int Humans(void)
{
    int i, n = 0;
    for (i = 0; i < 16; i++) n += *(int *)(REC(i) + PI_TYPE) == 0;
    return n;
}
static void PlayerStart(void)
{
    memset(f_plArg, 0xEE, sizeof(f_plArg));
    *(DWORD *)0x00E9FF6C = 0x5B5B5B5B;
    *(DWORD *)0x00E9FF74 = 0x7C7C7C7C;
    in_[5] = (DWORD)f_mode;
    f_mode[0x3106] = 1;
    if (Enter(0x00B3F7CC) != 0x00B3F7E9 || out_d != 0) { printf("  FAIL host player: %08lX %d\n", k_pad - 5, out_d); g_fail++; }
}
static DWORD Role(DWORD role) { in_[5] = role; return Enter(0x007529DE); }
static DWORD f_frame[8];
static int Team(int slot, int want)
{
    DWORD at;
    in_[4] = (DWORD)f_frame;
    in_[6] = (DWORD)f_ip[slot];
    f_frame[3] = want;
    at = Enter(0x00756AFD);
    if (at != 0x00756B03 || out_d != 0 || out_r[4] != (DWORD)f_frame || out_r[6] != (DWORD)f_ip[slot] || out_r[0] != f_frame[3] ||
        ((out_r[7] & 0x40) != 0) != (f_frame[3] == 0xFFFFFFFF)) { printf("  FAIL side hook\n"); g_fail++; }
    return (int)f_frame[3];
}
static DWORD Name(int notAllowed) { in_[0] = notAllowed; return Enter(0x0074F535); }

static void World(void)
{
    int i;
    *(DWORD *)f_game = VT_EXG_GAME;
    f_game[0xC] = 1;
    *(DWORD *)f_host = VT_EXP_PLAYER;
    *(DWORD *)G_PLAYERINFO = (DWORD)(f_mode + HM_INFO);
    f_teams[0] = 1; f_teams[1] = 3;
    *(DWORD *)G_TEAMS = (DWORD)f_teams;
    *(DWORD *)G_BOTS = (DWORD)f_bots;
    *(DWORD *)0x00E30B90 = (DWORD)f_cam;
    *(DWORD *)f_cam = 0x00D48BFC;
    for (i = 0; i < 16; i++) {
        f_ip[i][IP_SLOT] = (BYTE)i;
        *(DWORD *)(f_gp[i] + GP_PLAYER) = (DWORD)f_ip[i];
        *(DWORD *)f_ip[i] = i == 0 ? VT_EXP_PLAYER : i < 7 ? VT_AI_PLAYER : VT_EXR_PLAYER;
        *(DWORD *)(f_game + GAME_CONN0 + i * 4) = i < 7 ? (DWORD)f_gp[i] : 0;
        f_gp[i][GP_LOADED] = f_gp[i][GP_ROLE] = i < 7;
    }
    *(int *)(f_set + 0x3A8) = 4000;
    *(int *)(f_set + 0x3AC) = 100;
}
/* every module of this exe asks our clock: waiting costs no time */
static DWORD t_skip;
static DWORD (WINAPI *t_ticks)(void);
static DWORD t_frozen;                       /* the time stands still here, 0 = it runs */
static DWORD WINAPI Ticks(void) { return t_frozen ? t_frozen : t_ticks() + t_skip; }
static void Wait(DWORD ms) { t_skip += ms; }
static int OwnClock(void)
{
    BYTE *m = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(m + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    FARPROC own = GetProcAddress(GetModuleHandleA("kernel32"), "GetTickCount");
    DWORD old;
    int n = 0;
    t_ticks = (DWORD (WINAPI *)(void))own;
    for (; d->Name; d++) {
        FARPROC *f = (FARPROC *)(m + d->FirstThunk);
        for (; *f; f++)
            if (*f == own && VirtualProtect(f, sizeof(*f), PAGE_READWRITE, &old)) {
                *f = (FARPROC)Ticks;
                n++;
            }
    }
    return n;
}
static void Tick(int ms)
{
    int i;
    for (i = 0; i < 16; i++) {
        s_mate[i].since -= ms;
        if (s_mate[i].readyAt) s_mate[i].readyAt -= ms;
        s_mate[i].lastTry -= ms;
    }
    Wait(260);
    Coop_Tick((DWORD)f_game, (DWORD)f_host);
}

static void Flow(const char *pyOut)
{
    int i;
    Jmp(0x00B41366, F_Load);
    Jmp(0x00B405D0, F_Init);
    Jmp(0x00985DD0, F_SrvScript);
    Jmp(0x00984310, F_SpScript);
    Jmp(0x00B41200, F_Python);
    Jmp(0x00B41E20, F_Player);
    Jmp(0x00986CD0, F_Read);
    Jmp(0x007639B0, F_Points);
    Jmp(0x00760960, F_Order);
    Jmp(0x0075DD00, F_Sound);
    Jmp(0x0098BD80, F_Sides);
    Pad(0x00B4145D); Pad(0x00B4148B);
    Pad(0x00B3F3E3); Pad(0x00B3F7E9); Pad(0x00987E18); Pad(0x00752B92); Pad(0x007529EA); Pad(0x00756B03); Pad(0x0074F53D); Pad(0x0074F5CD);
    World();

    printf("co-op off: everything as in the original\n");
    s_on = 0;
    Check(HostStart("maps/seattle2/seattle2.ice") == 0x00B3F3E3 && out_d == 0, "LAN host start runs through, stack balanced");
    Check(!s_session && Humans() == 16 && f_initArg == 0 && f_pyArg[1] == 0 && f_spCalls == 0 && *(int *)f_set == 8, "all players human, multiplayer rules, no campaign script");
    Check(f_pyArg[0] == (DWORD)f_mode && f_pyEax == (DWORD)k_srv && f_pyArg[2] == 0, "script call untouched");
    Check(ReadPlayersArg((DWORD)f_mode + HM_INFO) == 0x222, "player list: settings stay");
    Check(Sides() == 11, "sides of the multiplayer game");
    PlayerStart();
    Check(f_plEax == 0x7C7C7C7C && f_plArg[0] == 0 && f_plArg[1] == 1 && f_plArg[2] == 0 && f_plArg[3] == 1, "host joins as multiplayer player");
    Check(Role(0x5B5B5B5B) == 0x00752B92 && Role(0x123) == 0x007529EA, "role: only the single player role");
    Check(Team(7, 3) == 3 && Team(7, -1) == -1, "side: as asked");
    Check(Name(0) == 0x0074F53D && Name(1) == 0x0074F5CD, "rename: as in the original");
    Coop_Tick((DWORD)f_game, (DWORD)f_host); Coop_Frame(0);
    Check(!g_msgs && !f_execs && !Coop_Running(), "nothing happens in the tick");

    printf("co-op on, but no campaign map\n");
    s_on = 1;
    HostStart("maps/do_studio/do_studio.ice");
    Check(!s_session && Humans() == 16 && f_initArg == 0, "multiplayer map: normal game");
    HostStart("maps/usdesert2/usdesert2.ice");
    Check(!s_session, "tutorial: normal game");
    HostStart(NULL);
    Check(!s_session, "no path: normal game");

    printf("co-op on, first mission\n");
    Check(HostStart("maps/seattle2/seattle2.ice") == 0x00B3F3E3 && out_d == 0 && s_session, "LAN host start runs through, stack balanced");
    Check(out_r[3] == (DWORD)f_mode && out_r[5] == (DWORD)(f_mode + HM_INFO), "ebx, esi kept");
    Check(Humans() == 10 && s_free == 9 && *(int *)f_set == 16, "6 commanders stay, 9 places free, 16 players");
    Check(f_initArg == 1, "campaign rules");
    Check(f_pyArg[0] == (DWORD)f_mode && f_pyArg[1] == (DWORD)k_sps && f_pyArg[2] == 0 && f_pyEax == (DWORD)k_srv && f_spEax == (DWORD)(f_mode + HM_INFO), "both scripts");
    Check(ReadPlayersArg((DWORD)f_mode + HM_INFO) == 0 && f_readArg[1] == 0x111, "player list of the campaign is read");
    Check(ReadPlayersArg((DWORD)f_lobby) == 0x222, "another mission info: untouched");
    Check(Sides() == 0, "sides of the campaign, server and client");
    PlayerStart();
    Check(f_plEax == 0x5B5B5B5B && f_plArg[0] == 0 && f_plArg[1] == 0 && f_plArg[2] == 1 && f_plArg[3] == 0, "host joins as the campaign player");
    Check(Role(0x123) == 0x00752B92, "partner may take any role");
    f_bots[0x168] = 1;
    Check(Team(3, 3) == 3, "a commander keeps his side");
    Check(f_bots[0x168] == 1 && Team(7, 3) == 1 && f_bots[0x168] == 0 && Team(7, -1) == 1 && Team(7, 1) == 1, "partner comes to the host's side, bots do not make room");
    Check(Name(1) == 0x0074F53D, "renaming does not throw him out");

    printf("mission runs, partner comes\n");
    *(DWORD *)G_GAME = (DWORD)f_game;
    Coop_Frame(0);
    Check(s_state == CS_RUNNING && Coop_Running(), "running");
    Tick(0);
    Check(g_msgs == 1 && !f_execs, "host is told, nothing for a partner yet");
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    *(int *)(REC(7) + PI_TEAM) = 1;
    *(const wchar_t **)(REC(7) + PI_NAME) = L"J\x00F6rg";
    Tick(0);
    Check(Coop_Mates() == 1 && !f_points && !s_mate[7].readyAt, "connecting: nothing yet");
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    Tick(0);
    Check(s_mate[7].readyAt && !f_points && !wcscmp(g_msg, L"J\x00F6rg ist in der Koop-Mission"), "in the mission, name shown");
    f_host[0x12A25] = 1;
    Tick(4000);
    Check(f_points == 4000 && f_order == 1 && f_sound == 1 && f_gp[7][GP_DROPZONE] == 1 && !f_execs, "points and orders, tanks wait for the cutscene");
    f_host[0x12A25] = 0;
    f_evalRes = 0;
    Tick(0);
    Check(f_execs == 1 && !s_mate[7].tanks, "host has no units yet: tries again");
    f_evalRes = 3;
    Tick(1000); Check(f_execs == 1, "not every tick");
    Tick(3000);
    Check(f_execs == 2 && s_mate[7].tanks && strstr(f_src, "_wfcoop_r = _wfcoop(8, 1, 3, 131, 124, 1510, 1313, ['US_M60A3'], 1)\n"), "three tanks for owner 8, side 1");
    Tick(5000); Check(f_execs == 2 && f_points == 4000, "only once");
    Check(strlen(f_src) < sizeof(k_tanks) + 150, "source not cut");
    if (pyOut) {
        FILE *f = fopen(pyOut, "wb");
        if (f) { fwrite(f_src, 1, strlen(f_src), f); fclose(f); }
    }
    f_gp[7][GP_DROPZONE] = 0; Tick(0);
    Check(f_order == 2 && f_gp[7][GP_DROPZONE] == 1 && f_points == 4000, "new role: order menu again, no points again"); f_order = 1;
    Coop_Give(3, 0); Coop_Give(0, 1000);
    Tick(0);
    Check(f_execs == 3 && f_points == 5000, "both buttons");
    f_execRes = 0; Coop_Give(3, 0); Tick(0);
    Check(f_execs == 4 && wcsstr(g_msg, L"Hier sind keine Einheiten"), "script error is told"); f_execRes = 1;
    {
        CoopInfo ci;
        DWORD ip[4];
        Coop_Info(&ci);
        Check(ci.running && !ci.lobby && !ci.hold && ci.mates == 1 && ci.ready && ci.setUp && ci.free == 9 && !wcscmp(ci.name, L"J\x00F6rg"), "what the page shows");
        Check(Coop_MatePlayers(ip, 4) == 0 && !Coop_Line(), "without the lobby: no story for him, no line");
    }
    f_gp[7][GP_LEAVING] = 1; Tick(0);
    Check(Coop_Mates() == 0 && wcsstr(g_msg, L"verlassen"), "partner leaves");
    f_gp[7][GP_LEAVING] = 0; f_gp[7][GP_DROPZONE] = 0; Tick(0); Tick(4000); Tick(0);
    Check(Coop_Mates() == 1 && s_mate[7].setUp && f_order == 2, "and comes back");
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = 1;
    Tick(0); Check(Coop_Mates() == 0, "bad pointer: treated as gone");
    *(DWORD *)G_GAME = 0; Coop_Frame(1);
    Check(!Coop_Running() && s_state == CS_NONE && !s_session, "mission over: co-op ends");

    printf("the next game\n");
    HostStart("maps/seattle2/seattle2.ice");
    Check(s_session, "again co-op");
    Coop_Frame(1); Check(s_session, "main menu flag while loading: stays");
    s_since -= 100000; Coop_Frame(1); Check(!s_session, "never started: ends after 90 s");
    HostStart("maps/seattle2/seattle2.ice");
    in_[0] = 0; in_a[0] = 0x00B40CD3; in_a[1] = (DWORD)f_mode; in_a[2] = (DWORD)"maps/seattle2/seattle2.ice"; in_a[3] = in_a[4] = in_a[5] = 0;
    Pad(0x00B40CD3);
    i = Enter(0x00B41360) == 0x00B40CD3 && out_d == 24;
    Check(i && !s_session && s_state == CS_NONE, "single player mission afterwards: normal");
    f_full = 15;
    HostStart("maps/usfarmland1/usfarmland1.ice");
    Check(s_free == 1 && Humans() == 2 && *(int *)(REC(6) + PI_TYPE) == 0 && *(int *)(REC(6) + PI_TEAM) == 0, "all places taken: the commander without units of Wheat Fields makes room");
    HostStart("maps/russia3/russia3.ice"); Check(s_free == 0 && Humans() == 1, "full in another mission: nobody is thrown out");
    HostStart("maps/seattle3/seattle3.ice");
    Check(s_free == 1 && Humans() == 2 && *(int *)(REC(7) + PI_TYPE) == 0, "... the one of the I-90 bridge, too");
    f_full = 6;
    Coop_SetHost(0);
    Check(!s_on && s_session && GetPrivateProfileIntA("Coop", "CampaignHost", 9, g_ini) == 0, "switched off in the menu: counts for the next game");
    HostStart("maps/seattle2/seattle2.ice");
    Check(!s_session && Humans() == 16, "now off");
}

/* a mission of the lobby: the common start and the story */
static DWORD t_ret, t_fn;
static void Tramp(void)
{
    BYTE *c = (BYTE *)0x00729000;
    c[0] = 0x58;                                                    /* pop eax */
    c[1] = 0xA3; *(DWORD *)(c + 2) = (DWORD)&t_ret;                 /* mov [t_ret],eax */
    c[6] = 0xFF; c[7] = 0x15; *(DWORD *)(c + 8) = (DWORD)&t_fn;     /* call [t_fn] */
    c[12] = 0xFF; c[13] = 0x25; *(DWORD *)(c + 14) = (DWORD)&t_ret; /* jmp [t_ret] */
}
typedef DWORD (__fastcall *Fc7)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *Fc2)(DWORD, DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *Fc1)(DWORD, DWORD, DWORD);
typedef DWORD (__fastcall *Fc0)(DWORD, DWORD);
static struct { DWORD self, a[7]; float v[3]; int n, mp, sp; char text[64]; } e_own, e_far;
static char e_cmds[4000];
static BYTE f_clientIg[0x20];
static DWORD f_cmdArg, f_tup[4], f_tup2[4];
static void Note1(int far_, DWORD self, const DWORD *a, int n)
{
    int i;
    if (far_) { e_far.n++; e_far.self = self; for (i = 0; i < n; i++) e_far.a[i] = a[i]; if (n == 7 && a[4] > 0x10000) memcpy(e_far.v, (void *)a[4], 12); }
    else {
        e_own.n++; e_own.self = self; for (i = 0; i < n; i++) e_own.a[i] = a[i];
        e_own.mp = f_host[0x11418]; e_own.sp = f_clientIg[4];
    }
}
static DWORD __fastcall O_Obj(DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f, DWORD g, DWORD h) { DWORD x[7] = { a, b, c, d, f, g, h }; Note1(0, t, x, 7); return 0x77; }
static DWORD __fastcall R_Obj(DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f, DWORD g, DWORD h) { DWORD x[7] = { a, b, c, d, f, g, h }; Note1(1, t, x, 7); return 1; }
static DWORD __fastcall O_Cmd(DWORD t, DWORD e, DWORD a, DWORD b) { DWORD x[2] = { a, b }; Note1(0, t, x, 2); return 1; }
static DWORD __fastcall R_Cmd(DWORD t, DWORD e, DWORD a, DWORD b) { DWORD x[2] = { a, b }; Note1(1, t, x, 2); f_cmdArg = b; strcat(strcat(e_cmds, (char *)a), ";"); return 1; }
static int f_markN; static DWORD f_markA;
static DWORD __fastcall O_Mark(DWORD t, DWORD e, DWORD a, DWORD b, DWORD c) { return 1; }
static DWORD __fastcall R_Mark(DWORD t, DWORD e, DWORD a, DWORD b, DWORD c) { f_markN++; f_markA = a; return 1; }
static DWORD __fastcall O_Cine(DWORD t, DWORD e, DWORD a) { Note1(0, t, &a, 1); return 1; }
static DWORD __fastcall O_Fade(DWORD t, DWORD e, DWORD a) { Note1(0, t, &a, 1); return 1; }
static DWORD __fastcall O_Purge(DWORD t, DWORD e) { Note1(0, t, NULL, 0); return 1; }
static DWORD __fastcall R_Purge(DWORD t, DWORD e) { Note1(1, t, NULL, 0); return 1; }
static int f_pauses, f_refuse, f_farPause;
static char __fastcall F_Pause(DWORD ig, DWORD e, DWORD p, int on)
{
    f_pauses++;
    if (ig != (DWORD)f_game + 8 || p != (DWORD)f_host) { printf("  FAIL pause arguments\n"); g_fail++; }
    if (!f_refuse) f_game[0x13207D] = (BYTE)on;
    return 1;
}
static char __fastcall R_Pause(DWORD t, DWORD e, int on) { f_farPause += on ? 1 : 100; return 1; }
static DWORD GateGo(void) { in_[4] = (DWORD)f_game; in_[3] = 0x31; in_[6] = 0x61; return Enter(0x00757977); }
static int f_coreOwn, f_coreMp, f_coreN; static DWORD f_core[8][2];
static DWORD __fastcall O_Core(DWORD t, DWORD e, DWORD a, DWORD b) { f_coreOwn++; f_coreMp = f_host[0x11418]; return 1; }
static DWORD __fastcall R_Core(DWORD t, DWORD e, DWORD a, DWORD b) { if (f_coreN < 8) { f_core[f_coreN][0] = a; f_core[f_coreN][1] = b; } f_coreN++; return 1; }
static BYTE f_all[0x100], f_allGp[2][0x120];
static void CoreAll(int part, int state)
{
    DWORD c = (DWORD)f_all;
    __asm { mov eax, c } __asm { push state } __asm { push part } __asm { mov ecx, 0x0073FD90 } __asm { call ecx }
}
static DWORD Vt(DWORD off) { return *(DWORD *)(VT_EXP_PLAYER + off); }
static void Clear(void) { memset(&e_own, 0, sizeof(e_own)); memset(&e_far, 0, sizeof(e_far)); e_cmds[0] = 0; }

static void LobbyStart(const CoopRules *r)
{
    int i;
    for (i = 7; i < 16; i++) { *(DWORD *)(f_game + GAME_CONN0 + i * 4) = 0; f_gp[i][GP_LOADED] = f_gp[i][GP_ROLE] = f_gp[i][GP_LEAVING] = f_gp[i][GP_DROPZONE] = 0; *(int *)(f_ip[i] + IP_AP) = 0; }
    *(DWORD *)G_GAME = 0;
    Coop_Frame(1);
    Coop_LobbySession(r);
    HostStart("maps/seattle2/seattle2.ice");
    *(DWORD *)G_GAME = (DWORD)f_game;
    f_game[0x13207D] = 0;
    *(int *)(REC(7) + PI_TEAM) = 1;
    f_pauses = f_points = f_order = f_execs = 0;
    Coop_Frame(0);
    Clear();
}

static void LobbyFlow(void)
{
    CoopRules r = { 1, 1, 2, 1 };
    CoopInfo ci;
    float pos[3] = { 1.0f, 2.0f, 3.0f }, *pv = pos;
    DWORD a7[7], at;
    int i;
    Jmp(0x0074F840, F_Pause); Jmp(0x00761540, R_Pause);
    Jmp(0x0093C6F0, O_Obj); Jmp(0x00760000, R_Obj);
    Jmp(0x00930270, O_Cmd); Jmp(0x0075E910, R_Cmd);
    Jmp(0x0092EF70, O_Cine); Jmp(0x0092F0E0, O_Fade);
    Jmp(0x00935BF0, O_Purge); Jmp(0x0075DAA0, R_Purge); Jmp(0x00935640, O_Core); Jmp(0x0075E890, R_Core);
    Pad(0x007587C6); Pad(0x00757984);
    Tramp();
    *(DWORD *)(f_game + 8) = 0x00D78F94;
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    printf("mission of the lobby: waits for the partner\n");
    s_on = 0;
    s_session = 0;
    Check(GateGo() == 0x00757984 && !f_pauses, "no co-op mission: the server goes on");
    LobbyStart(&r);
    Coop_Info(&ci);
    Check(s_session && ci.lobby && ci.hold && !ci.waiting, "co-op although the switch without lobby is off");
    at = GateGo();
    Coop_Info(&ci);
    Check(at == 0x007587C6 && out_d == 0 && out_r[3] == 0x31 && out_r[6] == 0x61 && f_game[0x13207D] && f_pauses == 1 && ci.waiting, "loaded: server paused, registers kept");
    Check(Coop_Line() && wcsstr(Coop_Line(), L"Warte auf deinen Mitspieler") != NULL, "line on the screen");
    GateGo();
    Check(f_pauses == 1, "asks only once for the pause");
    f_game[0x13207D] = 0;
    Check(GateGo() == 0x007587C6 && f_pauses == 2 && f_game[0x13207D], "Esc menu closed: paused again");
    f_refuse = 1; f_game[0x13207D] = 0;
    Check(GateGo() == 0x007587C6, "pause refused: waits all the same"); f_refuse = 0;
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    GateGo();
    Check(Coop_Line() && wcsstr(Coop_Line(), L"l\x00E4" L"dt") && Coop_Mates() == 1, "partner connects");
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    Check(GateGo() == 0x007587C6 && !e_cmds[0], "he is there: a moment longer");
    s_mate[7].readyAt -= 2000;
    Check(GateGo() == 0x00757984 && !f_game[0x13207D] && !s_hold && !Coop_Line(), "both there: the mission starts");
    Check(!strcmp(e_cmds, "wf!rules 1;wf!start;"), "he learns the rules and the start");

    printf("story\n");
    for (i = 0; i < 7; i++) a7[i] = 0x100 + i;
    a7[4] = (DWORD)pv;
    t_fn = Vt(0x380); Clear();
    Check(((Fc7)0x00729000)((DWORD)f_host, 0, a7[0], a7[1], a7[2], a7[3], a7[4], a7[5], a7[6]) == 0x77, "the host's own answer comes back");
    Check(e_own.n == 1 && e_own.self == (DWORD)f_host && !memcmp(e_own.a, a7, 28) && e_far.n == 1 && e_far.self == (DWORD)f_ip[7] && !memcmp(e_far.a, a7, 28), "objective: both get the same");
    Clear(); ((Fc7)t_fn)((DWORD)f_host, 0, a7[0], a7[1], a7[2], a7[3], a7[4], a7[5], a7[6]);
    Check(e_own.n == 1 && !e_far.n, "a call of the engine: not repeated");
    Clear(); ((Fc7)0x00729000)((DWORD)f_ip[7], 0, a7[0], a7[1], a7[2], a7[3], a7[4], a7[5], a7[6]);
    Check(e_own.n == 1 && !e_far.n, "not the host's player: not repeated");
    t_fn = Vt(0x290); Clear(); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"PostEvent", 0x4711);
    Check(e_own.n == 1 && e_far.a[1] == 0x4711 && !strcmp(e_cmds, "PostEvent;"), "script command with its arguments");
    t_fn = Vt(0x3D8); Clear(); ((Fc1)0x00729000)((DWORD)f_host, 0, 0xABCD0001);
    Check(e_own.a[0] == 0xABCD0001 && !strcmp(e_cmds, "wf!cine 1;"), "cinematic mode as a command");
    t_fn = Vt(0x3C4); Clear(); ((Fc1)0x00729000)((DWORD)f_host, 0, 0x40200000);
    Check(!strcmp(e_cmds, "wf!fade 1075838976;"), "fade as a command");
    t_fn = Vt(0x270); Clear(); ((Fc0)0x00729000)((DWORD)f_host, 0);
    Check(e_own.n == 1 && e_far.n == 1, "no arguments");
    for (i = 0; i < 2; i++) { *(DWORD *)(f_all + 0x4C + i * 4) = (DWORD)f_allGp[i]; f_allGp[i][0x110] = 1; *(DWORD *)(f_allGp[i] + 0x1C) = (DWORD)(i ? f_ip[7] : f_host); }
    f_coreOwn = f_coreN = 0;
    CoreAll(1, 2); CoreAll(3, 2); CoreAll(3, 0);
    Check(f_coreOwn == 3 && f_coreN == 3 && f_core[0][0] == 1 && f_core[0][1] == 2, "orders hidden, minimap on: the server tells both itself, nothing twice");
    t_fn = Vt(0x290); Clear(); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"HideAllDropZones", 0x4711);
    Check(!strcmp(e_cmds, "HideAllDropZones;") && f_cmdArg == 0x4711, "drop zones hidden: as it is");
    f_tup[0] = 1; f_tup[1] = 0x00DBBEE8; f_tup[2] = 2; f_tup2[0] = 1; f_tup2[1] = 0x00DBBEE8;
    Clear(); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"SetMoodFrame", (DWORD)f_tup);
    ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"SetMoodFrame", (DWORD)f_tup2);
    Check(!strcmp(e_cmds, "SetMoodFrame;SetMoodFrame;") && f_cmdArg == (DWORD)f_tup2 && f_tup[0] == 2 && f_tup2[0] == 2, "light of the map: as it is, its arguments are kept");
    t_fn = Vt(0x270);
    f_gp[7][GP_LEAVING] = 1; Clear(); ((Fc0)0x00729000)((DWORD)f_host, 0);
    Check(e_own.n == 1 && !e_far.n, "he is leaving: only the host");
    Tick(0); f_gp[7][GP_LEAVING] = 0;

    printf("he comes back while the mission runs\n");
    t_fn = Vt(0x380); a7[0] = 0x200; ((Fc7)0x00729000)((DWORD)f_host, 0, a7[0], a7[1], a7[2], a7[3], a7[4], 7, a7[6]);
    ((Fc7)0x00729000)((DWORD)f_host, 0, a7[0], a7[1], a7[2], a7[3], a7[4], 9, a7[6]);
    pos[0] = 99.0f;
    Clear(); f_game[0x13207D] = 1; f_farPause = f_coreN = 0;
    Tick(0); Check(s_mate[7].readyAt && !e_far.n, "seen");
    Tick(4000);
    Check(!strcmp(e_cmds, "wf!rules 1;wf!start;HideAllDropZones;SetMoodFrame;") && f_cmdArg == (DWORD)f_tup2, "rules, start, drop zones and the last light as the mission wants them");
    Check(e_far.n == 6 && e_far.a[0] == 0x200 && e_far.a[5] == 9 && e_far.v[0] == 1.0f, "the last state of both objectives");
    Check(f_coreN == 2 && f_core[0][0] == 1 && f_core[0][1] == 2 && f_core[1][0] == 3 && f_core[1][1] == 0, "orders hidden, minimap on: the last state of each part");
    Check(f_farPause == 1, "he learns about the pause");
    Tick(4000);
    Check(f_order == 1 && f_points == 4000 && strstr(f_src, "_wfcoop(8, 1, 2,"), "points, orders, two tanks as in the rules");
    printf("he leaves and comes back while the host has the Esc menu open (no server tick)\n");
    f_gp[7][GP_LEAVING] = 1; Wait(260);
    Check(GateGo() == 0x007587C6 && !Coop_Mates(), "leaving is seen");   /* 0x7587C6 = where the paused server goes */
    f_gp[7][GP_LEAVING] = 0; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = f_gp[7][GP_DROPZONE] = 0; Wait(260); GateGo();
    Check(Coop_Mates() == 1 && !s_mate[7].readyAt, "coming back is seen, same addresses as before");
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; Wait(260); GateGo(); Clear(); f_farPause = 0;
    s_mate[7].readyAt -= 4000; Wait(260); GateGo();
    Check(!strcmp(e_cmds, "wf!rules 1;wf!start;HideAllDropZones;SetMoodFrame;") && e_far.n == 6 && f_farPause == 1, "rules, objectives and the pause at once");
    f_game[0x13207D] = 0; f_execs = f_points = 0; *(int *)(f_ip[7] + IP_AP) = 0;
    Clear(); Tick(300); Tick(4000);
    Check(f_execs == 1 && f_points == 4000 && s_mate[7].tanks && strstr(f_src, ", 1)\n") && !e_cmds[0], "tanks and points again, his camera goes to the host's units");
    f_gp[7][GP_LOADED] = 0; Tick(300);
    Check(!s_mate[7].readyAt && !s_mate[7].tanks, "nobody saw him leave: loading again means it is a new one");
    Jmp(0x00935080, O_Mark); Jmp(0x0075FD60, R_Mark); t_fn = Vt(0x388);
    for (i = 0; i < 180; i++) ((void (__fastcall *)(DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, i, 2, (DWORD)pv);
    Check(!f_markN, "not ready yet: no markers for him");
    f_gp[7][GP_LOADED] = 1; f_coreN = 0; Clear(); Tick(0); Tick(4000);
    Check(f_markN == 156 && f_markA == 179 && f_coreN == 2 && !strcmp(e_cmds, "wf!rules 1;wf!start;HideAllDropZones;SetMoodFrame;"), "180 markers: the memory (160) drops the oldest, the display stays");

    printf("other rules, start without him\n");
    r.anywhere = r.orders = r.tanks = 0;
    LobbyStart(&r);
    GateGo(); Coop_StartAlone();
    Check(GateGo() == 0x00757984 && !f_game[0x13207D] && !s_hold, "button: starts alone");
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    Tick(0); Tick(4000); Tick(4000);
    Check(!strcmp(e_cmds, "wf!rules 0;wf!start;") && !f_order && !f_points && !f_execs && !f_dz, "later partner without orders, points and tanks");
    LobbyStart(&r);
    *(DWORD *)(f_host + 0x11034) = (DWORD)f_lobby; f_lobby[0x26] = 1;
    GateGo(); Coop_StartAlone(); f_pauses = 0;
    GateGo();
    Check(!s_hold && f_game[0x13207D] && !f_pauses, "Esc menu open at the start: stays paused until it is closed");
    f_lobby[0x26] = 0; *(DWORD *)(f_host + 0x11034) = 0;
    *(DWORD *)G_GAME = 0; Coop_Frame(1);
    Check(!s_session && !s_sides, "over");
}

/* the game's own sending code */
static const DWORD k_real[] = { 0x00761540, 0x00760000, 0x0075E910, 0x0075DAA0, 0x0075FD60, 0x0075E890, 0x00935640 };
static BYTE k_realBytes[7][5];
static void KeepReal(void) { int i; for (i = 0; i < 7; i++) memcpy(k_realBytes[i], (void *)k_real[i], 5); }
static BYTE w_msg[0x80], w_packet[0x20], w_data[0x600];
static WORD w_used;
static int x_n;
#define XO(name, params) static DWORD __fastcall name params { x_n++; return 1; }
XO(X0, (DWORD t, DWORD e))
XO(X1, (DWORD t, DWORD e, DWORD a))
XO(X2, (DWORD t, DWORD e, DWORD a, DWORD b))
XO(X3, (DWORD t, DWORD e, DWORD a, DWORD b, DWORD c))
XO(X5, (DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f))
XO(X6, (DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f, DWORD g))
XO(X7, (DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f, DWORD g, DWORD h))
XO(X11, (DWORD t, DWORD e, DWORD a, DWORD b, DWORD c, DWORD d, DWORD f, DWORD g, DWORD h, DWORD i, DWORD j, DWORD k, DWORD l))

/* The packet must hold exactly this one message, whole. f */
static char w_text[600];
static int Whole(int id, const char *f)
{
    const BYTE *p = w_data + 2;
    int k = 4;
    char *t = w_text;
    *t = 0;
    if (w_used < 4 || *(const WORD *)p != 0x444C || *(const WORD *)(p + 2) != id) { sprintf(t, "no message %02X at the beginning (%d bytes)", id, w_used); return 0; }
    for (; *f; f++) {
        static const struct { char c; WORD tag; BYTE n; } k_tag[] = { { 'i', 0x494E, 4 }, { 'u', 0x5549, 4 }, { 'f', 0x464C, 4 }, { 'v', 0x5633, 12 }, { 'b', 0x5543, 1 }, { 'c', 0x4348, 1 } };
        int j;
        if (*f == 's') {
            int n = *(const WORD *)(p + k);
            if (k + 2 + n > w_used || !n || p[k + 1 + n]) { strcat(t, " <broken text>"); return 0; }
            sprintf(t + strlen(t), " '%s'", (const char *)p + k + 2);
            k += 2 + n;
            continue;
        }
        for (j = 0; k_tag[j].c != *f; j++) ;
        if (k + 2 + k_tag[j].n > w_used || *(const WORD *)(p + k) != k_tag[j].tag) { sprintf(t + strlen(t), " <tag %04X instead of %c>", *(const WORD *)(p + k), *f); return 0; }
        k += 2;
        if (*f == 'f') sprintf(t + strlen(t), " %g", *(const float *)(p + k));
        else if (*f == 'v') sprintf(t + strlen(t), " (%g %g %g)", ((const float *)(p + k))[0], ((const float *)(p + k))[1], ((const float *)(p + k))[2]);
        else sprintf(t + strlen(t), " %d", k_tag[j].n == 1 ? p[k] : *(const int *)(p + k));
        k += k_tag[j].n;
    }
    if (k != w_used) sprintf(t + strlen(t), " <%d bytes too many>", w_used - k);
    return k == w_used;
}
static void Sent(int id, const char *f, const char *want, const char *what)
{
    int ok = Whole(id, f) && !strcmp(w_text, want);
    if (!ok) { int i; printf("    got%s\n   ", w_text); for (i = 0; i < w_used && i < 120; i++) printf(" %02X", w_data[2 + i]); printf("\n"); }
    Check(ok && x_n == 1, what);
    x_n = 0; w_used = 0;
}
#define SAY(off) x_n = 0; w_used = 0; t_fn = Vt(off)

static void WireFlow(void)
{
    float f1 = 1.5f, p1[3] = { 10.0f, 20.0f, 30.0f };
    DWORD F = *(DWORD *)&f1;
    CoopRules r = { 1, 1, 2, 1 };
    int i;
    printf("the game's own sending code\n");
    for (i = 0; i < 6; i++) memcpy((void *)k_real[i], k_realBytes[i], 5);
    Jmp(0x0093F6A0, X11); Jmp(0x00936270, X1); Jmp(0x00935C60, X5); Jmp(0x00935C30, X1); Jmp(0x00935BF0, X0); Jmp(0x00930290, X2);
    Jmp(0x00930270, X2); Jmp(0x0092D9F0, X2); Jmp(0x00935100, X6); Jmp(0x0093C6F0, X7); Jmp(0x0093C630, X7); Jmp(0x00935080, X3);
    Jmp(0x00935000, X3); Jmp(0x00934EC0, X3); Jmp(0x0093BE60, X2); Jmp(0x0093BD40, X3); Jmp(0x0092F0E0, X1); Jmp(0x0092EF70, X1);
    *(DWORD *)(f_ip[7] + 0x30) = (DWORD)w_msg;
    w_msg[4] = 1;
    *(DWORD *)(w_msg + 8) = (DWORD)w_packet;
    *(DWORD *)(w_packet + 4) = (DWORD)w_data;
    *(DWORD *)(w_packet + 8) = sizeof(w_data);
    *(DWORD *)(w_packet + 0xC) = (DWORD)&w_used;
    *(WORD *)(w_packet + 0x10) = sizeof(w_data);
    LobbyStart(&r);
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    GateGo(); s_mate[7].readyAt -= 2000; GateGo();
    g_logAll[0] = 0;
    SAY(0xB0);
    ((void (__fastcall *)(DWORD, DWORD, const char *, float, float, float, float, float, float, float, const char *, const char *, DWORD))0x00729000)
        ((DWORD)f_host, 0, "CinModel_Fire25", 1.0f, 2.0f, 3.0f, 40.0f, 4.0f, 5.0f, 6.0f, NULL, NULL, 77);
    Sent(0xC2, "svfvssi", " 'CinModel_Fire25' (1 2 3) 40 (4 5 6) '' '' 77", "create model without the two texts: whole");
    t_fn = Vt(0xB0);
    ((void (__fastcall *)(DWORD, DWORD, const char *, float, float, float, float, float, float, float, const char *, const char *, DWORD))0x00729000)
        ((DWORD)f_host, 0, "a", 1.0f, 2.0f, 3.0f, 40.0f, 4.0f, 5.0f, 6.0f, "anim", "path", 78);
    Sent(0xC2, "svfvssi", " 'a' (1 2 3) 40 (4 5 6) 'anim' 'path' 78", "... and with them");
    SAY(0xB4); ((Fc1)0x00729000)((DWORD)f_host, 0, 77); Sent(0xC3, "i", " 77", "delete model");
    SAY(0x268); ((void (__fastcall *)(DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, 1, 2, 3, (DWORD)p1, 1);
    Sent(0xAA, "iiivi", " 1 2 3 (10 20 30) 1", "message");
    SAY(0x26C); ((Fc1)0x00729000)((DWORD)f_host, 0, F); Sent(0xAB, "f", " 1.5", "hide message");
    SAY(0x270); ((Fc0)0x00729000)((DWORD)f_host, 0); Sent(0xAC, "", "", "no messages");
    SAY(0x288); ((void (__fastcall *)(DWORD, DWORD, const char *, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, "radio", F, 3); x_n++; /* empty in EXP_Player */ Sent(0xB2, "sfu", " 'radio' 1.5 3", "flash");
    SAY(0x28C); ((void (__fastcall *)(DWORD, DWORD, const char *, DWORD))0x00729000)((DWORD)f_host, 0, "minimap", 2); Sent(0xB3, "si", " 'minimap' 2", "widget");
    SAY(0x378); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)p1, (DWORD)p1); Sent(0xBC, "vv", " (10 20 30) (10 20 30)", "camera");
    SAY(0x37C); ((void (__fastcall *)(DWORD, DWORD, const char *, DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, "spline", 4, F, F, (DWORD)p1, (DWORD)p1);
    Sent(0xBD, "siffvv", " 'spline' 4 1.5 1.5 (10 20 30) (10 20 30)", "camera flight");
    SAY(0x380); ((Fc7)0x00729000)((DWORD)f_host, 0, 1, 2, 1, 4, (DWORD)p1, 6, 7); Sent(0xBE, "uubifffii", " 1 2 1 4 10 20 30 6 7", "objective");
    SAY(0x384); ((Fc7)0x00729000)((DWORD)f_host, 0, 1, 2, 3, 1, 5, (DWORD)p1, 7); Sent(0xBF, "uuubifffi", " 1 2 3 1 5 10 20 30 7", "objective update");
    SAY(0x388); ((void (__fastcall *)(DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, 1, 2, (DWORD)p1); Sent(0xC0, "uifff", " 1 2 10 20 30", "marker");
    SAY(0x38C); ((void (__fastcall *)(DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, 1, 2, 1); Sent(0xC1, "uic", " 1 2 1", "marker off");
    SAY(0x390); ((void (__fastcall *)(DWORD, DWORD, DWORD, const char *, DWORD))0x00729000)((DWORD)f_host, 0, 1, "Zeit", F); Sent(0xC4, "bsf", " 1 'Zeit' 1.5", "timer");
    SAY(0x3CC); ((Fc2)0x00729000)((DWORD)f_host, 0, 8, 9); Sent(0xD3, "ii", " 8 9", "event");
    SAY(0x418); ((void (__fastcall *)(DWORD, DWORD, DWORD, const char *, const char *))0x00729000)((DWORD)f_host, 0, 77, "engine_us_F-15", "MIG_MasterNull");
    Sent(0xB4, "ss", " 'wf!sound 77 engine_us_F-15 MIG_MasterNull' ''", "model sound as a command");
    SAY(0x3D8); ((Fc1)0x00729000)((DWORD)f_host, 0, 1); Sent(0xB4, "ss", " 'wf!cine 1' ''", "cinematic mode as a command");
    SAY(0x3C4); ((Fc1)0x00729000)((DWORD)f_host, 0, F); Sent(0xB4, "ss", " 'wf!fade 1069547520' ''", "fade as a command");
    x_n = 1; w_used = 0; ((Fc2)*(DWORD *)(VT_EXR_PLAYER + 0x3C0))((DWORD)f_ip[7], 0, 3, 0); Sent(0xD2, "ii", " 3 0", "display part (for a later partner)");
    Check(!strstr(g_logAll, "exception"), "no exception on the way");
    SAY(0xB4); ((Fc1)0x00729000)((DWORD)f_host, 0, 5); i = w_used;
    t_fn = Vt(0x37C); ((void (__fastcall *)(DWORD, DWORD, const char *, DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, "spline", 4, F, F, (DWORD)p1, (DWORD)VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_NOACCESS) + 16);
    Check(w_used == i && x_n == 2 && strstr(g_logAll, "exception C0000005 while 'camera flight'"), "broken off halfway: taken back, the host's own call goes on");
    x_n = 1; Sent(0xC3, "i", " 5", "the message before it is whole");
    SAY(0x378); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)p1, 0); Check(!w_used && x_n == 1, "camera without a position: not sent");
    *(DWORD *)(f_ip[7] + 0x30) = 0;
    *(DWORD *)G_GAME = 0; Coop_Frame(1);
    Jmp(0x0093C6F0, O_Obj); Jmp(0x00930270, O_Cmd); Jmp(0x0092EF70, O_Cine); Jmp(0x0092F0E0, O_Fade); Jmp(0x00935BF0, O_Purge);
}

#define G_UIH 0x00E30B08
static DWORD u_side, u_role, u_sides;
static __declspec(naked) void F_ChooseSide(void) { __asm { mov u_side, esi } __asm { inc u_sides } __asm { xor eax, eax } __asm { ret } }
static void __stdcall F_ChooseRole(DWORD role) { u_role = role; }
static int f_upd;
static wchar_t u_name[24];
static int u_names;
static char __fastcall F_Rename(DWORD ig, DWORD e, DWORD player, const wchar_t *name) { u_names += player == (DWORD)f_host; lstrcpynW(u_name, name, 24); return 1; }
static DWORD u_snd[2]; static char u_sndT[2][40];
static DWORD __fastcall O_Snd(DWORD t, DWORD e, DWORD a, const char *b, const char *c) { u_snd[0] = t; u_snd[1] = a; strcpy(u_sndT[0], b); strcpy(u_sndT[1], c); return 1; }
static int u_sweep, u_sweepMp, u_sweepRet;
static char __stdcall F_Sweep(int on) { u_sweep += on ? 100 : 1; u_sweepMp = f_host[0x11418]; return (char)u_sweepRet; }
static int __cdecl F_Update(DWORD py, const char *n, const char *f) { f_upd = py == 0x99 && !strcmp(n, "OnUpdate") ? 1 + f_host[0x11418] * 2 + f_clientIg[4] * 4 : 0; return 5; }
static int Init(DWORD ret, const char *path)
{
    in_[0] = 0; in_a[0] = ret; in_a[1] = (DWORD)f_mode; in_a[2] = (DWORD)path; in_a[3] = in_a[4] = in_a[5] = 0;
    Pad(ret);
    return Enter(0x00B41360) == ret && out_d == 24;
}
static DWORD Screen(DWORD ui, DWORD st) { *(DWORD *)(ui + 0x1C0) = st; in_[4] = ui; Enter(0x0094DE9E); return out_r[0]; }

static void Display(int partner)
{
    static BYTE h[0x40], pl[0x11420];
    int mp, zone, ok = 1;
    Pad(0x0094CDDC); Pad(0x00941D45); Pad(0x00941D7A); Pad(0x00950A79); Pad(0x00950AC7); Pad(0x00950C17); Pad(0x00950C57);
    for (mp = 0; mp < 2; mp++)
        for (zone = 0; zone < 2; zone++) {
            pl[0x11418] = (BYTE)mp; h[0x22] = (BYTE)zone;
            in_[0] = 0; in_[1] = (DWORD)pl; in_[3] = (DWORD)h; h[0x24] = 0;
            ok &= Enter(0x0094CDCF) == 0x0094CDDC && h[0x24] == (mp && !partner) && out_r[1] == (DWORD)pl;
            in_[3] = 0x33; in_[1] = (DWORD)h; ok &= Enter(0x00941D3F) == (partner || zone ? 0x00941D7Au : 0x00941D45u) && out_r[3] == 0x33;
            in_[5] = (DWORD)h; ok &= Enter(0x00950A74) == (partner || zone ? 0x00950AC7u : 0x00950A79u) && out_r[5] == (DWORD)h;
            in_[2] = (DWORD)pl; in_[6] = 0x66; ok &= Enter(0x00950C0E) == (partner || !mp ? 0x00950C57u : 0x00950C17u) && out_r[6] == 0x66;
        }
    Check(ok, partner ? "partner: neither waiting screen nor drop zone question" : "normal game: display as before");
}
static int m_n; static float m_s;
static DWORD __fastcall O_Ready(DWORD t, DWORD e) { m_n++; return 7; }
static DWORD __fastcall O_Count(DWORD t, DWORD e, float s) { m_n += 10; m_s = s; return 8; }
static void Match(int partner)
{
    DWORD a, b;
    Jmp(0x009358D0, O_Ready); Jmp(0x00935880, O_Count);
    m_n = 0; m_s = 0;
    a = ((Fc0)Vt(0x1C))((DWORD)f_host, 0);
    b = ((DWORD (__fastcall *)(DWORD, DWORD, float))Vt(0x20))((DWORD)f_host, 0, 2.5f);
    Check(partner ? a == 1 && b == 1 && !m_n : a == 7 && b == 8 && m_n == 11 && m_s == 2.5f, partner ? "ready question and countdown of a multiplayer game: ignored" : "ready question and countdown as before");
}

/* the game's own code for "minimap on" */
static BYTE m_combat[0x60], m_gui[0x40], m_win[0x80], m_place[0x200], m_root[0x200], m_handler[0x20];
static DWORD m_wins[1];
static int m_try, m_open;
static int __stdcall F_OpenWindow(DWORD gui, DWORD hash, DWORD x)
{
    int ok = gui == (DWORD)m_gui && ((int(__stdcall *)(DWORD))0x008AF770)((DWORD)m_handler);
    m_try++;
    m_open |= ok;
    return ok;
}
static __declspec(naked) void F_Ret8(void) { __asm { ret 8 } }
static DWORD NameHash(const char *s) { DWORD a = 1, b = 0; for (; *s; s++) { a = (a + (BYTE)*s) % 65521; b = (b + a) % 65521; } return b << 16 | a; }
static void Minimap(void)
{
    int once;
    memcpy((void *)0x00935640, k_realBytes[6], 5);
    Jmp(0x00B820E0, F_Ret8); Jmp(0x009BBB50, F_OpenWindow);
    *(DWORD *)(f_host + 0xFC) = (DWORD)m_combat; *(DWORD *)(f_host + 0x10724) = (DWORD)m_place; *(DWORD *)0x00E30B0C = (DWORD)m_root;
    f_host[0x12A25] = 0;
    *(DWORD *)(m_combat + 4) = *(DWORD *)(m_handler + 4) = (DWORD)m_gui;
    *(DWORD *)(m_gui + 4) = 1; *(DWORD *)(m_gui + 0x10) = (DWORD)m_wins; m_wins[0] = (DWORD)m_win;
    *(DWORD *)(m_win + 0x5C) = NameHash("Combat"); m_win[0x6D] = 1;
    *(DWORD *)(m_combat + 0x3C) = 2; m_try = m_open = 0;
    ((Fc2)0x00935640)((DWORD)f_host, 0, 3, 0);
    once = m_try == 1 && !m_open && *(DWORD *)(m_combat + 0x3C) == 0;
    Check(once, "the game alone: 'minimap on' notes the state, but the window stays shut");
    *(DWORD *)(m_combat + 0x3C) = 2; m_try = m_open = 0;
    ((Fc2)Vt(0x3C0))((DWORD)f_host, 0, 3, 0);
    Check(m_open && m_try == 2 && *(DWORD *)(m_combat + 0x3C) == 0, "'minimap on' at the partner opens it");
    *(DWORD *)(f_host + 0xFC) = *(DWORD *)(f_host + 0x10724) = 0;
}

static DWORD f_moods, f_moodKey;
static int f_moodN;
static char *__fastcall F_MoodNode(DWORD node, DWORD e, const char *key, int one) { (void)node; (void)e; (void)one; f_moodKey = (DWORD)key; return (char *)0x5150; }
static __declspec(naked) void F_MoodLoad(void) { __asm { mov f_moods, eax } __asm { inc f_moodN } __asm { cmp dword ptr [esp + 4], 0x5150 } __asm { je good } __asm { mov f_moods, 0 } __asm { good: ret 4 } }
static void Light(void)
{
    static DWORD list[0x20], info[0xB00];
    BYTE a[5], b[5];
    DWORD m = *(DWORD *)0x00E1E6A8, g = *(DWORD *)0x00E30B10;
    memcpy(a, (void *)0x007864E0, 5); memcpy(b, (void *)0x00B01120, 5);
    Jmp(0x007864E0, F_MoodNode); Jmp(0x00B01120, F_MoodLoad);
    f_host[0x12A40] = 1; info[0x29DC / 4] = 1;
    *(DWORD *)0x00E1E6A8 = 0; *(DWORD *)0x00E30B10 = (DWORD)info; f_moodN = 0;
    Enter(0x00944FEB); Check(!f_moodN && f_host[0x12A40] == 1, "light: the 3D world is not there yet, wait");
    *(DWORD *)0x00E1E6A8 = (DWORD)list;
    Enter(0x00944FEB); Check(f_moodN == 1 && !f_host[0x12A40] && f_moods == (DWORD)list && !strcmp((char *)f_moodKey, "myMoodSetupOverrides"), "light: automatic one off, list of the mission loaded");
    Enter(0x00944FEB); Check(f_moodN == 1, "light: once");
    *(DWORD *)0x00E1E6A8 = m; *(DWORD *)0x00E30B10 = g;
    memcpy((void *)0x007864E0, a, 5); memcpy((void *)0x00B01120, b, 5);
}

#include "coopend.inc"
#include "coopbrief.inc"
#include "coopmovie.inc"

static void PartnerFlow(void)
{
    static BYTE ui[0x400];
    DWORD old, u = (DWORD)ui;
    printf("this copy is the partner\n");
    Jmp(0x00B76E20, F_ChooseSide); Jmp(0x0089F3D0, F_ChooseRole); Jmp(0x009255B0, F_Update);
    Jmp(0x00773FE0, F_Rename); Jmp(0x0093BD40, O_Snd);
    *(DWORD *)f_clientIg = 0x00D72AF4;
    Pad(0x00B38917); Pad(0x0094DEA4); Pad(0x00893B2E); Pad(0x00893B4D);
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    *(DWORD *)G_GAMEHANDLER = (DWORD)f_clientIg;
    *(DWORD *)G_UIH = u;
    f_host[0x11418] = 1;
    Check(Init(0x00B38805, "maps/seattle2/seattle2.ice") && !Mate_Running() && !s_sides, "joined by hand: normal multiplayer");
    in_[0] = (DWORD)k_srv; in_[5] = 0x55; in_a[0] = (DWORD)f_mode; in_a[1] = 0; in_a[2] = 1; f_spCalls = 0;
    Check(Enter(0x00B38912) == 0x00B38917 && f_pyArg[1] == 0 && !f_spCalls, "client script of the multiplayer game");
    Mate_Expect("seattle2", 1, 0x10E00313, CR_ANYWHERE, L"Mia");
    Check(Init(0x00B38805, "maps/as_x/as_x.ice") && !Mate_Running(), "another map than the lobby said: normal");
    Check(Init(0x00B38805, "maps/seattle2/seattle2.ice") && !Mate_Running(), "the wish counts once");
    Mate_Expect("seattle2", 1, 0x10E00313, CR_ANYWHERE, L"Mia");
    Display(0); Match(0);
    Check(Init(0x00B38805, "maps/seattle2/seattle2.ice") && Mate_Running() && s_sides && !s_session, "joined through the lobby");
    Display(1); Match(1);
    Check(Sides() == 0, "sides of the campaign here too");
    in_[0] = (DWORD)k_srv; in_[5] = 0x55; in_a[0] = (DWORD)f_mode; in_a[1] = 0; in_a[2] = 1;
    Check(Enter(0x00B38912) == 0x00B38917 && out_d == 12 && f_pyArg[0] == (DWORD)f_mode && f_pyArg[1] == (DWORD)k_sps && f_pyArg[2] == 1 && f_pyEax == (DWORD)k_srv && f_spEax == 0x55,
          "client script of the campaign");
    old = *(DWORD *)0x00DC1CAC;
    in_a[0] = 0x00893B4D;
    Check(Enter(0x00893B20) == 0x00893B4D && out_r[0] == 0x00DC1CAC && *(DWORD *)0x00DC1CAC == old + 1, "IsSinglePlayer says True to the script");
    *(int *)(ui + 0x2C) = 1; u_sides = 0;
    Check(Screen(u, 7) == 0 && u_side == 1 && *(int *)(ui + 0x2C) == -2, "choose a side: done for him");
    Check(u_names == 1 && !wcscmp(u_name, L"Mia"), "his name from the lobby goes to the host");
    Check(Screen(u, 3) == 3 && Screen(u, 0) == 0 && u_sides == 1, "other screens stay");
    Check(!Mate_Line() && Screen(u, 8) == 0 && u_role == 0x10E00313, "choose a branch: done for him");
    Check(Mate_Line() && wcsstr(Mate_Line(), L"Du bist dabei") != NULL, "line on the screen");
    Check(Screen(u, 8) == 8 && Screen(u, 7) == 7, "afterwards he can open both himself");
    Coop_Frame(0); Check(f_dz == 1, "drop anywhere on");
    Clear(); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"PostEvent", 5);
    Check(e_own.n == 1 && e_own.mp == 0 && e_own.sp == 1 && f_host[0x11418] == 1 && f_clientIg[4] == 0, "script command: single player only while it runs");
    Clear(); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!cine 1", 0);
    Check(e_own.n == 1 && e_own.a[0] == 1 && e_own.mp == 0, "cinematic mode");
    Clear(); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!fade 1075838976", 0);
    Check(e_own.n == 1 && e_own.a[0] == 0x40200000, "fade");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!sound 77 engine_us_F-15 MIG_MasterNull", 0);
    Check(u_snd[0] == (DWORD)f_host && u_snd[1] == 77 && !strcmp(u_sndT[0], "engine_us_F-15") && !strcmp(u_sndT[1], "MIG_MasterNull"), "sound of a model");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!rules 0", 0); Check(f_dz == 0, "rules of the host");
    Clear(); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!unknown", 0); Check(e_own.n == 0, "unknown command of a newer version: ignored");
    Jmp(0x00924F30, F_Sweep); *(DWORD *)0x00E30B4C = (DWORD)f_clientIg;
    f_host[0x12A58] = 1; u_sweep = 0; u_sweepRet = 0;
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!start", 0);
    Check(u_sweep == 1 && f_host[0x12A58] == 1 && strstr(g_logAll, "camera flight does not end"), "the script does not end the camera flight: said, state kept");
    u_sweepRet = 1; ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!start", 0);
    Check(u_sweep == 2 && u_sweepMp == 1 && !f_host[0x12A58], "start: the camera flight over the map ends (rings and camera are his)");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!start", 0);
    Check(u_sweep == 2 && !Mate_Line(), "started: no line, no second end");
    f_coreOwn = 0; ((Fc2)Vt(0x3C0))((DWORD)f_host, 0, 3, 2); ((Fc2)Vt(0x3C0))((DWORD)f_host, 0, 1, 0); Check(f_coreOwn == 2 && f_coreMp == 1, "display parts: as in a multiplayer game");
    Minimap();
    {
        static BYTE t[0x40], fin[0x500], orders[0x800];
        DWORD keep = *(DWORD *)G_TIME;
        *(DWORD *)(f_host + 0x11034) = (DWORD)fin; *(DWORD *)(f_host + 0x11038) = (DWORD)orders; *(DWORD *)G_TIME = (DWORD)t; *(float *)(t + 0x20) = 1.0f;
        ui[0x22] = 1; orders[0x7A8] = orders[0x7A9] = 1;
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!set zone 0", 0); Check(!ui[0x22], "a new drop zone: his next order asks again where to land");
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!set black 1", 0); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!set disband 0", 0);
        Check(fin[0x475] == 1 && orders[0x7A8] == 0 && orders[0x7A9] == 1, "black last screen, disbanding forbidden");
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!set hold 0", 0); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!set nonsense 1", 0); Check(orders[0x7A9] == 0, "hold fire forbidden");
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!speed 1058642330", 0); Check(*(float *)(t + 0x20) == 0.6f, "slow motion like the host");
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!speed 0", 0); Check(*(float *)(t + 0x20) == 0.6f, "a speed that makes no sense is ignored");
        ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!speed 1065353216", 0); Check(*(float *)(t + 0x20) == 1.0f, "normal again");
        *(DWORD *)G_TIME = keep;
    }
    f_host[0x1140C] = 1; Check(!wcscmp(Mate_Line(), L"Der Host hat pausiert"), "the host pauses"); f_host[0x1140C] = 0;
    in_a[0] = 0x99; in_a[1] = 0x00D41AF4; in_a[2] = 0; Pad(0x00944FF0);
    Check(Enter(0x00944FEB) == 0x00944FF0 && f_upd == 1 + 4 && out_r[0] == 5 && f_host[0x11418] == 1, "script update: single player only while it runs");
    Light();
    ZoneMate();
    FilmMate();
    BriefMate();
    EndMate();
    *(DWORD *)0x0092EF70 = 0x0B0F0B0F;  /* ud2 */
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!cine 0", 0);
    Check(f_host[0x11418] == 1 && f_clientIg[4] == 0 && strstr(g_logAll, "in 'cinematic' of the story"), "a crash inside is caught, state put back");
    *(float *)(f_host + 0x11404) = 77.0f; Coop_Frame(0); Check(*(float *)(f_host + 0x11404) == -1.0f && *(float *)(f_host + 0x11408) == -1.0f, "end of the mission: he is not thrown out after 30 s without a message");
    *(DWORD *)G_PLAYER = 0; Coop_Frame(1);
    {
        int quiet = 1, k;
        DWORD keep = t_skip;
        for (k = 0; k < 2; k++) {
            Coop_Frame(0); t_frozen = 0x1000 + k; Coop_Frame(1); Coop_Frame(1); Coop_Frame(1); quiet &= Enter(0x00781CA3) == 0x00781CA8;
        }
        t_frozen += 11000; Coop_Frame(1); Check(quiet && Enter(0x00781CA3) == 0x00995680, "in the menu: the lost connection stays quiet for ten seconds, then it is news again");
        t_frozen = 0; t_skip = keep;
    }
    Check(!Mate_Running() && !f_dz && strstr(g_logAll, "received: script command 1, model sound 1, fade 1, cinematic 2, display part 3, new drop zone 1, disband allowed 1, hold fire allowed 1, last screen black 1"), "mission over: normal again");
    Check(Init(0x00B38805, "maps/seattle2/seattle2.ice") && !Mate_Running() && !s_sides, "next LAN game: normal multiplayer");
}

#include "coopsame.inc"
static __declspec(naked) void F_No0(void) { __asm { xor eax, eax } __asm { ret } }
#include "coopown.inc"

static char *__fastcall F_Node(DWORD node, DWORD edx, const char *key, int one) { (void)node; (void)one; return (char *)(strstr(key, "SinglePlayer") ? "SP" : "MP"); }
static __declspec(naked) void F_Same(void) { __asm { mov eax, ecx } __asm { ret } }
static const char *ListName(DWORD info)
{
    const char *r;
    __asm { push esi } __asm { push edi } __asm { mov esi, info } __asm { mov eax, 0x00986190 } __asm { call eax } __asm { mov r, eax } __asm { pop edi } __asm { pop esi }
    return r;
}
static LONG CALLBACK Crashed(EXCEPTION_POINTERS *e)
{
    if (e->ExceptionRecord->ExceptionCode == 0xC0000005 && 1)
        printf("  crash at %08lX, data %08lX, stack %08lX %08lX %08lX %08lX\n", e->ContextRecord->Eip, (DWORD)e->ExceptionRecord->ExceptionInformation[1],
               ((DWORD *)e->ContextRecord->Esp)[0], ((DWORD *)e->ContextRecord->Esp)[1], ((DWORD *)e->ContextRecord->Esp)[2], ((DWORD *)e->ContextRecord->Esp)[3]);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void UnitList(void)
{
    static DWORD info[0xB00];
    BYTE a[5], b[5];
    BYTE keep = s_sides;
    memset(info, 0, sizeof(info));
    memcpy(a, (void *)0x007864E0, 5); memcpy(b, (void *)0x00786130, 5);
    *(BYTE *)0x007864E0 = *(BYTE *)0x00786130 = 0xE9;
    *(DWORD *)0x007864E1 = (DWORD)F_Node - 0x007864E5; *(DWORD *)0x00786131 = (DWORD)F_Same - 0x00786135;
    *(DWORD *)0x00EBD37C = 1;                /* the static text of 0x984020 is made */
    info[0x29DC / 4] = 1;
    s_sides = 0; Check(!strcmp(ListName((DWORD)info), "MP"), "unit list: multiplayer as always");
    s_sides = 1; Check(!strcmp(ListName((DWORD)info), "SP"), "unit list: co-op, host and partner, has the one of the campaign");
    info[0x29DC / 4] = 0; Check(!ListName((DWORD)info), "... no mission file: none, as the game does it");
    s_sides = keep != 0;
    memcpy((void *)0x007864E0, a, 5); memcpy((void *)0x00786130, b, 5);
}

int main(int argc, char **argv)
{
    BYTE save;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2 || !LoadImageFile(argv[1]))
        return 2;
    GetModuleFileNameA(NULL, g_ini, MAX_PATH);
    strcpy(strrchr(g_ini, '\\') + 1, "cooptest.ini");
    WritePrivateProfileStringA("Coop", "CampaignHost", "1", g_ini);
    if (!OwnClock()) { printf("FAIL no own clock\n"); return 2; }
    printf("bytes of %s\n", argv[1]);
    save = *(BYTE *)0x00752B93;
    *(BYTE *)0x00752B93 = 0x90;
    Check(!Coop_Install(1) && g_okN == 0 && !s_on && f_lobbyHave == 0, "one wrong byte: nothing patched, page says so");
    *(BYTE *)0x00752B93 = save;
    Check(!Coop_Install(0) && g_okN == 0, "without the server tick: nothing patched");
    save = *(BYTE *)0x0094DEA5;
    *(BYTE *)0x0094DEA5 = 0x90;
    Check(!Story_Install() && g_okN == 0, "story: one wrong byte, nothing patched");
    *(BYTE *)0x0094DEA5 = save;
    Check(Map_Install(), "map start hooks before them, as in the game"); g_okN = 0;
    Check(Coop_Install(1) && g_okN == H_COUNT + 67 && g_skipN == 0 && s_on && f_lobbyHave == 1, "all bytes match, all hooks in, switch read from the ini");
    AddVectoredExceptionHandler(1, Crashed);
    UnitList();
    Flow(argc > 2 ? argv[2] : NULL);
    KeepReal();
    LobbyFlow();
    WireFlow();
    CountFlow();
    FilmFlow();
    ZoneHost();
    FilmHost();
    BriefHost();
    MovieFlow();
    EndHost();
    PartnerFlow();
    SameHost();
    SameMate();
    OwnHost();
    OwnMate();
    printf("%d ok, %d failed\n", g_pass, g_fail);
    return g_fail != 0;
}
