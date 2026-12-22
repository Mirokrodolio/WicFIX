/* unit limits, all unit types, drop zone anywhere */
#define _CRT_SECURE_NO_WARNINGS
#include "cheatmod.h"
#include "mapstart.h"
#include "coop.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define VA_ISLIM        0x00961D40   /* bool IsLimitedForRole */
#define VA_ISLIM_BACK   0x00961D46
#define RET_CARTADD     0x008D7320
#define RET_GREYOUT     0x008D749C
#define RET_SEND        0x00948D75
#define RET_LABEL       0x008D6EC0
#define VA_BTNVIS       0x008D6C17
#define VA_BTNVIS_BACK  0x008D6C1E   /* ja 0x8D6C25 */
#define VA_BTNVIS_ADD   0x008D6C25
#define VA_LISTVIS      0x00976885
#define VA_LISTVIS_BACK 0x0097688C   /* ja 0x976893 */
#define VA_LISTVIS_ADD  0x00976893
#define VT_EXP_PLAYER   0x00D4397C
#define FN_MENUREFRESH  0x009395A0

static BYTE g_limOn;
static BYTE g_limDirty;
static BYTE g_limRefreshOk;
static BYTE g_limListOk;
static int g_limState;       /* 0 = not tried, 1 = installed, -1 = failed */

static DWORD r_isLimBack = VA_ISLIM_BACK;
static DWORD r_btnBack = VA_BTNVIS_BACK;
static DWORD r_btnAdd = VA_BTNVIS_ADD;
static DWORD r_listBack = VA_LISTVIS_BACK;
static DWORD r_listAdd = VA_LISTVIS_ADD;

/* 0x961D40 entry */
static __declspec(naked) void Stub_IsLimited(void)
{
    __asm {
        cmp byte ptr [g_limOn], 0
        je islim_orig
        cmp byte ptr [g_cheatActive], 0
        je islim_orig
        mov edx, dword ptr [esp]
        cmp edx, RET_CARTADD
        je islim_no
        cmp edx, RET_GREYOUT
        je islim_no
        cmp edx, RET_SEND
        je islim_no
        cmp edx, RET_LABEL
        je islim_no
    islim_orig:
        mov edx, dword ptr [ecx + 0x180]
        jmp dword ptr [r_isLimBack]
    islim_no:
        xor eax, eax
        ret
    }
}

/* 0x8D6C17 in the button list builder */
static __declspec(naked) void Stub_BtnVis(void)
{
    __asm {
        cmp byte ptr [g_limOn], 0
        je btnvis_orig
        cmp byte ptr [g_cheatActive], 0
        je btnvis_orig
        jmp dword ptr [r_btnAdd]
    btnvis_orig:
        cmp dword ptr [esi + 0x260], 0
        jmp dword ptr [r_btnBack]
    }
}

/* 0x976885 in the type list builder: ebp = unit type, edi = role entry kind */
static __declspec(naked) void Stub_ListVis(void)
{
    __asm {
        cmp byte ptr [g_limOn], 0
        je listvis_orig
        cmp byte ptr [g_cheatActive], 0
        je listvis_orig
        jmp dword ptr [r_listAdd]
    listvis_orig:
        cmp dword ptr [ebp + 0x260], 0
        jmp dword ptr [r_listBack]
    }
}

static int Same(DWORD va, const BYTE *b, SIZE_T n)
{
    return memcmp((const void *)va, b, n) == 0;
}

/* call rel32 at ret-5 must target IsLimited and be followed by "test al,al" */
static int CallsIsLimited(DWORD ret)
{
    return RDB(ret - 5) == 0xE8 && ret + RD(ret - 4) == VA_ISLIM && RDB(ret) == 0x84 && RDB(ret + 1) == 0xC0;
}

static int Lim_Install(void)
{
    static const BYTE eIsLim[] = { 0x8B, 0x91, 0x80, 0x01, 0x00, 0x00 };
    static const BYTE eIsLimNext[] = { 0x33, 0xC0, 0x85, 0xD2, 0x56, 0x7E, 0x16 };
    static const BYTE eBtn[] = { 0x83, 0xBE, 0x60, 0x02, 0x00, 0x00, 0x00 };
    static const BYTE eBtnNext[] = { 0x77, 0x05, 0x83, 0xF8, 0x04, 0x74, 0x12 };
    static const BYTE eBtnAdd[] = { 0x8B, 0x44, 0x24, 0x1C };
    static const BYTE eList[] = { 0x83, 0xBD, 0x60, 0x02, 0x00, 0x00, 0x00 };
    static const BYTE eListNext[] = { 0x77, 0x05, 0x83, 0xFF, 0x04, 0x74, 0x32 };
    static const BYTE eListAdd[] = { 0x8B, 0x3E, 0x8B, 0x46, 0x04 };
    static const BYTE eRefresh[] = { 0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x70, 0x10, 0x01, 0x00 };
    int ok = 0;

    if (g_limState)
        return g_limState > 0;
    g_limState = -1;
    __try {
        ok = Same(VA_ISLIM, eIsLim, sizeof(eIsLim)) && Same(VA_ISLIM_BACK, eIsLimNext, sizeof(eIsLimNext)) &&
             CallsIsLimited(RET_CARTADD) && CallsIsLimited(RET_GREYOUT) &&
             CallsIsLimited(RET_SEND) && CallsIsLimited(RET_LABEL) &&
             Same(VA_BTNVIS, eBtn, sizeof(eBtn)) && Same(VA_BTNVIS_BACK, eBtnNext, sizeof(eBtnNext)) &&
             Same(VA_BTNVIS_ADD, eBtnAdd, sizeof(eBtnAdd)) &&
             Same(VA_LISTVIS, eList, sizeof(eList)) && Same(VA_LISTVIS_BACK, eListNext, sizeof(eListNext)) &&
             Same(VA_LISTVIS_ADD, eListAdd, sizeof(eListAdd));
        g_limRefreshOk = (BYTE)(RD(VT_EXP_PLAYER + 0x3DC) == FN_MENUREFRESH &&
                                Same(FN_MENUREFRESH, eRefresh, sizeof(eRefresh)));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: no unit limits (code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_ISLIM, (void *)Stub_IsLimited, eIsLim, sizeof(eIsLim),
                        "Cheat: no unit limits (cart/order)"))
        return 0;
    if (!Cheat_JmpPatch(VA_BTNVIS, (void *)Stub_BtnVis, eBtn, sizeof(eBtn), "Cheat: no unit limits (buttons)") ||
        !Cheat_JmpPatch(VA_LISTVIS, (void *)Stub_ListVis, eList, sizeof(eList), "Cheat: no unit limits (list)"))
        Log("  Note: limited units with 0 left stay hidden");
    else
        g_limListOk = 1;
    if (!g_limRefreshOk)
        Log("  Note: the reinforcement menu is not rebuilt right after switching");
    g_limState = 1;
    return 1;
}

