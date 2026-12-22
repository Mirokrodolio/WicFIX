/* reveal map, map lighting */
#include "cheatmod.h"

#define VT_EXP_PLAYER  0x00D4397C
#define P_LOSCHEAT     0x11400

static int s_revState;
static int s_revOn;
static DWORD s_revP;     /* EXP_Player whose flag we set (0 = none) */

static int Rev_Install(void)
{
    static const BYTE eRead[] = { 0x80, 0xBF, 0x00, 0x14, 0x01, 0x00, 0x00, 0x74, 0x5E };   /* cmp [edi+0x11400],0 / je */
    static const BYTE eHud[] = { 0x80, 0xBB, 0x00, 0x14, 0x01, 0x00, 0x00, 0x74, 0x3F };    /* cmp [ebx+0x11400],0 / je */
    static const BYTE eCtor[] = { 0x88, 0x9D, 0x00, 0x14, 0x01, 0x00 };                     /* mov [ebp+0x11400],bl */
    int ok = 0;
    if (s_revState)
        return s_revState > 0;
    s_revState = -1;
    __try {
        ok = memcmp((void *)0x009356C1, eRead, sizeof(eRead)) == 0 &&
             memcmp((void *)0x00944EF2, eHud, sizeof(eHud)) == 0 &&
             memcmp((void *)0x0093AD58, eCtor, sizeof(eCtor)) == 0 &&
             RD(VT_EXP_PLAYER + 0x6C) == 0x00935670;   /* visible-units handler */
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: reveal map (LOS flag code does not match)");
        return 0;
    }
    Log("  [ok] Cheat: reveal map (EXP_Player+0x11400, no patch)");
    s_revState = 1;
    return 1;
}

static int Rev_Valid(DWORD p)
{
    return p >= 0x10000 && RD(G_PLAYER) == p && RD(p) == VT_EXP_PLAYER;
}

