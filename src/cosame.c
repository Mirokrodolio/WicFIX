/* co-op: the partner orders the same units as the host */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cheatmod.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define VT_EXP_PLAYER 0x00D4397C
#define VT_EXR_PLAYER 0x00D755F4
#define VT_EXG_SUPPORT 0x00D83BD0
#define VT_RH         0x00D4B0CC    /* order menu = [p+0x11070] */
#define VT_TAH        0x00D4B5F8    /* aid menu = [p+0x1106C] */
#define VT_HUD        0x00D4DCCC
#define G_TYPES       0x00E30B3C
#define G_UIH         0x00E30B08    /* +0x2C own side */
#define G_SPROLE      0x00E9FF6C
#define FN_SETCOST    0x009622B0
#define FN_BTNLIST    0x008D6AA0
#define MISSION_NUKE  0x849809AE
#define KIND_REBATED  1
#define KIND_LIMITED  4
#define MAXUNIT 80
#define MAXAID  30

typedef struct UnitRow { DWORD hash; int cost, kind, left; } UnitRow;
typedef struct AidRow { DWORD hash; int cat; } AidRow;

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }
static int s_have, s_errs;

static void Oops(const char *what, DWORD code)
{
    if (s_errs++ < 10)
        Log("Coop: exception %08X, %s", code, what);
}

/* unit types */
static DWORD FindType(DWORD hash)
{
    DWORD n = RD(RD(G_TYPES) + 8);
    int i;
    for (i = 0; n && i < 64; i++) {
        int k = RDI(n + 4);
        if ((int)hash == k)
            return RD(n);
        n = RD(n + ((int)hash < k ? 8 : 0xC));
    }
    return 0;
}

static int Offer(DWORD t, int *cost, int *kind)
{
    DWORD role = RD(G_SPROLE), a = RD(t + 0x18C), b = RD(t + 0x17C);
    int i, n = RDI(t + 0x180), nb = RDI(t + 0x170);
    *cost = -1;
    *kind = 0;
    for (i = 0; i < nb && i < 64; i++)
        if (RD(b + i * 4) == role)
            return -1;
    for (i = 0; i < n && i < 64; i++)
        if (RD(a + i * 12) == role) {
            *cost = RDI(a + i * 12 + 4);
            *kind = RDI(a + i * 12 + 8);
            return 1;
        }
    return 0;
}

static void SetCost(DWORD ut, int cost, int kind)
{
    __asm {
        push kind
        push cost
        mov eax, ut
        mov ecx, FN_SETCOST
        call ecx
    }
}

static void Recolour(DWORD p)
{
    DWORD rh = PtrOk(p) ? RD(p + 0x11070) : 0;
    if (PtrOk(rh) && RD(rh) == VT_RH)
        *(volatile BYTE *)(rh + 0x34) = 1;
}

/* host */
static UnitRow s_unit[MAXUNIT];
static AidRow s_aid[MAXAID];
static int s_nUnit, s_nAid, s_all;
static DWORD s_unitNo, s_aidNo;
static int s_said[3];
static struct { DWORD unitNo, aidNo; DWORD aid[MAXAID]; int nAid, part[3]; } s_to[16];
static volatile BYTE s_rule;

void Same_Begin(int on)
{
    memset(s_to, 0, sizeof(s_to));
    memset(s_said, 0, sizeof(s_said));
    s_nUnit = s_nAid = s_all = 0;
    s_unitNo = s_aidNo = 1;
    s_errs = 0;
    s_rule = (BYTE)(on && s_have);
}

void Same_NewMate(int slot)
{
    memset(&s_to[slot], 0, sizeof(s_to[slot]));
    memcpy(s_to[slot].part, s_said, sizeof(s_said));
}

/* the script switches a part of the display for everybody */
void Same_Part(DWORD part, DWORD state)
{
    int i;
    if (part != 1 && part != 2)
        return;
    s_said[part] = (int)state;
    for (i = 0; i < 16; i++)
        s_to[i].part[part] = (int)state;
}

