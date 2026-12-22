/* free text in the game's HUD */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "wicfix.h"
#include "gametext.h"

#define P_PLAYER      0x00E30B00
#define P_IGAME       0x00E30B04      /* interface; vtable +0x180 = IsSinglePlayer */
#define PL_MSGBOX     0x10494
#define PL_EVENTS     0x11060
#define MB_LIST       0x48
#define MB_WIDGET     0x68            /* handler: text widget; 0 = GUI not built yet */
#define MB_MAXQUEUE   16
#define MSG_SIZE      0x4C
#define MSG_TIMED     1

#define pHash   ((DWORD (__cdecl *)(const char *))0x00A03830)
#define pAlloc  ((void *(__cdecl *)(unsigned))0x00B2DDE0)
typedef char (__stdcall *AddEventFn)(void *gui, const wchar_t *text, const char *icon, DWORD id, const char *sound, const char *flash,
                                     const char *pyClient, const char *pyServer, DWORD sysMsg, DWORD func, DWORD data,
                                     const wchar_t *tip);
#define pAddEvent ((AddEventFn)0x008DBF10)

static const struct { DWORD va; BYTE b[12]; const char *name; } k_code[] = {
    { 0x00A03830, { 0x8B,0x54,0x24,0x04,0x8A,0x02,0x56,0x33,0xF6,0x84,0xC0,0xB9 }, "key hash" },
    { 0x00B2DDE0, { 0x53,0x55,0x8B,0x6C,0x24,0x0C,0x56,0x57,0xE8,0x13,0xFD,0xFF }, "operator new" },
    { 0x008DBF10, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x81,0xEC,0x4C,0x08,0x00,0x00 }, "AddScriptEvent" },
    { 0x008B74B0, { 0x56,0x8B,0xF0,0xA1,0xEC,0xE3,0xE0,0x00,0x33,0xD2,0x3B,0xC2 }, "message item constructor" },
    { 0x008B75B0, { 0x83,0xEC,0x18,0x53,0x55,0x8B,0x6C,0x24,0x30,0x56,0x57,0x8B }, "message queue" },
    { 0x004018C0, { 0x55,0x8B,0x6C,0x24,0x08,0x57,0x8B,0xF8,0x39,0x2F,0x74,0x7C }, "string assignment" },
    { 0x00786030, { 0x8B,0x41,0x14,0x83,0xF8,0xFE,0x56,0x57,0x75,0x18,0x8B,0x49 }, "find key" },
    { 0x008CC130, { 0x51,0x83,0x7E,0x14,0xFE,0x75,0x15,0x8B,0x46,0x08,0x85,0xC0 }, "copy objective texts" },
};
typedef struct MsgNode { void *item; struct MsgNode *next, *prev; } MsgNode;

static int s_ok;
static DWORD s_thread;

/* own objective texts */
#define GT_MAXOBJ 64
static struct { DWORD hash; wchar_t title[128], text[512]; } s_obj[GT_MAXOBJ];
static int s_nobj;
static DWORD s_node[8];
static int s_found;

static void Clean(wchar_t *dst, size_t cap, const wchar_t *src)
{
    size_t n = 0;
    for (; src && *src && n + 1 < cap; src++) {
        wchar_t c = *src;
        if (c == L'<') c = L'(';
        else if (c == L'>') c = L')';
        else if (c < 0x20 && c != L'\n') continue;
        dst[n++] = c;
    }
    if (n && dst[n - 1] >= 0xD800 && dst[n - 1] < 0xDC00)
        n--;
    dst[n] = 0;
}

/* objectives */
/* Replaces the call of 0x786030 (thiscall, 1 argument) */
static void *__fastcall FindNode(void *list, void *edx, DWORD hash)
{
    void *r = ((void *(__fastcall *)(void *, void *, DWORD))0x00786030)(list, edx, hash);
    int i;
    if (r)
        return r;
    for (i = 0; i < s_nobj; i++)
        if (s_obj[i].hash == hash) {
            s_found = i;
            return s_node;
        }
    return NULL;
}

static void SetStr(void *dst, const wchar_t *src)
{
    __asm {
        push src
        mov eax, dst
        mov ecx, 0x004018C0             /* eax = &string, 1 stack argument, callee cleans */
        call ecx
    }
}

/* What 0x8CC130 does for a node of the map, for our text */
static void __cdecl FillItem(BYTE *item)
{
    *(DWORD *)(item + 0x04) = s_obj[s_found].hash;
    SetStr(item + 0x0C, s_obj[s_found].title);       /* myDescription */
    SetStr(item + 0x10, s_obj[s_found].text);        /* myLongDescription */
    SetStr(item + 0x14, L"");                        /* myVisualisationText */
    *(DWORD *)(item + 0x18) = 0;                     /* myOptionalImage */
    *(BYTE *)(item + 0x1C) = 0;                      /* myDontShowInPOLFlag */
    *(DWORD *)(item + 0x20) = 0;
    *(DWORD *)(item + 0x24) = 0;
}

/* Replaces the call of 0x8CC130: esi = node, edi = objective item, no stack arguments */
static __declspec(naked) void FillStub(void)
{
    __asm {
        cmp esi, offset s_node
        jne game
        push edi
        call FillItem
        pop ecx
        ret
    game:
        push 0x008CC130
        ret
    }
}

