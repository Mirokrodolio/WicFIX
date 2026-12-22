/* instant tactical aid */
#include "cheatmod.h"

#define VT_BARRAGE    0x00D875C8   /* EXG_SupportBarrage */
#define TA_RET_CHILD  0x007166BC
#define TA_GRPMAX     16
#define WRF(a, v) (*(volatile float *)(DWORD)(a) = (float)(v))

static BYTE g_taOn;
static BYTE g_mTaOn;
static int s_taState;    /* 0 = not tried, 1 = hooks in, -1 = failed */

static DWORD r_taA = 0x00BB5D1A, r_taB = 0x00BB6211, r_taC = 0x00BB629A;

/* The strike being created */
static struct {
    DWORD owner;
    float t;
    float d;
    int n;
    DWORD bar[TA_GRPMAX];
} s_grp;

/* One part's activation start */
static void Ta_Place(DWORD b, float now, float d)
{
    DWORD def = RD(b + 0x1C);
    float ini = RDF(def + 0xD8), k = ini + RDF(def + 0x34);
    if (d >= 0.0f && d < k)
        k = d;
    if (!(k > 0.0f))
        k = 0.0f;
    WRF(b + 0x58, now + ini - k);
}

/* From Stub_TaA */
static void __cdecl Ta_Created(DWORD b, DWORD def, DWORD ret)
{
    float now, total;
    DWORD owner;
    int i;
    __try {
        now = RDF(G_NOW);
        owner = RD(b + 0x28);
        if (ret != TA_RET_CHILD || !s_grp.n || s_grp.n >= TA_GRPMAX || s_grp.owner != owner || s_grp.t != now) {
            s_grp.owner = owner;   /* a new strike */
            s_grp.t = now;
            s_grp.d = -1.0f;
            s_grp.n = 0;
        }
        s_grp.bar[s_grp.n++] = b;
        total = RDF(def + 0xD8) + RDF(def + 0x34);
        if (RDI(def + 0x44) > 0 && total >= 0.0f && (s_grp.d < 0.0f || total < s_grp.d))
            s_grp.d = total;
        WRF(b + 0x54, now);   /* marker at once */
        for (i = 0; i < s_grp.n; i++) {
            DWORD m = s_grp.bar[i];
            if (RD(m) == VT_BARRAGE && RD(m + 0x28) == owner)
                Ta_Place(m, now, s_grp.d);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_grp.n = 0;
    }
}

static __declspec(naked) void Stub_TaA(void)   /* 0xBB5D12, barrage ctor */
{
    __asm {
        mov byte ptr [ebp + 0x5C], 0
        mov byte ptr [ebp + 0x5D], 0
        cmp byte ptr [g_cheatActive], 0
        je ta_a_back
        push eax
        mov eax, dword ptr [ebp + 0x28]         /* owner EXG_Player */
        test eax, eax
        jz ta_a_pop
        mov eax, dword ptr [eax + 0x1C]         /* its IPlayer */
        test eax, eax
        jz ta_a_pop
        cmp eax, dword ptr ds:[0x00E30B00]      /* local human */
        jne ta_a_mate
        cmp byte ptr [g_taOn], 0
        je ta_a_pop
        jmp ta_a_go
    ta_a_mate:
        cmp eax, dword ptr [g_mateP]
        jne ta_a_pop
        cmp byte ptr [g_mTaOn], 0
        je ta_a_pop
    ta_a_go:
        pop eax
        pushad                                  /* eax/ecx/edx are live here */
        sub esp, 0x80
        movups xmmword ptr [esp], xmm0
        movups xmmword ptr [esp + 0x10], xmm1
        movups xmmword ptr [esp + 0x20], xmm2
        movups xmmword ptr [esp + 0x30], xmm3
        movups xmmword ptr [esp + 0x40], xmm4
        movups xmmword ptr [esp + 0x50], xmm5
        movups xmmword ptr [esp + 0x60], xmm6
        movups xmmword ptr [esp + 0x70], xmm7
        push dword ptr [esp + 0xB4]             /* ctor return address */
        push edi                                /* def */
        push ebp                                /* barrage */
        call Ta_Created
        add esp, 12
        movups xmm0, xmmword ptr [esp]
        movups xmm1, xmmword ptr [esp + 0x10]
        movups xmm2, xmmword ptr [esp + 0x20]
        movups xmm3, xmmword ptr [esp + 0x30]
        movups xmm4, xmmword ptr [esp + 0x40]
        movups xmm5, xmmword ptr [esp + 0x50]
        movups xmm6, xmmword ptr [esp + 0x60]
        movups xmm7, xmmword ptr [esp + 0x70]
        add esp, 0x80
        popad
        jmp dword ptr [r_taA]
    ta_a_pop:
        pop eax
    ta_a_back:
        jmp dword ptr [r_taA]
    }
}

static __declspec(naked) void Stub_TaB(void)   /* 0xBB620C, activation */
{
    __asm {
        cmp byte ptr [g_cheatActive], 0
        je ta_b_orig
        push eax
        mov eax, dword ptr [ebx + 0x28]
        test eax, eax
        jz ta_b_other
        mov eax, dword ptr [eax + 0x1C]
        test eax, eax
        jz ta_b_other
        cmp eax, dword ptr ds:[0x00E30B00]
        jne ta_b_mate
        cmp byte ptr [g_taOn], 0
        je ta_b_other
        jmp ta_b_go
    ta_b_mate:
        cmp eax, dword ptr [g_mateP]
        jne ta_b_other
        cmp byte ptr [g_mTaOn], 0
        je ta_b_other
    ta_b_go:
        pop eax
        movss xmm1, xmm0
        subss xmm1, dword ptr [edi + 0x34]
        maxss xmm1, dword ptr [ebx + 0x58]
        movss dword ptr [ebx + 0x58], xmm1
        addss xmm1, dword ptr [edi + 0x34]
        subss xmm1, xmm0                        /* first shot - now; 0xBB6211 adds now again */
        comiss xmm0, dword ptr [ebx + 0x60]
        jae ta_b_back
        movss dword ptr [ebx + 0x60], xmm0
    ta_b_back:
        jmp dword ptr [r_taB]
    ta_b_other:
        pop eax
    ta_b_orig:
        movss xmm1, dword ptr [edi + 0x34]
        jmp dword ptr [r_taB]
    }
}

static __declspec(naked) void Stub_TaC(void)   /* 0xBB6292, own-team notify */
{
    __asm {
        cmp byte ptr [g_cheatActive], 0
        je ta_c_orig
        mov edx, dword ptr [ebx + 0x28]
        test edx, edx
        jz ta_c_orig
        mov edx, dword ptr [edx + 0x1C]
        test edx, edx
        jz ta_c_orig
        cmp edx, dword ptr ds:[0x00E30B00]
        jne ta_c_mate
        cmp byte ptr [g_taOn], 0
        je ta_c_orig
        jmp ta_c_go
    ta_c_mate:
        cmp edx, dword ptr [g_mateP]
        jne ta_c_orig
        cmp byte ptr [g_mTaOn], 0
        je ta_c_orig
    ta_c_go:
        fld dword ptr ds:[0x00E17CE4]
        fsub dword ptr [ebx + 0x58]
        jmp ta_c_tail
    ta_c_orig:
        fldz
    ta_c_tail:
        mov edx, dword ptr [ebx + 0x8C]
        jmp dword ptr [r_taC]
    }
}

static int Ta_Install(void)
{
    static const BYTE eA[] = { 0xC6, 0x45, 0x5C, 0x00, 0xC6, 0x45, 0x5D, 0x00 };
    static const BYTE eB[] = { 0xF3, 0x0F, 0x10, 0x4F, 0x34 };
    static const BYTE eC[] = { 0xD9, 0xEE, 0x8B, 0x93, 0x8C, 0x00, 0x00, 0x00 };
    /* context: ctor prologue */
    static const BYTE ePro[] = { 0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x56, 0x57 };
    static const BYTE ePush[] = { 0x50, 0x89, 0x11, 0xE8, 0x33, 0xBB, 0x84, 0xFF };   /* push eax; ...; call 0x4017D0 */
    static const BYTE eRet4[] = { 0xC2, 0x04, 0x00 };                                 /* 0x401850 / 0x40185E */
    static const BYTE eVt[] = { 0xC7, 0x45, 0x00, 0xC8, 0x75, 0xD8, 0x00 };
    static const BYTE eOwner[] = { 0x89, 0x55, 0x28 };
    static const BYTE eCount[] = { 0x8B, 0x47, 0x44 };                                /* 0xBB5CC0 mov eax,[edi+0x44] */
    static const BYTE eBeforeA[] = { 0xF3, 0x0F, 0x10, 0x87, 0xD8, 0x00, 0x00, 0x00,
                                     0xF3, 0x0F, 0x58, 0x05, 0xE4, 0x7C, 0xE1, 0x00, 0xF3, 0x0F, 0x11, 0x45, 0x58 };
    static const BYTE eAfterA[] = { 0xC6, 0x45, 0x5E, 0x00, 0xF3, 0x0F, 0x10, 0x87, 0xB0, 0x01, 0x00, 0x00 };
    /* children: 0x716590 calls the ctor at 0x7166B7 */
    static const BYTE eChild[] = { 0xE8, 0x94, 0xF5, 0x49, 0x00 };
    static const BYTE eKeyTba[] = { 0x68, 0x90, 0xEA, 0xD3, 0x00 };   /* 0x956FFB "myTimeBeforeActivation" */
    static const BYTE eRegTba[] = { 0x68, 0xA8, 0xEA, 0xD3, 0x00, 0x8B, 0xCF, 0xF3, 0x0F, 0x11, 0x43, 0x34 };   /* 0x957024 */
    static const BYTE eKeyIni[] = { 0x68, 0xC4, 0xEA, 0xD3, 0x00 };   /* 0x95704F "myInitialTimeDelay" */
    static const BYTE eRegIni[] = { 0x68, 0xD8, 0xEA, 0xD3, 0x00, 0x8B, 0xCF, 0xF3, 0x0F, 0x11, 0x83, 0xD8, 0x00, 0x00, 0x00 };   /* 0x95707A */
    static const BYTE eKeyN[] = { 0x68, 0x10, 0xEB, 0xD3, 0x00 };     /* 0x9570F4 "myNumberOfProjectiles" */
    static const BYTE eRegN[] = { 0x6A, 0x01, 0x68, 0x28, 0xEB, 0xD3, 0x00, 0x8B, 0xCF, 0x89, 0x43, 0x44 };   /* 0x957112 */
    /* LOS check (comiss xmm0,[ebx+0x60]) */
    static const BYTE eLos[] = { 0xF3, 0x0F, 0x10, 0x05, 0xE4, 0x7C, 0xE1, 0x00, 0x0F, 0x2F, 0x43, 0x60 };
    static const BYTE eAct[] = { 0xF3, 0x0F, 0x10, 0x05, 0xE4, 0x7C, 0xE1, 0x00, 0xF3, 0x0F, 0x10, 0x4B, 0x58, 0x0F, 0x2F, 0xC8 };
    static const BYTE eBeforeB[] = { 0x8B, 0x7B, 0x1C };
    static const BYTE eAfterB[] = { 0xF3, 0x0F, 0x58, 0xC8, 0xF3, 0x0F, 0x11, 0x4B, 0x4C };
    static const BYTE eChain[] = { 0x8B, 0x53, 0x28, 0x8B, 0x4A, 0x1C };
    static const BYTE eAfterC[] = { 0x6A, 0x00, 0x6A, 0x01, 0x83, 0xEC, 0x10, 0xD9, 0x5C, 0x24, 0x0C };
    static const BYTE eLate[] = { 0xF3, 0x0F, 0x10, 0x05, 0xE4, 0x7C, 0xE1, 0x00, 0xF3, 0x0F, 0x5C, 0x43, 0x58 };
    int ok = 0;

    if (s_taState)
        return s_taState > 0;
    s_taState = -1;
    __try {
        ok = memcmp((void *)0x00BB5C50, ePro, sizeof(ePro)) == 0 &&
             memcmp((void *)0x00BB5C95, ePush, sizeof(ePush)) == 0 &&
             memcmp((void *)0x00401850, eRet4, sizeof(eRet4)) == 0 &&
             memcmp((void *)0x0040185E, eRet4, sizeof(eRet4)) == 0 &&
             memcmp((void *)0x00BB5C7F, eVt, sizeof(eVt)) == 0 &&
             memcmp((void *)0x00BB5C89, eOwner, sizeof(eOwner)) == 0 &&
             memcmp((void *)0x00BB5CC0, eCount, sizeof(eCount)) == 0 &&
             memcmp((void *)0x00BB5CFD, eBeforeA, sizeof(eBeforeA)) == 0 &&
             memcmp((void *)0x00BB5D1A, eAfterA, sizeof(eAfterA)) == 0 &&
             memcmp((void *)0x007166B7, eChild, sizeof(eChild)) == 0 &&
             memcmp((void *)0x00956FFB, eKeyTba, sizeof(eKeyTba)) == 0 &&
             memcmp((void *)0x00957024, eRegTba, sizeof(eRegTba)) == 0 &&
             memcmp((void *)0x0095704F, eKeyIni, sizeof(eKeyIni)) == 0 &&
             memcmp((void *)0x0095707A, eRegIni, sizeof(eRegIni)) == 0 &&
             memcmp((void *)0x009570F4, eKeyN, sizeof(eKeyN)) == 0 &&
             memcmp((void *)0x00957112, eRegN, sizeof(eRegN)) == 0 &&
             memcmp((void *)0x00BB5FE7, eLos, sizeof(eLos)) == 0 &&
             memcmp((void *)0x00BB61E9, eAct, sizeof(eAct)) == 0 &&
             memcmp((void *)0x00BB6209, eBeforeB, sizeof(eBeforeB)) == 0 &&
             memcmp((void *)0x00BB6211, eAfterB, sizeof(eAfterB)) == 0 &&
             memcmp((void *)0x00BB6231, eChain, sizeof(eChain)) == 0 &&
             memcmp((void *)0x00BB629A, eAfterC, sizeof(eAfterC)) == 0 &&
             memcmp((void *)0x00BB64AD, eLate, sizeof(eLate)) == 0 &&
             memcmp((void *)0x00BB5D12, eA, sizeof(eA)) == 0 &&
             memcmp((void *)0x00BB620C, eB, sizeof(eB)) == 0 &&
             memcmp((void *)0x00BB6292, eC, sizeof(eC)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: instant tactical aid (barrage code does not match)");
        return 0;
    }
    /* all three or none */
    if (!Cheat_JmpPatch(0x00BB5D12, (void *)Stub_TaA, eA, sizeof(eA), "Cheat: instant tactical aid (barrage start)") ||
        !Cheat_JmpPatch(0x00BB620C, (void *)Stub_TaB, eB, sizeof(eB), "Cheat: instant tactical aid (activation)") ||
        !Cheat_JmpPatch(0x00BB6292, (void *)Stub_TaC, eC, sizeof(eC), "Cheat: instant tactical aid (animation)"))
        return 0;
    s_taState = 1;
    return 1;
}

static void Ta_Set(int value)
{
    g_taOn = (BYTE)(value != 0 && s_taState == 1);
}

void Partner_Ta(int on)
{
    g_mTaOn = (BYTE)(on != 0 && s_taState == 1);
}

static void Ta_Reset(void)
{
    s_grp.n = 0;
}

static const CheatItem k_items[] = {
    { "InstantTacticalAid", { L"Tactical aid hits instantly", L"Hilfswaffen schlagen sofort ein" }, CG_COMBAT, CK_TOGGLE,
      NULL, 0, Ta_Install, Ta_Set, NULL, NULL, Ta_Reset,
      CF_MPOK, NULL, 0, { L"Instant TA", L"TA sofort" } },
};

int ModTa_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
