/* range, view, fire rate and speed of units */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <string.h>
#include "cheatmod.h"

#define VT_EXP_PLAYER   0x00D4397C   /* local human EXP_Player */
#define VT_EXG_GAME     0x00D78F6C   /* EXG_Game */
#define VT_UNITCONT     0x00D79590   /* EXG_UnitContainer */
#define VT_EXG_UNIT     0x00D82EC4
#define FN_GETOWNER     0x00718DE0   /* EXG_Unit vt+0x54: mov eax,[ecx+0xC8]; ret */
#define FN_CONT_VT0     0x004696C0
#define FN_STOP         0x0071DEF0   /* EXG_Unit::Stop, ecx = unit */
#define FN_CLIENTSPEED  0x0092CD00   /* EXP_Player vt+0x21C */
#define FN_SAMETEAM     0x00970920
#define VA_RELOAD       0x006FA230
#define VA_FALLBACK     0x0070BEA7
#define MAX_UNITS       0x200

/* EXG_Unit */
#define U_TEAM   0x18
#define U_ID     0xC0
#define U_OWNER  0xC8    /* EXP_Player-family owner */
#define U_HEALTH 0xD0    /* int */
#define U_TYPE   0x210   /* unit type */
#define U_STATE  0x230
#define U_SPEED  0x278
#define U_RANGE  0x280
#define U_VIEW   0x288
#define U_FROZEN 0x34C   /* byte Immovable */
/* EXP_Player (client) */
#define P_CUNITS 0x107A4 /* EXP_Unit* [0x200] by unit id */
#define CU_SPEED 0x370   /* float client copy of +0x278 */

#define FRZ_PER_TICK 64

typedef struct {
    DWORD game, p, c;
    int team;
} Ctx;

enum { SD_OWN, SD_MATE, SD_ENEMY, SD_COUNT };
static const char *const k_side[SD_COUNT] = { "own", "the partner's", "enemy" };

typedef struct {
    const char *name;      /* log name */
    int off;               /* unit field */
    BYTE client;           /* also keep the client copy (+0x370, speed only) */
    BYTE any;
    float want[SD_COUNT];  /* factor per side, 1.0 = off */
    BYTE logged[SD_COUNT];
    DWORD game;
    DWORD ptr[MAX_UNITS];  /* unit we changed in this slot (0 = none) */
    BYTE side[MAX_UNITS];
    float orig[MAX_UNITS];
    float val[MAX_UNITS];
} Field;

static Field s_range = { "weapon range", U_RANGE, 0, 0, { 1.0f, 1.0f, 1.0f } };
static Field s_view  = { "view range", U_VIEW, 0, 0, { 1.0f, 1.0f, 1.0f } };
static Field s_speed = { "speed", U_SPEED, 1, 0, { 1.0f, 1.0f, 1.0f } };

static BOOL g_commonOk, g_teamOk, g_clientOk, g_haveFreeze;
static int g_rangeState, g_spdState, g_rofState;   /* 0 = not tried, 1 = ok, -1 = failed */
static int g_err;

/* read by the asm stubs */
static BYTE g_spdOn;
static BYTE g_rofOn;
static float g_rofMul = 1.0f;
static BYTE g_mRofOn;
static float g_mRofMul = 1.0f;
static DWORD r_fbBack = 0x0070BEB2;
static DWORD r_rofBack = VA_RELOAD + 9;
static DWORD k_stop = FN_STOP;

/* freeze */
static int s_frzOn, s_frzMsg, s_frzAny;
static DWORD s_frzGame;
static DWORD s_frz[MAX_UNITS];

