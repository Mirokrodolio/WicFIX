/* co-op: briefing for both players */
#include <string.h>
#include "cheatmod.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (BYTE)(v))
#define G_PLAYER      0x00E30B00
#define VT_EXP_PLAYER 0x00D4397C
#define P_LOADSCREEN  0x110
#define P_INPUT       0x444         /* byte: 0 = no input for the mission */
#define P_MUSIC       0x10738
#define P_ISMP        0x11418
#define P_EXIT        0x11384
#define G_APP         0x00E1E664
#define G_MISSION     0x00E30B10    /* data of the mission: +0x29C0 campaign part */
#define VT_LOADING    0x00CF40D0    /* EX_LoadingScreenHandler: [app+0x65C] + 0xE1C */
#define L_GUI         0x04
#define L_SOUND       0x4C
#define L_BUTTON      0x68
#define L_VISIBLE     0x78
#define L_COMPLETE    0x506
#define NAME_LOADING  0x0AA802BF    /* adler32 of "Loading" */
#define NAME_CHAT     0x0CE802FB
#define G_RENDER      0x00E1E69C
#define OVER_SIZE     0x1C
#define OVER_START    0xABBAABBA
#define RET_BUTTON    0x00B5534B
#define RET_KEY       0x00B566F5

static volatile BYTE s_open;
static int s_want, s_have, s_errs;
static DWORD s_openAt, s_player, s_no, s_answer;
static int s_hostDone, s_hisDone;
static int s_dark, s_chat;
static DWORD s_darkCol, s_darkOver;

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }

static DWORD Screen(void)                    /* the loading screen of the game, 0 = not there */
{
    DWORD app = RD(G_APP), menu, h;
    if (!PtrOk(app) || !PtrOk(menu = RD(app + 0x65C)))
        return 0;
    h = menu + 0xE1C;
    return RD(h) == VT_LOADING && PtrOk(RD(h + L_GUI)) ? h : 0;
}

static DWORD Player(void)
{
    DWORD p = RD(G_PLAYER);
    return PtrOk(p) && RD(p) == VT_EXP_PLAYER ? p : 0;
}

static DWORD Node(DWORD parent, const char *name)
{
    return ((DWORD(__fastcall *)(DWORD, DWORD, const char *, int))0x007864E0)(parent, 0, name, 1);
}

static void Sound(DWORD h)                   /* 0xB55177: what "OK" does with the narrator */
{
    DWORD obj = RD(h + L_SOUND), i;
    float fade = *(const float *)0x00E011C0;
    if (!PtrOk(obj))
        return;
    if (RD(obj))
        __asm {
            push esi
            mov esi, obj
            push fade
            mov eax, 0x00945DF0
            call eax
            pop esi
        }
    for (i = 4; i <= 0x18; i += 4)
        WRD(obj + i, 0);
    __asm {
        push esi
        push edi
        push ebx
        mov esi, obj
        mov eax, 0x00945D90
        call eax
        pop ebx
        pop edi
        pop esi
    }
}

static void Dark(int on)
{
    DWORD r = RD(G_RENDER), a, n, i;
    if (!PtrOk(r))
        return;
    if (!on) {
        a = RD(r + 0x2D8);
        n = RD(r + 0x2CC);
        for (i = 0; PtrOk(a) && i < n && i < 64; i++, a += OVER_SIZE)
            if (RD(a) == OVER_START && RD(a + 4) == 1) {
                s_darkCol = RD(a + 8);
                s_darkOver = RDB(a + 0x18);
                s_dark = 1;
                __asm {
                    pushad
                    mov eax, r
                    mov edi, OVER_START
                    push 0
                    mov edx, 0x00B034C0
                    call edx
                    popad
                }
                return;
            }
    } else if (s_dark) {
        s_dark = 0;
        __asm {
            pushad
            mov ecx, r
            mov eax, OVER_START
            push s_darkOver
            push 0
            push s_darkCol
            mov edx, 0x00B03570
            call edx
            popad
        }
    }
}

