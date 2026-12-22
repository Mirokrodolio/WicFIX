/* all tactical aid */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "cheatmod.h"

#define MS_VT_EXP_PLAYER  0x00D4397C
#define MS_VT_EXG_SUPPORT 0x00D83BD0
#define MS_VT_TAHANDLER   0x00D4B5F8   /* WICP_TacticalAidHandler = [p+0x1106C] */
#define MS_DEFS           0x00E1F568   /* WICO_SupportManager* */
#define MS_FN_ADD         0x0092FF90   /* EXP_Player::AddSupportWeapon (vt+0x394) */
#define MS_FN_REMOVE      0x0092FF70   /* EXP_Player::RemoveSupportWeapon (vt+0x398) */
#define MS_FN_READY       0x00715680
#define MS_TA_ADD_IMPL    0x008D4470
#define MS_TA_REM_IMPL    0x008D43D0
#define MS_SETCAT         0x008D3DC0

#define TA_SLOTS    30   /* client menu slots */
#define TA_VISIBLE  10
#define TA_CATS     3    /* categories = tabs ([h+0x3C] == 3 live) */
#define TA_CAP      26
#define MAX_MINE    TA_SLOTS
#define SYNC_TICKS  16

/* TA types, strongest first */
enum { F_US, F_USSR, F_NATO, F_COUNT };
typedef struct { DWORD h[F_COUNT][3]; int cat; const char *name; } TaType;
static const TaType k_types[] = {
    /* TacticalNuke */
    { { { 0x98990A38, 0x2E8F05C0 }, { 0x98EC0A53 }, { 0x98990A38 } }, 2, "nuke" },
    { { { 0x10B60D33, 0x8E6D0A13 }, { 0x2CEB0DD8, 0xA38B0AB8 }, { 0xA3380A9D } }, 2, "carpet bombing" },
    /* DaisyCutter_US | DaisyCutter_USSR_REBALANCED */
    { { { 0x7B270967 }, { 0x10E90D2C }, { 0x8E9A09F1 } }, 2, "BLU-82B/fuel-air bomb" },
    /* Napalmstrike */
    { { { 0x861E09E1 }, { 0x9AD80A86 }, { 0x9A850A6B } }, 1, "napalm" },
    /* HeavyArtilleryBarrage */
    { { { 0xF06F0D5F }, { 0x0C340E04 }, { 0x0BE10DE9 } }, 2, "heavy artillery" },
    { { { 0xDBC70BC4, 0x695208A4, 0x7B8C0958 }, { 0x7B920949, 0x8F3409FD }, { 0x7B3F092E, 0x8EE109E2 } }, 2, "airstrike" },
    /* Tankbuster */
    { { { 0x72C40919 }, { 0x85EE09BE }, { 0x859B09A3 } }, 1, "tank killer" },
    /* Artillery (precision) */
    { { { 0x696008AE }, { 0x7BB40953 }, { 0x7B610938 } }, 2, "precision artillery" },
    /* LightArtilleryBarrage */
    { { { 0xF0250D5A }, { 0x0BE00DFF }, { 0x0B8D0DE4 } }, 2, "light artillery" },
    /* HeavyAirSupport */
    { { { 0xA50A0B0C }, { 0xBC1A0BB1 }, { 0xBBC70B96 } }, 1, "heavy air support" },
    /* Bunkerbuster (laser-guided bomb) */
    { { { 0x869309F2 }, { 0x9B6F0A97 }, { 0x9B1C0A7C } }, 1, "laser bomb" },
    { { { 0x8F3D0A30 }, { 0x2F340DF5, 0xA4950AD5 }, { 0xA4420ABA } }, 1, "air-to-air" },
    /* GasAttack (chemical) */
    { { { 0x67580869 }, { 0x7922090E }, { 0x78CF08F3 } }, 1, "chemical" },
    /* Paratrooper */
    { { { 0x7C7F0985 }, { 0x90810A2A }, { 0x902E0A0F } }, 0, "airborne infantry" },
    /* RadarScan (aerial recon) */
    { { { 0x677D0865 }, { 0x793F090A }, { 0x78EC08EF } }, 0, "aerial recon" },
    /* AirDropTank: light tank by helicopter */
    { { { 0x710908DB, 0x22DC04ED }, { 0x2DAE0592 }, { 0x83640965, 0x2D5B0577 } }, 0, "airdrop tank" },
    /* AirDropTransport */
    { { { 0x7A7C093C, 0x2861054E }, { 0x8DEC09E1, 0x33F505F3 }, { 0x8D9909C6, 0x33A205D8 } }, 0, "airdrop transport" },
    /* RepairBridge */
    { { { 0x98E40A7D, 0x3AFF068F }, { 0xAED60B22, 0x49150734 }, { 0xAE830B07, 0x48C20719 } }, 0, "bridge repair" },
    { { { 0 }, { 0xB2940B56 }, { 0 } }, 2, "phosphorus bomb" },
};
#define NTYPES (int)(sizeof(k_types) / sizeof(k_types[0]))

static BYTE g_on;              /* menu value */
static BYTE g_broken;
static BYTE g_announce;
static int g_tickCnt;
static int g_fac = -1;
static DWORD g_mine[MAX_MINE];
static DWORD g_mineEnt[MAX_MINE];
static BYTE g_mineSlot[MAX_MINE];
static int g_nMine;
static DWORD g_menuP;
static BYTE g_mineTabs;
static BYTE g_fillLogged;

static volatile BYTE g_tabShow;

typedef char(__fastcall *TaFn_t)(DWORD self, DWORD edx, DWORD hash);   /* thiscall, 1 stack arg, ret 4 */
typedef void(__stdcall *SetCat_t)(DWORD h, int cat);                    /* 0x8D3DC0, ret 8 */

/* game calls */
static int CallAdd(DWORD p, DWORD hash)
{
    TaFn_t f = (TaFn_t)((DWORD *)RD(p))[0x394 / 4];
    if ((DWORD)f != MS_FN_ADD)
        return 0;
    return f(p, 0, hash) != 0;
}

static int CallRemove(DWORD p, DWORD hash)
{
    TaFn_t f = (TaFn_t)((DWORD *)RD(p))[0x398 / 4];
    if ((DWORD)f != MS_FN_REMOVE)
        return 0;
    return f(p, 0, hash) != 0;
}

/* EXG_Support::SetCooldownFinished: eax = hash, one stack arg (EXG_Support*), ret 4 */
static int CallReady(DWORD sup, DWORD hash)
{
    BYTE r;
    __asm {
        mov eax, hash
        push sup
        mov ecx, MS_FN_READY
        call ecx
        mov r, al
    }
    return r != 0;
}