static const float k_boost[] = { 1.0f, 1.25f, 1.5f, 2.0f };
static const wchar_t *const k_boostNames[][2] = {
    { L"normal", L"normal" }, { L"1.25x", L"1,25x" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" } };
static const float k_rof[] = { 1.0f, 1.5f, 2.0f, 3.0f };
static const wchar_t *const k_rofNames[][2] = {
    { L"normal", L"normal" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" }, { L"3x", L"3x" } };
static const float k_eview[] = { 1.0f, 1.25f, 1.5f };
static const wchar_t *const k_eviewNames[][2] = { { L"normal", L"normal" }, { L"1.25x", L"1,25x" }, { L"1.5x", L"1,5x" } };
static const float k_slow[] = { 1.0f, 0.75f, 0.5f, 0.25f };   /* never below 0.1 (0x6E5BF7 divides by it) */
static const wchar_t *const k_slowNames[][2] = {
    { L"normal", L"normal" }, { L"0.75x", L"0,75x" }, { L"0.5x", L"0,5x" }, { L"0.25x", L"0,25x" } };
#define NCHO(a) ((int)(sizeof(a) / sizeof(a[0])))

#define WRF(a, v) (*(volatile float *)(DWORD)(a) = (v))
#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (v))

/* asm stubs */
/* 0x70BEA7, fallback branch of the move request */
static __declspec(naked) void Stub_Fallback(void)
{
    __asm {
        mov eax, dword ptr [ecx + 0x34]
        mov ecx, dword ptr [eax + 0x3C]
        movss xmm0, dword ptr [ecx + 4]            /* base speed */
        cmp byte ptr [g_spdOn], 0
        je fb_back
        cmp byte ptr [g_cheatActive], 0
        je fb_back
        mov eax, dword ptr [ebx + 4]               /* the unit */
        mov edx, dword ptr [eax + 0x278]           /* speed factor */
        cmp edx, 0x3DCCCCCD                        /* >= 0.1 */
        jb fb_back
        cmp edx, 0x40800000
        ja fb_back
        mulss xmm0, dword ptr [eax + 0x278]
    fb_back:
        jmp dword ptr [r_fbBack]                   /* 0x70BEB2: movss [esp+0x10],xmm0 */
    }
}

/* the first two instructions of 0x6FA230, then the rest of the original function */
static __declspec(naked) void Rof_Orig(void)
{
    __asm {
        mov eax, dword ptr [ecx + 4]
        mov eax, dword ptr [eax + 0x26C]
        jmp dword ptr [r_rofBack]
    }
}

/* 0x6FA230 entry: [esp+4] = base reload, ecx = shooter */
static __declspec(naked) void Stub_Reload(void)
{
    __asm {
        mov al, byte ptr [g_rofOn]                 /* eax is dead: the original loads it first */
        or al, byte ptr [g_mRofOn]
        jz rl_orig
        cmp byte ptr [g_cheatActive], 0
        je rl_orig
        mov eax, dword ptr [ecx + 4]               /* shooter's unit */
        test eax, eax
        jz rl_orig
        cmp dword ptr [eax], VT_EXG_UNIT
        jne rl_orig
        mov eax, dword ptr [eax + 0xC8]            /* owner */
        test eax, eax
        jz rl_orig
        cmp eax, dword ptr ds:[0x00E30B00]         /* local human EXP_Player */
        je rl_own
        cmp eax, dword ptr [g_mateP]
        jne rl_orig
        cmp byte ptr [g_mRofOn], 0
        je rl_orig
        push dword ptr [esp + 4]
        call Rof_Orig
        fmul dword ptr [g_mRofMul]
        ret 4
    rl_own:
        cmp byte ptr [g_rofOn], 0
        je rl_orig
        push dword ptr [esp + 4]                   /* base reload again */
        call Rof_Orig                              /* ret 4 pops our copy, st0 = reload time */
        fmul dword ptr [g_rofMul]
        ret 4
    rl_orig:
        jmp Rof_Orig
    }
}

/* game calls (from tick only) */
static __declspec(noinline) void CallStop(DWORD unit)
{
    __asm {
        pushad
        mov ebx, esp
        mov ecx, unit
        call dword ptr [k_stop]
        mov esp, ebx
        popad
    }
}

/* unit access */
static void LogErr(const char *what, DWORD code)
{
    if (g_err++ < 5)
        Log("Cheat unit boost: exception %08X caught in %s", code, what);
}

static BOOL CodeIs(DWORD va, const BYTE *b, SIZE_T n)
{
    return memcmp((const void *)va, b, n) == 0;
}

/* tick context */
static BOOL CtxGet(DWORD game, DWORD p, Ctx *x)
{
    DWORD c;
    BYTE slot;
    if (!game || !p || RD(game) != VT_EXG_GAME || RD(G_PLAYER) != p || RD(p) != VT_EXP_PLAYER)
        return FALSE;
    c = RD(G_UNITS);
    if (!c || RD(c) != VT_UNITCONT)
        return FALSE;
    slot = RDB(p + 0xC);   /* as IsSameTeam 0x970920 */
    x->team = RDI(RD(p + 8) + (slot == 0xFF ? 0x2740 : slot * 0x274) + 0x234);
    x->game = game;
    x->p = p;
    x->c = c;
    return TRUE;
}

static DWORD LivingUnit(DWORD c, int id)
{
    DWORD u = RD(c + 0x74 + id * 4);
    if (!u || RD(u) != VT_EXG_UNIT || RDW(u + U_ID) != (WORD)id)
        return 0;
    if (!RD(u + U_TYPE) || RD(u + U_STATE) != 0 || RDI(u + U_HEALTH) <= 0)
        return 0;
    return u;
}

static BOOL Matches(DWORD u, int enemy, const Ctx *x)
{
    int team;
    if (!enemy)
        return RD(u + U_OWNER) == x->p;
    team = RDI(u + U_TEAM);
    return team > 0 && team != x->team && RD(u + U_OWNER) != x->p;
}

/* the local client's copy of the speed factor, like EXP_Player 0x92CD00 */
static void ClientSpeed(DWORD p, DWORD u, float f)
{
    DWORD id = RDW(u + U_ID), cu;
    if (!g_clientOk || !p || id >= MAX_UNITS)
        return;
    cu = RD(p + P_CUNITS + id * 4);
    if (cu && RDF(cu + CU_SPEED) != f)
        WRF(cu + CU_SPEED, f);
}

static int SideOf(DWORD u, const Ctx *x)
{
    if (RD(u + U_OWNER) == x->p)
        return SD_OWN;
    if (g_mateP && RD(u + U_OWNER) == g_mateP)
        return SD_MATE;
    return Matches(u, 1, x) ? SD_ENEMY : -1;
}

static int FieldOff(const Field *f)
{
    return f->want[SD_OWN] == 1.0f && f->want[SD_MATE] == 1.0f && f->want[SD_ENEMY] == 1.0f;
}

static void FieldUndo(Field *f, int id, DWORD u, DWORD p)
{
    if (RD(u) == VT_EXG_UNIT && RDF(u + f->off) == f->val[id]) {
        WRF(u + f->off, f->orig[id]);
        if (f->client)
            ClientSpeed(p, u, f->orig[id]);
    }
    f->ptr[id] = 0;
}

static void FieldTick(Field *f, DWORD game, DWORD p)
{
    Ctx x;
    int id, any = 0, sd, n[SD_COUNT] = { 0 };
    if (FieldOff(f) && !f->any && f->game == game)
        return;
    __try {
        if (!CtxGet(game, p, &x))
            return;
        if (f->game != game) {
            memset(f->ptr, 0, sizeof(f->ptr));
            memset(f->logged, 0, sizeof(f->logged));
            f->game = game;
        }
        for (id = 0; id < MAX_UNITS; id++) {
            DWORD raw = RD(x.c + 0x74 + id * 4), u, t = f->ptr[id];
            float cur, v;
            if (t && t != raw) {
                f->ptr[id] = 0;
                t = 0;
            }
            u = LivingUnit(x.c, id);
            sd = u ? SideOf(u, &x) : -1;
            if (sd < 0 || f->want[sd] == 1.0f) {
                if (t)
                    FieldUndo(f, id, t, x.p);
                continue;
            }
            cur = RDF(u + f->off);
            if (!t || cur != f->val[id]) {
                if (!(cur >= 0.0f && cur <= 1000.0f)) {
                    f->ptr[id] = 0;
                    continue;
                }
                f->orig[id] = cur;
            }
            v = f->orig[id] * f->want[sd];
            if (cur != v) {
                WRF(u + f->off, v);
                n[sd]++;
            }
            if (f->client)
                ClientSpeed(x.p, u, v);
            f->ptr[id] = u;
            f->side[id] = (BYTE)sd;
            f->val[id] = v;
            any = 1;
        }
        f->any = (BYTE)any;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr(f->name, GetExceptionCode());
        return;
    }
    for (sd = 0; sd < SD_COUNT; sd++)
        if (n[sd] && !f->logged[sd]) {
            f->logged[sd] = 1;
            Log("Cheat unit boost: %s %.2fx on %d %s units", f->name, f->want[sd], n[sd], k_side[sd]);
        }
}

static void FieldReset(Field *f, int sd)
{
    int id;
    DWORD c, p;
    __try {
        c = RD(G_UNITS);
        if (f->game && RD(G_GAME) == f->game && RD(f->game) == VT_EXG_GAME && c == f->game + 0x10138 &&
            RD(c) == VT_UNITCONT) {
            p = RD(G_PLAYER);
            if (p && RD(p) != VT_EXP_PLAYER)
                p = 0;
            for (id = 0; id < MAX_UNITS; id++)
                if (f->ptr[id] && (sd < 0 || f->side[id] == sd) && RD(c + 0x74 + id * 4) == f->ptr[id])
                    FieldUndo(f, id, f->ptr[id], p);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr(f->name, GetExceptionCode());
    }
    if (sd >= 0) {
        for (id = 0; id < MAX_UNITS; id++)
            if (f->side[id] == sd)
                f->ptr[id] = 0;
        f->logged[sd] = 0;
        return;
    }
    memset(f->ptr, 0, sizeof(f->ptr));
    memset(f->logged, 0, sizeof(f->logged));
    f->game = 0;
    f->any = 0;
}

static void FieldSet(Field *f, int sd, const float *k, int n, int v)
{
    float w = v > 0 && v < n ? k[v] : 1.0f;
    if (w != f->want[sd])
        f->logged[sd] = 0;
    f->want[sd] = w;
}

/* items: range, view, speed, enemy speed */
static void Spd_Update(void) { g_spdOn = (BYTE)!FieldOff(&s_speed); }

static void Range_Set(int v) { FieldSet(&s_range, SD_OWN, k_boost, NCHO(k_boost), v); }
static void View_Set(int v)  { FieldSet(&s_view, SD_OWN, k_boost, NCHO(k_boost), v); }
static void EView_Set(int v) { FieldSet(&s_view, SD_ENEMY, k_eview, NCHO(k_eview), v); }
static void Speed_Set(int v) { FieldSet(&s_speed, SD_OWN, k_boost, NCHO(k_boost), v); Spd_Update(); }
static void Slow_Set(int v)  { FieldSet(&s_speed, SD_ENEMY, k_slow, NCHO(k_slow), v); Spd_Update(); }

static void Range_Tick(DWORD game, DWORD p) { FieldTick(&s_range, game, p); }
static void View_Tick(DWORD game, DWORD p)  { FieldTick(&s_view, game, p); }
static void Speed_Tick(DWORD game, DWORD p) { FieldTick(&s_speed, game, p); }

static void Range_Reset(void) { FieldReset(&s_range, -1); }
static void View_Reset(void)  { FieldReset(&s_view, -1); }
static void Speed_Reset(void) { FieldReset(&s_speed, -1); }

/* the partner of a co-op mission (cocheat.c, server tick) */
void Partner_Boost(DWORD game, DWORD p, int range, int view, int rof, int speed)
{
    float f = rof > 0 && rof < NCHO(k_rof) ? k_rof[rof] : 1.0f;
    if (g_rangeState == 1) {
        FieldSet(&s_range, SD_MATE, k_boost, NCHO(k_boost), range);
        FieldSet(&s_view, SD_MATE, k_boost, NCHO(k_boost), view);
        FieldTick(&s_range, game, p);
        FieldTick(&s_view, game, p);
    }
    if (g_spdState == 1) {
        FieldSet(&s_speed, SD_MATE, k_boost, NCHO(k_boost), speed);
        FieldTick(&s_speed, game, p);
        Spd_Update();
    }
    g_mRofMul = 1.0f / f;
    g_mRofOn = (BYTE)(f != 1.0f && g_rofState == 1);
}

void Partner_BoostOff(void)
{
    s_range.want[SD_MATE] = s_view.want[SD_MATE] = s_speed.want[SD_MATE] = 1.0f;
    FieldReset(&s_range, SD_MATE);
    FieldReset(&s_view, SD_MATE);
    FieldReset(&s_speed, SD_MATE);
    Spd_Update();
    g_mRofOn = 0;
}

/* At the partner */
#define VT_EXP_UNIT 0x00D46A50
#define CU_RECORD   0x164
void Partner_LocalSpeed(DWORD p, int speed)
{
    static int s_any;
    float f = speed > 0 && speed < NCHO(k_boost) ? k_boost[speed] : 1.0f;
    DWORD rec, u;
    int id;
    if ((f == 1.0f && !s_any) || !g_clientOk)
        return;
    __try {
        if (!p || RD(p) != VT_EXP_PLAYER || RDB(p + 0xC) > 15)
            return;
        rec = RD(p + 8) + RDB(p + 0xC) * 0x274;
        for (id = 0; id < MAX_UNITS; id++) {
            u = RD(p + P_CUNITS + id * 4);
            if (u && RD(u) == VT_EXP_UNIT && RD(u + CU_RECORD) == rec && RDF(u + CU_SPEED) != f)
                WRF(u + CU_SPEED, f);
        }
        s_any = f != 1.0f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("speed at the partner", GetExceptionCode());
    }
}

/* freeze enemies */
static void Frz_Set(int v)
{
    s_frzOn = v != 0;
    s_frzMsg = s_frzOn;
}

static void Frz_Tick(DWORD game, DWORD p)
{
    Ctx x;
    int id, n = 0, stops = 0, total = 0;
    if (!s_frzOn && !s_frzAny && s_frzGame == game)
        return;
    __try {
        if (!CtxGet(game, p, &x))
            return;
        if (s_frzGame != game) {
            memset(s_frz, 0, sizeof(s_frz));
            s_frzGame = game;
        }
        for (id = 0; id < MAX_UNITS; id++) {
            DWORD raw = RD(x.c + 0x74 + id * 4), u, t = s_frz[id];
            if (t && t != raw) {
                s_frz[id] = 0;
                t = 0;
            }
            u = LivingUnit(x.c, id);
            if (s_frzOn && u && Matches(u, 1, &x)) {
                if (t)
                    total++;
                if (RDB(u + U_FROZEN) || stops >= FRZ_PER_TICK)
                    continue;
                WRB(u + U_FROZEN, 1);   /* like Python Immovable = 1 (0x726308) */
                CallStop(u);
                stops++;
                if (!t) {
                    n++;
                    total++;
                }
                s_frz[id] = u;
            } else if (t) {
                if (RD(t) == VT_EXG_UNIT && RDB(t + U_FROZEN))
                    WRB(t + U_FROZEN, 0);
                s_frz[id] = 0;
            }
        }
        s_frzAny = total > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("freeze", GetExceptionCode());
        return;
    }
    if (n)
        Log("Cheat unit boost: %d enemy units frozen", n);
    if (s_frzMsg && total && stops < FRZ_PER_TICK) {
        s_frzMsg = 0;
        Cheat_Msg(3000, TR(L"%d enemy units frozen", L"%d gegnerische Einheiten eingefroren"), total);
    }
}

static void Frz_Reset(void)
{
    int id;
    DWORD c;
    __try {
        c = RD(G_UNITS);
        if (s_frzGame && RD(G_GAME) == s_frzGame && RD(s_frzGame) == VT_EXG_GAME && c == s_frzGame + 0x10138 &&
            RD(c) == VT_UNITCONT)
            for (id = 0; id < MAX_UNITS; id++) {
                DWORD t = s_frz[id];
                if (t && RD(c + 0x74 + id * 4) == t && RD(t) == VT_EXG_UNIT && RDB(t + U_FROZEN))
                    WRB(t + U_FROZEN, 0);
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogErr("freeze reset", GetExceptionCode());
    }
    memset(s_frz, 0, sizeof(s_frz));
    s_frzGame = 0;
    s_frzAny = 0;
    s_frzMsg = s_frzOn;
}

/* install: the code must be exactly the analysed 1.0.1.1 code */
static BOOL CommonOk(void)
{
    /* EXG_Unit vt+0x54 = GetOwner */
    static const BYTE eOwner[] = { 0x8B, 0x81, 0xC8, 0x00, 0x00, 0x00, 0xC3 };
    /* the ctor writes 1.0 into +0x278 / +0x280 / +0x288 */
    static const BYTE eCtorSpeed[] = { 0xF3, 0x0F, 0x11, 0x85, 0x78, 0x02, 0x00, 0x00 };
    static const BYTE eCtorRange[] = { 0xF3, 0x0F, 0x11, 0x85, 0x80, 0x02, 0x00, 0x00 };
    static const BYTE eCtorView[] = { 0xF3, 0x0F, 0x11, 0x85, 0x88, 0x02, 0x00, 0x00 };
    /* IsSameTeam: team = [[p+8] + id*0x274 */
    static const BYTE eTeam[] = { 0x8A, 0x41, 0x0C, 0x3C, 0xFF, 0x75, 0x18, 0x8B, 0x41, 0x08, 0x8B, 0x4C, 0x24, 0x04,
                                  0x05, 0x40, 0x27, 0x00, 0x00, 0x3B, 0x88, 0x34, 0x02, 0x00, 0x00 };
    static const BYTE eTeam2[] = { 0x69, 0xC0, 0x74, 0x02, 0x00, 0x00, 0x03, 0x41, 0x08 };
    static int done;
    if (done)
        return g_commonOk;
    done = 1;
    __try {
        g_commonOk = RD(VT_EXG_UNIT + 0x54) == FN_GETOWNER && CodeIs(FN_GETOWNER, eOwner, sizeof(eOwner)) &&
                     RD(VT_UNITCONT) == FN_CONT_VT0 && CodeIs(0x0071D02B, eCtorSpeed, sizeof(eCtorSpeed)) &&
                     CodeIs(0x0071D03B, eCtorRange, sizeof(eCtorRange)) && CodeIs(0x0071D04B, eCtorView, sizeof(eCtorView));
        g_teamOk = CodeIs(FN_SAMETEAM, eTeam, sizeof(eTeam)) && CodeIs(FN_SAMETEAM + 0x22, eTeam2, sizeof(eTeam2));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_commonOk = g_teamOk = FALSE;
    }
    if (!g_commonOk)
        Log("  [skipped] Cheat unit boost: unit layout does not match");
    return g_commonOk;
}

static int RangeView_Install(void)
{
    /* getter 0x7194F0: movss xmm0,[edx+0x280] */
    static const BYTE eRange[] = { 0xF3, 0x0F, 0x10, 0x82, 0x80, 0x02, 0x00, 0x00 };
    static const BYTE eView[] = { 0xF3, 0x0F, 0x59, 0x81, 0x88, 0x02, 0x00, 0x00 };
    BOOL ok = FALSE;
    if (g_rangeState)
        return g_rangeState > 0;
    __try {
        ok = CommonOk() && CodeIs(0x0071950B, eRange, sizeof(eRange)) && CodeIs(0x00719477, eView, sizeof(eView));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = FALSE;
    }
    g_rangeState = ok ? 1 : -1;
    Log(ok ? "  [ok] Cheat: units range/view (unit +0x280/+0x288)"
           : "  [skipped] Cheat: units range/view (code does not match)");
    return ok;
}

static int EView_Install(void) { return RangeView_Install() && g_teamOk; }

static int Speed_Install(void)
{
    static const BYTE eFall[] = { 0x8B, 0x41, 0x34, 0x8B, 0x48, 0x3C, 0xF3, 0x0F, 0x10, 0x41, 0x04 };
    static const BYTE eUnit[] = { 0x8B, 0x5D, 0x08, 0x8B, 0x4B, 0x04 };   /* 0x70BE2D: ebx = arg 1, ecx = [ebx+4] */
    static const BYTE eMax[] = { 0xF3, 0x0F, 0x10, 0x81, 0x78, 0x02, 0x00, 0x00 };   /* 0x70BE6A: modded max */
    static const BYTE eBranch[] = { 0x8B, 0x89, 0x84, 0x01, 0x00, 0x00, 0x85, 0xC9, 0x75, 0x08 };   /* 0x70BE95 */
    static const BYTE eStore[] = { 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x10, 0x8B, 0x55, 0x1C };   /* 0x70BEB2 */
    /* EXP_Player 0x92CD00 */
    static const BYTE eClient[] = { 0x66, 0x8B, 0x44, 0x24, 0x04, 0x66, 0x3D, 0x00, 0x02, 0x73, 0x0E, 0x0F, 0xB7, 0xC0,
                                    0x8B, 0x84, 0x81, 0xA4, 0x07, 0x01, 0x00, 0x85, 0xC0, 0x75, 0x05, 0x32, 0xC0, 0xC2,
                                    0x08, 0x00, 0xF3, 0x0F, 0x10, 0x44, 0x24, 0x08, 0xF3, 0x0F, 0x11, 0x80, 0x70, 0x03,
                                    0x00, 0x00 };
    BOOL ok = FALSE;
    if (g_spdState)
        return g_spdState > 0;
    g_spdState = -1;
    __try {
        ok = CommonOk() && g_teamOk && CodeIs(0x0070BE2D, eUnit, sizeof(eUnit)) && CodeIs(0x0070BE6A, eMax, sizeof(eMax)) &&
             CodeIs(0x0070BE95, eBranch, sizeof(eBranch)) && CodeIs(0x0070BEB2, eStore, sizeof(eStore));
        g_clientOk = RD(VT_EXP_PLAYER + 0x21C) == FN_CLIENTSPEED && CodeIs(FN_CLIENTSPEED, eClient, sizeof(eClient));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = g_clientOk = FALSE;
    }
    if (!ok || !g_clientOk) {
        Log("  [skipped] Cheat: unit speed (move request / client code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_FALLBACK, (void *)Stub_Fallback, eFall, sizeof(eFall), "Cheat: unit speed (move request fallback)"))
        return 0;
    g_spdState = 1;
    return 1;
}

static int Rof_Install(void)
{
    static const BYTE eHead[] = { 0x8B, 0x41, 0x04, 0x8B, 0x80, 0x6C, 0x02, 0x00, 0x00 };
    static const BYTE eBase[] = { 0xD8, 0x4C, 0x24, 0x0C };                     /* 0x6FA2AF fmul [esp+0xC] = base arg */
    static const BYTE eRet[] = { 0x83, 0xC4, 0x08, 0xC2, 0x04, 0x00 };          /* 0x6FA2B5 add esp,8; ret 4 */
    BOOL ok = FALSE;
    if (g_rofState)
        return g_rofState > 0;
    g_rofState = -1;
    __try {
        ok = CommonOk() && CodeIs(0x006FA2AF, eBase, sizeof(eBase)) && CodeIs(0x006FA2B5, eRet, sizeof(eRet));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = FALSE;
    }
    if (!ok) {
        Log("  [skipped] Cheat: own units fire rate (reload code does not match)");
        return 0;
    }
    if (!Cheat_JmpPatch(VA_RELOAD, (void *)Stub_Reload, eHead, sizeof(eHead), "Cheat: own units fire rate (reload time)"))
        return 0;
    g_rofState = 1;
    return 1;
}

static void Rof_Set(int v)
{
    float f = v > 0 && v < NCHO(k_rof) ? k_rof[v] : 1.0f;
    g_rofMul = 1.0f / f;
    g_rofOn = (BYTE)(f != 1.0f);
}

static int Frz_Install(void)
{
    static const BYTE eCheck[] = { 0x8B, 0x47, 0x1C, 0x80, 0xB8, 0x4C, 0x03, 0x00, 0x00, 0x00, 0x74, 0x26 };  /* 0x6FF40D */
    static const BYTE eStop[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0x53, 0x56, 0x8B, 0xF1, 0x57 };
    static const BYTE eStopRet[] = { 0x5F, 0x5E, 0xB0, 0x01, 0x5B, 0x8B, 0xE5, 0x5D, 0xC3 };                   /* 0x71E023 */
    static const BYTE eHelper[] = { 0x88, 0x81, 0x4C, 0x03, 0x00, 0x00, 0xE9, 0xB5, 0xF8, 0xFF, 0xFF };        /* 0x71E630 */
    if (g_haveFreeze)
        return 1;
    __try {
        g_haveFreeze = CommonOk() && g_teamOk && CodeIs(0x006FF40D, eCheck, sizeof(eCheck)) &&
                       CodeIs(FN_STOP, eStop, sizeof(eStop)) && CodeIs(0x0071E023, eStopRet, sizeof(eStopRet)) &&
                       CodeIs(0x0071E630, eHelper, sizeof(eHelper));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_haveFreeze = FALSE;
    }
    Log(g_haveFreeze ? "  [ok] Cheat: freeze enemies (unit +0x34C, Stop 0x71DEF0)"
                     : "  [skipped] Cheat: freeze enemies (code does not match)");
    return g_haveFreeze;
}

/* items */
static const CheatItem k_items[] = {
    { "UnitRange", { L"Own units: weapon range", L"Eigene Einheiten: Waffenreichweite" }, CG_UNITS, CK_CHOICE,
      k_boostNames, NCHO(k_boostNames), RangeView_Install, Range_Set, Range_Tick, NULL, Range_Reset,
      CF_MPOK, NULL, 0, { L"Range %s", L"Reichweite %s" } },
    { "UnitViewRange", { L"Own units: view range", L"Eigene Einheiten: Sichtweite" }, CG_UNITS, CK_CHOICE,
      k_boostNames, NCHO(k_boostNames), RangeView_Install, View_Set, View_Tick, NULL, View_Reset,
      CF_MPOK, NULL, 0, { L"View %s", L"Sicht %s" } },
    { "UnitFireRate", { L"Own units: fire rate", L"Eigene Einheiten: Feuerrate" }, CG_UNITS, CK_CHOICE,
      k_rofNames, NCHO(k_rofNames), Rof_Install, Rof_Set, NULL, NULL, NULL,
      CF_MPOK, NULL, 0, { L"Fire rate %s", L"Feuerrate %s" } },
    { "UnitSpeed", { L"Own units: speed", L"Eigene Einheiten: Geschwindigkeit" }, CG_UNITS, CK_CHOICE,
      k_boostNames, NCHO(k_boostNames), Speed_Install, Speed_Set, Speed_Tick, NULL, Speed_Reset,
      CF_MPOK, NULL, 0, { L"Unit speed %s", L"Einheitentempo %s" } },
    { "EnemySpeed", { L"Enemies slower", L"Gegner langsamer" }, CG_ENEMY, CK_CHOICE,
      k_slowNames, NCHO(k_slowNames), Speed_Install, Slow_Set, Speed_Tick, NULL, Speed_Reset,
      CF_MPOK, NULL, 0, { L"Enemies %s", L"Gegner %s" } },
    { "EnemyViewRange", { L"Enemies see farther", L"Gegner sehen weiter" }, CG_ENEMY, CK_CHOICE,
      k_eviewNames, NCHO(k_eviewNames), EView_Install, EView_Set, View_Tick, NULL, View_Reset,
      CF_MPOK, NULL, 0, { L"Enemy view %s", L"Gegner-Sicht %s" } },
    { NULL, { L"Freeze enemies (can block missions!)", L"Gegner einfrieren (Mission kann hängen!)" }, CG_ENEMY, CK_TOGGLE,
      NULL, 0, Frz_Install, Frz_Set, Frz_Tick, NULL, Frz_Reset,
      CF_MPOK, NULL, 0, { L"Enemies frozen", L"Gegner eingefroren" } },
};

int ModUnitBoost_Items(const CheatItem **items)
{
    *items = k_items;
    return NCHO(k_items);
}