static void CloseGui(DWORD gui, DWORD name)
{
    __asm {
        pushad
        mov esi, gui
        mov edi, name
        mov eax, 0x009BB600
        call eax
        popad
    }
}

static void Chat(int on)
{
    DWORD h = Screen(), gui = h ? RD(h + L_GUI) : 0, a, n, i, w;
    if (!gui)
        return;
    if (on) {
        if (s_chat)
            ((char(__stdcall *)(DWORD, DWORD, int))0x009BBB50)(gui, NAME_CHAT, 0);
        s_chat = 0;
        return;
    }
    a = RD(gui + 0x10);
    n = RD(gui + 4);
    for (i = 0; PtrOk(a) && i < n && i < 1024; i++)
        if (PtrOk(w = RD(a + i * 4)) && RD(w + 0x5C) == NAME_CHAT) {
            if (RDB(w + 0x6D)) {
                CloseGui(gui, NAME_CHAT);
                s_chat = 1;
            }
            return;
        }
}

static void Leave(void)
{
    DWORD p = Player();
    s_open = 0;
    s_want = 0;
    if (p && p == s_player) {
        WRB(p + P_LOADSCREEN, 0);
        WRB(p + P_INPUT, 1);
        if (!RD(p + P_EXIT)) {
            Dark(1);
            Chat(1);
        }
    }
    s_dark = s_chat = 0;
}

int Brief_Open(void)
{
    DWORD h, p, mi, n, slides, gui, sound, b;
    const char *why = "screen";
    if (!s_have || s_open)
        return s_open;
    __try {
        h = Screen();
        p = Player();
        mi = RD(G_MISSION);
        if (!h || !p || RDB(h + L_VISIBLE) || !PtrOk(mi) || !PtrOk(RD(mi + 0x29C0)))
            goto none;
        why = "pictures";
        n = Node(RD(mi + 0x29C0), "mySinglePlayerData.mySinglePlayerMissionStats");
        n = n ? Node(n, "myLoadingBriefing") : 0;
        slides = n ? Node(n, "myLoadingSlides") : 0;
        if (slides && (int)RD(slides + 0x14) == -2 && PtrOk(RD(slides + 8)))
            slides = RD(slides + 8);
        if (!slides || (int)RD(slides + 0x14) < 1)
            goto none;
        why = "opening";
        gui = RD(h + L_GUI);
        sound = RD(h + L_SOUND);
        if (!((char(__stdcall *)(DWORD, DWORD, int))0x009BBB50)(gui, NAME_LOADING, 0) || !RDB(h + L_VISIBLE))
            goto none;
        s_player = p;
        s_want = 0;
        s_openAt = GetTickCount();
        s_open = 1;
        WRB(p + P_LOADSCREEN, 1);
        WRB(p + P_INPUT, 0);
        __asm {
            pushad
            mov edi, h
            push 0
            push sound
            push n
            mov eax, 0x00B54C80
            call eax
            popad
        }
        WRB(h + L_COMPLETE, 1);
        b = RD(h + L_BUTTON);
        if (PtrOk(b))
            ((void(__fastcall *)(DWORD, DWORD, int))RD(RD(b) + 0x20))(b, 0, 0);
        s_dark = s_chat = 0;
        Dark(0);
        Chat(0);
        Log("Coop: briefing, %d pictures%s%s", (int)RD(slides + 0x14), s_dark ? ", dark overlay taken away" : "", s_chat ? ", chat closed" : "");
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X while the briefing opens", GetExceptionCode());
        s_errs++;
        if (s_open)
            Brief_Close();
        return 0;
    }
none:
    Log("Coop: no briefing to show (%s)", why);
    return 0;
}

