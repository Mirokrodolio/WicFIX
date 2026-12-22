/* heal, veterans, ammo */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "cheatmod.h"

#define VT_EXP_PLAYER   0x00D4397C   /* local human EXP_Player */
#define VT_UNITCONT     0x00D79590   /* EXG_UnitContainer */
#define VT_EXG_UNIT     0x00D82EC4
#define FN_GETOWNER     0x00718DE0   /* EXG_Unit vt+0x54: mov eax,[ecx+0xC8]; ret */
#define FN_CONT_VT0     0x004696C0
#define FN_CHANGEHEALTH 0x0071F560   /* ecx=unit, eax=delta; push -1,0,0; ret 0xC */
#define FN_SETEXPLEVEL  0x0071D0A0   /* esi=unit; push level; ret 4 */
#define MAX_UNITS       0x200

/* EXG_Unit */
#define U_ID     0xC0
#define U_OWNER  0xC8    /* EXP_Player* */
#define U_HEALTH 0xD0    /* int */
#define U_TYPE   0x210   /* unit type */
#define U_STATE  0x230
#define U_LEVEL  0x26C
/* unit type */
#define T_MAXHP   0xD8   /* int */
#define T_NLEVELS 0x198

static DWORD k_changeHealth = FN_CHANGEHEALTH;
static BOOL g_haveHeal, g_haveVet;
static int g_vetOn, g_err;
static DWORD g_vetNext, g_vetFailClear, g_vetMsgNext;
static DWORD g_vetFail[MAX_UNITS];

/* calls into the game (register conventions checked in the disassembly) */
static __declspec(noinline) void CallChangeHealth(DWORD unit, int delta)
{
    /* 0x71F560: ecx = unit, eax = delta, stack */
    __asm {
        pushad
        mov ebx, esp
        push -1
        push 0
        push 0
        mov eax, delta
        mov ecx, unit
        call dword ptr [k_changeHealth]
        mov esp, ebx
        popad
    }
}

static __declspec(noinline) void CallSetExpLevel(DWORD unit, int level)
{
    /* 0x71D0A0: esi = unit, stack (level), ret 4 */
    __asm {
        pushad
        mov ebx, esp
        mov esi, unit
        push level
        mov eax, FN_SETEXPLEVEL
        call eax
        mov esp, ebx
        popad
    }
}

/* unit access */
static BOOL LocalPlayerOk(DWORD game, DWORD p)
{
    return game && p && Cheat_SpGame() == game && RD(G_PLAYER) == p && RD(p) == VT_EXP_PLAYER;
}

static DWORD Container(void)
{
    DWORD c = RD(G_UNITS);
    return (c && RD(c) == VT_UNITCONT) ? c : 0;
}

static DWORD OwnLivingUnit(DWORD c, int id, DWORD p)
{
    DWORD u = RD(c + 0x74 + id * 4);
    if (!u || RD(u) != VT_EXG_UNIT || RD(u + U_OWNER) != p || RDW(u + U_ID) != (WORD)id)
        return 0;
    if (!RD(u + U_TYPE) || RD(u + U_STATE) != 0 || RDI(u + U_HEALTH) <= 0)
        return 0;
    return u;
}

static void LogErr(const char *what, DWORD code)
{
    if (g_err++ < 5)
        Log("Cheat units: exception %08X caught in %s", code, what);
}

