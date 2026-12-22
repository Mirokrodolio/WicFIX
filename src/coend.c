/* co-op: end of a mission */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "cheatmod.h"
#include "mapstart.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define G_PLAYER      0x00E30B00
#define VT_EXP_PLAYER 0x00D4397C
#define P_WINNER      0x111B4
#define VT_END        0x00D4F070    /* screen "MissionEnd": +4 show, +0xC click */
#define END_STATS     0x50          /* its buttons */
#define END_MENU      0x54
#define END_NEXT      0x58
#define END_AGAIN     0x5C
#define END_LEVEL     0x4C
#define P_GUI         0x10780
#define P_TEXTS       0x1078C
#define P_SPLASH      0x11040
#define P_ENDSCREEN   0x11044
#define W_ID          0xD4
#define EV_CLICK      0x20000
#define VT_IGAME      0x00D78F94    /* server; +0x198 "restart" */
#define IG_RESTART    0x0074D590

static volatile BYTE s_stay;
static volatile BYTE s_quiet;
static volatile BYTE s_mateOver;
static volatile DWORD s_medals;
static DWORD s_medalsSent;
static int s_won, s_have;

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }

/* the way SetUpGuis does it; the game deletes both with the player */
static DWORD NewScreen(DWORD size, DWORD ctor, DWORD gui, DWORD texts)
{
    DWORD m = (DWORD)((void *(__cdecl *)(DWORD))0x00B2DDE0)(size), r = 0;
    if (!m)
        return 0;
    __asm {
        push esi
        push edi
        push ebx
        mov esi, m
        mov edi, gui
        mov eax, ctor
        push texts
        call eax
        mov r, eax
        pop ebx
        pop edi
        pop esi
    }
    return r;
}

static void OwnScreens(DWORD p)
{
    DWORD gui = RD(p + P_GUI), texts = RD(p + P_TEXTS);
    if (RD(p + P_SPLASH) || RD(p + P_ENDSCREEN) || !PtrOk(gui) || !PtrOk(texts))
        return;
    *(volatile DWORD *)(p + P_SPLASH) = NewScreen(0x28, 0x008B80A0, gui, texts);
    *(volatile DWORD *)(p + P_ENDSCREEN) = NewScreen(0x84, 0x00B791D0, gui, texts);
    Log("Coop: screens of the campaign's end made for the partner");
}

/* 0x94E266: which screen? edx = EXP_Player; 1 = the one of the campaign */
static int __cdecl OnScreen(void)
{
    __try {
        DWORD p = RD(G_PLAYER), rec;
        int slot;
        if (!Mate_Running() && !Coop_Running())
            return 0;
        slot = RDB(p + 0xC);
        rec = RD(p + 8) + (slot == 0xFF ? 0x2740 : slot * 0x274);
        s_won = RDI(p + P_WINNER) == RDI(rec + 0x234);
        Log("Coop: the mission is %s", s_won ? "won" : "lost");
        if (Mate_Running()) {
            s_mateOver = 1;
            s_quiet = 1;
            OwnScreens(p);
            return 1;
        }
        Lobby_Ended(s_won);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X at the end of the mission", GetExceptionCode());
    }
    return 0;
}

static DWORD r_screen = 0x0094E26C;
static __declspec(naked) void Stub_Screen(void)
{
    __asm {
        pushad
        call OnScreen
        test eax, eax
        popad
        jne campaign
        cmp byte ptr [edx + 0x11418], bl
        jmp dword ptr [r_screen]
    campaign:
        cmp eax, eax
        jmp dword ptr [r_screen]
    }
}

/* 0xB3FC01, once after the end */
static DWORD r_cycle = 0x0074EF10;
static __declspec(naked) void Stub_Cycle(void)
{
    __asm {
        cmp byte ptr [s_stay], 0
        jne stay
        jmp dword ptr [r_cycle]
    stay:
        mov al, 1
        ret 0x10
    }
}