int Gt_Objective(const char *name, const wchar_t *title, const wchar_t *longText)
{
    const char *p;
    DWORD h;
    int i;
    if (!s_ok || GetCurrentThreadId() != s_thread || !name || !*name || !title || !*title)
        return 0;
    for (p = name; *p; p++)
        if (!((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || *p == '_') || p - name > 60)
            return 0;
    h = pHash(name);
    for (i = 0; i < s_nobj && s_obj[i].hash != h; i++)
        ;
    if (i == GT_MAXOBJ)
        return 0;
    Clean(s_obj[i].title, ARRAYSIZE(s_obj[i].title), title);
    Clean(s_obj[i].text, ARRAYSIZE(s_obj[i].text), longText && *longText ? longText : title);
    s_obj[i].hash = h;
    if (i == s_nobj)
        s_nobj++;
    return 1;
}

void Gt_Clear(void)
{
    s_nobj = 0;
}

/* message box, event feed */
static BYTE *Player(void)
{
    BYTE *pl = *(BYTE **)P_PLAYER, *g = *(BYTE **)P_IGAME;
    if (!s_ok || GetCurrentThreadId() != s_thread || !pl || !g)
        return NULL;
    return ((char (__fastcall *)(void *, void *))(*(DWORD **)g)[0x180 / 4])(g, NULL) ? pl : NULL;
}

/* eax = memory, 12 stack arguments, callee cleans */
static void *MakeMsg(void *mem, const wchar_t *text, const char *sound, float secs, int ending, int id, const char *portrait,
                     const wchar_t *speaker)
{
    void *r;
    __asm {
        push -1
        push speaker
        push portrait
        push 0                          /* blink */
        push 0                          /* world position */
        push 0
        push 0
        push id
        push ending
        push secs
        push sound
        push text
        mov eax, mem
        mov ecx, 0x008B74B0
        call ecx
        mov r, eax
    }
    return r;
}

int Gt_Message(const wchar_t *text, const wchar_t *speaker, const char *portrait, const char *sound, float secs, int id)
{
    wchar_t t[512], who[64];
    BYTE *pl, *h, *list;
    MsgNode *n;
    void *mem;
    int r = 0;
    Clean(t, ARRAYSIZE(t), text);
    Clean(who, ARRAYSIZE(who), speaker);
    if (!t[0])
        return 0;
    if (!(secs >= 1.0f)) secs = 1.0f;
    if (secs > 60.0f) secs = 60.0f;
    __try {
        pl = Player();
        h = pl ? *(BYTE **)(pl + PL_MSGBOX) : NULL;
        if (h && *(DWORD *)(h + MB_WIDGET)) {
            list = h + MB_LIST;
            if (*(int *)(list + 12) < MB_MAXQUEUE && (n = pAlloc(sizeof(*n))) != NULL && (mem = pAlloc(MSG_SIZE)) != NULL) {
                n->item = MakeMsg(mem, t, sound ? sound : "", secs, MSG_TIMED, id, portrait ? portrait : "", who);
                n->next = NULL;
                n->prev = *(MsgNode **)(list + 8);
                if (*(MsgNode **)(list + 4) == NULL)
                    *(MsgNode **)(list + 4) = n;
                else
                    n->prev->next = n;
                *(MsgNode **)(list + 8) = n;
                *(int *)(list + 12) += 1;
                r = 1;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("gametext: message box failed (%08X), free texts off", GetExceptionCode());
        s_ok = 0;
    }
    return r;
}

int Gt_Notice(const wchar_t *text, const char *icon)
{
    wchar_t t[200];
    BYTE *pl, *gui;
    int r = 0;
    Clean(t, ARRAYSIZE(t), text);
    if (!t[0])
        return 0;
    __try {
        pl = Player();
        gui = pl ? *(BYTE **)(pl + PL_EVENTS) : NULL;
        if (gui)
            r = pAddEvent(gui, t, icon, 0, NULL, NULL, NULL, NULL, 0, 0, 0, NULL) != 0;     /* zeros as in 0xBACB9B */
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("gametext: event line failed (%08X), free texts off", GetExceptionCode());
        s_ok = 0;
    }
    return r;
}

int Gt_Install(void)
{
    /* call sites in UpdateObjective 0x8CC250 and SetObjective 0x8CC430 */
    static const struct { DWORD va; BYTE b[9]; int fill; } k[6] = {
        { 0x008CC3B6, { 0xE8,0x75,0x9C,0xEB,0xFF,0x85,0xC0,0x75,0x3F }, 0 },
        { 0x008CC5E1, { 0xE8,0x4A,0x9A,0xEB,0xFF,0x85,0xC0,0x75,0x3F }, 0 },
        { 0x008CC6CF, { 0xE8,0x5C,0x99,0xEB,0xFF,0x85,0xC0,0x75,0x3F }, 0 },
        { 0x008CC400, { 0xE8,0x2B,0xFD,0xFF,0xFF,0x85,0xED,0x8B,0x4C }, 1 },
        { 0x008CC631, { 0xE8,0xFA,0xFA,0xFF,0xFF,0x8D,0x4C,0x24,0x2C }, 1 },
        { 0x008CC729, { 0xE8,0x02,0xFA,0xFF,0xFF,0x8D,0x54,0x24,0x2C }, 1 },
    };
    int i;
    s_ok = 0;
    for (i = 0; i < (int)ARRAYSIZE(k_code); i++)
        if (memcmp((void *)k_code[i].va, k_code[i].b, sizeof(k_code[i].b)) != 0) {
            Log("  [skipped] free texts: %s at %08X does not match", k_code[i].name, k_code[i].va);
            return 0;
        }
    for (i = 0; i < 6; i++)             /* all or nothing */
        if (memcmp((void *)k[i].va, k[i].b, sizeof(k[i].b)) != 0) {
            Log("  [skipped] free texts: call at %08X does not match", k[i].va);
            return 0;
        }
    for (i = 5; i >= 0; i--)
        if (!PatchCall(k[i].va, k[i].fill ? (void *)FillStub : (void *)FindNode, k[i].b, sizeof(k[i].b), "free texts: objectives"))
            return 0;
    s_thread = GetCurrentThreadId();
    s_ok = 1;
    return 1;
}