static void Rev_Clear(void)
{
    DWORD p = s_revP;
    s_revP = 0;
    __try {
        if (Rev_Valid(p) && RDB(p + P_LOSCHEAT))
            *(volatile BYTE *)(p + P_LOSCHEAT) = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void Rev_Tick(DWORD game, DWORD p)
{
    if (s_revState != 1 || !s_revOn)
        return;
    __try {
        if (!Rev_Valid(p))
            return;
        if (!RDB(p + P_LOSCHEAT))
            *(volatile BYTE *)(p + P_LOSCHEAT) = 1;
        s_revP = p;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_revP = 0;
    }
}

static void Rev_Set(int value)
{
    DWORD p;
    s_revOn = value != 0;
    if (s_revState != 1)
        return;
    if (!s_revOn) {
        Rev_Clear();
        return;
    }
    p = Cheat_Player();
    if (p)
        Rev_Tick(0, p);
}

/* Mission over/left */
static void Rev_Reset(void)
{
    Rev_Clear();
}

/* light The game keeps a list of light settings */
#define P_AUTOMOOD  0x12A40
#define G_MOODS     0x00E1E6A8
#define MD_COUNT    0x04
#define MD_LIST     0x10
#define MD_CUR      0x14
#define MD_LOCK     0x1C
#define MD_FADE     0x44
#define MD_START    0x48
enum { LG_MISSION, LG_CLEAR, LG_GLOOMY, LG_NIGHT, LG_BOMB, LG_N };
static const wchar_t *const k_lgNames[LG_N][2] = {
    { L"as in the mission", L"wie in der Mission" }, { L"clear", L"klar" }, { L"gloomy", L"düster" },
    { L"night", L"Nacht" }, { L"after the bomb", L"nach der Bombe" } };
static const struct { int light; DWORD name; } k_lgFrame[] = {
    { LG_GLOOMY, 0x1A780449 }, { LG_GLOOMY, 0x154F03F8 }, { LG_GLOOMY, 0x052101CB },
    { LG_NIGHT, 0x0648021B }, { LG_BOMB, 0x066E0218 } };                               /* night, nuked */
static DWORD k_moodSet = 0x00B00220, k_moodAuto = 0x0093CD50;
static int s_lgState;
static int s_lgSel, s_lgDone;
static DWORD s_lgList;               /* list we changed, 0 = nothing changed */
static BYTE s_lgAuto, s_lgFiles;
static int s_lgOld, s_lgOur;
static DWORD s_lgFade, s_lgStart;
static BYTE s_lgTell;

static void CallMoodSet(DWORD list, int n)
{
    __asm {
        mov eax, list
        mov edx, n
        xorps xmm0, xmm0
        call dword ptr [k_moodSet]
    }
}

static void CallMoodAuto(int on)
{
    __asm {
        mov eax, on
        call dword ptr [k_moodAuto]
    }
}

static int Light_Find(DWORD list, int light)
{
    int i, k, n = RDI(list + MD_COUNT);
    for (k = 0; k < (int)(sizeof(k_lgFrame) / sizeof(k_lgFrame[0])); k++)
        for (i = 0; i < n && i < 64 && k_lgFrame[k].light == light; i++)
            if (RD(RD(RD(list + MD_LIST) + i * 4)) == k_lgFrame[k].name)
                return i;
    return -2;
}

static void Light_Put(DWORD list, int n)
{
    CallMoodSet(list, n);
    s_lgOur = n;
    s_lgFade = RD(list + MD_FADE);
    s_lgStart = RD(list + MD_START);
}

/* Back to what the mission has */
static void Light_Undo(DWORD p, DWORD list)
{
    BOOL ours = s_lgList == list && !RDB(p + P_AUTOMOOD);
    s_lgList = 0;
    if (!ours)
        return;
    if (s_lgAuto) {
        CallMoodAuto(1);
    } else if (s_lgFiles) {
        if (RDI(list + MD_COUNT) > 0) {
            *(volatile BYTE *)(p + P_AUTOMOOD) = 1;
            CallMoodAuto(0);
        }
    } else if (RDI(list + MD_CUR) == s_lgOur) {
        CallMoodSet(list, s_lgOld);
    }
}

static BOOL Light_Do(DWORD p, DWORD list)
{
    int n = -1;
    s_lgAuto = RDB(p + P_AUTOMOOD) != 0;
    s_lgFiles = 0;
    if (s_lgAuto)
        CallMoodAuto(0);
    s_lgOld = RDI(list + MD_CUR);
    s_lgList = list;
    if (s_lgSel == LG_GLOOMY && RDI(list + MD_COUNT) <= 0) {
        CallMoodAuto(1);
        *(volatile BYTE *)(p + P_AUTOMOOD) = 0;
        s_lgFiles = 1;
        n = RDI(list + MD_COUNT) > 1 ? RDI(list + MD_COUNT) - 1 : -2;
    } else if (s_lgSel != LG_CLEAR) {
        n = Light_Find(list, s_lgSel);
    }
    if (n < -1) {
        Light_Undo(p, list);
        return FALSE;
    }
    Light_Put(list, n);
    return TRUE;
}

static void Light_Tick(DWORD game, DWORD p)
{
    static int s_errs;
    if (s_lgState != 1 || (!s_lgSel && !s_lgList))
        return;
    __try {
        DWORD list = RD(G_MOODS);
        if (!Rev_Valid(p) || list < 0x10000 || (RDB(list + MD_LOCK) & 1))
            return;
        if (s_lgList && (s_lgList != list || RDB(p + P_AUTOMOOD) || (s_lgFiles && RDI(list + MD_COUNT) <= 0))) {
            s_lgList = 0;
            s_lgDone = 0;
        }
        if (s_lgDone != s_lgSel) {
            if (s_lgList)
                Light_Undo(p, list);
            s_lgDone = s_lgSel;
            if (s_lgSel && !Light_Do(p, list)) {
                Log("Cheat: light: this map has no '%ls'", k_lgNames[s_lgSel][0]);
                if (s_lgTell)
                    Cheat_Msg(5000, TR(L"This map does not have this lighting", L"Diese Karte hat dieses Licht nicht"));
            }
            s_lgTell = 0;
        } else if (s_lgList && (RDI(list + MD_CUR) != s_lgOur || RD(list + MD_FADE) != s_lgFade || RD(list + MD_START) != s_lgStart)) {
            s_lgOld = RDI(list + MD_CUR);
            Light_Put(list, s_lgOur);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_lgList = 0;
        if (++s_errs == 5)
            s_lgState = -1;
        Log("Cheat: light: exception %08X", GetExceptionCode());
    }
}

/* Only game functions can change it, so tick() does the work */
static void Light_Set(int v)
{
    s_lgSel = v > 0 && v < LG_N ? v : 0;
    s_lgTell = s_lgSel != 0;
}

/* Mission over: the list goes with the map */
static void Light_Reset(void)
{
    s_lgList = 0;
    s_lgDone = 0;
}

static int Light_Install(void)
{
    static const BYTE eAuto[] = { 0x8B, 0x0D, 0x00, 0x0B, 0xE3, 0x00, 0x3A, 0x81, 0x40, 0x2A, 0x01, 0x00, 0x74, 0x66, 0x84, 0xC0 };
    static const BYTE eSet[] = { 0xF6, 0x40, 0x1C, 0x01, 0x75, 0x3C, 0x3B, 0x50, 0x04, 0x7C, 0x03, 0x32, 0xC0, 0xC3 };
    int ok = 0;
    if (s_lgState)
        return s_lgState > 0;
    __try {
        ok = memcmp((void *)k_moodAuto, eAuto, sizeof(eAuto)) == 0 && memcmp((void *)k_moodSet, eSet, sizeof(eSet)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    s_lgState = ok ? 1 : -1;
    Log(ok ? "  [ok] Cheat: light of the map (no patch)" : "  [skipped] Cheat: light of the map (code does not match)");
    return ok;
}

DWORD ModVision_Lights(void)
{
    DWORD m = 1u << LG_MISSION | 1u << LG_CLEAR, p = Cheat_Player(), list;
    int i;
    __try {
        if (!p || !Rev_Valid(p) || (list = RD(G_MOODS)) < 0x10000)
            return ~0u;
        if (RDB(p + P_AUTOMOOD) || RDI(list + MD_COUNT) <= 0 || (s_lgList == list && s_lgFiles))
            return m | 1u << LG_GLOOMY;
        for (i = LG_GLOOMY; i < LG_N; i++)
            if (Light_Find(list, i) >= 0)
                m |= 1u << i;
        return m;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return ~0u;
    }
}

static const CheatItem k_items[] = {
    { "RevealMap", { L"Reveal map (show all units)", L"Karte aufdecken (alle Einheiten zeigen)" }, CG_GAME, CK_TOGGLE,
      NULL, 0, Rev_Install, Rev_Set, Rev_Tick, NULL, Rev_Reset,
      CF_MPOK, NULL, 0, { L"Map revealed", L"Karte offen" } },
    { "MissionLight", { L"Map lighting", L"Licht der Karte" }, CG_GAME, CK_CHOICE,
      k_lgNames, LG_N, Light_Install, Light_Set, Light_Tick, NULL, Light_Reset,
      CF_MPOK, NULL, 0, { L"Light: %s", L"Licht: %s" } },
};

int ModVision_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
