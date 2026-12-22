/* Part of pytest.exe ("text" mode) */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include "../gametext.c"

void Check(int ok, const char *what);
BOOL PatchJmp(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    if (memcmp((void *)va, expect, n)) { printf("  FAIL %s: bytes at %08lX\n", what, va); return FALSE; }
    *(BYTE *)va = 0xE9;
    *(DWORD *)(va + 1) = (DWORD)target - (va + 5);
    return TRUE;
}
BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    if (memcmp((void *)va, expect, n)) { printf("    %s: bytes at %08lX\n", what, va); return FALSE; }
    *(BYTE *)va = 0xE8;
    *(DWORD *)(va + 1) = (DWORD)target - (va + 5);
    return TRUE;
}
typedef struct Ice { struct Ice *parent; DWORD f4; struct Ice *child; DWORD fC, hash; int count; DWORD f18; const char *name; } Ice;
static void Node(Ice *n, Ice *parent, const char *name, Ice *child, int count)
{
    memset(n, 0, sizeof(*n));
    n->parent = parent; n->name = name; n->hash = pHash(name); n->child = child; n->count = count;
}
static char __fastcall IsSp(void *t, void *e) { (void)t; (void)e; return 1; }
static int SetObj(DWORD kind, DWORD state, BYTE *objs, DWORD hash, DWORD total, DWORD flag, DWORD unit, float *pos)
{
    int r;
    __asm {
        push pos
        push unit
        push flag
        push total
        push hash
        push objs
        mov eax, kind
        mov ecx, state
        mov edx, 0x008CC430
        call edx
        movzx eax, al
        mov r, eax
    }
    return r;
}
static int UpdObj(DWORD oldHash, BYTE *objs, DWORD newHash, DWORD count, DWORD kind)     /* eax = old key, 4 stack arguments */
{
    int r;
    __asm {
        push kind
        push count
        push newHash
        push objs
        mov eax, oldHash
        mov edx, 0x008CC250
        call edx
        movzx eax, al
        mov r, eax
    }
    return r;
}
#define ITEM(i)   ((BYTE *)(*(DWORD **)(objs + 0x34))[i])
#define TXT(p, o) (*(const wchar_t **)((p) + (o)))
void GtTests(void)
{
    static Ice root[1], sp[1], stats[1], lists[2], prim[1], desc[1];
    static BYTE map[0x3000], objs[0x100], player[0x13000], handler[0x200], mgr[0x100];
    static DWORD vt[0x100], igame[4];
    float pos[3] = { 10, 20, 30 };
    BYTE *it;
    MsgNode *n;
    int i, logs;

    Check(Gt_Install(), "gametext: all code bytes match, 6 calls patched");
    Check(*(DWORD *)0x008CC5E2 == (DWORD)FindNode - 0x008CC5E6, "patched call leads to FindNode");
    Node(root, NULL, "root", sp, 1);
    Node(sp, root, "mySinglePlayerData", stats, 1);
    Node(stats, sp, "mySinglePlayerMissionStats", lists, 2);
    Node(&lists[0], stats, "myPrimaryObjectives", prim, 1);
    Node(&lists[1], stats, "mySecondaryObjectives", NULL, 0);
    Node(prim, &lists[0], "MapGoal", desc, 0);
    *(Ice **)(map + 0x29C0) = root;
    *(BYTE **)(objs + 0x1C) = map;
    *(int *)(objs + 0x30) = 8;

    Check(!Gt_Objective("a.b", L"x", NULL) && !Gt_Objective("", L"x", NULL) && !Gt_Objective("ok", L"", NULL), "bad keys refused");
    Check(SetObj(0, 3, objs, pHash("WF_1"), 0, 0, 0xFFFFFFFF, pos) == 0, "unknown key: the game still refuses it");
    Check(Gt_Objective("WF_1", L"Br\x00FC" L"cke <halten>", L"Lang") && Gt_Objective("WF_2", L"Nebenziel", NULL), "texts registered");
    Check(SetObj(0, 3, objs, pHash("WF_1"), 5, 1, 0xFFFFFFFF, pos) == 1 && *(int *)(objs + 0x28) == 1, "primary objective with own text added");
    it = ITEM(0);
    Check(*(DWORD *)(it + 4) == pHash("WF_1") && !wcscmp(TXT(it, 0xC), L"Br\x00FC" L"cke (halten)") && !wcscmp(TXT(it, 0x10), L"Lang"),
          "item holds hash, title (markup made harmless), long text");
    Check(*(int *)it == 0 && *(int *)(it + 0xD0) == 5 && it[0x28] == 1 && *(float *)(it + 0x54) == 10.0f, "type, counter, position as given");
    Check(SetObj(0, 3, objs, pHash("WF_1"), 5, 1, 0xFFFFFFFF, pos) == 0, "adding it twice is refused as for map keys");
    Check(SetObj(1, 3, objs, pHash("WF_2"), 0, 0, 0xFFFFFFFF, pos) == 1 && !wcscmp(TXT(ITEM(1), 0x10), L"Nebenziel"), "secondary objective");
    Check(SetObj(0, 3, objs, pHash("MapGoal"), 0, 0, 0xFFFFFFFF, pos) == 1 && *(DWORD *)(ITEM(2) + 4) == pHash("MapGoal")
          && !wcscmp(TXT(ITEM(2), 0xC), L""), "objective of the map still goes through the game's own copy");
    Check(Gt_Objective("WF_1", L"Br\x00FC" L"cke 2", NULL) && UpdObj(pHash("WF_1"), objs, pHash("WF_1"), 2, 0) == 1
          && !wcscmp(TXT(it, 0xC), L"Br\x00FC" L"cke 2") && *(int *)(it + 0xCC) == 2, "UpdateObjective shows a changed text and counter");
    Check(SetObj(0, 1, objs, pHash("WF_1"), 0, 0, 0xFFFFFFFF, pos) == 1 && *(int *)(it + 8) == 1, "state change works");
    Gt_Clear();
    Check(SetObj(0, 3, objs, pHash("WF_9"), 0, 0, 0xFFFFFFFF, pos) == 0, "after Gt_Clear unknown again");

    /* message box */
    Check(Gt_Message(L"x", NULL, NULL, NULL, 5, 1) == 0, "no mission (player 0): message refused");
    vt[0x180 / 4] = (DWORD)IsSp;
    igame[0] = (DWORD)vt;
    *(DWORD *)P_IGAME = (DWORD)igame;
    *(DWORD *)P_PLAYER = (DWORD)player;
    *(DWORD *)0x00E1F534 = (DWORD)mgr;
    *(BYTE **)(player + PL_MSGBOX) = handler;
    Check(Gt_Message(L"x", NULL, NULL, NULL, 5, 1) == 0, "GUI not built: message refused");
    *(DWORD *)(handler + MB_WIDGET) = 1;
    Check(Gt_Message(L"Achtung, <Panzer>!", L"Sgt. M\x00FC" L"ller", NULL, NULL, 7, 4711) == 1
          && Gt_Message(L"zwei", NULL, "a.dds", "b.wav", 999, 4712) == 1, "two messages queued");
    n = *(MsgNode **)(handler + 0x4C);
    Check(*(int *)(handler + 0x54) == 2 && n && n->next && n->next == *(MsgNode **)(handler + 0x50) && n->next->prev == n && !n->prev
          && !n->next->next, "queue linked in order");
    it = (BYTE *)n->item;
    Check(*(DWORD *)it == 0x00D4F334 && !wcscmp(TXT(it, 0x1C), L"Achtung, (Panzer)!") && !wcscmp(TXT(it, 0x34), L"Sgt. M\x00FC" L"ller")
          && *(float *)(it + 0x24) == 7.0f && *(int *)(it + 0x28) == MSG_TIMED && *(int *)(it + 0x2C) == 4711 && **(char **)(it + 0x20) == 0
          && *(int *)(it + 0x38) == -1 && it[0x48] == 0, "message item: text, speaker, time, type, id, no sound, no unit");
    it = (BYTE *)n->next->item;
    Check(!strcmp(*(char **)(it + 0x20), "b.wav") && !strcmp(*(char **)(it + 0x30), "a.dds") && *(float *)(it + 0x24) == 60.0f, "sound, portrait, time limit");
    for (i = 0; i < 40; i++) Gt_Message(L"voll", NULL, NULL, NULL, 2, i);
    Check(*(int *)(handler + 0x54) == MB_MAXQUEUE, "queue limited");
    *(BYTE **)(player + PL_MSGBOX) = (BYTE *)0x10;
    logs = Gt_Message(L"x", NULL, NULL, NULL, 5, 1);
    Check(logs == 0 && !s_ok, "crash inside: caught, switched off");
}
