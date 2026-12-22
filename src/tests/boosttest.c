/* Test harness for mod_unitboost.c, mod_damage.c and the self-repair of mod_units.c outside the game */
#include <stdio.h>
#include <stdarg.h>
#include "../mod_unitboost.c"
#define k_items k_dmgItems
#include "../mod_damage.c"
#undef k_items
#define k_items k_unitItems
#define CommonOk UnitsCommonOk
#define CodeIs UnitsCodeIs
#define LogErr UnitsLogErr
#define g_err g_unitsErr
#include "../mod_units.c"
#undef k_items
#undef CommonOk
#undef CodeIs
#undef LogErr
#undef g_err

int g_de;
BYTE g_cheatActive;
static int s_msgN, s_msgLast;
void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("  log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static int s_bad;
#define CHK(name, cond) do { int ok_ = (cond) != 0; s_bad += !ok_; printf("RESULT %s: %s (exp ok)\n", name, ok_ ? "ok" : "FAIL"); } while (0)
static DWORD s_spGame;
DWORD Cheat_SpGame(void) { return s_spGame; }
DWORD Cheat_Player(void) { return 0; }
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    (void)va; (void)target; (void)expect; (void)n; (void)what;
    return FALSE;
}
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...)
{
    va_list a;
    (void)ms;
    va_start(a, fmt);
    s_msgLast = va_arg(a, int);
    va_end(a);
    s_msgN++;
}

/* fake objects */
#define NU 80
static __declspec(align(16)) BYTE s_unit[NU][0x400];
static __declspec(align(16)) BYTE s_cu[NU][0x400];       /* client units */
static __declspec(align(16)) BYTE s_game[0x10138 + 0x74 + 0x800 + 0x40];
static __declspec(align(16)) BYTE s_game2[0x10];
static __declspec(align(16)) BYTE s_p[0x11000];
static __declspec(align(16)) BYTE s_pinfo[0x2A00];
static __declspec(align(16)) BYTE s_script[0x40];        /* shared owner of script units (id 0xFF) */
static DWORD s_c;                                        /* container = game + 0x10138 */

#define D(a)  (*(DWORD *)(DWORD)(a))
#define F(a)  (*(float *)(DWORD)(a))
#define B(a)  (*(BYTE *)(DWORD)(a))
#define U(i)  ((DWORD)s_unit[i])

static void MakeUnit(int i, int slot, DWORD owner, int team, int state, int client)
{
    DWORD u = U(i);
    memset(s_unit[i], 0, sizeof(s_unit[i]));
    D(u) = VT_EXG_UNIT;
    *(WORD *)(u + U_ID) = (WORD)slot;
    D(u + U_OWNER) = owner;
    D(u + U_TEAM) = (DWORD)team;
    D(u + U_HEALTH) = 100;
    D(u + U_TYPE) = 1;
    D(u + U_STATE) = (DWORD)state;
    D(u + 0x26C) = 7;
    F(u + U_SPEED) = F(u + U_RANGE) = F(u + U_VIEW) = 1.0f;
    D(s_c + 0x74 + slot * 4) = u;
    memset(s_cu[i], 0, sizeof(s_cu[i]));
    F((DWORD)s_cu[i] + CU_SPEED) = 1.0f;
    D((DWORD)s_p + P_CUNITS + slot * 4) = client ? (DWORD)s_cu[i] : 0;
}
static float CU(int i) { return F((DWORD)s_cu[i] + CU_SPEED); }

static float s_fbOut, s_rand = 0.25f;
static DWORD s_dUid = 0x200, s_dNone;
static DWORD s_rofEax, s_dEdi, s_dEdx, s_dArg, s_esp0, s_esp1, s_stopEcx, s_stopN;

static __declspec(naked) void FbBack(void)     /* 0x70BEB2: movss [esp+0x10],xmm0  */
{
    __asm {
        movss dword ptr [s_fbOut], xmm0
        ret
    }
}
static __declspec(naked) void RofBody(void)    /* rest of 0x6FA230 */
{
    __asm {
        mov dword ptr [s_rofEax], eax
        fld dword ptr [esp + 4]
        fadd dword ptr [s_rand]
        ret 4
    }
}
static __declspec(naked) void DmgBack(void)    /* 0x71E699: cmova edi,eax  */
{
    __asm {
        mov dword ptr [s_dEdi], edi
        mov dword ptr [s_dEdx], edx
        ret
    }
}
static __declspec(naked) void DmgNone(void)    /* 0x71E92F: out of the function */
{
    __asm {
        inc dword ptr [s_dNone]
        mov dword ptr [s_dEdi], 0
        ret
    }
}
static DWORD s_chgN, s_chgLast;
static void __cdecl ChangeHp(DWORD u, int delta)
{
    int hp = RDI(u + U_HEALTH) + delta, mx = RDI(RD(u + U_TYPE) + T_MAXHP);
    *(int *)(u + U_HEALTH) = hp > mx ? mx : hp;
    s_chgN++;
    s_chgLast = delta;
}
static __declspec(naked) void ChangeStandIn(void)   /* 0x71F560: ecx = unit, eax = delta, ret 0xC */
{
    __asm {
        push eax
        push ecx
        call ChangeHp
        add esp, 8
        ret 0x0C
    }
}
static __declspec(naked) void StopStandIn(void) /* Stop 0x71DEF0 */
{
    __asm {
        mov dword ptr [s_stopEcx], ecx
        inc dword ptr [s_stopN]
        xor edx, edx
        mov al, 1
        ret
    }
}
static __declspec(naked) void SameTeam3(void)
{
    __asm {
        xor eax, eax
        cmp dword ptr [esp + 4], 3
        sete al
        ret 4
    }
}

