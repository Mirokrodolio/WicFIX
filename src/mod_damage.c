/* damage multipliers */
#include "cheatmod.h"

#define VA_HOOK      0x0071E691
#define VA_BACK      0x0071E699
#define VA_NODAMAGE  0x0071E92F
#define FN_SAMETEAM  0x00970920

static BYTE g_dmgOn;
static BYTE g_dmgOneHit;      /* item "EinTrefferKills" */
static DWORD g_dmgFactor = 1;
static int g_dmgState;        /* 0 = not tried, 1 = hook installed, -1 = failed */
static BYTE g_takenOn;
static DWORD g_takenDiv = 1;
static BYTE g_mDmgOn, g_mOneHit, g_mTakenOn;
static DWORD g_mFactor = 1, g_mTakenDiv = 1;

static BYTE g_allyMode;          /* item "AllyProtection" */
static BYTE g_hardOn;
static DWORD g_hardQ = 4;        /* enemy damage in quarters: 4 = normal, 5, 6, 8 */

static DWORD r_dmgBack = VA_BACK;
static DWORD r_dmgNone = VA_NODAMAGE;
static DWORD k_sameTeam = FN_SAMETEAM;

static const DWORD k_factors[] = { 1, 2, 3, 5, 10 };
static const wchar_t *const k_factorNames[][2] = {
    { L"1x (normal)", L"1x (normal)" }, { L"2x", L"2x" }, { L"3x", L"3x" }, { L"5x", L"5x" }, { L"10x", L"10x" } };
static const DWORD k_takenDivs[] = { 1, 2, 4, 10 };
static const wchar_t *const k_takenNames[][2] = {
    { L"normal", L"normal" }, { L"1/2", L"1/2" }, { L"1/4", L"1/4" }, { L"1/10", L"1/10" } };
static const wchar_t *const k_allyNames[][2] = {
    { L"normal", L"normal" }, { L"half", L"halb" }, { L"none", L"keiner" } };