void Brief_Close(void)
{
    DWORD h;
    if (!s_open)
        return;
    __try {
        h = Screen();
        if (h && RDB(h + L_VISIBLE)) {
            Sound(h);
            CloseGui(RD(h + L_GUI), NAME_LOADING);
        }
        Log("Coop: briefing closed after %.0f s", (GetTickCount() - s_openAt) / 1000.0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X while the briefing closes", GetExceptionCode());
        s_errs++;
    }
    __try {
        Leave();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_open = 0;
    }
}

/* "OK" of the loading screen while ours is up; ret = who calls */
static void __cdecl OnClick(DWORD ret)
{
    DWORD pid = 0;
    if (GetTickCount() - s_openAt < 700)
        return;
    if (ret == RET_BUTTON) {
        s_want = 1;
        return;
    }
    if (ret != RET_KEY)
        return;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid == GetCurrentProcessId() && ((GetAsyncKeyState(VK_RETURN) | GetAsyncKeyState(VK_SPACE) | GetAsyncKeyState(VK_ESCAPE)) & 0x8000))
        s_want = 1;
}

/* 0xB55170, EX_LoadingScreenHandler::ClickOK, eax = handler */
static DWORD r_click = 0x00B55175;
static __declspec(naked) void Stub_Click(void)
{
    __asm {
        cmp byte ptr [s_open], 0
        jne ours
        sub esp, 0x14
        push esi
        push edi
        jmp dword ptr [r_click]
    ours:
        push dword ptr [esp]
        call OnClick
        add esp, 4
        mov al, 1
        ret
    }
}

static DWORD r_chat = 0x00B54175;
static __declspec(naked) void Stub_Chat(void)
{
    __asm {
        cmp byte ptr [s_open], 0
        je theirs
        mov ecx, [esi + 0x34]
        mov eax, 0x009AF950
        call eax
        xor al, al
    theirs:
        mov ecx, [esi + 0x34]
        neg al
        jmp dword ptr [r_chat]
    }
}

void Brief_Frame(int mate)
{
    __try {
        DWORD p = Player(), h;
        /* the campaign has its own music */
        if (mate && p && RDB(p + P_ISMP) && RD(p + P_MUSIC + 0x24) && RD(p + P_MUSIC + 0x24) < 64)
            WRD(p + P_MUSIC + 0x24, 0);
        if (!s_open)
            return;
        h = Screen();
        if (!h || !RDB(h + L_VISIBLE))
            Leave();
        else if (s_want || !p || p != s_player || RD(p + P_EXIT))
            Brief_Close();
        else {
            Chat(0);
            Dark(0);
        }
        if (!s_open && s_no)
            s_answer = s_no;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 5)
            Log("Coop: exception %08X during the briefing", GetExceptionCode());
    }
}

int Brief_Showing(void) { return s_open; }

/* partner */
void Brief_Order(DWORD no)
{
    if (!no) {
        Brief_Close();
        s_no = s_answer = 0;
        return;
    }
    s_no = no;
    s_answer = 0;
    s_hostDone = 0;
    if (!Brief_Open())
        s_answer = no;
}
void Brief_Wait(int hostDone) { s_hostDone = hostDone; }   /* once a second */
DWORD Brief_Answer(void) { return s_answer; }

/* lines */
void Brief_HisDone(int on) { s_hisDone = on; }
const wchar_t *Brief_Line(int host)
{
    if (s_open) {
        if (host ? s_hisDone : s_hostDone)
            return host ? TR(L"Your partner is ready. Click the button when you are too", L"Dein Mitspieler ist so weit. Klick auf den Knopf, wenn du es auch bist")
                        : TR(L"The host is ready. Click the button when you are too", L"Der Host ist so weit. Klick auf den Knopf, wenn du es auch bist");
        return GetTickCount() - s_openAt < 9000
                   ? TR(L"Briefing for both of you. Go on with the button, Enter or Space", L"Einsatzbesprechung für euch beide. Weiter mit dem Knopf, Eingabe oder Leertaste") : NULL;
    }
    return host ? TR(L"Your partner is still in the briefing", L"Dein Mitspieler ist noch in der Einsatzbesprechung")
                : TR(L"The host is still in the briefing", L"Der Host ist noch in der Einsatzbesprechung");
}