/* a heal / repair */
static int HealAll(DWORD owner)              /* number of units, -1 = failed */
{
    int id, n = 0, failed = 0;
    DWORD c;
    __try {
        c = Container();
        if (!c) {
            Log("Cheat units: unit list not found");
            failed = 1;
        } else {
            for (id = 0; id < MAX_UNITS; id++) {
                DWORD u = OwnLivingUnit(c, id, owner);
                int hp, mx;
                if (!u)
                    continue;
                hp = RDI(u + U_HEALTH);
                mx = RDI(RD(u + U_TYPE) + T_MAXHP);
                if (mx <= 0 || hp >= mx)
                    continue;
                CallChangeHealth(u, mx - hp);
                if (RDI(u + U_HEALTH) > hp)
                    n++;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("heal", GetExceptionCode());
        failed = 1;
    }
    return failed ? -1 : n;
}

static void Heal_Action(DWORD game, DWORD p)
{
    int n;
    if (!LocalPlayerOk(game, p))
        return;
    n = HealAll(p);
    if (n < 0)
        Cheat_Msg(4000, TR(L"Healing not possible", L"Heilen nicht möglich"));
    else if (n == 1)
        Cheat_Msg(3000, TR(L"1 unit healed", L"1 Einheit geheilt"));
    else if (n > 1)
        Cheat_Msg(3000, TR(L"%d units healed", L"%d Einheiten geheilt"), n);
    else
        Cheat_Msg(3000, TR(L"No unit needed healing", L"Keine Einheit musste geheilt werden"));
    Log("Cheat units: %d healed", n);
}

int Partner_Heal(DWORD game, DWORD p)
{
    return g_mateP && LocalPlayerOk(game, p) ? HealAll(g_mateP) : -1;
}

/* c self-repair */
#define REP_WAIT 8.0f
#define REP_STEP 1.0f
static const float k_repRate[] = { 0.0f, 0.01f, 0.02f, 0.05f };
static const wchar_t *const k_repNames[][2] = {
    { L"off", L"aus" }, { L"slow", L"langsam" }, { L"normal", L"normal" }, { L"fast", L"schnell" } };
static int s_repSel;
static DWORD s_repGame;
static float s_repLast;
static struct {
    DWORD ptr;
    int hp;
    float hit;
    float rem;
} s_rep[MAX_UNITS];

static void Rep_Reset(void) { s_repGame = 0; }

static void Rep_Set(int v)
{
    s_repSel = v > 0 && v < (int)(sizeof(k_repRate) / sizeof(k_repRate[0])) ? v : 0;
    s_repGame = 0;
}

static void Rep_Tick(DWORD game, DWORD p)
{
    float now;
    DWORD c;
    int id;
    if (!s_repSel || !g_haveHeal || !LocalPlayerOk(game, p))
        return;
    __try {
        now = RDF(G_NOW);
        if (s_repGame != game || now < s_repLast) {
            memset(s_rep, 0, sizeof(s_rep));
            s_repGame = game;
        } else if (now - s_repLast < REP_STEP) {
            return;
        }
        s_repLast = now;
        if ((c = Container()) == 0)
            return;
        for (id = 0; id < MAX_UNITS; id++) {
            DWORD u = OwnLivingUnit(c, id, p);
            int hp, mx, d;
            if (!u || s_rep[id].ptr != u) {
                s_rep[id].ptr = u;
                s_rep[id].hp = u ? RDI(u + U_HEALTH) : 0;
                s_rep[id].hit = now;
                s_rep[id].rem = 0.0f;
                continue;
            }
            hp = RDI(u + U_HEALTH);
            mx = RDI(RD(u + U_TYPE) + T_MAXHP);
            if (hp < s_rep[id].hp) {
                s_rep[id].hit = now;
                s_rep[id].rem = 0.0f;
            }
            s_rep[id].hp = hp;
            if (mx <= 0 || hp >= mx || now - s_rep[id].hit < REP_WAIT)
                continue;
            s_rep[id].rem += (float)mx * k_repRate[s_repSel];
            d = (int)s_rep[id].rem;
            if (d < 1)
                continue;
            s_rep[id].rem -= (float)d;
            CallChangeHealth(u, d < mx - hp ? d : mx - hp);
            s_rep[id].hp = RDI(u + U_HEALTH);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("self-repair", GetExceptionCode());
    }
}

/* b maximum veterancy */
#define VET_PERIOD_MS  250   /* scan interval */
#define VET_PER_PASS   16

static void Vet_Set(int v)
{
    g_vetOn = v != 0;
    g_vetNext = 0;
}

static int Promote(DWORD owner, DWORD *fail)
{
    DWORD c;
    int id, done = 0, promoted = 0;
    __try {
        if (!(c = Container()))
            return 0;
        for (id = 0; id < MAX_UNITS && done < VET_PER_PASS; id++) {
            DWORD u = OwnLivingUnit(c, id, owner);
            int top;
            if (!u || fail[id] == u)
                continue;
            top = RDI(RD(u + U_TYPE) + T_NLEVELS) - 1;
            if (top < 1 || top > 15 || RDI(u + U_LEVEL) >= top)
                continue;
            CallSetExpLevel(u, top);
            done++;
            if (RDI(u + U_LEVEL) >= top)
                promoted++;
            else
                fail[id] = u;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("promote", GetExceptionCode());
        return 0;
    }
    return promoted;
}

static void Vet_Tick(DWORD game, DWORD p)
{
    DWORD now;
    int promoted;
    if (!g_vetOn || !g_haveVet)
        return;
    now = GetTickCount();
    if (g_vetNext && (int)(now - g_vetNext) < 0)
        return;
    g_vetNext = now + VET_PERIOD_MS;
    if (!g_vetFailClear || (int)(now - g_vetFailClear) >= 0) {
        memset(g_vetFail, 0, sizeof(g_vetFail));
        g_vetFailClear = now + 10000;
    }
    if (!LocalPlayerOk(game, p))
        return;
    promoted = Promote(p, g_vetFail);
    if (promoted) {
        Log("Cheat units: %d set to the highest veterancy", promoted);
        if (!g_vetMsgNext || (int)(now - g_vetMsgNext) >= 0) {
            g_vetMsgNext = now + 5000;
            Cheat_Msg(2500, TR(L"%d units promoted to the highest rank", L"%d Einheiten auf höchste Stufe befördert"), promoted);
        }
    }
}

void Partner_Vet(DWORD game, DWORD p)
{
    static DWORD s_fail[MAX_UNITS], s_clear;
    DWORD now = GetTickCount();
    int n;
    if (!g_haveVet || !g_mateP || !LocalPlayerOk(game, p))
        return;
    if (!s_clear || (int)(now - s_clear) >= 0) {
        memset(s_fail, 0, sizeof(s_fail));
        s_clear = now + 10000;
    }
    n = Promote(g_mateP, s_fail);
    if (n)
        Log("Cheat units: %d of the partner set to the highest veterancy", n);
}

static void Vet_Reset(void)
{
    memset(g_vetFail, 0, sizeof(g_vetFail));
    g_vetNext = g_vetFailClear = g_vetMsgNext = 0;
}

/* install: the code must be exactly the analysed 1.0.1.1 code */
static BOOL CodeIs(DWORD va, const BYTE *b, SIZE_T n)
{
    return memcmp((const void *)va, b, n) == 0;
}

static BOOL CommonOk(void)
{
    /* EXG_Unit vt+0x54 = GetOwner */
    static const BYTE eOwner[] = { 0x8B, 0x81, 0xC8, 0x00, 0x00, 0x00, 0xC3 };
    return RD(VT_EXG_UNIT + 0x54) == FN_GETOWNER && CodeIs(FN_GETOWNER, eOwner, sizeof(eOwner))
        && RD(VT_UNITCONT) == FN_CONT_VT0;
}

static int Heal_Install(void)
{
    static const BYTE eHead[] = { 0x53, 0x8B, 0x5C, 0x24, 0x08, 0x55, 0x8B, 0x6C, 0x24, 0x10,
                                  0x56, 0x57, 0x8B, 0xF8, 0x85, 0xFF, 0x8B, 0xF1 };
    static const BYTE eRet[] = { 0xC2, 0x0C, 0x00 };
    static int s_done;
    if (s_done++)
        return g_haveHeal;
    __try {
        g_haveHeal = CommonOk() && CodeIs(FN_CHANGEHEALTH, eHead, sizeof(eHead))
            && CodeIs(0x0071F65D, eRet, 3) && CodeIs(0x0071F687, eRet, 3);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_haveHeal = FALSE;
    }
    Log(g_haveHeal ? "  [ok] Cheat: heal units (ChangeHealth 0x71F560)"
                   : "  [skipped] Cheat: heal units (code does not match)");
    return g_haveHeal;
}

static int Vet_Install(void)
{
    static const BYTE eHead[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x08,
                                  0x8B, 0x8E, 0x6C, 0x02, 0x00, 0x00, 0x8B, 0x55, 0x08 };
    static const BYTE eRet[] = { 0xC2, 0x04, 0x00 };
    __try {
        g_haveVet = CommonOk() && CodeIs(FN_SETEXPLEVEL, eHead, sizeof(eHead))
            && CodeIs(0x0071D4B1, eRet, 3) && CodeIs(0x0071D56A, eRet, 3) && CodeIs(0x0071D574, eRet, 3);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_haveVet = FALSE;
    }
    Log(g_haveVet ? "  [ok] Cheat: highest veterancy (SetExperienceLevel 0x71D0A0)"
                  : "  [skipped] Cheat: highest veterancy (code does not match)");
    return g_haveVet;
}

/* items */
static const CheatItem k_items[] = {
    { NULL, { L"Heal/repair all own units", L"Alle eigenen Einheiten heilen/reparieren" }, CG_UNITS, CK_ACTION, NULL, 0,
      Heal_Install, NULL, NULL, Heal_Action, NULL, CF_MPOK, "HealKey", 0 },
    { "SelfRepair", { L"Own units repair themselves", L"Eigene Einheiten reparieren sich selbst" }, CG_UNITS, CK_CHOICE,
      k_repNames, (int)(sizeof(k_repNames) / sizeof(k_repNames[0])), Heal_Install, Rep_Set, Rep_Tick, NULL, Rep_Reset,
      CF_MPOK, NULL, 0, { L"Self-repair %s", L"Selbstreparatur %s" } },
    { "MaxVeterancy", { L"Own units: highest veterancy", L"Eigene Einheiten: höchste Erfahrungsstufe" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      Vet_Install, Vet_Set, Vet_Tick, NULL, Vet_Reset, CF_MPOK },
};

int ModUnits_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