static void ScanUnits(void)
{
    static UnitRow u[MAXUNIT];
    DWORD st[64], n = RD(RD(G_TYPES) + 8);
    int k = 0, sp = 0, guard = 0, team = RDI(RD(G_UIH) + 0x2C), all = Units_AllOn(), noLimit = Units_NoLimit();
    memset(u, 0, sizeof(u));
    while ((n || sp) && guard++ < 1024 && k < MAXUNIT) {
        DWORD t;
        while (n) {
            if (sp >= 64)
                return;
            st[sp++] = n;
            n = RD(n + 8);
        }
        n = st[--sp];
        t = RD(n);
        if (t && RDI(t + 0xC0) == team && RD(t + 0xF4) && Offer(t, &u[k].cost, &u[k].kind)) {
            u[k].hash = RD(n + 4);
            if (u[k].kind == KIND_LIMITED && noLimit)
                u[k].kind = KIND_REBATED;
            u[k].left = u[k].kind == KIND_LIMITED ? RDI(t + 0x260) : 0;
            k++;
        } else
            memset(&u[k], 0, sizeof(u[k]));
        n = RD(n + 0xC);
    }
    if (k == s_nUnit && all == s_all && memcmp(u, s_unit, k * sizeof(u[0])) == 0)
        return;
    memcpy(s_unit, u, sizeof(u));
    s_nUnit = k;
    s_all = all;
    s_unitNo++;
}

static void ScanAids(DWORD p)
{
    AidRow a[MAXAID];
    DWORD h = RD(p + 0x1106C);
    int i, j, k = 0;
    if (!PtrOk(h) || RD(h) != VT_TAH)
        return;
    memset(a, 0, sizeof(a));
    for (i = 0; i < MAXAID; i++) {
        DWORD e = RD(h + 0x1F8 + i * 4), hash = PtrOk(e) ? RD(e) : 0;
        for (j = 0; j < k && a[j].hash != hash; j++)
            ;
        if (!hash || hash == MISSION_NUKE || j < k)
            continue;
        a[k].hash = hash;
        a[k++].cat = RDI(e + 0x14);
    }
    if (k == s_nAid && memcmp(a, s_aid, sizeof(a)) == 0)
        return;
    memcpy(s_aid, a, sizeof(a));
    s_nAid = k;
    s_aidNo++;
}

/* EXG_Support::SetCooldownFinished 0x715680: eax = hash, push support, ret 4 */
static void Ready(DWORD sup, DWORD hash)
{
    __asm {
        mov eax, hash
        push sup
        mov ecx, 0x00715680
        call ecx
    }
}

static void SendUnits(int slot, DWORD ip)
{
    char c[200];
    int i, n = 0;
    sprintf(c, "wf!units %d %d", s_all, s_nUnit);
    Story_Command(ip, c);
    for (i = 0; i < s_nUnit; i++) {
        n += sprintf(c + n, "%s%lX,%d,%d,%d;", n ? "" : "wf!unit ", s_unit[i].hash, s_unit[i].cost, s_unit[i].kind, s_unit[i].left);
        if (n > 140 || i == s_nUnit - 1) {
            Story_Command(ip, c);
            n = 0;
        }
    }
    if (!s_to[slot].unitNo)
        Log("Coop: slot %d can order what the host can: %d unit types%s", slot, s_nUnit, s_all ? ", all types" : "");
    s_to[slot].unitNo = s_unitNo;
}