static float CallFallback(DWORD movetype, DWORD comp)
{
    __asm {
        push ebx
        mov ecx, movetype
        mov ebx, comp
        call Stub_Fallback
        pop ebx
    }
    return s_fbOut;
}
static float CallReload(DWORD shooter, float base)
{
    float r;
    __asm {
        mov s_esp0, esp
        mov ecx, shooter
        push base
        call Stub_Reload
        fstp r
        mov s_esp1, esp
    }
    return r;
}
static int CallDamage(DWORD victim, int dmg, DWORD attacker)
{
    __asm {
        push ebx
        push esi
        push edi
        sub esp, 0x20
        mov esi, victim
        mov edx, dmg
        mov edi, edx
        mov ebx, attacker
        mov eax, s_dUid
        mov dword ptr [esp + 0x18], eax            /* arg 3 */
        mov dword ptr [esp + 0x10], edx
        call Stub_Damage
        mov eax, dword ptr [esp + 0x10]
        mov s_dArg, eax
        add esp, 0x20
        pop edi
        pop esi
        pop ebx
    }
    return (int)s_dEdi;
}

static void Tick(void)
{
    DWORD g = (DWORD)s_game, p = (DWORD)s_p;
    Range_Tick(g, p); View_Tick(g, p); Speed_Tick(g, p); Frz_Tick(g, p);
}

static BOOL Bits(DWORD a, float f) { return D(a) == *(DWORD *)&f; }

static void ExactTests(void)
{
    DWORD g = (DWORD)s_game, p = (DWORD)s_p, sc = (DWORD)s_script;
    int i;
    for (i = 0; i < 512; i++)
        D(s_c + 0x74 + i * 4) = 0;
    g_rangeState = g_spdState = 1;
    MakeUnit(1, 1, p, 3, 0, 1);
    MakeUnit(2, 2, sc, 2, 0, 1);
    MakeUnit(3, 3, sc, 3, 0, 1);
    F(U(1) + U_VIEW) = 0.7f; F(U(2) + U_VIEW) = 1.3f; F(U(3) + U_VIEW) = 0.9f;
    F(U(2) + U_SPEED) = 0.6f; F((DWORD)s_cu[2] + CU_SPEED) = 0.6f;
    EView_Set(2); View_Set(1); Slow_Set(2);
    Tick(); Tick();
    CHK("enemies see 1.5x of their own value, ours 1.25x, allies stay", Bits(U(2) + U_VIEW, 1.3f * 1.5f) && Bits(U(1) + U_VIEW, 0.7f * 1.25f) && Bits(U(3) + U_VIEW, 0.9f));
    CHK("enemy speed: half of what the mission gave, client too", Bits(U(2) + U_SPEED, 0.6f * 0.5f) && CU(2) == 0.6f * 0.5f);
    EView_Set(1);
    Tick();
    CHK("another factor counts from the own value again", Bits(U(2) + U_VIEW, 1.3f * 1.25f));
    EView_Set(0); View_Set(0); Slow_Set(0);
    Tick();
    CHK("off: exactly what they had", Bits(U(2) + U_VIEW, 1.3f) && Bits(U(1) + U_VIEW, 0.7f) && Bits(U(3) + U_VIEW, 0.9f) &&
        Bits(U(2) + U_SPEED, 0.6f) && CU(2) == 0.6f && !s_view.any && !s_speed.any);

    EView_Set(2);
    Tick();
    F(U(2) + U_VIEW) = 2.2f;
    Tick();
    CHK("a script's new value is raised as well", Bits(U(2) + U_VIEW, 2.2f * 1.5f));
    EView_Set(0);
    Tick();
    CHK("off: the script's value stays", Bits(U(2) + U_VIEW, 2.2f));

    /* the unit changes sides */
    F(U(2) + U_VIEW) = 1.1f;
    EView_Set(2); View_Set(3);
    Tick();
    D(U(2) + U_OWNER) = p; D(U(2) + U_TEAM) = 3;
    Tick();
    CHK("changed sides: our factor on its own value", Bits(U(2) + U_VIEW, 1.1f * 2.0f));
    View_Set(0);
    Tick();
    CHK("changed sides, ours off: exact", Bits(U(2) + U_VIEW, 1.1f));
    D(U(2) + U_OWNER) = sc; D(U(2) + U_TEAM) = 2;
    Tick();
    View_Reset();
    CHK("mission end with the item on: exact", Bits(U(2) + U_VIEW, 1.1f) && !s_view.any && !s_view.game);
    F(U(2) + U_VIEW) = 0.0f;
    Tick();
    CHK("blind stays blind", Bits(U(2) + U_VIEW, 0.0f));
    D(U(2) + U_VIEW) = 0x7FC00000;
    Tick(); Tick();
    CHK("no number: hands off", D(U(2) + U_VIEW) == 0x7FC00000);
    EView_Set(0);
    Tick();
    CHK("no number, off", D(U(2) + U_VIEW) == 0x7FC00000);
    F(U(2) + U_VIEW) = 1.0f;

    EView_Set(1);
    Tick();
    MakeUnit(2, 2, sc, 2, 0, 1);
    Tick();
    CHK("new unit at the same address", Bits(U(2) + U_VIEW, 1.25f));
    EView_Set(0);
    Tick();
    CHK("... and back", Bits(U(2) + U_VIEW, 1.0f));

    MakeUnit(9, 9, (DWORD)s_script + 0x20, 3, 0, 1);
    F(U(9) + U_VIEW) = 0.8f; F(U(1) + U_VIEW) = 0.7f;
    g_mateP = (DWORD)s_script + 0x20;
    View_Set(1);
    Partner_Boost(g, p, 0, 3, 0, 0);
    CHK("partner: his factor on his own value", Bits(U(9) + U_VIEW, 1.6f) && Bits(U(1) + U_VIEW, 0.7f * 1.25f));
    Partner_BoostOff();
    CHK("partner gone: his exact, the host's stay on", Bits(U(9) + U_VIEW, 0.8f) && Bits(U(1) + U_VIEW, 0.7f * 1.25f));
    g_mateP = 0;
    View_Set(0);
    Tick();
    CHK("all off", Bits(U(1) + U_VIEW, 0.7f) && Bits(U(9) + U_VIEW, 0.8f) && !s_view.any);
}