/* reads (callers hold __try) */
static DWORD FindDef(DWORD hash)
{
    DWORD m = RD(MS_DEFS), arr, d;
    int n, i;
    if (!m)
        return 0;
    n = RDI(m + 8);
    arr = RD(m + 0x14);
    if (!arr || n <= 0 || n > 1024)
        return 0;
    if (n > 256)
        n = 256;
    for (i = 0; i < n; i++) {
        d = RD(arr + i * 4);
        if (d && RD(d + 4) == hash)
            return d;
    }
    return 0;
}

/* children of an in-memory ice node (like the game's 0x786000) */
static int NodeKids(DWORD n)
{
    int k, c;
    for (k = 0; k < 8 && n; k++) {
        c = RDI(n + 0x14);
        if (c != -2)
            return c > 0 ? c : 0;
        n = RD(n + 8);
    }
    return 0;
}

/* a TA def that delivers nothing */
static int DefIsDummy(DWORD def)
{
    return NodeKids(RD(def + 0x08)) == 0 && NodeKids(RD(def + 0x1B8)) == 0
        && RD(def + 0x1A0) == 0 && RDB(def + 0x1D8) == 0;
}

static int RoleForbidden(DWORD def, DWORD role)
{
    int n = RDI(def + 0x138), i;
    DWORD a = RD(def + 0x144);
    if (n <= 0)
        return 0;
    if (!a || n > 64)
        return 1;
    for (i = 0; i < n; i++)
        if (RD(a + i * 4) == role)
            return 1;
    return 0;
}

static int ServerHas(DWORD sup, DWORD hash)
{
    int n = RDI(sup + 0x38), i;
    DWORD a = RD(sup + 0x44), e;
    if (!a || n <= 0 || n > 4096)
        return 0;
    for (i = 0; i < n; i++) {
        e = RD(a + i * 4);
        if (e && RD(e) == hash)
            return 1;
    }
    return 0;
}

/* same localisation key (= same TA type, e.g. "InGame_TA_NapalmStrike") */
static int LocEq(DWORD a, DWORD b)
{
    const volatile char *x = (const volatile char *)a, *y = (const volatile char *)b;
    int i;
    if (a < 0x10000 || b < 0x10000 || !x[0])
        return 0;
    for (i = 0; i < 64; i++) {
        if (x[i] != y[i])
            return 0;
        if (!x[i])
            return 1;
    }
    return 1;
}

typedef struct {
    DWORD ent[TA_SLOTS];
    DWORD hash[TA_SLOTS];
    int cat[TA_SLOTS];   /* entry+0x14: category (tab) */
    int n;   /* used slots */
} Menu;

static void ScanMenu(DWORD h, Menu *m)
{
    int i;
    m->n = 0;
    for (i = 0; i < TA_SLOTS; i++) {
        DWORD e = RD(h + 0x1F8 + i * 4);
        m->ent[i] = e;
        m->hash[i] = e ? RD(e) : 0;
        m->cat[i] = e ? RDI(e + 0x14) : -1;
        if (e)
            m->n++;
    }
}

/* tabs shown for this sync (set by Sync) */
static BYTE g_syncTabs;

static int Visible(int cat)
{
    return g_syncTabs ? (unsigned)cat < TA_CATS : cat == 0;
}

/* entries with `hash` in any category */
static int CountHash(const Menu *m, DWORD hash)
{
    int i, c = 0;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && m->hash[i] == hash)
            c++;
    return c;
}

/* entries with `hash` the player can see */
static int CountHashVis(const Menu *m, DWORD hash)
{
    int i, c = 0;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && m->hash[i] == hash && Visible(m->cat[i]))
            c++;
    return c;
}

static int CatCount(const Menu *m, int cat)
{
    int i, c = 0;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && m->cat[i] == cat)
            c++;
    return c;
}

/* category for a new entry of preferred category `pref`, -1 = no visible category has room */
static int PickCat(const Menu *m, int pref)
{
    int c;
    if (!g_syncTabs)
        return CatCount(m, 0) < TA_VISIBLE ? 0 : -1;
    if ((unsigned)pref < TA_CATS && CatCount(m, pref) < TA_VISIBLE)
        return pref;
    for (c = 0; c < TA_CATS; c++)
        if (CatCount(m, c) < TA_VISIBLE)
            return c;
    return -1;
}

/* menu entry `ent` is one we added */
static int IsMineEnt(DWORD ent)
{
    int j;
    if (!ent)
        return 0;
    for (j = 0; j < g_nMine; j++)
        if (g_mineEnt[j] == ent)
            return 1;
    return 0;
}

static int MineAlive(const Menu *m, int j)
{
    int s = g_mineSlot[j];
    return s < TA_SLOTS && m->ent[s] && m->ent[s] == g_mineEnt[j] && m->hash[s] == g_mine[j];
}

static int FirstSlot(const Menu *m, DWORD hash)
{
    int i;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && m->hash[i] == hash)
            return i;
    return -1;
}

static void DropMine(int j)
{
    for (; j + 1 < g_nMine; j++) {
        g_mine[j] = g_mine[j + 1];
        g_mineEnt[j] = g_mineEnt[j + 1];
        g_mineSlot[j] = g_mineSlot[j + 1];
    }
    if (g_nMine > 0)
        g_nMine--;
}

static BYTE g_touched;

static void RemoveMine(DWORD p, DWORD h, DWORD sup, int j)
{
    Menu m;
    DWORD hash = g_mine[j];
    ScanMenu(h, &m);
    if (MineAlive(&m, j) && FirstSlot(&m, hash) == g_mineSlot[j]) {
        g_touched = 1;
        CallRemove(p, hash);
        ScanMenu(h, &m);
        if (CountHash(&m, hash) > 0)
            CallReady(sup, hash);
    }
    DropMine(j);
}

static int OtherHasType(const Menu *m, DWORD loc, DWORD exceptHash)
{
    int i;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && Visible(m->cat[i]) && m->hash[i] != exceptHash && !IsMineEnt(m->ent[i])
            && LocEq(RD(m->ent[i] + 4), loc))
            return 1;
    return 0;
}

/* a visible entry of this type */
static int AnyHasType(const Menu *m, DWORD loc)
{
    int i;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && Visible(m->cat[i]) && LocEq(RD(m->ent[i] + 4), loc))
            return 1;
    return 0;
}