static void SendAids(int slot, DWORD gp, DWORD ip)
{
    char c[200];
    int i, j, n = 0;
    sprintf(c, "wf!aids %d", s_nAid);
    Story_Command(ip, c);
    for (i = 0; i < s_nAid; i++) {
        n += sprintf(c + n, "%s%lX,%d;", n ? "" : "wf!aid ", s_aid[i].hash, s_aid[i].cat);
        if (n > 140 || i == s_nAid - 1) {
            Story_Command(ip, c);
            n = 0;
        }
    }
    for (i = 0; i < s_nAid; i++) {
        for (j = 0; j < s_to[slot].nAid && s_to[slot].aid[j] != s_aid[i].hash; j++)
            ;
        if (j == s_to[slot].nAid && RD(gp + 0x20) == VT_EXG_SUPPORT)
            Ready(gp + 0x20, s_aid[i].hash);
    }
    Log("Coop: slot %d can call what the host can: %d tactical aids (before: %d)", slot, s_nAid, s_to[slot].nAid);
    for (i = 0; i < s_nAid; i++)
        s_to[slot].aid[i] = s_aid[i].hash;
    s_to[slot].nAid = s_nAid;
    s_to[slot].aidNo = s_aidNo;
}

/* server tick, for every partner who is in the mission. cutscene */
void Same_Tick(DWORD p, int slot, DWORD gp, DWORD ip, int cutscene)
{
    DWORD hud;
    int i;
    if (!s_rule)
        return;
    __try {
        ScanUnits();
        ScanAids(p);
        if (s_to[slot].unitNo != s_unitNo)
            SendUnits(slot, ip);
        if (s_to[slot].aidNo != s_aidNo)
            SendAids(slot, gp, ip);
        hud = RD(p + 0xFC);
        for (i = 1; !cutscene && PtrOk(hud) && RD(hud) == VT_HUD && i <= 2; i++) {
            int st = RDI(hud + 0x30 + i * 4);
            if (st == 0 && s_to[slot].part[i] != 0) {
                s_to[slot].part[i] = 0;
                Story_Part(ip, i, 0);
                Log("Coop: slot %d sees the %s menu like the host", slot, i == 1 ? "order" : "aid");
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Oops("the partner gets the host's menus", GetExceptionCode());
    }
}

/* EXG_Spawner::SetPayload 0x70D82A, the order is paid */
static void __cdecl OnPayload(DWORD ip, DWORD list)
{
    int i, n, cost, kind, took = 0;
    __try {
        if (!s_rule || !PtrOk(ip) || RD(ip) != VT_EXR_PLAYER || Units_NoLimit())
            return;
        n = RDI(list);
        for (i = 0; i < n && i < 32; i++) {
            DWORD t = RD(RD(list + 0xC) + i * 4);
            if (Offer(t, &cost, &kind) == 1 && kind == KIND_LIMITED && RDI(t + 0x260) > 0) {
                *(volatile int *)(t + 0x260) = RDI(t + 0x260) - 1;
                took++;
            }
        }
        if (took)
            Recolour(RD(G_PLAYER));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Oops("the partner's order is counted", GetExceptionCode());
    }
}

static DWORD r_payload = 0x0070D832;
static __declspec(naked) void Stub_Payload(void)
{
    __asm {
        pushad
        mov eax, dword ptr [esp + 32 + 0x34]
        push ebp
        push eax
        call OnPayload
        add esp, 8
        popad
        mov ecx, dword ptr [esp + 0x14]
        mov edx, dword ptr [esp + 0x30]
        jmp dword ptr [r_payload]
    }
}

/* partner */
static volatile BYTE s_mate;
static UnitRow s_inUnit[MAXUNIT];
static AidRow s_inAid[MAXAID];
static int s_nIn, s_wantIn, s_inAll, s_nInAid, s_wantInAid;
static int s_told;

void Same_Mate(int on)
{
    BYTE v = (BYTE)(on && s_have);
    if (s_mate && !v) {
        Units_MateEnd();
        Aids_MateEnd();
    }
    if (v && !s_mate)
        Units_MateEnd();
    s_nIn = s_nInAid = s_told = s_inAll = 0;
    s_wantIn = s_wantInAid = -1;
    s_errs = 0;
    s_mate = v;
}

static void ApplyUnits(void)
{
    DWORD p = RD(G_PLAYER);
    int i, cost, kind, menu = 0, left = 0, unknown = 0;
    s_wantIn = -1;
    if (!PtrOk(p) || RD(p) != VT_EXP_PLAYER)
        return;
    for (i = 0; i < s_nIn; i++) {
        const UnitRow *u = &s_inUnit[i];
        DWORD t = FindType(u->hash);
        int has;
        if (!t) {
            unknown++;
            continue;
        }
        has = Offer(t, &cost, &kind);
        if (u->cost < 0 ? has != -1 : has != 1 || cost != u->cost || kind != u->kind) {
            SetCost(t, u->cost, u->kind);
            menu++;
        }
        if (u->kind == KIND_LIMITED && RDI(t + 0x260) != u->left) {
            *(volatile int *)(t + 0x260) = u->left;
            left++;
        }
    }
    if (!s_told || unknown)
        Log("Coop: orders like the host: %d unit types%s, %d unknown", s_nIn, s_inAll ? ", all types" : "", unknown);
    s_told = 1;
    Sp_Enter();
    __try {
        Units_MateSet(p, s_inAll, menu);
    } __finally {
        Sp_Leave();
    }
    if (left)
        Recolour(p);
}

static void ApplyAids(void)
{
    DWORD p = RD(G_PLAYER), hash[MAXAID];
    int cat[MAXAID], i, r;
    s_wantInAid = -1;
    if (!PtrOk(p) || RD(p) != VT_EXP_PLAYER)
        return;
    for (i = 0; i < s_nInAid; i++) {
        hash[i] = s_inAid[i].hash;
        cat[i] = s_inAid[i].cat;
    }
    r = Aids_MateSet(p, hash, cat, s_nInAid);
    Log("Coop: tactical aid like the host: %d (%d now in the menu)", s_nInAid, r);
}

/* what follows "wf!"; 1 = it was for us */
int Same_Command(const char *c)
{
    int a, n;
    if (strncmp(c, "unit", 4) != 0 && strncmp(c, "aid", 3) != 0)
        return 0;
    if (!s_mate)
        return 1;
    __try {
        if (sscanf(c, "units %d %d", &a, &n) == 2) {
            s_inAll = a != 0;
            s_wantIn = n;
            s_nIn = 0;
        } else if (sscanf(c, "aids %d", &n) == 1) {
            s_wantInAid = n;
            s_nInAid = 0;
        } else if (strncmp(c, "unit ", 5) == 0) {
            for (c += 5; s_nIn < MAXUNIT && sscanf(c, "%lx,%d,%d,%d;", &s_inUnit[s_nIn].hash, &s_inUnit[s_nIn].cost, &s_inUnit[s_nIn].kind,
                                                   &s_inUnit[s_nIn].left) == 4; c++) {
                s_nIn++;
                if ((c = strchr(c, ';')) == NULL)
                    break;
            }
        } else if (strncmp(c, "aid ", 4) == 0) {
            for (c += 4; s_nInAid < MAXAID && sscanf(c, "%lx,%d;", &s_inAid[s_nInAid].hash, &s_inAid[s_nInAid].cat) == 2; c++) {
                s_nInAid++;
                if ((c = strchr(c, ';')) == NULL)
                    break;
            }
        }
        if (s_wantIn >= 0 && s_nIn >= s_wantIn)
            ApplyUnits();
        if (s_wantInAid >= 0 && s_nInAid >= s_wantInAid)
            ApplyAids();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_wantIn = s_wantInAid = -1;
        Oops("the host's menus are taken over", GetExceptionCode());
    }
    return 1;
}

int Same_MateOn(void) { return s_mate != 0; }

void Same_MateFrame(void)
{
    DWORD p = RD(G_PLAYER);
    if (!s_mate || !s_told || !PtrOk(p) || RD(p) != VT_EXP_PLAYER)
        return;
    Sp_Enter();
    __try {
        Units_MateTick(p);
    } __finally {
        Sp_Leave();
    }
}

/* instead of the three "call 0x8D6AA0": menu opened, menu anew, click on a tab */
static void __stdcall Hook_BtnList(DWORD rh, int list)
{
    typedef void(__stdcall *List_t)(DWORD, int);
    if (!s_mate) {
        ((List_t)FN_BTNLIST)(rh, list);
        return;
    }
    Sp_Enter();
    __try {
        ((List_t)FN_BTNLIST)(rh, list);
    } __finally {
        Sp_Leave();
    }
}

/* 0x8D8247, menu opened: cmp byte [ecx+11418h],0 / je "hide the four branch tabs" */
static DWORD r_tabs = 0x008D8254, r_noTabs = 0x008D8442;
static __declspec(naked) void Stub_Tabs(void)
{
    __asm {
        cmp byte ptr [s_mate], 0
        jne no
        cmp byte ptr [ecx + 0x11418], 0
        je no
        jmp dword ptr [r_tabs]
    no:
        jmp dword ptr [r_noTabs]
    }
}

/* 0x8D6490 */
static DWORD r_tabKey = 0x008D6496;
static __declspec(naked) void Stub_TabKey(void)
{
    __asm {
        cmp byte ptr [s_mate], 0
        jne no
        sub esp, 0x24
        mov eax, dword ptr [ecx + 4]
        jmp dword ptr [r_tabKey]
    no:
        ret 4
    }
}

/* install */
enum { H_PAYLOAD, H_OPEN, H_ANEW, H_TAB, H_TABS, H_TABKEY, H_COUNT };
static const struct { DWORD va; BYTE n, b[14]; int call; const char *what; } k_hook[H_COUNT] = {
    { 0x0070D82A, 8, { 0x8B,0x4C,0x24,0x14,0x8B,0x54,0x24,0x30 }, 0, "Coop: orders of the partner" },
    { 0x008D823C, 5, { 0xE8,0x5F,0xE8,0xFF,0xFF }, 1, "Coop partner: order menu opened" },
    { 0x008D76D6, 5, { 0xE8,0xC5,0xF3,0xFF,0xFF }, 1, "Coop partner: order menu anew" },
    { 0x008D85F7, 5, { 0xE8,0xA4,0xE4,0xFF,0xFF }, 1, "Coop partner: order menu, tab" },
    { 0x008D8247, 13, { 0x80,0xB9,0x18,0x14,0x01,0x00,0x00,0x0F,0x84,0xEE,0x01,0x00,0x00 }, 0, "Coop partner: order menu, tabs" },
    { 0x008D6490, 6, { 0x83,0xEC,0x24,0x8B,0x41,0x04 }, 0, "Coop partner: order menu, tab keys" },
};
static const struct { DWORD va; BYTE n, b[12]; const char *what; } k_sig[] = {
    { 0x0070D832, 6, { 0x89,0x4A,0x38,0xB0,0x01,0x5F }, "order accepted" },
    { FN_SETCOST, 12, { 0x53,0x55,0x8B,0x6C,0x24,0x0C,0x85,0xED,0x56,0x57,0x8B,0xF8 }, "price of a unit" },
    { 0x00715680, 9, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x8B,0x55,0x08 }, "aid is ready" },
    { 0x008D8254, 6, { 0x8B,0x15,0x10,0x0B,0xE3,0x00 }, "tabs shown" },
    { 0x008D8442, 5, { 0x8B,0x4B,0x40,0x8B,0x01 }, "tabs hidden" },
    { 0x00983520, 5, { 0xA1,0x38,0xF5,0xE1,0x00 }, "role is valid" },
};

int Same_Install(void)
{
    void *const fn[H_COUNT] = { (void *)Stub_Payload, (void *)Hook_BtnList, (void *)Hook_BtnList, (void *)Hook_BtnList, (void *)Stub_Tabs, (void *)Stub_TabKey };
    int i, bad = !Units_MateReady() || !Aids_MateReady();
    if (bad)
        Log("  [skipped] Coop: the partner cannot order like the host (menus not verified)");
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            bad = 1;
        }
    for (i = 0; !bad && i < H_COUNT; i++)
        if (!(k_hook[i].call ? PatchCall(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)
                             : Cheat_JmpPatch(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)))
            bad = 1;
    s_have = !bad;
    return s_have;
}