int Brief_Clear(void)
{
    __try {
        DWORD h = Screen(), p = Player(), ui;
        if (!h || !p || RDB(h + L_VISIBLE))
            return 0;
        ui = RD(p + 0x11034);
        return PtrOk(ui) && !RDB(ui + 0x26);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void Brief_Reset(void)
{
    s_open = 0;
    s_want = s_hostDone = s_hisDone = 0;
    s_no = s_answer = 0;
    s_dark = s_chat = 0;
}

int Brief_Install(void)
{
    static const struct { DWORD va; BYTE n, b[12]; const char *what; } k_sig[] = {
        { 0x00B55170, 12, { 0x83,0xEC,0x14,0x56,0x57,0x8B,0xF8,0x8B,0x77,0x4C,0x85,0xF6 }, "OK" },
        { 0x00B54C80, 12, { 0x8B,0x4F,0x58,0x83,0xEC,0x1C,0x53,0x8A,0x5C,0x24,0x2C,0x84 }, "pictures" },
        { 0x009BBB50, 12, { 0x53,0x8B,0x5C,0x24,0x08,0x8B,0x43,0x18,0x55,0x8B,0x6C,0x24 }, "open a screen" },
        { 0x009BB600, 12, { 0x8B,0x86,0xA4,0x00,0x00,0x00,0x85,0xC0,0x74,0x14,0x57,0xE8 }, "close a screen" },
        { 0x007864E0, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x64,0xA1,0x00,0x00,0x00,0x00 }, "data of the mission" },
        { 0x00945DF0, 12, { 0x8B,0x16,0x85,0xD2,0x74,0x6F,0xF3,0x0F,0x10,0x4A,0x24,0x0F }, "stop the sound" },
        { 0x00945D90, 12, { 0x53,0x33,0xDB,0x39,0x5E,0x20,0x76,0x36,0x57,0x33,0xFF,0xEB }, "sounds behind it" },
        { 0x00B034C0, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x14,0x56,0x57,0x8B }, "dark overlay off" },
        { 0x00B03570, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x1C,0x53,0x56,0x57 }, "dark overlay on" },
        { 0x00B55346, 5, { 0xE8,0x25,0xFE,0xFF,0xFF }, "button" },
        { 0x00B566F0, 5, { 0xE8,0x7B,0xEA,0xFF,0xFF }, "key" },
        { 0x00B5680E, 5, { 0xE8,0x5D,0xD9,0xFF,0xFF }, "chat of the loading screen" },
        { 0x00B5682A, 10, { 0x8B,0x43,0x34,0x83,0xB8,0x08,0x01,0x00,0x00,0x02 }, "Enter in the chat" },
        { 0x009AF950, 12, { 0x8B,0x81,0xF8,0x00,0x00,0x00,0x33,0xD2,0x3B,0x05,0x0C,0xFE }, "text of the chat line" },
        { VT_LOADING, 12, { 0xD0,0x22,0x40,0x00,0x90,0x59,0xB5,0x00,0x60,0x4A,0xB5,0x00 }, "loading screen" },
        { 0x00944C2D, 7, { 0x80,0xBB,0x10,0x01,0x00,0x00,0x00 }, "world behind it" },
        { 0x0094F0FA, 7, { 0x80,0xBF,0x10,0x01,0x00,0x00,0x00 }, "display behind it" },
        { 0x0094524A, 6, { 0x38,0x9D,0x44,0x04,0x00,0x00 }, "input" },
        { 0x008E9790, 12, { 0x51,0x56,0x8B,0xF1,0x8B,0x0D,0x00,0x0B,0xE3,0x00,0x80,0xB9 }, "music of a multiplayer game" },
    };
    int i;
    s_have = 1;
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: briefing: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            s_have = 0;
        }
    if (s_have)
        s_have = Cheat_JmpPatch(0x00B55170, (void *)Stub_Click, k_sig[0].b, 5, "Coop: briefing for both");
    if (s_have) {
        static const BYTE eChat[5] = { 0x8B, 0x4E, 0x34, 0xF6, 0xD8 };
        Cheat_JmpPatch(0x00B54170, (void *)Stub_Chat, eChat, 5, "Coop: briefing without chat");
    }
    return s_have;
}