/* 0x781CA3, 0x781D63: "connection to the server lost" goes into the list of messages */
static DWORD r_message = 0x00995680;
static __declspec(naked) void Stub_Lost(void)
{
    __asm {
        cmp byte ptr [s_quiet], 0
        jne quiet
        jmp dword ptr [r_message]
    quiet:
        ret 4
    }
}

/* 0xB7986F: the results of this mission, needed for the medals */
static DWORD r_results = 0x00B79875, r_noResults = 0x00B7987F;
static __declspec(naked) void Stub_Results(void)
{
    __asm {
        cmp byte ptr [s_mateOver], 0
        jne mate
        mov ecx, 0x00E30B04
        mov ecx, dword ptr [ecx]
        jmp dword ptr [r_results]
    mate:
        mov eax, 1
        jmp dword ptr [r_noResults]
    }
}

/* 0xB79901: is this medal earned? eax = its number, (medal, results) on the stack */
static DWORD r_medal = 0x00BCF530;
static __declspec(naked) void Stub_Medal(void)
{
    __asm {
        cmp byte ptr [s_mateOver], 0
        jne mate
        push eax
        push dword ptr [esp + 0x0C]
        push dword ptr [esp + 0x0C]
        call dword ptr [r_medal]
        pop ecx
        and ecx, 31
        test al, al
        je none
        bts dword ptr [s_medals], ecx
    none:
        ret 8
    mate:
        mov ecx, eax
        and ecx, 31
        mov eax, dword ptr [s_medals]
        shr eax, cl
        and eax, 1
        ret 8
    }
}

typedef char (__fastcall *Show_t)(DWORD self, DWORD edx);
typedef char (__fastcall *Click_t)(DWORD self, DWORD edx, DWORD *ev);
typedef void (__fastcall *State_t)(DWORD self, DWORD edx, int state);
static const Show_t k_show = (Show_t)0x00B7A980;
static const Click_t k_click = (Click_t)0x00B79310;

static void Button(DWORD screen, int which, int on)
{
    DWORD b = RD(screen + which);
    if (PtrOk(b))
        ((State_t)RD(RD(b) + 0x20))(b, 0, on ? 0 : 1);
}

/* the partner may look and go to the main menu */
static void MateButtons(DWORD self)
{
    Button(self, END_NEXT, 0);
    Button(self, END_AGAIN, 0);
    Button(self, END_STATS, 0);
    Button(self, END_LEVEL, 0);
}

static void TellMedals(void)
{
    DWORD mate[15];
    char c[32];
    int i, n;
    if (!s_medals || s_medals == s_medalsSent)
        return;
    s_medalsSent = s_medals;
    n = Coop_MatePlayers(mate, NEL(mate));
    sprintf(c, "wf!medals %lu", s_medals);
    for (i = 0; i < n; i++)
        Story_Now(mate[i], c);
    Log("Coop: medals of this mission: %lX, told %d partners", s_medals, n);
}

void End_Medals(DWORD bits)
{
    s_medals = bits;
    Log("Coop: medals of the host: %lX", bits);
    __try {
        DWORD p = RD(G_PLAYER), self;
        if (!s_mateOver || !PtrOk(p) || RD(p) != VT_EXP_PLAYER)
            return;
        self = RD(p + P_ENDSCREEN);
        if (!PtrOk(self) || RD(self) != VT_END || !RDB(self + 0x14) || !PtrOk(RD(self + 8)))
            return;
        Sp_Enter();
        __try {
            __asm {
                pushad
                mov edi, self
                mov eax, 0x00B79540
                call eax
                popad
            }
            MateButtons(self);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log("Coop: exception %08X, medals on the last screen", GetExceptionCode());
        }
        Sp_Leave();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X, medals of the host", GetExceptionCode());
    }
}