static const DWORD k_hardQ[] = { 4, 5, 6, 8 };
static const wchar_t *const k_hardNames[][2] = {
    { L"normal", L"normal" }, { L"1.25x", L"1,25x" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" } };

static int SameTeam(DWORD p, int team)
{
    return team > 0 && ((BYTE(__fastcall *)(DWORD, DWORD, int))k_sameTeam)(p, 0, team) != 0;
}

static DWORD Record(DWORD pl)
{
    BYTE id = RDB(pl + 0xC);
    return id < 16 ? RD(pl + 8) + id * 0x274 : 0;
}

/* Allied units and harder enemies */
static DWORD __cdecl VictimRule(DWORD u, DWORD dmg, DWORD by, DWORD uid)
{
    __try {
        DWORD p = RD(G_PLAYER), owner = RD(u + 0xC8), rec, at = 0;
        int team = 0;
        if (!p || !owner)
            return dmg;
        rec = Record(owner);
        if (owner == p || (rec && RDI(rec + 4) == 0)) {
            if (!g_hardOn || dmg > 0x0FFFFFFF)
                return dmg;
            uid &= 0xFFFF;
            if (uid < 0x200 && RD(G_UNITS))
                at = RD(RD(G_UNITS) + 0x74 + uid * 4);
            if (at)
                team = RDI(at + 0x18);
            else if (by && (rec = Record(by)) != 0)
                team = RDI(rec + 0x234);
            return team > 0 && !SameTeam(p, team) ? dmg * g_hardQ / 4 : dmg;
        }
        if (!g_allyMode || !by || !SameTeam(p, RDI(u + 0x18)))
            return dmg;
        return g_allyMode == 2 ? 0 : dmg > 1 ? dmg / 2 : 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return dmg;
    }
}

static __declspec(naked) void Stub_Damage(void)
{
    __asm {
        cmp byte ptr [g_cheatActive], 0
        je dmg_orig
        test edx, edx                              /* only positive damage */
        jle dmg_orig
        mov al, byte ptr [g_hardOn]
        or al, byte ptr [g_allyMode]
        jz dmg_own
        push ecx
        push dword ptr [esp + 0x20]
        push ebx
        push edx
        push esi
        call VictimRule
        add esp, 16
        pop ecx
        mov edx, eax
        test eax, eax
        jnz dmg_ruled
        jmp dword ptr [r_dmgNone]
    dmg_ruled:
        mov edi, edx
        mov dword ptr [esp + 0x14], edx
    dmg_own:
        mov eax, [esi + 0xC8]                      /* victim owner */
        test eax, eax
        jz dmg_out
        cmp eax, dword ptr ds:[0x00E30B00]
        je dmg_tkown
        cmp eax, dword ptr [g_mateP]
        jne dmg_out
        cmp byte ptr [g_mTakenOn], 0
        je dmg_out
        mov eax, edx
        xor edx, edx
        div dword ptr [g_mTakenDiv]
        jmp dmg_tkmin
    dmg_tkown:
        cmp byte ptr [g_takenOn], 0
        je dmg_out
        mov eax, edx
        xor edx, edx
        div dword ptr [g_takenDiv]                 /* eax = dmg / divisor */
    dmg_tkmin:
        test eax, eax
        jnz dmg_tkok
        inc eax
    dmg_tkok:
        mov edx, eax
        jmp dmg_set
    dmg_out:
        test ebx, ebx                              /* attacker player */
        jz dmg_orig
        cmp ebx, dword ptr ds:[0x00E30B00]         /* local human EXP_Player */
        je dmg_atown
        cmp ebx, dword ptr [g_mateP]
        jne dmg_orig
        cmp byte ptr [g_mDmgOn], 0
        je dmg_orig
        jmp dmg_attack
    dmg_atown:
        cmp byte ptr [g_dmgOn], 0
        je dmg_orig
    dmg_attack:
        cmp dword ptr [esi + 0x230], 2             /* victim already dead */
        je dmg_orig
        mov eax, [esi + 0xC8]                      /* victim owner */
        test eax, eax
        jz dmg_orig
        cmp eax, ebx
        je dmg_orig                                /* own unit */
        mov eax, [esi + 0x18]
        test eax, eax
        jle dmg_orig
        push ecx
        push edx
        push eax
        mov ecx, ebx
        call dword ptr [k_sameTeam]
        pop edx
        pop ecx
        test al, al
        jnz dmg_orig
        mov eax, [esi + 0xD0]                      /* health */
        cmp edx, eax
        jge dmg_orig
        cmp ebx, dword ptr ds:[0x00E30B00]
        jne dmg_mate
        cmp byte ptr [g_dmgOneHit], 0
        jne dmg_kill
        push ecx
        mov ecx, eax                               /* ecx = health (> dmg > 0) */
        mov eax, edx
        mul dword ptr [g_dmgFactor]                /* edx:eax = dmg * factor */
        jmp dmg_mulchk
    dmg_mate:
        cmp byte ptr [g_mOneHit], 0
        jne dmg_kill
        push ecx
        mov ecx, eax
        mov eax, edx
        mul dword ptr [g_mFactor]
    dmg_mulchk:
        test edx, edx
        jnz dmg_cap
        cmp eax, ecx
        jb dmg_mulok
    dmg_cap:
        mov eax, ecx
    dmg_mulok:
        mov edx, eax
        pop ecx
        jmp dmg_set
    dmg_kill:
        mov edx, eax
    dmg_set:
        mov edi, edx
        mov dword ptr [esp + 0x14], edx
    dmg_orig:
        mov eax, dword ptr [esi + 0xD0]
        cmp edx, eax
        jmp dword ptr [r_dmgBack]
    }
}

static int Dmg_Install(void)
{
    static const BYTE eHook[] = { 0x8B, 0x86, 0xD0, 0x00, 0x00, 0x00, 0x3B, 0xD0 };
    static const BYTE eBefore[] = { 0x85, 0xD2, 0x0F, 0x84, 0x9E, 0x02, 0x00, 0x00 };
    static const BYTE eAfter[] = { 0x0F, 0x47, 0xF8, 0x2B, 0xC7 };
    static const BYTE eSameTeam[] = { 0x8A, 0x41, 0x0C, 0x3C, 0xFF, 0x75, 0x18, 0x8B, 0x41, 0x08 };
    static const BYTE eExit[] = { 0x5F, 0x5E, 0x5D, 0x5B, 0xC2, 0x1C, 0x00 };                          /* 0x71E92F */
    static const BYTE eUnitArg[] = { 0x8B, 0x44, 0x24, 0x1C, 0x66, 0x3D, 0x00, 0x02 };   /* 0x71E712: arg 3 = unit id */
    int ok = 0;

    if (g_dmgState)
        return g_dmgState > 0;
    g_dmgState = -1;
    __try {
        ok = memcmp((void *)(VA_HOOK - sizeof(eBefore)), eBefore, sizeof(eBefore)) == 0 &&
             memcmp((void *)VA_BACK, eAfter, sizeof(eAfter)) == 0 &&
             memcmp((void *)FN_SAMETEAM, eSameTeam, sizeof(eSameTeam)) == 0 &&
             memcmp((void *)VA_NODAMAGE, eExit, sizeof(eExit)) == 0 &&
             memcmp((void *)0x0071E712, eUnitArg, sizeof(eUnitArg)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: damage (ApplyDamage code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_HOOK, (void *)Stub_Damage, eHook, sizeof(eHook), "Cheat: damage / one-hit kills (ApplyDamage)"))
        return 0;
    g_dmgState = 1;
    return 1;
}

static void Dmg_Update(void)
{
    g_dmgOn = (BYTE)(g_dmgOneHit || g_dmgFactor > 1);
}

static void OneHit_Set(int value)
{
    g_dmgOneHit = (BYTE)(value != 0);
    Dmg_Update();
}

static void Factor_Set(int value)
{
    if (value < 0 || value >= (int)(sizeof(k_factors) / sizeof(k_factors[0])))
        value = 0;
    g_dmgFactor = k_factors[value];
    Dmg_Update();
}

static void Taken_Set(int value)
{
    if (value < 0 || value >= (int)(sizeof(k_takenDivs) / sizeof(k_takenDivs[0])))
        value = 0;
    g_takenDiv = k_takenDivs[value];
    g_takenOn = (BYTE)(g_takenDiv > 1);
}

static void Ally_Set(int value)
{
    g_allyMode = (BYTE)(value == 1 || value == 2 ? value : 0);
}

static void Hard_Set(int value)
{
    if (value < 0 || value >= (int)(sizeof(k_hardQ) / sizeof(k_hardQ[0])))
        value = 0;
    g_hardQ = k_hardQ[value];
    g_hardOn = (BYTE)(g_hardQ != 4);
}

void Partner_Damage(int oneHit, int factor, int taken)
{
    g_mFactor = factor > 0 && factor < (int)(sizeof(k_factors) / sizeof(k_factors[0])) ? k_factors[factor] : 1;
    g_mTakenDiv = taken > 0 && taken < (int)(sizeof(k_takenDivs) / sizeof(k_takenDivs[0])) ? k_takenDivs[taken] : 1;
    g_mTakenOn = (BYTE)(g_mTakenDiv > 1);
    g_mOneHit = (BYTE)(oneHit != 0);
    g_mDmgOn = (BYTE)(g_mOneHit || g_mFactor > 1);
}

/* CF_MPOK on all three */
static const CheatItem k_items[] = {
    { "OneHitKills", { L"Enemies die from one hit", L"Gegner sterben mit einem Treffer" }, CG_COMBAT, CK_TOGGLE, NULL, 0,
      Dmg_Install, OneHit_Set, NULL, NULL, NULL, CF_MPOK },
    { "DamageMultiplier", { L"Damage of own units", L"Schaden eigener Einheiten" }, CG_COMBAT, CK_CHOICE, k_factorNames,
      (int)(sizeof(k_factorNames) / sizeof(k_factorNames[0])), Dmg_Install, Factor_Set, NULL, NULL, NULL, CF_MPOK },
    { "DamageTaken", { L"Own units take less damage", L"Eigene Einheiten nehmen weniger Schaden" }, CG_UNITS, CK_CHOICE,
      k_takenNames, (int)(sizeof(k_takenNames) / sizeof(k_takenNames[0])), Dmg_Install, Taken_Set, NULL, NULL, NULL,
      CF_MPOK, NULL, 0, { L"Damage taken %s", L"Erlittener Schaden %s" } },
    { "AllyProtection", { L"Damage to allied units", L"Schaden an Verbündeten" }, CG_COMBAT, CK_CHOICE,
      k_allyNames, (int)(sizeof(k_allyNames) / sizeof(k_allyNames[0])), Dmg_Install, Ally_Set, NULL, NULL, NULL,
      CF_MPOK, NULL, 0, { L"Damage to allies %s", L"Verbündeten-Schaden %s" } },
    { "EnemyDamage", { L"Enemies hit harder", L"Gegner treffen härter" }, CG_ENEMY, CK_CHOICE,
      k_hardNames, (int)(sizeof(k_hardNames) / sizeof(k_hardNames[0])), Dmg_Install, Hard_Set, NULL, NULL, NULL,
      CF_MPOK, NULL, 0, { L"Enemy damage %s", L"Gegner-Schaden %s" } },
};

int ModDamage_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