/* allied units take less, enemies hit harder (VictimRule behind the real stub) */
static void SideTests(void)
{
    static __declspec(align(16)) BYTE bot[2][0x40], m_[0x40];
    DWORD p = (DWORD)s_p, sc = (DWORD)s_script, pi = (DWORD)s_pinfo, foe = (DWORD)bot[0], pal = (DWORD)bot[1], m = (DWORD)m_;
    int i;
    for (i = 0; i < 512; i++)
        D(s_c + 0x74 + i * 4) = 0;
    D(sc + 8) = D(foe + 8) = D(pal + 8) = D(m + 8) = pi;
    B(foe + 0xC) = 5; D(pi + 5 * 0x274 + 4) = 1; D(pi + 5 * 0x274 + 0x234) = 1;
    B(pal + 0xC) = 6; D(pi + 6 * 0x274 + 4) = 1; D(pi + 6 * 0x274 + 0x234) = 3;
    B(m + 0xC) = 7;   D(pi + 7 * 0x274 + 4) = 0; D(pi + 7 * 0x274 + 0x234) = 3;
    MakeUnit(1, 1, p, 3, 0, 1);     /* own */
    MakeUnit(2, 2, sc, 2, 0, 1);    /* enemy */
    MakeUnit(3, 3, sc, 3, 0, 1);    /* allied script unit */
    MakeUnit(6, 6, sc, 0, 0, 1);    /* neutral */
    MakeUnit(7, 7, pal, 3, 0, 1);   /* allied bot */
    MakeUnit(9, 9, m, 3, 0, 1);     /* partner */
    for (i = 0; i < NU; i++)
        D(U(i) + U_HEALTH) = 500;
    s_dNone = 0;
    s_dUid = 2;
    CHK("both off: nothing changes", CallDamage(U(1), 100, sc) == 100 && CallDamage(U(3), 100, sc) == 100 && !s_dNone);
    Ally_Set(1);
    CHK("allies half", CallDamage(U(3), 101, sc) == 50 && s_dArg == 50 && s_dEdx == 50 && CallDamage(U(3), 1, sc) == 1 && CallDamage(U(7), 100, foe) == 50);
    CHK("... not ours, enemies, neutrals or the partner", CallDamage(U(1), 100, sc) == 100 && CallDamage(U(2), 100, sc) == 100 && CallDamage(U(6), 100, sc) == 100 && CallDamage(U(9), 100, sc) == 100);
    Ally_Set(2);
    CHK("allies none: out the game's own way", CallDamage(U(3), 100, sc) == 0 && s_dNone == 1 && CallDamage(U(7), 100, p) == 0 && s_dNone == 2);
    CHK("damage by a script without a player passes", CallDamage(U(3), 100, 0) == 100 && s_dNone == 2);
    CHK("others still take it", CallDamage(U(1), 100, sc) == 100 && CallDamage(U(2), 100, p) == 100 && CallDamage(U(9), 100, sc) == 100 && s_dNone == 2);
    g_cheatActive = 0;
    CHK("no mission: off", CallDamage(U(3), 100, sc) == 100 && s_dNone == 2);
    g_cheatActive = 1;
    Ally_Set(7);
    CHK("a value that does not exist is off", CallDamage(U(3), 100, sc) == 100);
    Ally_Set(0);

    Hard_Set(1);
    CHK("enemies 1.25x on us and the partner", CallDamage(U(1), 100, sc) == 125 && s_dArg == 125 && CallDamage(U(9), 100, sc) == 125);
    Hard_Set(2);
    CHK("1.5x", CallDamage(U(1), 101, sc) == 151);
    Hard_Set(3);
    CHK("2x", CallDamage(U(1), 100, sc) == 200);
    CHK("allies and enemies take the normal damage", CallDamage(U(3), 100, sc) == 100 && CallDamage(U(2), 100, p) == 100);
    s_dUid = 3;
    CHK("an allied unit hits us by mistake: normal", CallDamage(U(1), 100, sc) == 100);
    s_dUid = 1;
    CHK("our own fire: normal", CallDamage(U(1), 100, p) == 100);
    s_dUid = 0x200;
    CHK("no unit: a bot of the other side counts", CallDamage(U(1), 100, foe) == 200 && CallDamage(U(1), 100, pal) == 100);
    CHK("no unit: scripts, nobody and we ourselves do not", CallDamage(U(1), 100, sc) == 100 && CallDamage(U(1), 100, 0) == 100 && CallDamage(U(1), 100, p) == 100);
    s_dUid = 0xABCD0002;
    CHK("only the low word is the id", CallDamage(U(1), 100, sc) == 200);
    s_dUid = 40;
    CHK("the attacker is gone: normal", CallDamage(U(1), 100, sc) == 100);
    s_dUid = 2;
    Taken_Set(1);
    CHK("2x, then damage taken 1/2", CallDamage(U(1), 100, sc) == 100);
    Ally_Set(1);
    CHK("with allied units half", CallDamage(U(3), 100, sc) == 50 && CallDamage(U(1), 100, sc) == 100);
    Ally_Set(0); Taken_Set(0);
    CHK("huge damage does not wrap", CallDamage(U(1), 0x7FFFFFFF, sc) == 0x7FFFFFFF);
    Hard_Set(0);
    CHK("off with the next hit", CallDamage(U(1), 100, sc) == 100 && !g_hardOn);
    s_dUid = 0x200;
}