/* our last entry that sits in category `cat`, -1 if none */
static int LastMineInCat(const Menu *m, int cat)
{
    int j;
    for (j = g_nMine - 1; j >= 0; j--)
        if (MineAlive(m, j) && m->cat[g_mineSlot[j]] == cat)
            return j;
    return -1;
}

/* Add and Remove end with SetCategory(h, 0) */
static void ShowCat(DWORD h, int cat, int force)
{
    if ((force || RDI(h + 0x44) != cat) && RDI(h + 0x48) == -1)
        ((SetCat_t)MS_SETCAT)(h, cat);
}

#define MISSION_NUKE 0x849809AE
static BYTE g_nukePhase;

static int MissionNukeInMenu(const Menu *m)
{
    int i;
    for (i = 0; i < TA_SLOTS; i++)
        if (m->ent[i] && m->hash[i] == MISSION_NUKE)
            return 1;
    return 0;
}

static const struct { const char *loc; int cat; } k_locCat[] = {
    { "InGame_TA_NapalmStrike", 1 },      { "InGame_TA_TankKiller", 1 },        { "InGame_TA_HeavyAirSupport", 1 },
    { "InGame_TA_LaserBomb", 1 },         { "InGame_TA_AirToAir", 1 },          { "InGame_TA_ChemicalStrike", 1 },
    { "InGame_TA_TacticalNuke", 2 },      { "InGame_TA_CarpetBombing", 2 },     { "InGame_TA_DaisyCutter", 2 },
    { "InGame_TA_FuelAirBomb", 2 },       { "InGame_TA_HeavyArtillery", 2 },    { "InGame_TA_AirStrike", 2 },
    { "InGame_TA_PrecisionArtillery", 2 }, { "InGame_TA_LightArtillery", 2 },   { "InGame_TA_PhosphorusBomb", 2 },
};

static int LocCat(DWORD loc)
{
    int i;
    for (i = 0; i < (int)(sizeof(k_locCat) / sizeof(k_locCat[0])); i++)
        if (LocEq(loc, (DWORD)k_locCat[i].loc))
            return k_locCat[i].cat;
    return 0;
}

static DWORD g_movEnt[TA_SLOTS];
static BYTE g_movFrom[TA_SLOTS];
static BYTE g_movTo[TA_SLOTS];
static int g_nMoved;

static void DropMoved(int j)
{
    for (; j + 1 < g_nMoved; j++) {
        g_movEnt[j] = g_movEnt[j + 1];
        g_movFrom[j] = g_movFrom[j + 1];
        g_movTo[j] = g_movTo[j + 1];
    }
    if (g_nMoved > 0)
        g_nMoved--;
}

static int SlotOf(const Menu *m, DWORD ent)
{
    int i;
    for (i = 0; i < TA_SLOTS; i++)
        if (ent && m->ent[i] == ent)
            return i;
    return -1;
}

static void SetEntCat(Menu *m, int slot, int cat)
{
    *(volatile int *)(m->ent[slot] + 0x14) = cat;
    m->cat[slot] = cat;
}

/* tabs shown (g_syncTabs): move the mission's category-0 entries to their MP tab */
static int SortMission(Menu *m)
{
    int i, j, c, n = 0;
    for (j = g_nMoved - 1; j >= 0; j--) {
        i = SlotOf(m, g_movEnt[j]);
        if (i < 0 || m->cat[i] != g_movTo[j]) {
            DropMoved(j);
            continue;
        }
        if (!g_syncTabs) {
            SetEntCat(m, i, g_movFrom[j]);
            DropMoved(j);
            n++;
        }
    }
    if (!g_syncTabs)
        return n;
    for (i = 0; i < TA_SLOTS; i++) {
        if (!m->ent[i] || m->cat[i] != 0 || m->hash[i] == MISSION_NUKE || IsMineEnt(m->ent[i]))
            continue;
        c = LocCat(RD(m->ent[i] + 4));
        if (c <= 0 || CatCount(m, c) >= TA_VISIBLE)
            continue;
        j = g_nMoved;
        if (j >= TA_SLOTS)
            continue;
        g_movEnt[j] = m->ent[i];
        g_movFrom[j] = 0;
        g_movTo[j] = (BYTE)c;
        g_nMoved++;
        SetEntCat(m, i, c);
        n++;
    }
    return n;
}

static void LogSorted(int n)
{
    if (g_syncTabs)
        Log("Tactical aid: %d of the mission's own entries moved to their MP tab (%d moved in all)", n, g_nMoved);
    else
        Log("Tactical aid: %d of the mission's own entries back in the first tab (tabs hidden)", n);
}

/* faction of the mission's own TAs (-1 = none recognised) */
static int DetectFaction(const Menu *m)
{
    int votes[F_COUNT] = { 0 }, i, t, f, k, best = -1;
    for (i = 0; i < TA_SLOTS; i++) {
        if (!m->ent[i] || IsMineEnt(m->ent[i]))
            continue;
        for (t = 0; t < NTYPES; t++)
            for (f = 0; f < F_COUNT; f++)
                for (k = 0; k < 3; k++)
                    if (k_types[t].h[f][k] && k_types[t].h[f][k] == m->hash[i])
                        votes[f]++;
    }
    for (f = 0; f < F_COUNT; f++)
        if (votes[f] > 0 && (best < 0 || votes[f] > votes[best]))
            best = f;
    return best;
}

/* remove all our entries that are still in the menu */
static void RemoveAllMine(DWORD p, DWORD h, DWORD sup)
{
    while (g_nMine > 0)
        RemoveMine(p, h, sup, g_nMine - 1);
}

/* fill result per type and why the fill stopped (log) */
enum { TS_NODEF, TS_ADDED, TS_SHOWN, TS_ROOM, TS_HIDDEN };
enum { STOP_NONE, STOP_CAP, STOP_FULL, STOP_REFUSED };

static const char *FacName(int f)
{
    return f == F_US ? "US" : f == F_USSR ? "USSR" : "NATO";
}

static const char *StopWhy(int stop)
{
    if (stop == STOP_CAP)
        return "slot limit: we fill at most 26 of the 30 slots, the rest stays free for the mission";
    if (stop == STOP_REFUSED)
        return "the game's menu is full";
    if (!g_syncTabs)
        return "tabs off: the game shows one list of 10 - switch on 'Tactical aid menu: all tabs'";
    return "every tab holds 10, the game's limit";
}