static char __fastcall Hook_Show(DWORD self, DWORD edx)
{
    char r = 0;
    int mate = Mate_Running();
    if (!mate && !Coop_Running())
        return k_show(self, edx);
    if (mate)
        Sp_Enter();
    __try {
        r = k_show(self, edx);
        if (r && mate)
            MateButtons(self);
        else if (r) {
            if (Lobby_Next(0))
                Button(self, END_NEXT, s_won && Lobby_Next(1));
            TellMedals();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X, last screen of the mission", GetExceptionCode());
    }
    if (mate)
        Sp_Leave();
    return r;
}

static char __fastcall Hook_Click(DWORD self, DWORD edx, DWORD *ev)
{
    DWORD id, menu;
    int go = 0;
    char r;
    __try {
        if ((ev[1] & EV_CLICK) && (Mate_Running() || (Coop_Running() && Lobby_Next(0)))) {
            id = ev[0];
            menu = RD(RD(self + END_MENU) + W_ID);
            go = id == RD(RD(self + END_NEXT) + W_ID) ? 1 : id == RD(RD(self + END_AGAIN) + W_ID) ? 2 : 0;
            if (Mate_Running() && id != menu)
                return 1;
            if (go == 1 && !(s_won && Lobby_Next(1)))
                return 1;
            if (go) {
                Lobby_Go(go);
                ev[0] = menu;
                r = k_click(self, edx, ev);
                ev[0] = id;
                return r;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X, click on the last screen", GetExceptionCode());
        return 1;
    }
    return k_click(self, edx, ev);
}

void End_Begin(int host)
{
    s_stay = (BYTE)(host && s_have);
    s_quiet = 0;
    s_mateOver = 0;
    s_won = 0;
    s_medals = s_medalsSent = 0;
}

int End_Mate(void) { return s_mateOver; }

void End_Again(void)
{
    s_quiet = 1;
    s_mateOver = 2;
}

/* Esc menu, "Restart" (0x89D50D) */
static void __fastcall Hook_Restart(DWORD self, DWORD edx)
{
    if (Coop_Running()) {
        if (!Lobby_Next(0)) {
            Cheat_Msg(8000, TR(L"With two players only the lobby can restart a mission", L"Zu zweit kann nur die Lobby eine Mission neu starten"));
            return;
        }
        Log("Coop: restart, both go back to the lobby for a moment");
        Lobby_Go(2);
        Wm_MateRestart();
        if (Coop_Own())
            Map_Leave();
        else
            Map_LeaveCoop();
        return;
    }
    ((void (__fastcall *)(DWORD, DWORD))IG_RESTART)(self, edx);
}

void End_Frame(int mainMenu)
{
    static DWORD s_since;
    if (!s_quiet || Mate_Running() || !mainMenu)
        s_since = 0;
    else if (!s_since)
        s_since = GetTickCount() | 1;
    else if ((LONG)(GetTickCount() - s_since) > 10000)
        s_quiet = 0;
}

static const struct { DWORD va; BYTE n, b[8]; int call; void *fn; const char *what; } k_hook[] = {
    { 0x0094E266, 6, { 0x38,0x9A,0x18,0x14,0x01,0x00 }, 0, (void *)Stub_Screen, "Coop: last screen of the mission" },
    { 0x00B3FC01, 5, { 0xE8,0x0A,0xF3,0xC0,0xFF }, 1, (void *)Stub_Cycle, "Coop: the last screen stays" },
    { 0x00781CA3, 5, { 0xE8,0xD8,0x39,0x21,0x00 }, 1, (void *)Stub_Lost, "Coop: connection lost" },
    { 0x00781D63, 5, { 0xE8,0x18,0x39,0x21,0x00 }, 1, (void *)Stub_Lost, "Coop: connection lost, second place" },
    { 0x0078236B, 5, { 0xE8,0x10,0x33,0x21,0x00 }, 1, (void *)Stub_Lost, "Coop: connection lost, third place" },
    { 0x009451AD, 5, { 0xE8,0xCE,0x04,0x05,0x00 }, 1, (void *)Stub_Lost, "Coop: connection silent" },
    { 0x0093A120, 5, { 0xE8,0x5B,0xB5,0x05,0x00 }, 1, (void *)Stub_Lost, "Coop: the host has closed the game" },
    { 0x00B7986F, 6, { 0x8B,0x0D,0x04,0x0B,0xE3,0x00 }, 0, (void *)Stub_Results, "Coop: results for the medals" },
    { 0x00B79901, 5, { 0xE8,0x2A,0x5C,0x05,0x00 }, 1, (void *)Stub_Medal, "Coop: medals" },
};
static const struct { DWORD at, was; void *fn; const char *what; } k_table[] = {
    { VT_END + 4, 0x00B7A980, (void *)Hook_Show, "Coop: buttons of the last screen" },
    { VT_END + 0xC, 0x00B79310, (void *)Hook_Click, "Coop: click on the last screen" },
    { VT_IGAME + 0x198, IG_RESTART, (void *)Hook_Restart, "Coop: restart in the Esc menu" },
};

static const struct { DWORD va; BYTE n, b[12]; const char *what; } k_look[] = {
    { 0x008B80A0, 8, { 0x53,0x68,0xCC,0xFF,0xD3,0x00,0xC7,0x06 }, "make the first screen" },
    { 0x00B791D0, 8, { 0x53,0x68,0xD8,0xFF,0xD3,0x00,0xC7,0x06 }, "make the second screen" },
    { 0x00B2DDE0, 8, { 0x53,0x55,0x8B,0x6C,0x24,0x0C,0x56,0x57 }, "memory of the game" },
    { 0x00B79540, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x20,0xA1,0x00,0x0B }, "fill the second screen" },
    { 0x00B79875, 12, { 0x8B,0x11,0x8B,0x82,0xBC,0x01,0x00,0x00,0xFF,0xD0,0x8B,0xF0 }, "results" },
    { 0x00BCF530, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x8B,0x55,0x0C,0x83,0xEC,0x14 }, "medal" },
};

int End_Install(void)
{
    static const BYTE eScreen[] = { 0x53, 0x74, 0x44 };
    int i, bad = 0;
    if (memcmp((const void *)0x0094E26C, eScreen, sizeof(eScreen)) != 0) {
        Log("  [skipped] Coop: bytes of the last screen do not match");
        bad = 1;
    }
    for (i = 0; i < NEL(k_look); i++)
        if (memcmp((const void *)k_look[i].va, k_look[i].b, k_look[i].n) != 0) {
            Log("  [skipped] Coop: last screen: bytes of '%s' at %08lX do not match", k_look[i].what, k_look[i].va);
            bad = 1;
        }
    for (i = 0; i < NEL(k_hook); i++)
        if (memcmp((const void *)k_hook[i].va, k_hook[i].b, k_hook[i].n) != 0) {
            Log("  [skipped] %s: bytes at %08lX do not match", k_hook[i].what, k_hook[i].va);
            bad = 1;
        }
    for (i = 0; i < NEL(k_table); i++)
        if (RD(k_table[i].at) != k_table[i].was) {
            Log("  [skipped] %s: function table entry does not match", k_table[i].what);
            bad = 1;
        }
    for (i = 0; !bad && i < NEL(k_table); i++)
        if (!PatchCode(k_table[i].at, (const BYTE *)&k_table[i].was, 4, (const BYTE *)&k_table[i].fn, 4, k_table[i].what))
            bad = 1;
    for (i = 0; !bad && i < NEL(k_hook); i++)
        if (!(k_hook[i].call ? PatchCall(k_hook[i].va, k_hook[i].fn, k_hook[i].b, k_hook[i].n, k_hook[i].what)
                             : Cheat_JmpPatch(k_hook[i].va, k_hook[i].fn, k_hook[i].b, k_hook[i].n, k_hook[i].what)))
            bad = 1;
    s_have = !bad;
    return s_have;
}