/* self-repair */
static void RepairTests(void)
{
    static __declspec(align(16)) BYTE type[2][0x200];
    DWORD g = (DWORD)s_game, p = (DWORD)s_p, sc = (DWORD)s_script;
    BYTE *clk = (BYTE *)VirtualAlloc((void *)0x00E10000, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    int i, k;
#define STEPS(n) for (k = 0; k < (n); k++) { F(G_NOW) += 1.0f; Rep_Tick(g, p); }
    if (clk != (BYTE *)0x00E10000) {
        printf("RESULT self-repair skipped: the clock's address is not free in this process (exp - only if this line shows)\n");
        return;
    }
    for (i = 0; i < 512; i++)
        D(s_c + 0x74 + i * 4) = 0;
    k_changeHealth = (DWORD)ChangeStandIn;
    g_haveHeal = TRUE;
    s_spGame = g;
    D((DWORD)type[0] + T_MAXHP) = 1000;
    D((DWORD)type[1] + T_MAXHP) = 30;
    MakeUnit(1, 1, p, 3, 0, 1);  D(U(1) + U_TYPE) = (DWORD)type[0]; D(U(1) + U_HEALTH) = 500;
    MakeUnit(2, 2, p, 3, 0, 1);  D(U(2) + U_TYPE) = (DWORD)type[1]; D(U(2) + U_HEALTH) = 10;
    MakeUnit(3, 3, sc, 3, 0, 1); D(U(3) + U_TYPE) = (DWORD)type[0]; D(U(3) + U_HEALTH) = 500;
    MakeUnit(4, 4, p, 3, 2, 1);  D(U(4) + U_TYPE) = (DWORD)type[0]; D(U(4) + U_HEALTH) = 500;   /* dead */
    F(G_NOW) = 100.0f;
    STEPS(20);
    CHK("repair off", D(U(1) + U_HEALTH) == 500 && !s_chgN);
    Rep_Set(2);
    Rep_Tick(g, p);
    STEPS(7);
    CHK("repair: 8 s of rest first", D(U(1) + U_HEALTH) == 500 && !s_chgN);
    STEPS(5);
    CHK("repair normal: 2 % per second", D(U(1) + U_HEALTH) == 600);
    CHK("repair: a soldier too, parts add up", (D(U(2) + U_HEALTH) == 12 || D(U(2) + U_HEALTH) == 13));
    CHK("repair: own living units only", D(U(3) + U_HEALTH) == 500 && D(U(4) + U_HEALTH) == 500);
    D(U(1) + U_HEALTH) = 550;              /* hit */
    STEPS(8);
    CHK("repair: a hit stops it for 8 s", D(U(1) + U_HEALTH) == 550);
    STEPS(1);
    CHK("repair: then it goes on", D(U(1) + U_HEALTH) == 570);
    for (i = 0; i < 100; i++)
        Rep_Tick(g, p);
    CHK("repair: the game's clock counts, not the ticks", D(U(1) + U_HEALTH) == 570);
    D(U(1) + U_HEALTH) = 995;
    STEPS(3);
    CHK("repair: never above full", D(U(1) + U_HEALTH) == 1000 && s_chgLast <= 1000);
    i = (int)s_chgN;
    D(s_c + 0x74 + 2 * 4) = 0;
    STEPS(5);
    CHK("repair: nothing to do, nothing sent", (int)s_chgN == i);
    MakeUnit(5, 1, p, 3, 0, 1); D(U(5) + U_TYPE) = (DWORD)type[0]; D(U(5) + U_HEALTH) = 100;
    STEPS(8);
    CHK("repair: a new unit in the slot rests first", D(U(5) + U_HEALTH) == 100);
    STEPS(2);
    CHK("repair: ... then it is its turn", D(U(5) + U_HEALTH) == 140);
    F(G_NOW) = 20.0f;
    Rep_Tick(g, p);
    STEPS(7);
    CHK("repair: a loaded save starts anew", D(U(5) + U_HEALTH) == 140);
    Rep_Set(3);
    Rep_Tick(g, p); STEPS(8);
    CHK("repair fast: 5 %", D(U(5) + U_HEALTH) == 190);
    Rep_Set(1); Rep_Tick(g, p); STEPS(8);
    CHK("repair slow: 1 %", D(U(5) + U_HEALTH) == 200);
    s_spGame = 0;
    STEPS(3);
    CHK("repair: no mission, nothing", D(U(5) + U_HEALTH) == 200);
    Rep_Set(0); Rep_Reset();
    CHK("heal key: there, but not assigned", k_unitItems[0].keyIni && !strcmp(k_unitItems[0].keyIni, "HealKey") && k_unitItems[0].keyDef == 0);
}

int main(void)
{
    DWORD g = (DWORD)s_game, p = (DWORD)s_p, sc = (DWORD)s_script;
    BYTE *globals = (BYTE *)VirtualAlloc((void *)0x00E30000, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD mt[3][0x10], comp[2];
    DWORD shooter[2], old;
    int i, n0, n1;
    float f1, f2;

    if (globals != (BYTE *)0x00E30000) {
        printf("RESULT boosttest skipped: game addresses not free in this process (exp - only if this line shows)\n");
        return 0;
    }
    k_stop = (DWORD)StopStandIn;
    r_fbBack = (DWORD)FbBack;
    r_rofBack = (DWORD)RofBody;
    r_dmgBack = (DWORD)DmgBack;
    r_dmgNone = (DWORD)DmgNone;
    k_sameTeam = (DWORD)SameTeam3;
    g_clientOk = TRUE;
    g_cheatActive = 1;

    D(g) = VT_EXG_GAME;
    s_c = g + 0x10138;
    D(s_c) = VT_UNITCONT;
    D(p) = VT_EXP_PLAYER;
    D(p + 8) = (DWORD)s_pinfo;
    B(p + 0xC) = 0;
    D((DWORD)s_pinfo + 0x234) = 3;          /* human team 3 */
    B(sc + 0xC) = 0xFF;
    D(G_PLAYER) = p; D(G_GAME) = g; D(G_UNITS) = s_c;

    MakeUnit(1, 1, p, 3, 0, 1);    /* own */
    MakeUnit(2, 2, sc, 2, 0, 1);   /* enemy */
    MakeUnit(3, 3, sc, 3, 0, 1);   /* allied script unit */
    MakeUnit(4, 4, sc, 2, 2, 1);   /* dead enemy */
    MakeUnit(5, 5, sc, 2, 0, 0);
    MakeUnit(6, 6, sc, 0, 0, 1);   /* neutral (team 0) */

    Range_Set(3); View_Set(1);
    Tick();
    printf("RESULT range 2x: own %.2f enemy %.2f allied %.2f / view own %.2f enemy %.2f (exp 2.00 1.00 1.00 / 1.25 1.00)\n",
           F(U(1) + U_RANGE), F(U(2) + U_RANGE), F(U(3) + U_RANGE), F(U(1) + U_VIEW), F(U(2) + U_VIEW));
    Range_Set(0); View_Set(0);
    Tick();
    printf("RESULT range/view off: own %.2f %.2f any %d %d (exp 1.00 1.00 0 0)\n",
           F(U(1) + U_RANGE), F(U(1) + U_VIEW), s_range.any, s_view.any);

    /* speed: own 1.5x + client copy */
    Speed_Set(2); Slow_Set(2);
    Tick();
    printf("RESULT speed: own %.2f client %.2f / enemy %.2f client %.2f / no-client enemy %.2f / dead %.2f allied %.2f "
           "neutral %.2f / spdOn %d (exp 1.50 1.50 / 0.50 0.50 / 0.50 / 1.00 1.00 1.00 / 1)\n",
           F(U(1) + U_SPEED), CU(1), F(U(2) + U_SPEED), CU(2), F(U(5) + U_SPEED), F(U(4) + U_SPEED), F(U(3) + U_SPEED),
           F(U(6) + U_SPEED), g_spdOn);

    MakeUnit(7, 2, sc, 2, 0, 1);
    F(U(2) + U_SPEED) = 0.5f;
    Tick();
    Slow_Set(0);
    F(U(1) + U_SPEED) = 3.0f;
    Speed_Set(0);
    Tick();
    printf("RESULT slot reuse + off: new %.2f client %.2f / old %.2f / own changed by script %.2f / spdOn %d "
           "(exp 1.00 1.00 / 0.50 / 3.00 / 0)\n", F(U(7) + U_SPEED), CU(7), F(U(2) + U_SPEED), F(U(1) + U_SPEED), g_spdOn);
    F(U(1) + U_SPEED) = 1.0f;

    Range_Set(2);
    Tick();
    Range_Reset();
    f1 = F(U(1) + U_RANGE);
    Tick();
    D(G_GAME) = (DWORD)s_game2;
    Range_Reset();
    f2 = F(U(1) + U_RANGE);
    D(G_GAME) = g;
    printf("RESULT reset: same game %.2f / game gone %.2f / tracking %d (exp 1.00 / 1.50 / 0)\n", f1, f2, s_range.any);
    Range_Set(0);
    F(U(1) + U_RANGE) = 1.0f;

    MakeUnit(2, 2, sc, 2, 0, 1);
    MakeUnit(8, 8, sc, 2, 0, 1);
    B(U(8) + U_FROZEN) = 1;
    s_stopN = 0;
    Frz_Set(1);
    Tick();
    n0 = (int)s_stopN;
    Tick();
    printf("RESULT freeze on: enemy %d no-client enemy %d own %d allied %d dead %d / stops %d then %d / last ecx ok %d / "
           "msg %d n=%d (exp 1 1 0 0 0 / 2 then 2 / 1 / 1 n=2)\n", B(U(2) + U_FROZEN), B(U(5) + U_FROZEN),
           B(U(1) + U_FROZEN), B(U(3) + U_FROZEN), B(U(4) + U_FROZEN), n0, (int)s_stopN,
           s_stopEcx == U(2) || s_stopEcx == U(5), s_msgN, s_msgLast);
    Frz_Set(0);
    Tick();
    printf("RESULT freeze off: enemy %d no-client %d other's %d any %d (exp 0 0 1 0)\n",
           B(U(2) + U_FROZEN), B(U(5) + U_FROZEN), B(U(8) + U_FROZEN), s_frzAny);

    /* many enemies */
    for (i = 10; i < NU; i++)
        MakeUnit(i, i, sc, 2, 0, 1);
    s_stopN = 0; s_msgN = 0;
    Frz_Set(1);
    Tick();
    n0 = (int)s_stopN; n1 = s_msgN;
    Tick();
    printf("RESULT freeze 72 enemies: stops %d + %d, msg after 1st tick %d, after 2nd %d n=%d (exp 64 + 8, 0, 1 n=72)\n",
           n0, (int)s_stopN - n0, n1, s_msgN, s_msgLast);
    Frz_Reset();
    printf("RESULT freeze reset: unit 10 %d unit 79 %d other's %d (exp 0 0 1)\n",
           B(U(10) + U_FROZEN), B(U(79) + U_FROZEN), B(U(8) + U_FROZEN));
    Frz_Set(0);

    /* fallback stub */
    mt[0][0x34 / 4] = (DWORD)mt[1];
    mt[1][0x3C / 4] = (DWORD)mt[2];
    ((float *)mt[2])[1] = 10.0f;
    comp[1] = U(1);
    F(U(1) + U_SPEED) = 2.0f;
    g_spdOn = 1;
    f1 = CallFallback((DWORD)mt[0], (DWORD)comp);
    F(U(1) + U_SPEED) = 0.05f;
    f2 = CallFallback((DWORD)mt[0], (DWORD)comp);
    printf("RESULT fallback: 2x %.2f / 0.05 %.2f", f1, f2);
    F(U(1) + U_SPEED) = 5.0f;
    f1 = CallFallback((DWORD)mt[0], (DWORD)comp);
    F(U(1) + U_SPEED) = 0.5f;
    f2 = CallFallback((DWORD)mt[0], (DWORD)comp);
    printf(" / 5x %.2f / 0.5 %.2f", f1, f2);
    g_spdOn = 0;
    f1 = CallFallback((DWORD)mt[0], (DWORD)comp);
    g_spdOn = 1; g_cheatActive = 0;
    f2 = CallFallback((DWORD)mt[0], (DWORD)comp);
    g_cheatActive = 1;
    printf(" / item off %.2f / no mission %.2f (exp 20.00 / 10.00 / 10.00 / 5.00 / 10.00 / 10.00)\n", f1, f2);
    F(U(1) + U_SPEED) = 1.0f;

    shooter[1] = U(1);
    Rof_Set(2);
    f1 = CallReload((DWORD)shooter, 4.0f);
    printf("RESULT reload 2x own: %.3f eax %u esp %s", f1, s_rofEax, s_esp0 == s_esp1 ? "ok" : "BAD");
    shooter[1] = U(2);
    f2 = CallReload((DWORD)shooter, 4.0f);
    printf(" / enemy %.3f", f2);
    old = D(U(1));
    D(U(1)) = 0x12345678;
    shooter[1] = U(1);
    f1 = CallReload((DWORD)shooter, 4.0f);
    D(U(1)) = old;
    Rof_Set(3);
    f2 = CallReload((DWORD)shooter, 4.0f);
    printf(" / other class %.3f / 3x own %.3f esp %s", f1, f2, s_esp0 == s_esp1 ? "ok" : "BAD");
    Rof_Set(0);
    f1 = CallReload((DWORD)shooter, 4.0f);
    printf(" / off %.3f (exp 2.125 7 ok / 4.250 / 4.250 / 1.417 ok / 4.250)\n", f1);

    D(U(1) + U_HEALTH) = 500; D(U(2) + U_HEALTH) = 500;
    Taken_Set(2);
    n0 = CallDamage(U(1), 100, sc);
    printf("RESULT damage 1/4: own 100 -> %d (edx %u arg %u)", n0, s_dEdx, s_dArg);
    Taken_Set(3);
    n0 = CallDamage(U(1), 3, sc);
    n1 = CallDamage(U(1), 100, p);
    printf(" / 1/10: 3 -> %d, friendly 100 -> %d", n0, n1);
    n0 = CallDamage(U(2), 100, p);
    printf(" / enemy 100 -> %d", n0);
    OneHit_Set(1);
    n0 = CallDamage(U(2), 100, p);
    n1 = CallDamage(U(1), 100, p);
    printf(" / one-hit enemy %d own %d", n0, n1);
    OneHit_Set(0); Factor_Set(1);
    n0 = CallDamage(U(2), 100, p);
    printf(" / 2x enemy %d", n0);
    Factor_Set(0);
    g_cheatActive = 0;
    n0 = CallDamage(U(1), 100, sc);
    g_cheatActive = 1;
    Taken_Set(0);
    n1 = CallDamage(U(1), 100, sc);
    printf(" / no mission %d / off %d (exp 25 (edx 25 arg 25) / 1, 10 / 100 / 500 10 / 200 / 100 / 100)\n", n0, n1);

    {
        static __declspec(align(16)) BYTE m_[0x40];
        DWORD m = (DWORD)m_;
        for (i = 0; i < 512; i++)
            D(s_c + 0x74 + i * 4) = 0;
        MakeUnit(1, 1, p, 3, 0, 1);
        MakeUnit(2, 2, sc, 2, 0, 1);
        MakeUnit(9, 9, m, 3, 0, 1);
        D(U(1) + U_HEALTH) = D(U(2) + U_HEALTH) = D(U(9) + U_HEALTH) = 500;
        g_rangeState = g_spdState = g_rofState = 1;
        Partner_Damage(1, 3, 2); Partner_Boost(g, p, 3, 1, 2, 2);
        printf("RESULT partner, but nobody there: %d %d range %.2f (exp 100 100 1.00)\n", CallDamage(U(9), 100, sc), CallDamage(U(2), 100, m), F(U(9) + U_RANGE));
        Partner_BoostOff();
        g_mateP = m;
        Partner_Damage(0, 3, 2);
        printf("RESULT partner damage: taken %d, dealt 5x %d, on the host's unit %d", CallDamage(U(9), 100, sc), CallDamage(U(2), 60, m), CallDamage(U(1), 60, m));
        printf(" / the host: taken %d dealt %d (exp 25, 300, 60 / 100 100)\n", CallDamage(U(1), 100, sc), CallDamage(U(2), 100, p));
        Partner_Damage(1, 0, 0);
        printf("RESULT partner one hit: %d host %d taken %d (exp 500 100 100)\n", CallDamage(U(2), 60, m), CallDamage(U(2), 100, p), CallDamage(U(9), 100, sc));
        Taken_Set(3); Factor_Set(1); Partner_Damage(0, 0, 0);
        printf("RESULT the host's own cheats, not the partner's: %d %d / %d %d (exp 100 60 / 10 200)\n", CallDamage(U(9), 100, sc), CallDamage(U(2), 60, m), CallDamage(U(1), 100, sc), CallDamage(U(2), 100, p));
        Partner_Damage(0, 2, 1);
        printf("RESULT both: %d %d / %d %d (exp 50 180 / 10 200)\n", CallDamage(U(9), 100, sc), CallDamage(U(2), 60, m), CallDamage(U(1), 100, sc), CallDamage(U(2), 100, p));
        Taken_Set(0); Factor_Set(0); Partner_Damage(0, 0, 0);
        Range_Set(1); Tick();
        Partner_Boost(g, p, 3, 1, 2, 2);
        Tick();
        printf("RESULT partner boost: range %.2f view %.2f speed %.2f / host %.2f %.2f %.2f / enemy %.2f / spdOn %d (exp 2.00 1.25 1.50 / 1.25 1.00 1.00 / 1.00 / 1)\n",
               F(U(9) + U_RANGE), F(U(9) + U_VIEW), F(U(9) + U_SPEED), F(U(1) + U_RANGE), F(U(1) + U_VIEW), F(U(1) + U_SPEED), F(U(2) + U_RANGE), g_spdOn);
        shooter[1] = U(9); f1 = CallReload((DWORD)shooter, 4.0f); shooter[1] = U(1); f2 = CallReload((DWORD)shooter, 4.0f);
        printf("RESULT partner fire rate 2x: %.3f host %.3f esp %s", f1, f2, s_esp0 == s_esp1 ? "ok" : "BAD");
        Rof_Set(3); shooter[1] = U(9); f1 = CallReload((DWORD)shooter, 4.0f); shooter[1] = U(1); f2 = CallReload((DWORD)shooter, 4.0f);
        printf(" / the host 3x: %.3f %.3f", f1, f2);
        Partner_Boost(g, p, 0, 0, 0, 0); shooter[1] = U(9); f1 = CallReload((DWORD)shooter, 4.0f); Rof_Set(0);
        printf(" / his off %.3f (exp 2.125 4.250 ok / 2.125 1.417 / 4.250)\n", f1);
        printf("RESULT partner boost off: %.2f %.2f %.2f host %.2f spdOn %d (exp 1.00 1.00 1.00 1.25 0)\n", F(U(9) + U_RANGE), F(U(9) + U_VIEW), F(U(9) + U_SPEED), F(U(1) + U_RANGE), g_spdOn);
        Partner_Boost(g, p, 99, 200, 77, 5); f1 = F(U(9) + U_RANGE);
        printf("RESULT values that do not exist: %.2f %.2f %d (exp 1.00 1.00 0)\n", f1, F(U(9) + U_SPEED), g_mRofOn);
        Partner_Boost(g, p, 3, 0, 0, 0); Partner_BoostOff();
        printf("RESULT he leaves: %.2f (exp 1.00)\n", F(U(9) + U_RANGE));
        g_mateP = 0; Range_Set(0); Tick();
        B(p + 0xC) = 4;
        D((DWORD)s_cu[1]) = D((DWORD)s_cu[9]) = VT_EXP_UNIT; D((DWORD)s_cu[2]) = 0x11223344;
        D((DWORD)s_cu[9] + CU_RECORD) = D((DWORD)s_cu[2] + CU_RECORD) = (DWORD)s_pinfo + 4 * 0x274; D((DWORD)s_cu[1] + CU_RECORD) = (DWORD)s_pinfo;
        F((DWORD)s_cu[1] + CU_SPEED) = F((DWORD)s_cu[2] + CU_SPEED) = F((DWORD)s_cu[9] + CU_SPEED) = 1.0f;
        Partner_LocalSpeed(p, 3); f1 = CU(9); f2 = CU(1);
        printf("RESULT speed in his own game: own %.2f the host's %.2f other class %.2f", f1, f2, CU(2));
        Partner_LocalSpeed(p, 0); f1 = CU(9); F((DWORD)s_cu[9] + CU_SPEED) = 3.0f; Partner_LocalSpeed(p, 0);
        printf(" / off %.2f, then hands off %.2f (exp 2.00 1.00 1.00 / 1.00, 3.00)\n", f1, CU(9));
        B(p + 0xC) = 0;
    }
    ExactTests();
    SideTests();
    RepairTests();
    printf("RESULT boosttest checks failed: %d (exp 0)\n", s_bad);
    return s_bad != 0;
}