/* append `s` to the comma-separated list in `buf` */
static void AddName(char *buf, int size, const char *s)
{
    int n = (int)strlen(buf), k = (int)strlen(s), sep = n ? 2 : 0;
    if (n + sep + k >= size)
        return;
    if (sep) {
        buf[n] = ',';
        buf[n + 1] = ' ';
    }
    memcpy(buf + n + sep, s, (size_t)k + 1);
}

/* one sync pass */
static void Sync(DWORD game, DWORD p)
{
    DWORD gp, sup, h, mission, role;
    Menu m;
    int id, j, t, k, f, c, prev, added = 0, sorted;

    if (RD(p) != MS_VT_EXP_PLAYER)
        return;
    id = RDB(p + 0xC);
    if (id >= 16)
        return;
    gp = RD(game + 0x1007C + id * 4);
    if (!gp || RD(gp + 0x1C) != p || RDB(gp + 0x112) || !RDB(gp + 0x110))
        return;
    sup = gp + 0x20;
    if (RD(sup) != MS_VT_EXG_SUPPORT || RD(sup + 0x20) != gp)
        return;
    h = RD(p + 0x1106C);
    if (!h || RD(h) != MS_VT_TAHANDLER)
        return;
    if (RDI(h + 0x48) != -1)
        return;
    mission = RD(p + 8);
    if (!mission || RDI(mission + id * 0x274 + 4) != 0)   /* player type 0 = HUMAN */
        return;
    role = RD(mission + id * 0x274 + 0x260);

    if (g_menuP != p) {   /* another player object */
        g_menuP = p;
        g_nMine = 0;
        g_fac = -1;
        g_nMoved = 0;
    }
    g_syncTabs = g_tabShow;
    prev = g_syncTabs ? RDI(h + 0x44) : 0;
    if ((unsigned)prev >= TA_CATS)
        prev = 0;
    g_touched = 0;

    if (!g_on) {
        if (g_nMine > 0) {
            Log("Tactical aid: %d of our entries removed (the mission keeps its own)", g_nMine);
            RemoveAllMine(p, h, sup);
        }
        g_fac = -1;
        ScanMenu(h, &m);
        sorted = MissionNukeInMenu(&m) ? 0 : SortMission(&m);
        if (sorted)
            LogSorted(sorted);
        if (sorted || g_touched)
            ShowCat(h, prev, sorted != 0);
        return;
    }

    /* 0. ustown3 nuke phase */
    ScanMenu(h, &m);
    if (MissionNukeInMenu(&m)) {
        if (!g_nukePhase) {
            g_nukePhase = 1;
            Log("Tactical aid: the mission's script nuke is in the menu - our entries are out until it is gone");
        }
        if (g_nMine > 0) {
            RemoveAllMine(p, h, sup);
            if (g_touched)
                ShowCat(h, prev, 0);
        }
        return;
    }
    g_nukePhase = 0;

    /* tabs option changed */
    if (g_mineTabs != g_syncTabs) {
        if (g_nMine > 0) {
            Log("Tactical aid: tabs %s - our entries are placed again", g_syncTabs ? "shown" : "hidden");
            RemoveAllMine(p, h, sup);
            ScanMenu(h, &m);
        }
        g_mineTabs = g_syncTabs;
    }

    /* mission entries into their MP tab */
    sorted = SortMission(&m);
    if (sorted)
        LogSorted(sorted);

    /* 1. our entries */
    for (j = g_nMine - 1; j >= 0; j--) {
        DWORD hash = g_mine[j], d;
        if (!MineAlive(&m, j)) {
            DropMine(j);
            continue;
        }
        d = FindDef(hash);
        if (CountHash(&m, hash) >= 2 || (d && OtherHasType(&m, RD(d + 0x64), hash))) {
            RemoveMine(p, h, sup, j);
            ScanMenu(h, &m);
        }
    }
    for (c = 0; c < TA_CATS; c++) {
        while (Visible(c) && CatCount(&m, c) > TA_VISIBLE && (j = LastMineInCat(&m, c)) >= 0) {
            RemoveMine(p, h, sup, j);
            ScanMenu(h, &m);
        }
    }
    while (m.n > TA_CAP && g_nMine > 0) {
        RemoveMine(p, h, sup, g_nMine - 1);
        ScanMenu(h, &m);
    }
    f = DetectFaction(&m);
    if (f >= 0 && f != g_fac) {
        if (g_nMine > 0)
            RemoveAllMine(p, h, sup);
        Log("Tactical aid: side %s (from the mission's tactical aid)", FacName(f));
        g_fac = f;
        ScanMenu(h, &m);
    } else if (g_fac < 0) {
        int tm = RDI(mission + id * 0x274 + 0x234);
        g_fac = tm == 3 ? F_USSR : tm == 2 ? F_NATO : F_US;
        Log("Tactical aid: side %s (from the player's team %d; the mission shows no tactical aid of its own yet)",
            FacName(g_fac), tm);
    }
    /* 4. fill, strongest types first */
    {
        char addTxt[320], roomTxt[320], defTxt[320];
        int stop = 0, nRoom = 0, nDef = 0;   /* stop: STOP_* */
        addTxt[0] = roomTxt[0] = defTxt[0] = 0;
        for (t = 0; t < NTYPES; t++) {
            int tc = -1, st = TS_NODEF;
            if (!k_types[t].h[g_fac][0])
                continue;
            if (!stop && (m.n >= TA_CAP || g_nMine >= MAX_MINE))
                stop = STOP_CAP;
            if (!stop && (tc = PickCat(&m, k_types[t].cat)) < 0)
                stop = STOP_FULL;
            for (k = 0; k < 3; k++) {
                DWORD hash = k_types[t].h[g_fac][k], d, loc;
                if (!hash)
                    break;
                d = FindDef(hash);
                if (!d)
                    continue;
                loc = RD(d + 0x64);
                if (CountHashVis(&m, hash) > 0 || AnyHasType(&m, loc)) {
                    st = TS_SHOWN;
                    break;
                }
                if (CountHash(&m, hash) > 0) {
                    st = TS_HIDDEN;
                    continue;
                }
                if (DefIsDummy(d) || RoleForbidden(d, role) || !ServerHas(sup, hash))
                    continue;
                if (stop) {
                    st = TS_ROOM;
                    break;
                }
                {
                    Menu pre = m;
                    int s, slot = -1;
                    CallAdd(p, hash);
                    ScanMenu(h, &m);
                    for (s = 0; s < TA_SLOTS; s++)
                        if (!pre.ent[s] && m.ent[s] && m.hash[s] == hash) {
                            slot = s;
                            break;
                        }
                    if (slot < 0) {
                        stop = STOP_REFUSED;
                        st = TS_ROOM;
                        break;
                    }
                    if (tc != 0) {
                        *(volatile int *)(m.ent[slot] + 0x14) = tc;   /* like the MP builder 0x8D4165 (def+0x14) */
                        m.cat[slot] = tc;
                    }
                    ShowCat(h, prev, tc != 0);
                    CallReady(sup, hash);
                    g_mine[g_nMine] = hash;
                    g_mineEnt[g_nMine] = m.ent[slot];
                    g_mineSlot[g_nMine] = (BYTE)slot;
                    g_nMine++;
                }
                st = TS_ADDED;
                break;
            }
            if (st == TS_ADDED) {
                added++;
                AddName(addTxt, sizeof(addTxt), k_types[t].name);
            } else if (st == TS_ROOM || st == TS_HIDDEN) {
                nRoom++;
                AddName(roomTxt, sizeof(roomTxt), k_types[t].name);
            } else if (st == TS_NODEF) {
                nDef++;
                AddName(defTxt, sizeof(defTxt), k_types[t].name);
            }
        }
        if (g_touched || sorted)
            ShowCat(h, prev, sorted != 0);
        /* log: every fill that added something */
        if (added)
            Log("Tactical aid: %d unlocked (%d of %d slots used, tabs %s): %s", added, m.n, TA_SLOTS,
                g_syncTabs ? "on" : "off", addTxt);
        if (added || !g_fillLogged) {
            if (nRoom)
                Log("Tactical aid: %d left out (%s): %s", nRoom, StopWhy(stop), roomTxt);
            if (nDef)
                Log("Tactical aid: %d left out (no usable def: missing, dummy, role-forbidden or no server entry): %s",
                    nDef, defTxt);
        }
        if (!g_fillLogged) {
            g_fillLogged = 1;
            Log("Tactical aid: not offered on purpose: USS Missouri guns (ustown4 story phase, cost 0), script variants"
                " (1 s recharge, no unit, tutorial, scripted drops), script nukes, cinematic and helper defs%s",
                g_fac == F_USSR ? "" : "; phosphorus bomb: USSR only");
        }
        if (added && g_announce)
            Cheat_Msg(3000, TR(L"Tactical aid: %d more in the TA menu", L"Hilfs-Waffen: %d zusätzlich im TA-Menü"), added);
    }
    g_announce = 0;
}