static void Lim_Set(int value)
{
    BYTE v = (BYTE)(value != 0);
    if (v != g_limOn)
        g_limDirty = 1;
    g_limOn = v;
}

typedef void(__fastcall *MenuRefresh_t)(DWORD self, DWORD unusedEdx);

/* rebuild the reinforcement menu once after a toggle */
static void Lim_Tick(DWORD game, DWORD p)
{
    if (!g_limDirty)
        return;
    g_limDirty = 0;
    if (!g_limRefreshOk || g_limState <= 0 || !p)
        return;
    __try {
        if (RD(p) == VT_EXP_PLAYER)
            ((MenuRefresh_t)FN_MENUREFRESH)(p, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_limRefreshOk = 0;
        Log("  Cheat: no unit limits - menu refresh failed, switched off");
    }
}

/* AllUnits: all unit types in the role tabs (like multiplayer) */
#define VA_RULE         0x008D6B99
#define VA_RULE_JE      0x008D6BA9   /* 74 32 je 0x8D6BDD */
#define VA_RULE_MP      0x008D6BAB
#define VA_RULE_SP      0x008D6BDD
#define FN_SETSPCOST    0x009622B0   /* SetUnitCostForSPRole core */
#define FN_ALLOWED      0x009847C0   /* mission allow check */
#define FN_LOCINDEX     0x009AA0D0   /* text index: edi = char* key, esi = [0xE1F518] */
#define FN_STATE_BTN    0x009B79B0   /* widget vt+0x20 SetState(int) thiscall ret 4 */
#define FN_STATE_TXT    0x009B91C0
#define FN_BTNLIST      0x008D6AA0
#define VT_RH           0x00D4B0CC
#define VT_WBTN         0x00D3225C   /* tab button widgets RH+0x50+i*4 */
#define VT_WTXT         0x00D3206C   /* tab text widgets RH+0x78+i*4 */
#define G_TYPEREG       0x00E30B3C   /* unit types: +0 mission, +8 tree root */
#define G_UI            0x00E30B08
#define G_ROLES         0x00E1F538   /* +0x48 role objects */
#define G_SPROLE        0x00E9FF6C   /* SINGLEPLAYER_ROLE id */
#define G_LOCTAB        0x00E1F518
#define HASH_SPECIAL    0x67F40778
#define ROLE_ARMY       0x0E0002CB   /* role tab ids */
#define ROLE_ENGINEER   0x1ABF03DF
#define ROLE_ARMOR      0x10E00313
#define ROLE_AIR        0x0AE8026E
#define KIND_NORMAL     2
#define ALL_SCAN_TICKS  64
#define ALL_MAXT        256
#define ALL_MAXSET      64
#define ALL_MAXBUY      31
#define ALL_MAXBTN      10           /* buttons per list (0x8D6B87) */
#define ALL_SP          4
#define ALL_MAXAUTO     8

static BYTE g_allOn;
static BYTE g_allMate;
static BYTE g_allDirty;
static BYTE g_allRefreshOk;
static BYTE g_allBtnOk;
static BYTE g_allFailed;
static BYTE g_allTabs;
static BYTE g_allHold;
static BYTE g_allAutoOff;
static BYTE g_allLogged;
static BYTE g_allAutoLogged;
static int g_allState;        /* 0 = not tried, 1 = installed, -1 = failed */
static int g_allTicks;
static int g_allAutoWin, g_allAutoN;
static int g_allLastErr;
static int g_allNTab;         /* role tabs ([[0xE1F538]+0x6C]) at the last scan */
static int g_allSpIdx = -1;
static int g_allArmorIdx;
static int g_allLastTab = -1;
static int g_allUnreach;
static int g_allLogList[ALL_SP + 1], g_allLogUnreach = -1;
static DWORD g_allTabRole[4];
static volatile LONG g_allN;  /* entries in g_allSet */
static DWORD g_allSet[ALL_MAXSET];
static DWORD r_ruleMp = VA_RULE_MP;
static DWORD r_ruleSp = VA_RULE_SP;

/* 0x8D6B99 in the button list 0x8D6AA0: eax = [0xE30B00], edx = candidate array, ebx = index */
static __declspec(naked) void Stub_BtnRule(void)
{
    __asm {
        mov esi, dword ptr [edx + ebx*4]
        mov edx, dword ptr [esi + 0x180]
        cmp byte ptr [eax + 0x11418], 0
        jne rule_mp
        cmp byte ptr [g_allMate], 2
        je rule_set
        cmp byte ptr [g_allOn], 0
        je rule_sp
        cmp byte ptr [g_cheatActive], 0
        je rule_sp
    rule_set:
        mov ecx, dword ptr [g_allN]
    rule_scan:
        test ecx, ecx
        jz rule_sp
        dec ecx
        cmp esi, dword ptr [g_allSet + ecx*4]
        jne rule_scan
    rule_mp:
        jmp dword ptr [r_ruleMp]
    rule_sp:
        jmp dword ptr [r_ruleSp]
    }
}

/* 0x8D6E84 in the button label 0x8D6D90 */
#define VA_LABELKIND 0x008D6E84
#define FN_GETKIND   0x009618F0
static DWORD r_getKind = FN_GETKIND;
static __declspec(naked) void Stub_PriceKind(void)
{
    __asm {
        push ecx
        call dword ptr [r_getKind]
        pop ecx
        cmp eax, 2
        je pk_check
        cmp eax, 3
        jne pk_done
    pk_check:
        cmp byte ptr [g_allMate], 2
        je pk_set
        cmp byte ptr [g_allOn], 0
        je pk_done
        cmp byte ptr [g_cheatActive], 0
        je pk_done
    pk_set:
        mov edx, dword ptr [g_allN]
    pk_scan:
        test edx, edx
        jz pk_done
        dec edx
        cmp ecx, dword ptr [g_allSet + edx*4]
        jne pk_scan
        mov eax, 1
    pk_done:
        ret
    }
}

static void CallSetSpCost(DWORD unitType, int cost, int kind)
{
    __asm {
        push kind
        push cost
        mov eax, unitType
        mov ecx, FN_SETSPCOST
        call ecx
    }
}

static int CallAllowed(DWORD p, DWORD mission, DWORD hash)
{
    BYTE r;
    __asm {
        push hash
        push mission
        mov eax, p
        mov ecx, FN_ALLOWED
        call ecx
        mov r, al
    }
    return r != 0;
}

static DWORD CallLocIndex(DWORD keyStr, DWORD locTable)
{
    DWORD r;
    __asm {
        push esi
        push edi
        mov edi, keyStr
        mov esi, locTable
        mov ecx, FN_LOCINDEX
        call ecx
        mov r, eax
        pop edi
        pop esi
    }
    return r;
}

typedef void(__fastcall *SetState_t)(DWORD self, DWORD unusedEdx, int state);

static void WidgetState(DWORD w, int state)
{
    DWORD vt = w ? RD(w) : 0;
    if (vt == VT_WBTN && RD(vt + 0x20) == FN_STATE_BTN)
        ((SetState_t)FN_STATE_BTN)(w, 0, state);
    else if (vt == VT_WTXT && RD(vt + 0x20) == FN_STATE_TXT)
        ((SetState_t)FN_STATE_TXT)(w, 0, state);
}

/* role tabs 0..3 */
static void AllTabs(DWORD rh, int show)
{
    DWORD rm = RD(G_ROLES), roles = RD(rm + 0x48);
    int n = RDI(rm + 0x6C), i;
    if (n < 1 || n > 4 || n > RDI(rm + 0x70) || !roles)
        return;
    for (i = 0; i < n; i++) {
        DWORD tab = RD(rh + 0x50 + i * 4), txt = RD(rh + 0x78 + i * 4), role = RD(roles + i * 4);
        if (!show) {
            WidgetState(tab, 2);
            WidgetState(txt, 2);
            continue;
        }
        if (tab && RDI(tab + 0xE8) != 0)
            WidgetState(tab, 0);
        if (txt && RDI(txt + 0xE8) != 0 && role && RD(txt) == VT_WTXT) {
            DWORD idx = RD(txt + 0xD8);
            if (!idx && RD(role + 0x408))
                idx = CallLocIndex(RD(role + 0x408), RD(G_LOCTAB));
            if (idx) {
                *(volatile DWORD *)(txt + 0xD8) = idx;
                WidgetState(txt, 0);
            }
        }
    }
}

typedef struct {
    DWORD t, name, id;
    DWORD left;        /* +0x260 limited count left */
    int cost;
    int key;           /* +0x23C menu sort key */
    signed char kind[ALL_SP + 1];
    BYTE black[ALL_SP + 1];
    BYTE offered;
    BYTE hasSp, hasTab, cand, allowed, inSet, why, shown;
} AllType;
enum { WHY_NONE, WHY_VARIANT, WHY_CAP, WHY_DISALLOWED };
static AllType s_all[ALL_MAXT];

/* result of the last scan (log, auto tab, tests) */
typedef struct {
    int nSet, nChosen, nOff, added;
    int list[ALL_SP + 1];
    int unreach;
    int special, neutral, other, noRoom, variant, disallowed, cap;
    char specialNames[80];
} AllSum;
static AllSum s_sum;

static int SameName(DWORD a, DWORD b)
{
    const wchar_t *x = (const wchar_t *)a, *y = (const wchar_t *)b;
    int i;
    if (a == b)
        return 1;
    if (!a || !b)
        return 0;
    for (i = 0; i < 64; i++) {
        if (x[i] != y[i])
            return 0;
        if (!x[i])
            return 1;
    }
    return 1;
}

static void AppendName(char *dst, int cap, DWORD name)
{
    const wchar_t *s = (const wchar_t *)name;
    int n = (int)strlen(dst), i;
    if (n && n < cap - 2) {
        dst[n++] = ',';
        dst[n++] = ' ';
    }
    for (i = 0; s && s[i] && i < 40 && n < cap - 3; i++) {
        wchar_t c = s[i];
        const char *x = c == 0xE4 ? "ae" : c == 0xF6 ? "oe" : c == 0xFC ? "ue" : c == 0xC4 ? "Ae" : c == 0xD6 ? "Oe" :
                        c == 0xDC ? "Ue" : c == 0xDF ? "ss" : NULL;
        if (x) {
            dst[n++] = x[0];
            dst[n++] = x[1];
        } else {
            dst[n++] = (char)(c >= 0x20 && c < 0x7F ? c : '?');
        }
    }
    dst[n] = 0;
}

/* would the button list 0x8D6AA0 list this type in list r */
static int AllVisible(const AllType *a, int r, int limAct)
{
    int kind;
    if (!a->allowed || a->black[r])
        return 0;
    if (a->kind[r] == 4 && !a->left && !limAct)
        return 0;
    kind = a->inSet ? a->kind[r] : a->kind[ALL_SP];
    if (kind != 0 && kind != 1 && kind != 4)
        return 0;
    return kind != 4 || a->left || limAct;
}

static const char *TabName(DWORD role)
{
    return role == ROLE_ARMY ? "Infantry" : role == ROLE_ENGINEER ? "Support" : role == ROLE_ARMOR ? "Armor" :
           role == ROLE_AIR ? "Air" : "role tab";
}

/* appends to b (cap bytes, always terminated; a long line is cut) */
static void AllCat(char *b, int cap, const char *fmt, ...)
{
    int n = (int)strlen(b);
    va_list ap;
    if (n >= cap - 1)
        return;
    va_start(ap, fmt);
    _vsnprintf(b + n, cap - 1 - n, fmt, ap);
    va_end(ap);
    b[cap - 1] = 0;
}

static void AllLogLists(int nTab)
{
    char b[400];
    int i;
    b[0] = 0;
    for (i = 0; i <= nTab; i++) {
        int r = i < nTab ? i : ALL_SP;
        AllCat(b, sizeof(b), "%s%s %d", i ? ", " : "", i < nTab ? TabName(g_allTabRole[i]) : "mission list", s_sum.list[r]);
    }
    for (i = 0; i <= nTab; i++) {
        int r = i < nTab ? i : ALL_SP;
        if (s_sum.list[r] > ALL_MAXBTN)
            AllCat(b, sizeof(b), "; %s: only the first %d by type order get a button",
                   i < nTab ? TabName(g_allTabRole[i]) : "mission list", ALL_MAXBTN);
    }
    if (s_sum.unreach)
        AllCat(b, sizeof(b), "; %d mission units only in the mission list, so the panel stays there", s_sum.unreach);
    Log("  lists: %s", b);
}

/* once per mission: what is not offered and why (see AllScan) */
static void AllLogLeftOut(void)
{
    char b[440];
    const AllSum *s = &s_sum;
    b[0] = 0;
    if (s->special)
        AllCat(b, sizeof(b), "%s%d scripted special%s (%s): mission props, not real units", b[0] ? "; " : "",
               s->special, s->special > 1 ? "s" : "", s->specialNames);
    if (s->neutral)
        AllCat(b, sizeof(b), "%s%d captured vehicles (team 0): never orderable in the game, no drop ship model",
               b[0] ? "; " : "", s->neutral);
    if (s->other)
        AllCat(b, sizeof(b), "%s%d types of other factions: team filter, as in MP", b[0] ? "; " : "", s->other);
    if (s->noRoom)
        AllCat(b, sizeof(b), "%s%d without dropship room: airborne squads come by TA, soldiers belong to squads",
               b[0] ? "; " : "", s->noRoom);
    if (s->variant)
        AllCat(b, sizeof(b), "%s%d same-name variants: one button per name", b[0] ? "; " : "", s->variant);
    if (s->disallowed)
        AllCat(b, sizeof(b), "%s%d disallowed by the mission", b[0] ? "; " : "", s->disallowed);
    if (s->cap)
        AllCat(b, sizeof(b), "%s%d over the cart limit of %d", b[0] ? "; " : "", s->cap, ALL_MAXBUY);
    Log("  left out: %s", b[0] ? b : "nothing");
}

/* Builds the MP-rule set and gives chosen types their SP price */
static int AllScan(DWORD p, int *added)
{
    DWORD rh = RD(p + 0x11070), spRole = RD(G_SPROLE), rm, roles, reg, mission, node, sep = 0, sepId;
    DWORD tabRole[4], stack[64], newSet[ALL_MAXSET];
    int vis[ALL_MAXT];
    int team, nTab, nRoles, spIdx = -1, armorIdx = 0, nT = 0, nSet = 0, nOff = 0, nChosen = 0, sp = 0, guard,
        limAct = g_limOn && g_limListOk, i, j, k, r;
    AllSum *s = &s_sum;

    *added = 0;
    memset(s, 0, sizeof(*s));
    if (!rh || RD(rh) != VT_RH)
        return -1;
    if (RD(rh + 0x20) != spRole)
        return -2;
    team = RDI(RD(G_UI) + 0x2C);
    rm = RD(G_ROLES);
    nTab = RDI(rm + 0x6C);
    nRoles = RDI(rm + 0x70);
    roles = RD(rm + 0x48);
    if (nTab < 1 || nTab > 4 || nTab > nRoles || nRoles > 64 || !roles)
        return -3;
    for (i = 0; i < nTab; i++) {
        tabRole[i] = RD(RD(roles + i * 4) + 0x404);
        if (tabRole[i] == ROLE_ARMOR)
            armorIdx = i;
    }
    for (i = 0; i < nRoles && spIdx < 0; i++)   /* the list RH::Activate opens (0x8D8220) */
        if (RD(RD(roles + i * 4) + 0x404) == spRole)
            spIdx = i;
    reg = RD(G_TYPEREG);
    mission = RD(reg);
    /* separator: tree search by signed key, like 0x9761A0 */
    node = RD(reg + 8);
    for (guard = 0; node && guard < 64; guard++) {
        int key = RDI(node + 4);
        if ((int)HASH_SPECIAL < key)
            node = RD(node + 8);
        else if ((int)HASH_SPECIAL > key)
            node = RD(node + 0xC);
        else {
            sep = RD(node);
            break;
        }
    }
    if (!sep)
        return -4;
    sepId = RD(sep + 0x14);           /* creation id (0x433CDF), file order */

    node = RD(reg + 8);
    guard = 0;
    while (node || sp) {
        DWORD t, ra, ba, occ;
        int rc, bc, tm, best = -1;
        AllType a;
        while (node) {
            if (sp >= 64)
                return -5;
            stack[sp++] = node;
            node = RD(node + 8);
        }
        node = stack[--sp];
        if (++guard > 1024)
            return -5;
        t = RD(node);
        node = RD(node + 0xC);
        if (!t)
            continue;
        tm = RDI(t + 0xC0);
        occ = RD(t + 0xF4);
        rc = RDI(t + 0x180);
        ra = RD(t + 0x18C);
        bc = RDI(t + 0x170);
        ba = RD(t + 0x17C);
        if (rc < 0 || rc > 64 || bc < 0 || bc > 64 || (rc && !ra) || (bc && !ba))
            continue;
        memset(&a, 0, sizeof(a));
        memset(a.kind, 0xFF, sizeof(a.kind));
        for (j = 0; j < bc; j++) {
            DWORD role = RD(ba + j * 4);
            if (role == spRole)
                a.black[ALL_SP] = 1;
            for (k = 0; k < nTab; k++)
                if (role == tabRole[k])
                    a.black[k] = 1;
        }
        for (i = 0; i < rc; i++) {
            DWORD role = RD(ra + i * 12);
            int cost = RDI(ra + i * 12 + 4), kind = RDI(ra + i * 12 + 8);
            signed char kc = (signed char)(kind >= 0 && kind < 100 ? kind : 100);
            if (role == spRole) {
                if (a.kind[ALL_SP] < 0)
                    a.kind[ALL_SP] = kc;  /* first match, like 0x8D6BF2 */
                continue;
            }
            for (k = 0; k < nTab && tabRole[k] != role; k++)
                ;
            if (k == nTab)
                continue;
            if (a.kind[k] < 0)
                a.kind[k] = kc;           /* first match, like 0x8D6BC4 / 0x976810 */
            if ((kind == 0 || kind == 1) && cost >= 0 && !a.black[k] && (best < 0 || cost < best))
                best = cost;
        }
        if (tm != team) {
            if (occ && best >= 0) {
                if (tm == 0)
                    s->neutral++;     /* captured vehicles */
                else
                    s->other++;
            }
            continue;
        }
        if (!occ) {
            s->noRoom++;
            continue;
        }
        if (nT >= ALL_MAXT)
            break;
        a.t = t;
        a.name = RD(t + 0x240);
        a.id = RD(t + 0x14);
        a.left = RD(t + 0x260);
        a.key = RDI(t + 0x23C);
        a.cost = best;
        a.hasSp = (BYTE)(a.kind[ALL_SP] >= 0);
        a.offered = (BYTE)(a.kind[ALL_SP] == 0 || a.kind[ALL_SP] == 1 || a.kind[ALL_SP] == 4);
        a.hasTab = (BYTE)(best >= 0);
        a.cand = (BYTE)(!a.offered && a.hasTab && !a.black[ALL_SP] && a.name && a.id < sepId);
        s_all[nT++] = a;
    }
    for (i = 0; i < nT; i++) {
        s_all[i].allowed = (BYTE)CallAllowed(p, mission, RD(s_all[i].t + 0x4C));
        if (s_all[i].cand && !s_all[i].allowed) {
            s_all[i].cand = 0;
            s_all[i].why = WHY_DISALLOWED;
            s->disallowed++;
        }
        if (s_all[i].offered) {
            nOff++;
            if (s_all[i].hasTab && nSet < ALL_MAXSET) {
                newSet[nSet++] = s_all[i].t;
                s_all[i].inSet = 1;
            }
        }
    }
    for (i = 0; i < nT; i++) {
        int skip = 0;
        if (!s_all[i].cand)
            continue;
        for (j = 0; j < nT && !skip; j++)
            if (j != i && SameName(s_all[i].name, s_all[j].name) &&
                (s_all[j].offered || (s_all[j].cand && s_all[j].id < s_all[i].id)))
                skip = 1;
        if (skip) {
            s_all[i].why = WHY_VARIANT;
            s->variant++;
            continue;
        }
        if (nOff + nChosen >= ALL_MAXBUY || nSet >= ALL_MAXSET) {
            s_all[i].why = WHY_CAP;
            s->cap++;
            continue;
        }
        if (!s_all[i].hasSp) {
            CallSetSpCost(s_all[i].t, s_all[i].cost, KIND_NORMAL);
            (*added)++;
        }
        newSet[nSet++] = s_all[i].t;
        s_all[i].inSet = 1;
        nChosen++;
    }
    /* priced types after the separator */
    for (i = 0; i < nT; i++) {
        int same = 0, seen = 0;
        if (s_all[i].offered || s_all[i].inSet || !s_all[i].hasTab || s_all[i].black[ALL_SP] || !s_all[i].name ||
            s_all[i].id < sepId)
            continue;
        for (j = 0; j < nT && !same; j++)
            if (j != i && (s_all[j].offered || s_all[j].inSet) && SameName(s_all[i].name, s_all[j].name))
                same = 1;
        if (same) {
            s->variant++;
            continue;
        }
        for (j = 0; j < i && !seen; j++)
            if (!s_all[j].offered && !s_all[j].inSet && s_all[j].hasTab && !s_all[j].black[ALL_SP] &&
                s_all[j].id >= sepId && SameName(s_all[i].name, s_all[j].name))
                seen = 1;
        if (seen)
            continue;
        s->special++;
        if (s->special <= 2)
            AppendName(s->specialNames, sizeof(s->specialNames), s_all[i].name);
    }
    /* the lists as the button list 0x8D6AA0 builds them */
    for (r = 0; r <= ALL_SP; r++) {
        int nv = 0;
        if (r >= nTab && r != ALL_SP)
            continue;
        for (i = 0; i < nT; i++) {
            if (!AllVisible(&s_all[i], r, limAct))
                continue;
            for (j = nv; j > 0 && s_all[vis[j - 1]].key > s_all[i].key; j--)
                vis[j] = vis[j - 1];
            vis[j] = i;
            nv++;
        }
        s->list[r] = nv;
        for (j = 0; j < nv && j < ALL_MAXBTN; j++)
            s_all[vis[j]].shown |= (BYTE)(1 << r);
    }
    for (i = 0; i < nT; i++)
        if ((s_all[i].shown & (1 << ALL_SP)) && !(s_all[i].shown & ((1 << nTab) - 1)))
            s->unreach++;
    s->nSet = nSet;
    s->nChosen = nChosen;
    s->nOff = nOff;
    s->added = *added;
    g_allNTab = nTab;
    g_allSpIdx = spIdx >= nTab ? spIdx : -1;
    g_allArmorIdx = armorIdx;
    g_allUnreach = s->unreach;
    for (i = 0; i < nTab; i++)
        g_allTabRole[i] = tabRole[i];
    k = nSet != g_allN || memcmp(newSet, g_allSet, nSet * sizeof(DWORD)) != 0;
    if (k) {
        g_allN = 0;
        memcpy(g_allSet, newSet, nSet * sizeof(DWORD));
        g_allN = nSet;
        Log("Cheat: all unit types - %d types in role tabs (%d chosen, %d new prices, %d mission types)",
            nSet, nChosen, *added, nOff);
    }
    if (k || memcmp(s->list, g_allLogList, sizeof(g_allLogList)) != 0 || s->unreach != g_allLogUnreach) {
        AllLogLists(nTab);
        memcpy(g_allLogList, s->list, sizeof(g_allLogList));
        g_allLogUnreach = s->unreach;
    }
    if (!g_allLogged) {
        g_allLogged = 1;
        AllLogLeftOut();
    }
    return nChosen;
}

typedef void(__stdcall *BtnList_t)(DWORD rh, int list);

static int AllAutoOk(void)
{
    return g_allBtnOk && !g_allAutoOff && !g_allUnreach && g_allN > 0 && g_allSpIdx >= 0 && g_allNTab > 0;
}

/* The game puts the panel on the mission list */
static int AllAutoTab(DWORD p)
{
    DWORD rh, rm;
    int i, t;
    if (!AllAutoOk() || RDB(p + 0x11418))
        return 0;
    rh = RD(p + 0x11070);
    rm = RD(G_ROLES);
    if (!rh || RD(rh) != VT_RH || RD(rh + 0x20) != RD(G_SPROLE) || RDI(rh + 0x24) != g_allSpIdx ||
        RDI(rm + 0x6C) != g_allNTab)
        return 0;
    for (i = 0; i < g_allNTab; i++) {     /* 0x8D6C83 writes +0x14C of every tab widget */
        DWORD w = RD(rh + 0x50 + i * 4);
        if (!w || RD(w) != VT_WBTN)
            return 0;
    }
    if (g_allAutoN >= ALL_MAXAUTO) {
        g_allAutoOff = 1;
        Log("  Cheat: all unit types - the game keeps going back to the mission list; panel stays there in this mission");
        return 0;
    }
    g_allAutoN++;
    t = g_allLastTab >= 0 && g_allLastTab < g_allNTab ? g_allLastTab : g_allArmorIdx;
    ((BtnList_t)FN_BTNLIST)(rh, t);
    if (!g_allAutoLogged) {
        g_allAutoLogged = 1;
        Log("Cheat: all unit types - the reinforcement panel opens on the %s tab (the mission list's %d units are in "
            "the role tabs too)", TabName(g_allTabRole[t]), s_sum.list[ALL_SP]);
    }
    return 1;
}

static int All_Install(void)
{
    static const BYTE eRule[] = { 0x80, 0xB8, 0x18, 0x14, 0x01, 0x00, 0x00, 0x8B, 0x34, 0x9A,
                                  0x8B, 0x96, 0x80, 0x01, 0x00, 0x00 };
    static const BYTE eRuleJe[] = { 0x74, 0x32 };
    static const BYTE eRuleMp[] = { 0x33, 0xC0, 0x85, 0xD2, 0x0F, 0x8E };
    static const BYTE eRuleMpRole[] = { 0x8B, 0x6C, 0x24, 0x18, 0x39, 0x29 };   /* 0x8D6BC0 tab role */
    static const BYTE eRuleSp[] = { 0x33, 0xC0, 0x85, 0xD2, 0x7E, 0x54, 0x8B, 0x4C, 0x24, 0x38 };
    static const BYTE eSetCost[] = { 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x0C, 0x85, 0xED, 0x56, 0x57,
                                     0x8B, 0xF8, 0x7C, 0x1B, 0x8B, 0x1D, 0x6C, 0xFF, 0xE9, 0x00 };
    static const BYTE eAllowed[] = { 0x51, 0x53, 0x55, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x18, 0x8B, 0x8F,
                                     0xC0, 0x29, 0x00, 0x00 };
    static const BYTE eLoc[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x14, 0x85, 0xFF, 0x53 };
    static const BYTE eStBtn[] = { 0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0, 0x89, 0x81, 0xE8, 0x00, 0x00, 0x00 };
    static const BYTE eStTxt[] = { 0x8B, 0x44, 0x24, 0x04, 0x89, 0x81, 0xE8, 0x00, 0x00, 0x00, 0xC2, 0x04, 0x00 };
    static const BYTE eRefresh[] = { 0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x70, 0x10, 0x01, 0x00 };
    static const BYTE eBtnList[] = { 0x83, 0xEC, 0x24, 0xA1, 0x38, 0xF5, 0xE1, 0x00, 0x8B, 0x4C, 0x24, 0x2C, 0x53, 0x55 };
    static const BYTE eBtnListIdx[] = { 0x89, 0x46, 0x24 };   /* 0x8D6C73 mov [esi+0x24],eax */
    static const BYTE eBtnListRet[] = { 0xC2, 0x08, 0x00 };   /* 0x8D6CBE ret 8 */
    static const BYTE eTabClick[] = { 0x57, 0x56, 0xE8 };     /* 0x8D85F5 push edi (tab) / push esi (RH) / call */
    int ok = 0;

    if (g_allState)
        return g_allState > 0;
    g_allState = -1;
    __try {
        ok = Same(VA_RULE, eRule, sizeof(eRule)) && Same(VA_RULE_JE, eRuleJe, sizeof(eRuleJe)) &&
             Same(VA_RULE_MP, eRuleMp, sizeof(eRuleMp)) && Same(0x008D6BC0, eRuleMpRole, sizeof(eRuleMpRole)) &&
             Same(VA_RULE_SP, eRuleSp, sizeof(eRuleSp)) && Same(FN_SETSPCOST, eSetCost, sizeof(eSetCost)) &&
             Same(FN_ALLOWED, eAllowed, sizeof(eAllowed)) && Same(FN_LOCINDEX, eLoc, sizeof(eLoc)) &&
             Same(FN_STATE_BTN, eStBtn, sizeof(eStBtn)) && Same(FN_STATE_TXT, eStTxt, sizeof(eStTxt)) &&
             RD(VT_WBTN + 0x20) == FN_STATE_BTN && RD(VT_WTXT + 0x20) == FN_STATE_TXT;
        g_allRefreshOk = (BYTE)(RD(VT_EXP_PLAYER + 0x3DC) == FN_MENUREFRESH &&
                                Same(FN_MENUREFRESH, eRefresh, sizeof(eRefresh)));
        g_allBtnOk = (BYTE)(Same(FN_BTNLIST, eBtnList, sizeof(eBtnList)) &&
                            Same(0x008D6C73, eBtnListIdx, sizeof(eBtnListIdx)) &&
                            Same(0x008D6CBE, eBtnListRet, sizeof(eBtnListRet)) &&
                            Same(0x008D85F5, eTabClick, sizeof(eTabClick)) && 0x008D85FC + RD(0x008D85F8) == FN_BTNLIST);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: all unit types (code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_RULE, (void *)Stub_BtnRule, eRule, sizeof(eRule), "Cheat: all unit types (button rule)"))
        return 0;
    {
        static const BYTE eLabelKind[] = { 0xE8, 0x67, 0xAA, 0x08, 0x00 };
        static const BYTE eGetKind[] = { 0x8B, 0x91, 0x80, 0x01, 0x00, 0x00, 0x33, 0xC0, 0x85, 0xD2, 0x56 };
        int kindOk = 0;
        __try {
            kindOk = Same(FN_GETKIND, eGetKind, sizeof(eGetKind));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            kindOk = 0;
        }
        if (kindOk)
            PatchCall(VA_LABELKIND, (void *)Stub_PriceKind, eLabelKind, sizeof(eLabelKind), "Cheat: all unit types (price colour)");
        else
            Log("  [skipped] Cheat: all unit types (price colour) - GetKind does not match");
    }
    if (g_allBtnOk)
        Log("  [ok] Cheat: all unit types (panel opens on a role tab, list 0x8D6AA0)");
    else
        Log("  [skipped] Cheat: all unit types (panel opens on a role tab) - code does not match");
    g_allTicks = ALL_SCAN_TICKS;
    g_allState = 1;
    return 1;
}

static void All_Set(int value)
{
    BYTE v = (BYTE)(value != 0);
    if (v != g_allOn)
        g_allDirty = 1;
    g_allOn = v;
}

static void All_Refresh(DWORD p)
{
    if (g_allRefreshOk && RD(p) == VT_EXP_PLAYER)
        ((MenuRefresh_t)FN_MENUREFRESH)(p, 0);
}

/* hide the role tabs we showed */
static void AllTabsOff(DWORD p)
{
    if (!g_allTabs)
        return;
    __try {
        DWORD rh = RD(p + 0x11070);
        int t;
        AllTabs(rh, 0);
        if (g_allBtnOk && g_allSpIdx >= 0 && rh && RD(rh) == VT_RH && RD(rh + 0x20) == RD(G_SPROLE) && !RDB(p + 0x11418) &&
            (t = RDI(rh + 0x24)) >= 0 && t < g_allNTab)
            ((BtnList_t)FN_BTNLIST)(rh, g_allSpIdx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    g_allTabs = 0;
}

static void AllNotAvailable(void)
{
    if (g_allMate)
        return;
    Cheat_Msg(4000, TR(L"All unit types: not available in this mission", L"Alle Einheiten: in dieser Mission nicht verfügbar"));
}

static void All_Tick(DWORD game, DWORD p)
{
    BYTE dirty = g_allDirty, force = 0;
    int added = 0, n = 0, on = g_allMate ? g_allMate == 2 : g_allOn;

    if (g_allState <= 0 || !p)
        return;
    g_allDirty = 0;
    if (!on) {
        if (!dirty)
            return;
        g_allN = 0;
        AllTabsOff(p);
        __try {
            All_Refresh(p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_allFailed = 1;
            Log("  Cheat: all unit types - exception %08X while switching off", GetExceptionCode());
        }
        return;
    }
    if (g_allFailed) {
        if (dirty)
            AllNotAvailable();
        return;
    }
    if (++g_allAutoWin >= ALL_SCAN_TICKS) {
        g_allAutoWin = 0;
        g_allAutoN = 0;
    }
    if (dirty)
        g_allHold = 0;
    if (!dirty && g_allTabs) {
        __try {
            DWORD rh = RD(p + 0x11070), w;
            if (rh && RD(rh) == VT_RH) {
                int t = RDI(rh + 0x24);
                if ((w = RD(rh + 0x50)) != 0 && RDI(w + 0xE8) == 2) {
                    AllTabs(rh, 1);
                    g_allHold = 0;    /* panel (re)opened */
                }
                if (t >= 0 && t < g_allNTab) {
                    g_allLastTab = t;
                    g_allHold = 0;
                } else if (t == g_allSpIdx && !g_allHold && AllAutoOk()) {
                    force = 1;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_allN = 0;
            g_allFailed = 1;
            Log("  Cheat: all unit types - exception %08X, off for this mission", GetExceptionCode());
            AllTabsOff(p);
            return;
        }
    }
    if (!dirty && !force && ++g_allTicks < ALL_SCAN_TICKS)
        return;
    g_allTicks = 0;
    __try {
        n = AllScan(p, &added);
        if (n < 0) {
            g_allN = 0;
            AllTabsOff(p);
            if (n != g_allLastErr)
                Log("  Cheat: all unit types - not possible here (code %d)", n);
            if (dirty && n < -2)
                AllNotAvailable();
        } else {
            AllTabs(RD(p + 0x11070), 1);
            g_allTabs = 1;
            if (dirty) {
                All_Refresh(p);
                if (!g_allMate)
                    Cheat_Msg(4000, TR(L"Reinforcements: %d more unit types in the role tabs",
                                       L"Verstärkung: %d weitere Einheitentypen in den Reitern"), n);
            }
            if (!g_allHold && !AllAutoTab(p) && force)
                g_allHold = 1;
        }
        g_allLastErr = n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_allN = 0;
        g_allFailed = 1;
        Log("  Cheat: all unit types - exception %08X, off for this mission", GetExceptionCode());
        AllTabsOff(p);
        if (dirty)
            AllNotAvailable();
    }
}

static void All_Reset(void)
{
    g_allN = 0;
    g_allFailed = 0;
    g_allTabs = 0;
    g_allLastErr = 0;
    g_allTicks = ALL_SCAN_TICKS;
    g_allSpIdx = -1;
    g_allNTab = 0;
    g_allUnreach = 0;
    g_allHold = 0;
    g_allAutoOff = 0;
    g_allAutoN = 0;
    g_allAutoWin = 0;
    g_allLogged = 0;
    g_allLogUnreach = -1;
    g_allAutoLogged = 0;              /* g_allLastTab stays */
}

/* co-op: the partner orders like the host (cosame.c) */
int Units_AllOn(void) { return g_cheatActive && g_allOn && g_allN > 0; }
int Units_NoLimit(void) { return g_cheatActive && g_limOn && g_limState > 0; }
int Units_MateReady(void) { return All_Install() && g_allRefreshOk; }

void Units_MateSet(DWORD p, int all, int anew)
{
    BYTE v = (BYTE)(all ? 2 : 1);
    if (v != g_allMate) {
        g_allDirty = (BYTE)(all || g_allMate == 2);
        g_allMate = v;
    }
    g_allTicks = ALL_SCAN_TICKS;             /* look at once */
    if (anew && !g_allDirty)
        All_Refresh(p);
}

void Units_MateTick(DWORD p)
{
    if (g_allMate == 2 || g_allDirty)
        All_Tick(0, p);
}

void Units_MateEnd(void)
{
    All_Reset();
    g_allMate = 0;
    g_allDirty = 0;
}

#define VA_INZONE      0x009887A0
#define G_DZMGR        0x00E1F54C
#define G_UI           0x00E30B08   /* +0x22 byte: drop zone placed */
#define G_TEAMTAB      0x00E30D80
#define G_MAPINFO      0x00E186F4   /* +0x2F0..+0x2FC playable rectangle */
#define G_MAPSCALE     0x00CF6A98
#define DZ_RET_ORDER   0x0094DC71   /* DeployOrder */
#define DZ_RET_EXIT    0x008F7A82
#define DZ_RET_CLICK   0x0090E30B
#define DZ_RET_HOVER   0x00949FDB   /* direct-drop hover */
#define DZ_RET_PLACE   0x0074A4FD   /* server CreateUnit placement (edi = unit) */
#define DZ_RET_SETDZ   0x0070DC48   /* server SetDropzone check (edi = spawner) */

static BYTE g_dzOn;
static volatile BYTE g_dzCoop;
static BYTE g_dzPrompt;
static int g_dzState;
static float g_dzT0 = -1.0f;
static DWORD r_inZone = VA_INZONE + 5;

static int __cdecl Dz_Override(DWORD ret, const float *pos, int team, DWORD callerEdi)
{
    __try {
        DWORD p = RD(G_PLAYER), mission, tbl, m;
        int id, t, idx, cheat = g_dzOn && g_cheatActive;
        float s, x, z;
        if (!p || !pos)
            return 0;
        if (ret == DZ_RET_PLACE || ret == DZ_RET_SETDZ) {
            DWORD own = callerEdi;
            if (own)
                own = ret == DZ_RET_PLACE ? RD(own + 0xC8) : RD(own + 0x70) ? RD(RD(own + 0x70) + 0x1C) : 0;
            if (!own || !(own == p ? cheat : g_dzCoop && RD(own) == 0x00D755F4))   /* EXR_Player: the partner */
                return 0;
            p = own;
        } else if (!cheat && !(g_dzCoop && Mate_Running())) {
            return 0;
        } else if (ret != DZ_RET_ORDER && ret != DZ_RET_EXIT && ret != DZ_RET_CLICK && ret != DZ_RET_HOVER) {
            return 0;
        }
        id = RDB(p + 0xC);
        mission = RD(p + 8);
        tbl = RD(G_TEAMTAB);
        if (!tbl)
            tbl = RD(0x00E30B1C);
        if (id >= 16 || !mission || !tbl)
            return 0;
        t = RDI(mission + id * 0x274 + 0x234);
        idx = t == RDI(tbl) ? 0 : t == RDI(tbl + 4) ? 1 : 2;
        if (idx > 1 || team != idx)
            return 0;
        m = RD(G_MAPINFO);
        if (!m)
            return 0;
        s = RDF(G_MAPSCALE);
        x = pos[0];
        z = pos[2];
        return x >= RDI(m + 0x2F0) * s && x <= RDI(m + 0x2F8) * s && z >= RDI(m + 0x2F4) * s && z <= RDI(m + 0x2FC) * s;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

/* entry of IsInZone: "sub esp,14h / push ebx / push ebp" (5 bytes) */
static __declspec(naked) void Stub_IsInZone(void)
{
    __asm {
        cmp byte ptr [g_dzCoop], 0
        jne iz_ask
        cmp byte ptr [g_dzOn], 0
        je iz_orig
        cmp byte ptr [g_cheatActive], 0
        je iz_orig
    iz_ask:
        push eax
        push ecx
        push edx
        push edi                        /* 4th argument */
        push dword ptr [esp + 0x18]     /* team */
        push eax                        /* pos */
        push dword ptr [esp + 0x18]     /* return address */
        call Dz_Override
        add esp, 0x10
        pop edx
        pop ecx
        test eax, eax
        pop eax
        jnz iz_yes
    iz_orig:
        sub esp, 0x14
        push ebx
        push ebp
        jmp dword ptr [r_inZone]
    iz_yes:
        mov al, 1
        ret 8
    }
}

static int Dz_Install(void)
{
    static const BYTE eEntry[] = { 0x83, 0xEC, 0x14, 0x53, 0x55 };
    static const DWORD k_calls[] = { 0x0094DC6C, 0x008F7A7D, 0x0090E306, 0x00949FD6, 0x0074A4F8, 0x0070DC43 };
    static const BYTE eMap[] = { 0xF3, 0x0F, 0x10, 0x25, 0x98, 0x6A, 0xCF, 0x00, 0xF3, 0x0F, 0x2A, 0x87, 0xF0, 0x02, 0x00, 0x00 };
    int ok = 0, i;
    if (g_dzState)
        return g_dzState > 0;
    g_dzState = -1;
    __try {
        ok = Same(VA_INZONE, eEntry, sizeof(eEntry)) && Same(0x009887C4, eMap, sizeof(eMap)) &&
             RD(0x009887AD) == G_MAPINFO;
        for (i = 0; ok && i < (int)(sizeof(k_calls) / sizeof(k_calls[0])); i++)
            ok = RDB(k_calls[i]) == 0xE8 && k_calls[i] + 5 + RDI(k_calls[i] + 1) == VA_INZONE;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: drop zone anywhere (code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_INZONE, (void *)Stub_IsInZone, eEntry, sizeof(eEntry), "Cheat: drop zone anywhere (zone test)"))
        return 0;
    g_dzState = 1;
    return 1;
}

int Dz_CoopInstall(void) { return Dz_Install(); }
void Dz_Coop(int on)
{
    BYTE v = (BYTE)(on != 0 && g_dzState > 0);
    if (v != g_dzCoop)
        Log("Coop: drop anywhere for the partner %s", v ? "on" : "off");
    g_dzCoop = v;
}

static void Dz_Set(int v)
{
    BYTE on = (BYTE)(v != 0);
    if (on && !g_dzOn) {
        g_dzPrompt = 1;
        g_dzT0 = -1.0f;
    }
    g_dzOn = on;
}

/* Once per switch-on / mission */
static void Dz_Tick(DWORD game, DWORD p)
{
    DWORD mgr, ui, mission, tbl;
    int id, t, idx;
    float now;
    if (g_dzState <= 0 || !g_dzOn || !g_dzPrompt || !p)
        return;
    __try {
        now = RDF(G_NOW);
        if (g_dzT0 < 0.0f || now < g_dzT0)
            g_dzT0 = now;
        if (now - g_dzT0 < 1.0f)
            return;
        g_dzPrompt = 0;
        if (Map_IsCustom())
            return;
        mgr = RD(G_DZMGR);
        ui = RD(G_UI);
        mission = RD(p + 8);
        tbl = RD(G_TEAMTAB);
        id = RDB(p + 0xC);
        if (!mgr || !ui || !mission || !tbl || id >= 16 || !RDB(mgr + 0x54))
            return;
        t = RDI(mission + id * 0x274 + 0x234);
        idx = t == RDI(tbl) ? 0 : t == RDI(tbl + 4) ? 1 : 2;
        if (idx < 2 && RDI(mgr + 0x24 + idx * 0x10) == 0) {
            *(volatile BYTE *)(ui + 0x22) = 0;
            Log("Cheat: drop zone anywhere - the mission has no drop zone here; the next order asks where");
            Cheat_Msg(6000, TR(L"Drop zone anywhere: your next order asks where - click anywhere on the map",
                               L"Absetzzone überall: die nächste Bestellung fragt nach dem Ort - irgendwo auf die Karte klicken"));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("  Cheat: drop zone anywhere - exception %08X in tick", GetExceptionCode());
    }
}

static void Dz_Reset(void)
{
    g_dzPrompt = 1;
    g_dzT0 = -1.0f;
}

static const CheatItem k_items[] = {
    { "NoUnitLimits", { L"No unit limits", L"Keine Einheiten-Limits" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      Lim_Install, Lim_Set, Lim_Tick, NULL, NULL },
    { "AllUnits", { L"All unit types (like MP)", L"Alle Einheiten (wie MP)" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      All_Install, All_Set, All_Tick, NULL, All_Reset },
    { "DropZoneAnywhere", { L"Drop zone anywhere", L"Absetzzone überall" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      Dz_Install, Dz_Set, Dz_Tick, NULL, Dz_Reset },
};

int ModLimits_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