/* CheatItem callbacks */
static int Sup_Install(void)
{
    static const BYTE eAdd[] = { 0x8B, 0x81, 0x6C, 0x10, 0x01, 0x00, 0x50, 0x8B, 0x44, 0x24, 0x08, 0xE8 };
    static const BYTE eRem[] = { 0x8B, 0x81, 0x6C, 0x10, 0x01, 0x00, 0x57, 0x8B, 0x7C, 0x24, 0x08, 0x50, 0xE8 };
    static const BYTE eReady[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x8B, 0x55, 0x08, 0x8B, 0x4A, 0x38 };
    static const BYTE eRet4[] = { 0xC2, 0x04, 0x00 };
    static const BYTE eImpl[] = { 0x51, 0x53, 0x56, 0x8B, 0x35, 0x68, 0xF5, 0xE1, 0x00 };   /* add: mov esi,[0xE1F568] */
    int ok = 0;
    __try {
        ok = RD(MS_VT_EXP_PLAYER + 0x394) == MS_FN_ADD && RD(MS_VT_EXP_PLAYER + 0x398) == MS_FN_REMOVE
            && memcmp((void *)MS_FN_ADD, eAdd, sizeof(eAdd)) == 0
            && RD(MS_FN_ADD + 12) + MS_FN_ADD + 16 == MS_TA_ADD_IMPL
            && memcmp((void *)(MS_FN_ADD + 0x12), eRet4, sizeof(eRet4)) == 0
            && memcmp((void *)MS_FN_REMOVE, eRem, sizeof(eRem)) == 0
            && RD(MS_FN_REMOVE + 13) + MS_FN_REMOVE + 17 == MS_TA_REM_IMPL
            && memcmp((void *)(MS_FN_REMOVE + 0x14), eRet4, sizeof(eRet4)) == 0
            && memcmp((void *)MS_TA_ADD_IMPL, eImpl, sizeof(eImpl)) == 0
            && memcmp((void *)MS_FN_READY, eReady, sizeof(eReady)) == 0
            && memcmp((void *)(MS_FN_READY + 0x76), eRet4, sizeof(eRet4)) == 0
            && memcmp((void *)(MS_FN_READY + 0xEF), eRet4, sizeof(eRet4)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    Log(ok ? "  [ok] Cheat: all tactical aid (TA menu, game functions 0x92FF90/0x92FF70/0x715680)"
           : "  [skipped] Cheat: all tactical aid (game functions do not match)");
    return ok;
}

static void Sup_Set(int v)
{
    g_on = (BYTE)(v != 0);
    g_tickCnt = SYNC_TICKS;
    if (g_on)
        g_announce = 1;
}

static void Sup_Tick(DWORD game, DWORD p)
{
    if (g_broken || !g_cheatActive || (!g_on && g_nMine == 0 && !g_tabShow && g_nMoved == 0))
        return;
    if (++g_tickCnt < SYNC_TICKS)
        return;
    g_tickCnt = 0;
    __try {
        if (!game || !p || Cheat_SpGame() != game || Cheat_Player() != p)
            return;
        Sync(game, p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_broken = 1;
        g_nMine = 0;
        Log("Tactical aid: exception %08X caught - switched off for this mission", GetExceptionCode());
    }
}

static void Sup_Reset(void)
{
    g_nMine = 0;
    g_menuP = 0;
    g_fac = -1;
    g_broken = 0;
    g_tickCnt = SYNC_TICKS;
    g_announce = g_on;
    g_nukePhase = 0;
    g_nMoved = 0;
    g_fillLogged = 0;
}

/* "Tactical aid menu: all tabs (like MP)" */
#define TT_HOOK     0x008D5BAA   /* TA handler Update 0x8D5B10 (vt+0x10) */
#define TT_CALL     0x008D5BB0   /* call edx */
#define TT_MP       0x008D5BE4
#define TT_SETCAT_RET 0x008D3F55 /* SetCategory: ret 8 */

static BYTE g_tabOn;            /* menu value */
static BYTE g_tabReset;         /* switched off */
static BYTE g_tabBroken;
static DWORD r_ttCall = TT_CALL, r_ttMp = TT_MP, r_ttSp = 0x008D5BB6;   /* 0x8D5BB6: single player, the tabs are hidden */
static volatile BYTE g_mateTabs;

/* replaces "mov edx,[eax+0x180]" (6 bytes; no branch lands in 0x8D5BAB..0x8D5BAF) */
static __declspec(naked) void Stub_TaTabs(void)
{
    __asm {
        cmp byte ptr [g_mateTabs], 1
        je tt_one
        ja tt_mp
        cmp byte ptr [g_cheatActive], 0
        je tt_orig
        cmp byte ptr [g_tabShow], 0
        je tt_orig
    tt_mp:
        jmp dword ptr [r_ttMp]          /* skip IsSinglePlayerGame */
    tt_orig:
        mov edx, dword ptr [eax + 0x180]
        jmp dword ptr [r_ttCall]
    tt_one:
        jmp dword ptr [r_ttSp]
    }
}

static int Tt_Install(void)
{
    static const BYTE eSite[] = { 0x8B, 0x0D, 0x04, 0x0B, 0xE3, 0x00, 0x8B, 0x01, 0x8B, 0x90, 0x80, 0x01, 0x00, 0x00,
                                  0xFF, 0xD2, 0x84, 0xC0, 0x74, 0x2E };
    static const BYTE eMp[] = { 0x8D, 0xBB, 0xF8, 0x01, 0x00, 0x00 };   /* 0x8D5BE4: lea edi,[ebx+0x1F8] */
    static const BYTE eCat[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x6C, 0x53, 0x8B, 0x5D, 0x08 };
    static const BYTE eRet8[] = { 0xC2, 0x08, 0x00 };
    int ok = 0;
    __try {
        ok = RD(MS_VT_TAHANDLER + 0x10) == 0x008D5B10
            && memcmp((void *)(TT_HOOK - 8), eSite, sizeof(eSite)) == 0
            && memcmp((void *)TT_MP, eMp, sizeof(eMp)) == 0
            && memcmp((void *)MS_SETCAT, eCat, sizeof(eCat)) == 0
            && memcmp((void *)TT_SETCAT_RET, eRet8, sizeof(eRet8)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: TA menu all tabs (0x8D5BA2/0x8D3DC0 do not match)");
        return 0;
    }
    return Cheat_JmpPatch(TT_HOOK, (void *)Stub_TaTabs, eSite + 8, 6, "Cheat: TA menu all tabs (TA handler Update)") ? 1 : 0;
}

/* co-op: the partner has the host's menu (cosame.c) */
int Aids_MateReady(void)
{
    static const BYTE eSp[] = { 0x33, 0xFF, 0x39, 0x7B, 0x3C };
    return RDB(TT_HOOK) == 0xE9 && memcmp((const void *)0x008D5BB6, eSp, sizeof(eSp)) == 0 &&
           RD(MS_VT_EXP_PLAYER + 0x394) == MS_FN_ADD && RD(MS_VT_EXP_PLAYER + 0x398) == MS_FN_REMOVE;
}

void Aids_MateEnd(void) { g_mateTabs = 0; }

/* makes his menu the given list; returns the number of entries, -1 = no menu */
int Aids_MateSet(DWORD p, const DWORD *hash, const int *cat, int n)
{
    DWORD h = RD(p + 0x1106C);
    Menu m;
    int i, j, show, tabs = 0;
    if (!h || RD(h) != MS_VT_TAHANDLER)
        return -1;
    show = RDI(h + 0x44);
    ScanMenu(h, &m);
    for (i = 0; i < TA_SLOTS; i++) {
        for (j = 0; j < n && hash[j] != m.hash[i]; j++)
            ;
        if (!m.ent[i] || j < n)
            continue;
        if (RDI(h + 0x48) != -1)
            ((SetCat_t)MS_SETCAT)(h, show >= 0 && show < TA_CATS ? show : 0);
        CallRemove(p, m.hash[i]);
    }
    for (j = 0; j < n; j++) {
        ScanMenu(h, &m);
        if (!CountHash(&m, hash[j]))
            CallAdd(p, hash[j]);
    }
    ScanMenu(h, &m);
    for (i = 0; i < TA_SLOTS; i++)
        for (j = 0; m.ent[i] && j < n; j++)
            if (hash[j] == m.hash[i] && cat[j] >= 0 && cat[j] < TA_CATS) {
                *(volatile int *)(m.ent[i] + 0x14) = m.cat[i] = cat[j];
                tabs |= cat[j] != 0;
            }
    g_mateTabs = (BYTE)(tabs ? 2 : 1);
    if (show < 0 || show >= TA_CATS || !CatCount(&m, show))
        for (show = TA_CATS - 1; show > 0 && !CatCount(&m, show); show--)
            ;
    ((SetCat_t)MS_SETCAT)(h, show);
    return m.n;
}

static void Tt_Set(int v)
{
    BYTE on = (BYTE)(v != 0);
    g_tabReset = (BYTE)(g_tabOn && !on);
    g_tabOn = on;
    g_tabShow = (BYTE)(on && !g_tabBroken);
    g_tickCnt = SYNC_TICKS;
}

/* switched off: the SP branch hides the tabs again */
static void Tt_Tick(DWORD game, DWORD p)
{
    DWORD h;
    if (!g_tabReset || g_tabBroken || !g_cheatActive || !p)
        return;
    __try {
        if (Cheat_SpGame() != game || Cheat_Player() != p)
            return;
        h = RD(p + 0x1106C);
        if (h && RD(h) == MS_VT_TAHANDLER && RDI(h + 0x44) != 0) {
            if (RDI(h + 0x48) != -1)
                return;
            ((SetCat_t)MS_SETCAT)(h, 0);
            Log("TA menu: tabs hidden - back to category 0");
        }
        g_tabReset = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_tabBroken = 1;
        g_tabShow = 0;
        g_tabReset = 0;
        Log("TA menu tabs: exception %08X caught - switched off for this mission", GetExceptionCode());
    }
}

static void Tt_Reset(void)
{
    g_tabReset = 0;
    g_tabBroken = 0;
    g_tabShow = g_tabOn;
}

/* SetCoreSystemState hook */
#define TM_HOOK        0x00729B0A
#define TM_BACK        0x00729B0F
#define TM_SKIP        0x00729B20
#define TM_SETSTATE    0x00935640
#define TM_VT_SLOT     0x00D43D3C   /* EXP_Player vtable 0xD4397C + 0x3C0 */
#define TM_VT_HUD      0x00D4DCCC   /* EXP_CombatGuiHandler = [p+0xFC] */
#define TM_CHUNK       2
#define RM_CHUNK       1            /* 'reinforcements' */
#define P_INPUTLOCK    0x12A25      /* byte [p+0x12A25] */
#define P_GMPAUSE      0x2C4        /* byte [p+0x290+0x34] */

static BYTE g_tmOn;                 /* menu value */
static volatile BYTE g_tmForce;
static volatile LONG g_tmWanted;
static BYTE g_tmRestore;            /* switched off */
static BYTE g_tmBroken, g_tmLogged, g_tmPaused;

static BYTE g_rmOn;
static volatile BYTE g_rmForce;
static volatile LONG g_rmWanted;
static BYTE g_rmRestore, g_rmBroken, g_rmLogged, g_rmPaused;

static int g_csHook;
static DWORD r_tmBack = TM_BACK, r_tmSkip = TM_SKIP;

/* replaces "cmp esi,4 / je 0x729B20" */
static __declspec(naked) void Stub_CoreState(void)
{
    __asm {
        cmp esi, TM_CHUNK
        jne cs_rm
        mov dword ptr [g_tmWanted], edi
        cmp byte ptr [g_cheatActive], 0
        je cs_orig
        cmp byte ptr [g_tmForce], 0
        je cs_orig
        xor edi, edi
        jmp cs_orig
    cs_rm:
        cmp esi, RM_CHUNK
        jne cs_orig
        mov dword ptr [g_rmWanted], edi
        cmp byte ptr [g_cheatActive], 0
        je cs_orig
        cmp byte ptr [g_rmForce], 0
        je cs_orig
        xor edi, edi
    cs_orig:
        cmp esi, 4
        je cs_skip
        jmp dword ptr [r_tmBack]
    cs_skip:
        jmp dword ptr [r_tmSkip]
    }
}

typedef void(__fastcall *SetCoreState_t)(DWORD self, DWORD edx, int chunk, int state);

/* shared by both items: patched once */
static int CoreHook_Install(void)
{
    static const BYTE eHook[] = { 0x83, 0xFE, 0x04, 0x74, 0x11 };
    static const BYTE eSet[] = { 0x53, 0x8B, 0x5C, 0x24, 0x08, 0x56, 0x57, 0x8B };
    int ok = 0;
    if (g_csHook)
        return g_csHook > 0;
    __try {
        ok = RD(TM_VT_SLOT) == TM_SETSTATE && memcmp((void *)TM_SETSTATE, eSet, sizeof(eSet)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok)
        Log("  [skipped] Cheat: menus always available (0x935640 does not match)");
    else if (!Cheat_JmpPatch(TM_HOOK, (void *)Stub_CoreState, eHook, sizeof(eHook),
                             "Cheat: TA/reinforcement menu always available (SetCoreSystemState)"))
        ok = 0;
    g_csHook = ok ? 1 : -1;
    return ok;
}

static int Tm_Install(void)
{
    return CoreHook_Install();
}

static void Tm_Set(int v)
{
    if (g_tmOn && !v)
        g_tmRestore = 1;
    g_tmOn = (BYTE)(v != 0);
    if (!g_tmOn)
        g_tmForce = 0;
}

static void Tm_Tick(DWORD game, DWORD p)
{
    DWORD hud;
    volatile int *st;
    BYTE paused;
    if (g_tmBroken || !g_cheatActive || !p || (!g_tmOn && !g_tmRestore))
        return;
    __try {
        if (Cheat_SpGame() != game || Cheat_Player() != p)
            return;
        hud = RD(p + 0xFC);
        if (!hud || RD(hud) != TM_VT_HUD)
            return;
        st = (volatile int *)(hud + 0x38);
        paused = RDB(p + P_GMPAUSE);
        if (g_tmPaused && !paused)
            g_tmWanted = 0;
        g_tmPaused = paused;
        if (g_tmOn) {
            if (!g_tmForce)
                g_tmWanted = *st;
            g_tmForce = 1;
            g_tmRestore = 0;
            if (*st != 0) {
                /* hidden natively */
                g_tmWanted = *st;
                *st = 0;
                if (!g_tmLogged) {
                    g_tmLogged = 1;
                    Log("TA menu: hidden by the mission (%d) - stays available", g_tmWanted);
                }
            }
        } else {
            g_tmRestore = 0;
            if (g_tmWanted != 0 && *st == 0) {
                Log("TA menu: mission state restored (%d)", g_tmWanted);
                ((SetCoreState_t)TM_SETSTATE)(p, 0, TM_CHUNK, g_tmWanted);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_tmBroken = 1;
        g_tmForce = 0;
        Log("TA menu: exception %08X caught - switched off for this mission", GetExceptionCode());
    }
}

static void Tm_Reset(void)
{
    g_tmForce = 0;
    g_tmWanted = 0;
    g_tmRestore = 0;
    g_tmBroken = 0;
    g_tmLogged = 0;
    g_tmPaused = 0;
}

/* "Reinforcement menu always available" */
/* Chunk 1 handler 0x8C6090 (jump table 0x8C6218[1]) */
static void Ez_Install(void);

static int Rm_Install(void)
{
    static const BYTE eHide[] = { 0x83, 0xFD, 0x02, 0x0F, 0x94, 0xC1, 0x88, 0x4B, 0x40, 0x89, 0x6B, 0x34 };   /* 0x8C60BD */
    static const BYTE eShow[] = { 0xC6, 0x43, 0x40, 0x00, 0x89, 0x6B, 0x34 };                               /* 0x8C6138 */
    static const BYTE eGate[] = { 0x83, 0x78, 0x34, 0x00, 0x75, 0x59, 0x80, 0x78, 0x40, 0x00 };             /* 0x8D66A8 */
    int ok = 0;
    __try {
        ok = RD(0x008C621C) == 0x008C6090
            && memcmp((void *)0x008C60BD, eHide, sizeof(eHide)) == 0
            && memcmp((void *)0x008C6138, eShow, sizeof(eShow)) == 0
            && memcmp((void *)0x008D66A8, eGate, sizeof(eGate)) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: reinforcement menu always available (0x8C6090/0x8D6670 do not match)");
        return 0;
    }
    if (!CoreHook_Install())
        return 0;
    Ez_Install();
    return 1;
}

/* Reinforcements switched off by the mission */
#define VA_EZWRITE   0x0072C946      /* mov [eax+1D9h],dl (6 bytes) */
#define FN_EZCLIENT  0x0093E7D0
static volatile LONG g_ezWish = -1;
static BYTE g_ezHook, g_ezForced, g_ezLogged;
static DWORD r_ezBack = VA_EZWRITE + 6;

static __declspec(naked) void Stub_EzWrite(void)
{
    __asm {
        mov byte ptr [eax + 0x1D9], dl
        movzx ecx, dl
        mov dword ptr [g_ezWish], ecx
        jmp dword ptr [r_ezBack]
    }
}

typedef void(__fastcall *EzClient_t)(DWORD self, DWORD unusedEdx, int on);

static void Ez_Install(void)
{
    static const BYTE eWrite[] = { 0x88, 0x90, 0xD9, 0x01, 0x00, 0x00 };
    static const BYTE eClient[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0xA1, 0x00, 0x0B, 0xE3, 0x00 };
    int ok = 0;
    __try {
        ok = memcmp((void *)FN_EZCLIENT, eClient, sizeof(eClient)) == 0 && RD(0x00D4397C + 0x3C8) == FN_EZCLIENT;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (ok)
        ok = Cheat_JmpPatch(VA_EZWRITE, (void *)Stub_EzWrite, eWrite, sizeof(eWrite),
                            "Cheat: reinforcement menu always - reinforcements the mission switched off (EnableDropzone)");
    else
        Log("  [skipped] Cheat: reinforcements the mission switched off (0x93E7D0 does not match)");
    g_ezHook = (BYTE)ok;
}

/* main thread (server tick); caller holds __try */
static void Ez_Apply(DWORD game, DWORD p, int on)
{
    DWORD gp;
    int id = RDB(p + 0xC);
    if (!g_ezHook || id >= 16)
        return;
    gp = RD(game + 0x1007C + id * 4);
    if (!gp || RD(gp + 0x1C) != p || RD(RD(p) + 0x3C8) != FN_EZCLIENT)
        return;
    if (on) {
        if (!RDB(gp + 0x1D9) || !RDB(p + 0x11A)) {
            *(volatile BYTE *)(gp + 0x1D9) = 1;
            if (!RDB(p + 0x11A))
                ((EzClient_t)FN_EZCLIENT)(p, 0, 1);
            g_ezForced = 1;
            if (!g_ezLogged) {
                g_ezLogged = 1;
                Log("Reinforcement menu: the mission switched reinforcements off - switched on again");
            }
        }
    } else if (g_ezForced) {
        g_ezForced = 0;
        if (g_ezWish != 1 && RDB(gp + 0x1D9)) {
            *(volatile BYTE *)(gp + 0x1D9) = 0;
            ((EzClient_t)FN_EZCLIENT)(p, 0, 0);
            Log("Reinforcement menu: reinforcements off again, as the mission wants");
        }
    }
}

static void Rm_Set(int v)
{
    if (g_rmOn && !v)
        g_rmRestore = 1;
    g_rmOn = (BYTE)(v != 0);
    if (!g_rmOn)
        g_rmForce = 0;
}

static void Rm_Tick(DWORD game, DWORD p)
{
    DWORD hud;
    int st, hid;
    BYTE paused;
    if (g_rmBroken || !g_cheatActive || !p || (!g_rmOn && !g_rmRestore))
        return;
    __try {
        if (Cheat_SpGame() != game || Cheat_Player() != p)
            return;
        hud = RD(p + 0xFC);
        if (!hud || RD(hud) != TM_VT_HUD)
            return;
        st = RDI(hud + 0x34);
        hid = RDB(hud + 0x40);
        paused = RDB(p + P_GMPAUSE);
        if (g_rmPaused && !paused)
            g_rmWanted = 0;
        g_rmPaused = paused;
        if (g_rmOn) {
            if (!g_rmForce)
                g_rmWanted = st;
            g_rmForce = 1;
            g_rmRestore = 0;
            if (!RDB(p + P_INPUTLOCK))
                Ez_Apply(game, p, 1);
            if (RDB(p + P_INPUTLOCK)) {
                if (st == 0 && !hid && g_rmWanted != 0)
                    ((SetCoreState_t)TM_SETSTATE)(p, 0, RM_CHUNK, g_rmWanted);
            } else if (st != 0 || hid) {
                if (st != 0)
                    g_rmWanted = st;
                if (!g_rmLogged) {
                    g_rmLogged = 1;
                    Log("Reinforcement menu: hidden by the mission (%d) - stays available", st);
                }
                ((SetCoreState_t)TM_SETSTATE)(p, 0, RM_CHUNK, 0);
            }
        } else {
            g_rmRestore = 0;
            Ez_Apply(game, p, 0);
            if (g_rmWanted != 0 && st == 0 && !hid) {
                Log("Reinforcement menu: mission state restored (%d)", g_rmWanted);
                ((SetCoreState_t)TM_SETSTATE)(p, 0, RM_CHUNK, g_rmWanted);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_rmBroken = 1;
        g_rmForce = 0;
        Log("Reinforcement menu: exception %08X caught - switched off for this mission", GetExceptionCode());
    }
}

static void Rm_Reset(void)
{
    g_rmForce = 0;
    g_rmWanted = 0;
    g_rmRestore = 0;
    g_rmBroken = 0;
    g_rmLogged = 0;
    g_rmPaused = 0;
    g_ezForced = 0;
    g_ezLogged = 0;
    g_ezWish = -1;
}

static const CheatItem k_items[] = {
    { "AllTacticalAid", { L"Unlock all tactical aid (TA)", L"Alle Hilfs-Waffen (TA) freischalten" }, CG_COMBAT, CK_TOGGLE, NULL, 0,
      Sup_Install, Sup_Set, Sup_Tick, NULL, Sup_Reset },
    { "TacticalAidTabs", { L"Tactical aid menu: all tabs (like MP)", L"Hilfs-Waffen-Menü: alle Reiter (wie MP)" }, CG_COMBAT, CK_TOGGLE, NULL, 0,
      Tt_Install, Tt_Set, Tt_Tick, NULL, Tt_Reset },
    { "TacticalAidMenuAlways", { L"Tactical aid menu always available", L"Hilfs-Waffen-Menü immer verfügbar" }, CG_COMBAT, CK_TOGGLE, NULL, 0,
      Tm_Install, Tm_Set, Tm_Tick, NULL, Tm_Reset },
    { "ReinforcementMenuAlways", { L"Reinforcement menu always available", L"Verstärkungsmenü immer verfügbar" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      Rm_Install, Rm_Set, Rm_Tick, NULL, Rm_Reset },
};

int ModSupport_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
