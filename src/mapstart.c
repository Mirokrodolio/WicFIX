/* start any map with an own script */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cheatmod.h"
#include "pyrun.h"
#include "mapstart.h"

#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (BYTE)(v))

/* EX_App */
#define G_APP          0x00E1E664
#define APP_TYPE       0x150
#define APP_MAP        0x4CC
#define APP_GUI        0x65C      /* global GUI; +0xE1C = EX_LoadingScreenHandler */
#define APP_DIFF       0xEF8
#define APP_CAMP       0xF0C      /* campaign state */
#define APP_MODE       0x10E8     /* current state object */
#define APP_NAV        0x10EC     /* EX_AppStateNavigator */
#define APP_EVENT      (APP_NAV + 8)
#define APP_ENTRY      (APP_NAV + 0x10)
#define APP_DEPR       (APP_NAV + 0x14)
#define EV_PLAY        6
#define EV_RESTART     7
#define VT_IDLE        0x00CFBA78 /* menu; vt+4 returns 0 */
#define VT_PLAYSTATE   0x00CFBF70 /* +8 = play mode */
#define VT_SPMODE      0x00CFC840
#define VT_HOSTMODE    0x00CFCC90
#define SP_LOADING     0x322C
#define G_SAVELOAD     0x00E1F534 /* [+0x10] != 0: a saved game is being loaded */
#define G_MISSION      0x00E30B10
#define G_CLTEAMS      0x00E30B1C
#define G_REPLAY       0x00E1F55A
#define G_MASSGATE     0x00E30D40 /* 0 = not used */
/* game */
#define VT_IGAME       0x00D78F94
#define VT_PLAYER      0x00D4397C
#define GAME_SP        0xC        /* byte */
#define GAME_CONN0     0x1007C
#define GAME_RESTART   0x13209D
#define TEAM_US        1
#define TEAM_NATO      2
#define TEAM_USSR      3

typedef void (__fastcall *StrSet_t)(DWORD str, DWORD edx, const char *s);
typedef char (__cdecl *FileExists_t)(const char *path);
typedef void *(__cdecl *Import_t)(const char *name);
typedef void (__fastcall *IgVoid_t)(DWORD self, DWORD edx);
typedef char (__fastcall *IgPause_t)(DWORD self, DWORD edx, DWORD player, int on);
typedef void (__fastcall *IgLeave_t)(DWORD self, DWORD edx, DWORD player);
typedef void (__cdecl *Void_t)(void);
#define pStrSet      ((StrSet_t)0x004017D0)
#define pFileExists  ((FileExists_t)0x00401F10)
#define pImport      ((Import_t)0x004A6D40)
#define pLeaveTimer  ((Void_t)0x0092CB80)

/* maps */
typedef struct MapRow {
    MapInfo mi;
    float area[4];
    BYTE west;                  /* TEAM_US or TEAM_NATO */
    BYTE eastFirst;             /* 1 = the campaign player is Soviet here */
    WORD ai[2];
} MapRow;

/* Generated from the newest maps/<f>/<f>.ice + <f>_singleplayerdata.ice of all archives */
static const MapRow k_maps[] = {
    { { "berlin1", { L"Berlin, at the Wall", L"Berlin, an der Mauer" }, 1, 1, 1436.0f, 1286.0f }, { 50.0f, 50.0f, 1486.0f, 1336.0f }, 2, 1, { 0x803E, 0x07C0 } }, /* do_Mauer */
    { { "do_apocalypse", { L"Mekong Jungle", L"Dschungel am Mekong" }, 0, 1, 1135.0f, 1099.0f }, { 190.0f, 244.0f, 1325.0f, 1343.0f }, 1, 0, { 0x0000, 0x0000 } }, /* do_Apocalypse */
    { { "do_studio", { L"Hollywood Film Studios", L"Filmstudios in Hollywood" }, 0, 1, 1369.0f, 1364.0f }, { 117.0f, 122.0f, 1486.0f, 1486.0f }, 1, 0, { 0x0000, 0x0000 } }, /* do_Studio */
    { { "do_tequila", { L"Mexican Village", L"Mexikanisches Dorf" }, 0, 1, 1015.0f, 1210.0f }, { 271.0f, 69.0f, 1286.0f, 1279.0f }, 1, 0, { 0x0000, 0x0000 } }, /* do_Tequila */
    { { "europe1", { L"Castle Ruins by the Sea", L"Burgruine am Meer" }, 0, 1, 1423.4f, 1257.5f }, { 3.0f, 131.4f, 1426.4f, 1388.9f }, 2, 0, { 0x0000, 0x0000 } }, /* do_Ruins */
    { { "europe2", { L"Southern France, Hill Town", L"Südfrankreich, Stadt am Hang" }, 1, 1, 1139.0f, 1139.0f }, { 200.0f, 200.0f, 1339.0f, 1339.0f }, 2, 0, { 0x2AA8, 0x0016 } }, /* as_Hillside */
    { { "europe3", { L"French Vineyards", L"Weinberge in Frankreich" }, 0, 1, 1379.0f, 1326.0f }, { 82.0f, 97.0f, 1461.0f, 1423.0f }, 2, 0, { 0x0000, 0x0000 } }, /* do_Vineyard */
    { { "europe4", { L"French Riviera", L"Französische Riviera" }, 1, 1, 1172.3f, 1156.2f }, { 113.3f, 213.9f, 1285.6f, 1370.1f }, 2, 0, { 0x3064, 0x4F9A } }, /* do_Riviera */
    { { "europe5", { L"French Canal Village", L"Dorf am Kanal, Frankreich" }, 0, 1, 1436.0f, 1433.0f }, { 50.0f, 50.0f, 1486.0f, 1483.0f }, 2, 0, { 0x0000, 0x0000 } }, /* do_Canal */
    { { "newyork1", { L"New York, Liberty Island", L"New York, Freiheitsstatue" }, 1, 1, 1516.0f, 1498.9f }, { 10.0f, 10.0f, 1526.0f, 1508.9f }, 1, 0, { 0x007E, 0x0780 } }, /* do_Liberty */
    { { "norway1", { L"Norwegian Fjord", L"Norwegischer Fjord" }, 1, 1, 1436.0f, 1436.0f }, { 50.0f, 50.0f, 1486.0f, 1486.0f }, 2, 1, { 0x0018, 0x0066 } }, /* do_Fjord */
    { { "russia1", { L"Soviet Radar Station", L"Sowjetische Radarstation" }, 0, 1, 1410.6f, 1422.7f }, { 60.0f, 60.0f, 1470.6f, 1482.7f }, 2, 0, { 0x0000, 0x0000 } }, /* tw_Radar */
    { { "russia2", { L"Soviet Power Plant", L"Sowjetisches Kraftwerk" }, 1, 1, 1330.7f, 1307.0f }, { 104.3f, 136.6f, 1435.0f, 1443.6f }, 2, 0, { 0x0004, 0x07FA } }, /* do_Powerplant */
    { { "russia3", { L"Soviet Quarry", L"Sowjetischer Steinbruch" }, 1, 1, 1328.0f, 1368.0f }, { 123.0f, 92.0f, 1451.0f, 1460.0f }, 2, 1, { 0xAFF0, 0x000E } }, /* do_Quarry */
    { { "russia4", { L"Soviet Submarine Port", L"Sowjetischer U-Boot-Hafen" }, 1, 1, 1266.8f, 1313.8f }, { 65.7f, 168.9f, 1332.5f, 1482.7f }, 2, 0, { 0x03EA, 0x0014 } }, /* as_Typhoon */
    { { "seattle1", { L"Seattle, Space Needle", L"Seattle, Space Needle" }, 1, 1, 1304.3f, 1141.7f }, { 28.2f, 65.7f, 1332.5f, 1207.4f }, 1, 0, { 0x01EA, 0x0E14 } }, /* do_SpaceNeedle */
    { { "seattle2", { L"Seattle, Harbor and Kingdome", L"Seattle, Hafen und Kingdome" }, 1, 1, 1379.7f, 1189.0f }, { 131.1f, 124.8f, 1510.8f, 1313.8f }, 1, 0, { 0x0040, 0x003E } }, /* as_Dome */
    { { "seattle3", { L"Seattle, I-90 Bridge", L"Seattle, I-90-Brücke" }, 1, 1, 1323.2f, 1435.8f }, { 122.0f, 56.3f, 1445.2f, 1492.1f }, 1, 0, { 0x0C44, 0xF3BA } }, /* as_Bridge */
    { { "seattle4", { L"Island in Puget Sound", L"Insel im Puget-Sund" }, 1, 1, 1417.0f, 1351.3f }, { 65.7f, 84.5f, 1482.7f, 1435.8f }, 1, 0, { 0x0000, 0xEFFA } }, /* do_Island */
    { { "usdesert1", { L"Nevada Missile Base", L"Raketenbasis in Nevada" }, 0, 1, 1295.0f, 1276.2f }, { 122.0f, 178.3f, 1417.0f, 1454.5f }, 1, 0, { 0x0000, 0x0000 } }, /* do_Silo */
    { { "usdesert2", { L"Nevada Air Base", L"Luftwaffenstützpunkt in Nevada" }, 1, 1, 1426.4f, 1417.0f }, { 56.3f, 65.7f, 1482.7f, 1482.7f }, 1, 0, { 0x0004, 0x0000 } }, /* as_AirBase, tutorial map */
    { { "usfarmland1", { L"Wheat Fields", L"Weizenfelder" }, 1, 1, 1361.0f, 1413.0f }, { 84.0f, 65.0f, 1445.0f, 1478.0f }, 1, 1, { 0x54E2, 0xAB1C } }, /* do_Farmland */
    { { "usfarmland2", { L"Wasteland after the Bomb", L"Ödland nach der Bombe" }, 1, 1, 1323.2f, 1351.4f }, { 122.0f, 93.8f, 1445.2f, 1445.2f }, 1, 0, { 0x0054, 0x00AA } }, /* tw_Wasteland */
    { { "usfarmland3", { L"Cascade Foothills", L"Vorgebirge der Cascade Range" }, 1, 1, 1323.2f, 1351.4f }, { 122.0f, 93.8f, 1445.2f, 1445.2f }, 1, 0, { 0x0054, 0x002A } }, /* do_Riverbed */
    { { "usfarmland4", { L"Highway near Seattle", L"Autobahn vor Seattle" }, 1, 1, 1370.1f, 1388.8f }, { 75.1f, 65.7f, 1445.2f, 1454.5f }, 1, 1, { 0x0606, 0xF800 } }, /* tw_Highway */
    { { "usfarmland5", { L"Farmland with Waterways", L"Ackerland am Wasser" }, 1, 1, 1203.0f, 1403.0f }, { 156.0f, 54.0f, 1359.0f, 1457.0f }, 1, 1, { 0x0006, 0xF808 } }, /* do_Countryside */
    { { "ustown1", { L"Clearwater Creek", L"Clearwater Creek" }, 1, 1, 1362.1f, 1335.6f }, { 97.3f, 106.1f, 1459.4f, 1441.7f }, 1, 0, { 0x0154, 0xAEAA } }, /* do_Hometown */
    { { "ustown3", { L"Cascade Falls", L"Cascade Falls" }, 1, 1, 1304.4f, 1285.7f }, { 112.6f, 93.8f, 1417.0f, 1379.5f }, 1, 0, { 0x0036, 0x3FC8 } }, /* do_Xmas */
    { { "ustown4", { L"Pine Valley", L"Pine Valley" }, 1, 1, 1400.0f, 1400.0f }, { 60.0f, 60.0f, 1460.0f, 1460.0f }, 1, 0, { 0x0004, 0x002A } }, /* do_Seaside */
};
#define NMAPS ((int)(sizeof(k_maps) / sizeof(k_maps[0])))

int Map_Count(void) { return NMAPS; }
const MapInfo *Map_Get(int i) { return i >= 0 && i < NMAPS ? &k_maps[i].mi : NULL; }

int Map_Find(const char *folder)
{
    int i;
    for (i = 0; folder && i < NMAPS; i++)
        if (_stricmp(k_maps[i].mi.folder, folder) == 0)
            return i;
    return -1;
}

int Map_Area(int i, float area[4])
{
    if (i < 0 || i >= NMAPS)
        return 0;
    memcpy(area, k_maps[i].area, sizeof(k_maps[i].area));
    return 1;
}
int Map_CampaignSide(int i)
{
    return i < 0 || i >= NMAPS ? 0 : k_maps[i].eastFirst ? TEAM_USSR : k_maps[i].west;
}
/* Two missions fill all 15 places with commanders */
int Map_IdleAi(int i)
{
    return i < 0 || i >= NMAPS ? 0 : !strcmp(k_maps[i].mi.folder, "seattle3") ? 7 : !strcmp(k_maps[i].mi.folder, "usfarmland1") ? 6 : 0;
}
int Map_AiSlots(int i, int ussr) { return i >= 0 && i < NMAPS ? k_maps[i].ai[ussr != 0] : 0; }

/* state */
enum { S_IDLE, S_ASK_MENU /* start at the next 0xB35872 */, S_ASK_RESTART , S_LOADING, S_RUN,
       S_ASK_HOST, S_ASK_JOIN };
static volatile LONG s_st;
static int s_have;
static int s_map;                    /* index in k_maps */
static char s_path[80];              /* "maps/<f>/<f>.ice" */
static int s_diff, s_team;
static char *s_boot;
static DWORD s_t0, s_loadedAt;
static int s_oldDiff, s_diffSaved;
static char s_ip[16];                /* S_ASK_JOIN */
static WORD s_joinPort = COOP_PORT;
static int s_lanDiff = -1, s_lanOld;
static int s_lanAway;
static volatile BYTE s_lan;
static int s_lanOwn;
static volatile LONG s_mateMap = -1;
static int s_mateTeam;
static volatile LONG s_srv;
static volatile LONG s_bootPending;
static int s_clicked, s_leave;
static DWORD s_restartGame;
static volatile BYTE s_noSave;       /* read by Stub_EscSave */
static volatile BYTE s_leaveCoop;    /* Map_LeaveCoop */
static volatile BYTE s_coop;

static const char k_server[] =
    "# WicFix: plain server module, the mission script of this session is started by WicFix\n"
    "from serverimports import *\n";
static const char k_client[] =
    "# WicFix: plain client module\n"
    "from clientimports import *\n";

static const char *EvName(DWORD e)
{
    static const char *const k[] = { "OK", "CUTSCENE_FINISHED", "EXIT_APP", "EXIT_APP_CONFIRMED", "SET_CUTSCENE_STATE",
                                     "SET_CAMPAIGN_STATE", "SET_PLAY_STATE", "RESTART_PLAY_STATE", "RESTART_AND_LOAD",
                                     "GAME_EXIT" };
    return e < sizeof(k) / sizeof(k[0]) ? k[e] : "other";
}

static DWORD App(void)
{
    DWORD a = RD(G_APP);
    return a >= 0x10000 ? a : 0;
}

static int Mode(DWORD app, DWORD *sp)
{
    DWORD m = RD(app + APP_MODE), in, type = s_lan ? 5 : 1, vt = s_lan ? VT_HOSTMODE : VT_SPMODE;
    *sp = 0;
    if (!m || RD(m) == VT_IDLE)
        return 0;
    if (RD(m) != VT_PLAYSTATE || RD(app + APP_TYPE) != type)
        return 2;
    in = RD(m + 8);
    if (in < 0x10000 || RD(in) != vt)
        return 2;
    *sp = in;
    return 1;
}

/* The session in EX_App is the one Map_Start set up */
static int Ours(void)
{
    DWORD app;
    const char *map;
    if (s_st != S_LOADING && s_st != S_RUN)
        return 0;
    __try {
        app = App();
        if (!app || RD(app + APP_TYPE) != (s_lan ? 5u : 1u) || RD(app + APP_ENTRY) != 0)
            return 0;
        map = (const char *)RD(app + APP_MAP);
        return map && strcmp(map, s_path) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static int SaveLoading(void)
{
    __try {
        return RD(G_SAVELOAD) >= 0x10000 && RD(RD(G_SAVELOAD) + 0x10) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1;
    }
}

static void KeepMenuExit(DWORD app)
{
    DWORD c = RD(app + APP_CAMP);
    if (c >= 0x10000 && RDB(c + 0x45) == 0)
        WRB(c + 0x45, 1);
}

/* hooks in the loading thread */
static void *ImportOurs(const char *name, const char *plain, const char *src)
{
    char err[200];
    void *m;
    if (Py_ModuleLoading(name, src, err, sizeof(err))) {
        m = pImport(name);
        Log("Map: %s script of the map replaced by the plain one%s", name, m ? "" : " - but the import failed");
        return m;
    }
    m = pImport(plain);
    Log("Map: own %s module failed (%.120s), %s %s", name, err, m ? "using" : "cannot import", plain);
    return m;
}

static void *__cdecl Hook_ImportClient(const char *name)
{
    if (s_mateMap >= 0 || (Ours() && !SaveLoading()))
        return ImportOurs(name, "clientimports", k_client);
    return pImport(name);
}

static void *__cdecl Hook_ImportServer(const char *name)
{
    void *m;
    if (!Ours() || SaveLoading())
        return pImport(name);
    s_clicked = 0;
    m = ImportOurs(name, "serverimports", k_server);
    if (m) {
        InterlockedExchange(&s_srv, 1);
        InterlockedExchange(&s_bootPending, 1);
    }
    return m;
}

static int __cdecl PlainLoading(void)
{
    if (!Ours() || SaveLoading())
        return 0;
    Log("Map: loading screen: pictures of the map, no briefing");
    return 1;
}

/* After 0x98BD80 filled the second (client) team table. mi = mission info */
static void __cdecl SetTeams(DWORD mi)
{
    int mate = (int)s_mateMap, team = mate >= 0 ? s_mateTeam : s_team, i, n = 0;
    const MapRow *m = &k_maps[mate >= 0 ? mate : s_map];
    DWORD sv, cl, a, b;
    if (mate < 0 && (!Ours() || SaveLoading()))
        return;
    __try {
        sv = RD(G_TEAMS);
        cl = RD(G_CLTEAMS);
        if (sv < 0x10000 || cl < 0x10000) {
            Log("Map: team tables not found, side unchanged");
            return;
        }
        a = m->west;
        b = TEAM_USSR;
        if (team == 2 || (team == 0 && m->eastFirst)) {
            a = TEAM_USSR;
            b = m->west;
        }
        Log("Map: teams %u/%u -> %u/%u (1 US, 2 NATO, 3 USSR; the player has the first one)", RD(sv), RD(sv + 4), a, b);
        WRD(sv, a);
        WRD(sv + 4, b);
        WRD(cl, a);
        WRD(cl + 4, b);
        /* player record 0: team */
        if (mate < 0 && (s_lan || mi == RD(G_PLAYERINFO)))
            WRD(mi + 0x234, a);
        /* For two: no commanders */
        for (i = 1; (mate >= 0 || s_lan) && i < 16; i++)
            if (RD(mi + i * 0x274 + 4) == 1) {
                WRD(mi + i * 0x274 + 4, 0);
                WRD(mi + i * 0x274 + 0x234, 0);
                n++;
            }
        if (n)
            Log("Map: %d commanders of the campaign left out", n);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Map: exception %08lX while setting the teams", GetExceptionCode());
    }
}

/* start, main thread */
static void SetEvent_(DWORD ev, DWORD nav)
{
    __asm {
        pushad
        mov eax, ev
        mov edx, nav
        mov ecx, 0x00B42D00
        call ecx
        popad
    }
}

static void Fail(const char *why)
{
    Log("Map: start of %s cancelled: %s", k_maps[s_map].mi.folder, why);
    s_st = S_IDLE;
    s_leave = 0;
    Cheat_Msg(6000, TR(L"The mission could not be started (details in wicfix.log)",
                       L"Die Mission konnte nicht gestartet werden (Details in wicfix.log)"));
}

/* Writes what the custom mission button writes */
static int Apply(DWORD app)
{
    const char *now;
    pStrSet(app + APP_MAP, 0, s_path);
    now = (const char *)RD(app + APP_MAP);
    if (!now || strcmp(now, s_path) != 0)
        return 0;
    if (!s_diffSaved) {
        s_oldDiff = RDI(app + APP_DIFF);
        s_diffSaved = 1;
    }
    WRD(app + APP_DIFF, s_diff);
    WRD(app + APP_TYPE, 1);
    WRD(app + APP_ENTRY, 0);
    WRB(app + APP_DEPR, 0);
    KeepMenuExit(app);
    s_srv = s_bootPending = 0;
    s_clicked = s_leave = 0;
    s_t0 = GetTickCount();
    s_loadedAt = 0;
    s_st = S_LOADING;
    return 1;
}

/* What the command line -mmap writes for a LAN server */
static int ApplyHost(DWORD app)
{
    static const wchar_t k_name[] = L"WicFix Koop";
    const char *now;
    pStrSet(app + APP_MAP, 0, s_path);
    now = (const char *)RD(app + APP_MAP);
    if (!now || strcmp(now, s_path) != 0)
        return 0;
    if (s_lanDiff < 0)
        s_lanOld = RDI(app + APP_DIFF);
    s_lanDiff = s_diff;
    WRD(app + APP_DIFF, s_diff);
    WRD(app + 0x154, s_diff);
    WRD(app + APP_TYPE, 5);
    memcpy((void *)(app + 0x3CC), k_name, sizeof(k_name));   /* server name */
    *(volatile WORD *)(app + 0x170) = 0;                     /* password */
    WRD(app + 0x528, 0);
    WRD(app + 0x134, 0x10);                                  /* most players */
    WRB(app + 0x4D0, 1);
    WRB(app + 0x4F3, 0);
    WRB(app + 0x159, 0);
    WRB(app + 0x158, 0);
    WRB(app + 0x4FD, 0);
    WRB(app + 0x4F0, 0);
    WRB(app + 0x4F1, 0);
    WRB(app + 0x4F2, 0);
    WRB(app + 0x4FE, 0);
    *(volatile WORD *)(app + 0x3B6) = COOP_PORT;
    WRD(app + 0x14C, 0xFFFFFFFF);
    WRB(app + 0x53E, 0);
    *(volatile WORD *)(app + 0x550) = 0x59D1;
    WRD(app + 0x554, 0);
    WRB(app + 0x53D, 0);
    WRD(app + 0x538, 0);
    WRB(app + 0x53C, 0);
    WRD(app + 0x534, 0);
    WRD(app + 0x530, 0);
    WRD(app + 0x55C, 0);
    WRD(app + 0x558, 1);
    WRD(app + APP_ENTRY, 0);
    WRB(app + APP_DEPR, 0);
    return 1;
}

/* What the window "Connect to IP" writes (0xB5CF10..0xB5CFB5) */
static void ApplyJoin(DWORD app)
{
    WRD(app + APP_ENTRY, 0);
    WRB(app + APP_DEPR, 0);
    pStrSet(app + APP_MAP, 0, "");
    WRD(app + APP_TYPE, 7);
    WRB(app + 0x58C, 1);
    *(volatile WORD *)(app + 0x3CC) = 0;
    WRB(app + 0x4FE, 0);
    memset((void *)(app + 0x160), 0, 16);
    memcpy((void *)(app + 0x160), s_ip, strlen(s_ip));
    *(volatile WORD *)(app + 0x3B6) = s_joinPort;
    *(volatile WORD *)(app + 0x170) = 0;
    WRD(app + 0x558, 1);
    WRD(app + 0x530, 0);
    WRD(app + 0x560, 0);
    WRD(app + 0x55C, 0);
}

/* The three calls of the Esc menu's "Exit to main menu" (0x89D4C3..0x89D501) */
static void DoLeave(DWORD app)
{
    DWORD ig = RD(G_GAMEHANDLER), p = RD(G_PLAYER), vt;
    s_leave = 0;
    if (ig < 0x10000 || (vt = RD(ig)) != VT_IGAME || p < 0x10000 || RD(p) != VT_PLAYER) {
        Log("Map: cannot leave, game or player object not found");
        return;
    }
    if (!s_lan)
        KeepMenuExit(app);
    Log("Map: leaving the mission for the main menu");
    ((IgPause_t)RD(vt + 0x128))(ig, 0, p, 0);
    ((IgLeave_t)RD(vt + 0x110))(ig, 0, p);
    pLeaveTimer();
}

/* The loading screen is closed and the server runs the mission */
static int PlayerReady(void)
{
    DWORD g = RD(G_GAMEHANDLER) - 8, conn;
    if (g < 0x10000 || RD(g + 8) != VT_IGAME || !RDB(g + GAME_SP))
        return 0;
    conn = RD(g + GAME_CONN0);
    return conn >= 0x10000 && RDB(conn + 0x110);
}

/* Before the second HandleEvent of the frame */
void (*g_mapPump)(DWORD app);
static void __stdcall Pump(DWORD app)
{
    static char why[96];
    DWORD ev, sp;
    if (g_mapPump)
        g_mapPump(app);
    if (s_leaveCoop && !s_coop)
        s_leaveCoop = 0;
    if (s_st == S_IDLE && !s_leaveCoop)
        return;
    __try {
        if (s_st == S_IDLE) {
            if (RD(app + APP_EVENT) == 0 && PlayerReady()) {
                s_leaveCoop = 0;
                DoLeave(app);
            }
            return;
        }
        ev = RD(app + APP_EVENT);
        if (s_st == S_ASK_HOST || s_st == S_ASK_JOIN) {
            int host = s_st == S_ASK_HOST;
            s_st = S_IDLE;
            if (ev != 0 || Mode(app, &sp) != 0) {
                Log("Map: co-op %s cancelled: the game does something else now (event %s)", host ? "host" : "join", EvName(ev));
            } else if (host && !ApplyHost(app)) {
                Log("Map: co-op host cancelled: map name could not be set");
            } else {
                if (!host)
                    ApplyJoin(app);
                else if (s_lanOwn) {
                    s_lan = 1;
                    s_srv = s_bootPending = 0;
                    s_clicked = s_leave = 0;
                    s_t0 = GetTickCount();
                    s_loadedAt = 0;
                    s_st = S_LOADING;
                }
                Log("Map: main menu -> SET_PLAY_STATE, co-op %s%s", host ? s_path : "join", host && s_lanOwn ? ", own mission" : "");
                SetEvent_(EV_PLAY, app + APP_NAV);
            }
        } else if (s_st == S_ASK_MENU) {
            if (ev != 0 || Mode(app, &sp) != 0) {
                sprintf(why, "the game does something else now (event %s)", EvName(ev));
                Fail(why);
            } else if (!Apply(app)) {
                Fail("map name could not be set");
            } else {
                Log("Map: main menu -> SET_PLAY_STATE, %s", s_path);
                SetEvent_(EV_PLAY, app + APP_NAV);
            }
        } else if (s_st == S_ASK_RESTART && ev == EV_PLAY) {
            if (Apply(app))
                Log("Map: old mission closed, restart goes to %s", s_path);
            else
                Fail("map name could not be set, the old mission starts again");
        } else if (s_st == S_ASK_RESTART && ev != 0 && ev != EV_RESTART) {
            sprintf(why, "the old mission ended with event %s", EvName(ev));
            Fail(why);
        } else if (s_st == S_RUN && s_leave && PlayerReady()) {
            DoLeave(app);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sprintf(why, "exception %08lX", GetExceptionCode());
        Fail(why);
    }
}

/* 0xB564CA, loading screen visible, GUI part of the frame */
static int __cdecl AutoClick(DWORD h)
{
    if (s_st != S_RUN || s_clicked || !RDB(h + 0x506) || !Ours())
        return 0;
    s_clicked = 1;
    Log("Map: loading screen closed, the mission starts");
    return 1;
}

/* asm stubs */
static DWORD r_handle = 0x00B34740, r_teams = 0x0098BD80;
static DWORD r_brMp = 0x00B41562, r_brSp = 0x00B41569;
static DWORD r_lsBack = 0x00B564D1, r_lsClick = 0x00B56763;
static DWORD r_escTut = 0x0089CABC, r_escOut = 0x0089CAD1;

/* instead of "call HandleEvent" at 0xB35872: eax = EX_App */
static __declspec(naked) void Stub_Pump(void)
{
    __asm {
        pushad
        push eax
        call Pump
        popad
        jmp dword ptr [r_handle]
    }
}

/* instead of the second "call 0x98BD80" (0xB41486) */
static __declspec(naked) void Stub_Teams(void)
{
    __asm {
        cmp byte ptr [s_coop], 0
        je same
        mov dword ptr [esp + 8], 0
    same:
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        call dword ptr [r_teams]
        pushad
        push esi
        call SetTeams
        add esp, 4
        popad
        ret 8
    }
}

/* 0xB4155A: je 0xB41569 / mov ecx,[ebp+0x2A28]; ZF = single player, from 0xB41552 */
static __declspec(naked) void Stub_Briefing(void)
{
    __asm {
        jne mp
        pushad
        call PlainLoading
        test eax, eax
        popad
        jz sp_
    mp:
        mov ecx, dword ptr [ebp + 0x2A28]
        jmp dword ptr [r_brMp]
    sp_:
        jmp dword ptr [r_brSp]
    }
}

/* 0xB564CA: cmp byte [ebx+0x506],0 (flags used at 0xB564D1); ebx = EX_LoadingScreenHandler */
static __declspec(naked) void Stub_Loading(void)
{
    __asm {
        pushad
        push ebx
        call AutoClick
        add esp, 4
        test eax, eax
        popad
        jnz click
        cmp byte ptr [ebx + 0x506], 0
        jmp dword ptr [r_lsBack]
    click:
        jmp dword ptr [r_lsClick]
    }
}

/* 0x89CAB5 in the enable function of the Esc menu */
static __declspec(naked) void Stub_EscSave(void)
{
    __asm {
        test eax, eax
        mov ecx, dword ptr [esi + 0x24]
        jz tut
        cmp byte ptr [s_coop], 0
        jne tut
        cmp byte ptr [s_noSave], 0
        je out_
        mov edx, dword ptr [ecx]
        mov eax, dword ptr [edx + 0x20]
        push 1
        call eax
    out_:
        jmp dword ptr [r_escOut]
    tut:
        jmp dword ptr [r_escTut]
    }
}

/* interface */
typedef struct Sig { DWORD va; BYTE n, b[24]; const char *name; } Sig;
static const Sig k_sig[] = {
    { 0x00B45262, 24, { 0x8D,0xBE,0xEC,0x10,0x00,0x00,0x89,0x4F,0x10,0x88,0x4F,0x14,0x83,0xC0,0x40,0x8D,0x8E,0xCC,0x04,0x00,0x00,0x3B,0xC8,0x74 }, "custom mission button (model)" },
    { 0x00B45283, 22, { 0xB8,0x06,0x00,0x00,0x00,0x8B,0xD7,0xC7,0x86,0x50,0x01,0x00,0x00,0x01,0x00,0x00,0x00,0xE8,0x67,0xDA,0xFF,0xFF }, "custom mission button, event 6" },
    { 0x00B42D00, 17, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x8B,0x4A,0x08,0x83,0xEC,0x10,0x3B,0xC1,0x89,0x42,0x08 }, "SetEvent" },
    { 0x00B34740, 12, { 0x83,0xEC,0x1C,0x53,0x55,0x56,0x57,0x8B,0xF8,0x8B,0x87,0xF4 }, "HandleEvent" },
    { 0x00B34FA4, 17, { 0x8D,0x97,0xEC,0x10,0x00,0x00,0xB8,0x0E,0x00,0x00,0x00,0xE8,0x4C,0xDD,0x00,0x00,0x8B }, "HandleEvent, case 6" },
    { 0x00B34CE6, 18, { 0x8D,0xB7,0xEC,0x10,0x00,0x00,0xB8,0x06,0x00,0x00,0x00,0x8B,0xD6,0xE8,0x08,0xE0,0x00,0x00 }, "HandleEvent, case 7" },
    { 0x00B3494A, 13, { 0x8B,0x87,0x0C,0x0F,0x00,0x00,0x80,0x78,0x45,0x00,0x0F,0x85,0xAF }, "GAME_EXIT, single player" },
    { 0x00B402BD, 13, { 0x83,0xBD,0x98,0x32,0x00,0x00,0x00,0x0F,0x84,0xF2,0x02,0x00,0x00 }, "CampaignLogic without campaign entry" },
    { 0x00B42AD0,  5, { 0x33,0xC0,0xC2,0x04,0x00 }, "idle state Update" },
    { 0x00B40CEE, 24, { 0x6A,0x00,0x8D,0x77,0x4C,0x51,0x8B,0xC6,0xE8,0x15,0x36,0xE4,0xFF,0x83,0xC4,0x04,0x50,0xE8,0xCC,0x50,0xE4,0xFF,0x57,0xE8 }, "loading thread" },
    { 0x004017D0, 12, { 0x51,0x53,0x8B,0x5C,0x24,0x0C,0x57,0x8B,0xF9,0x39,0x1F,0x89 }, "MC_String =" },
    { 0x00401F10, 16, { 0x8B,0x54,0x24,0x04,0x83,0xEC,0x08,0x6A,0x00,0x8D,0x44,0x24,0x04,0x50,0x8D,0x4C }, "file exists" },
    { 0x004A6D40, 16, { 0x8B,0x44,0x24,0x04,0x56,0x50,0xE8,0xD5,0x87,0xFF,0xFF,0x8B,0xF0,0x83,0xC4,0x04 }, "PyImport_ImportModule" },
    { 0x0098BD80, 16, { 0x80,0x7C,0x24,0x08,0x00,0x53,0x8B,0x5C,0x24,0x08,0x56,0xC7,0x07,0x01,0x00,0x00 }, "team table" },
    { 0x0074D590, 15, { 0x8B,0x01,0x8B,0x90,0x80,0x01,0x00,0x00,0xC6,0x81,0x95,0x20,0x13,0x00,0x01 }, "IGame restart" },
    { 0x0075793F, 18, { 0x80,0xBD,0x9D,0x20,0x13,0x00,0x00,0x74,0x13,0xC6,0x45,0x0D,0x01,0xB8,0x03,0x00,0x00,0x00 }, "restart flag test" },
    { 0x0074F840, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x10,0x53,0x56,0x8B }, "IGame pause" },
    { 0x007502E0, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x51,0x53,0x56,0x8B,0x75,0x08 }, "IGame player leaves" },
    { 0x0092CB80, 14, { 0x8B,0x0D,0x00,0x0B,0xE3,0x00,0xF3,0x0F,0x10,0x81,0x70,0x2A,0x01,0x00 }, "leave timer" },
    { 0x0089D4C3, 24, { 0xA1,0x00,0x0B,0xE3,0x00,0x8B,0x88,0x40,0x04,0x00,0x00,0x8B,0x91,0x54,0x08,0x00,0x00,0x8B,0x0D,0x04,0x0B,0xE3,0x00,0xC6 }, "Esc menu exit (model)" },
    { 0x00B41562, 15, { 0x68,0x14,0xC0,0xCF,0x00,0xEB,0x18,0x8B,0x8D,0x0C,0x2A,0x00,0x00,0x68,0xCC }, "briefing, both ways" },
    { 0x00B564D1,  6, { 0x0F,0x84,0xA1,0x00,0x00,0x00 }, "loading screen Update" },
    { 0x00B56763, 15, { 0x8B,0xC3,0xE8,0x06,0xEA,0xFF,0xFF,0x84,0xC0,0x0F,0x85,0xF9,0xFD,0xFF,0xFF }, "loading screen, key pressed" },
    { 0x0089CABC, 12, { 0x8B,0x11,0x8B,0x42,0x20,0x6A,0x01,0xFF,0xD0,0x8B,0x4E,0x28 }, "Esc menu, tutorial map" },
    { 0x0089CAD1,  6, { 0x8B,0x0D,0x00,0x0B,0xE3,0x00 }, "Esc menu, end" },
    { VT_IGAME + 0x110, 4, { 0xE0,0x02,0x75,0x00 }, "IGame vt+0x110" },
    { VT_IGAME + 0x128, 4, { 0x40,0xF8,0x74,0x00 }, "IGame vt+0x128" },
    { VT_IGAME + 0x198, 4, { 0x90,0xD5,0x74,0x00 }, "IGame vt+0x198" },
    { VT_IDLE + 4, 4, { 0xD0,0x2A,0xB4,0x00 }, "idle state vt+4" },
    { VT_PLAYSTATE + 4, 4, { 0xE0,0x20,0xB4,0x00 }, "play state vt+4" },
    { VT_SPMODE + 4, 4, { 0x70,0x0A,0xB4,0x00 }, "single player mode vt+4" },
    { VT_HOSTMODE + 4, 4, { 0x50,0xFA,0xB3,0x00 }, "LAN host mode vt+4" },
    { 0x00B3FA2F, 7, { 0xC6,0x86,0x2C,0x32,0x00,0x00,0x01 }, "LAN host: loading flag" },
};

/* patched places */
enum { H_PUMP, H_TEAMS, H_CLIENT, H_SERVER, H_BRIEFING, H_LOADING, H_ESCSAVE, H_COUNT };
static const struct { DWORD va; BYTE n, b[8]; int call; const char *what; } k_hook[H_COUNT] = {
    { 0x00B35872, 5, { 0xE8,0xC9,0xEE,0xFF,0xFF }, 1, "Map start: event loop" },
    { 0x00B41486, 5, { 0xE8,0xF5,0xA8,0xE4,0xFF }, 1, "Map start: sides" },
    { 0x00925925, 5, { 0xE8,0x16,0x14,0xB8,0xFF }, 1, "Map start: client script" },
    { 0x00BBD00B, 5, { 0xE8,0x30,0x9D,0x8E,0xFF }, 1, "Map start: server script" },
    { 0x00B4155A, 8, { 0x74,0x0D,0x8B,0x8D,0x28,0x2A,0x00,0x00 }, 0, "Map start: loading screen without briefing" },
    { 0x00B564CA, 7, { 0x80,0xBB,0x06,0x05,0x00,0x00,0x00 }, 0, "Map start: loading screen closes by itself" },
    { 0x0089CAB5, 7, { 0x85,0xC0,0x75,0x18,0x8B,0x4E,0x24 }, 0, "Map start: no saving in custom missions" },
};

int Map_Install(void)
{
    void *const fn[H_COUNT] = { (void *)Stub_Pump, (void *)Stub_Teams, (void *)Hook_ImportClient, (void *)Hook_ImportServer,
                                (void *)Stub_Briefing, (void *)Stub_Loading, (void *)Stub_EscSave };
    int i, bad = 0;
    for (i = 0; i < (int)(sizeof(k_sig) / sizeof(k_sig[0])); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Map start: bytes of %s at %08lX do not match", k_sig[i].name, k_sig[i].va);
            bad = 1;
        }
    for (i = 0; i < H_COUNT; i++)
        if (memcmp((const void *)k_hook[i].va, k_hook[i].b, k_hook[i].n) != 0) {
            Log("  [skipped] %s: bytes at %08lX do not match", k_hook[i].what, k_hook[i].va);
            bad = 1;
        }
    if (bad)
        return s_have = 0;
    for (i = 0; i < H_COUNT; i++) {
        if (!(k_hook[i].call ? PatchCall(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)
                             : Cheat_JmpPatch(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)))
            bad = 1;
    }
    return s_have = !bad;
}

static const wchar_t *WhyNot(int *restart)
{
    DWORD app, sp, ig, p, mg;
    int mode;
    *restart = 0;
    app = App();
    if (!app || !RD(app + APP_GUI))
        return TR(L"The game is not ready yet", L"Das Spiel ist noch nicht bereit");
    if (s_st == S_ASK_MENU || s_st == S_ASK_RESTART || s_st == S_LOADING)
        return TR(L"A mission is already being loaded", L"Es wird schon eine Mission geladen");
    if (s_lan && s_st == S_RUN)
        return TR(L"Leave the mission for two first", L"Verlass zuerst die Mission zu zweit");
    if (RD(app + APP_CAMP) < 0x10000)
        return TR(L"Create a player profile in the game menu first", L"Erst im Spielmenü ein Spielerprofil anlegen");
    mode = Mode(app, &sp);
    if (mode == 0) {
        mg = RD(G_MASSGATE);
        if (mg >= 0x10000 && RD(mg + 0x48C) > 1)
            return TR(L"Leave the multiplayer menu first", L"Erst das Mehrspieler-Menü verlassen");
        if (RD(app + APP_EVENT) != 0)
            return TR(L"Not possible right now", L"Gerade nicht möglich");
        return NULL;
    }
    ig = RD(G_GAMEHANDLER);
    p = RD(G_PLAYER);
    if (mode == 2 || RDB(G_REPLAY) || (p >= 0x10000 && RD(p) == VT_PLAYER && RDB(p + 0x11418)))
        return TR(L"Not possible in multiplayer, in replays and during films", L"Nicht im Mehrspieler, in Wiederholungen und in Filmen");
    if (RDB(sp + SP_LOADING) || RD(app + APP_EVENT) != 0)
        return TR(L"A mission is already being loaded", L"Es wird schon eine Mission geladen");
    if (ig < 0x10000 || RD(ig) != VT_IGAME || ig != RD(G_GAME) + 8 || p < 0x10000 || RD(p) != VT_PLAYER || !RDB(ig - 8 + GAME_SP))
        return TR(L"Not possible right now", L"Gerade nicht möglich");
    if (!PlayerReady())
        return TR(L"Finish the briefing first (click)", L"Erst die Einsatzbesprechung beenden (Klick)");
    *restart = 1;
    return NULL;
}

int Map_Start(const char *folder, int difficulty, int team, const char *boot, const wchar_t **reason)
{
    const wchar_t *why = NULL;
    char path[80], *copy = NULL;
    const char *old;
    int i = Map_Find(folder), restart = 0;
    DWORD ig;
    if (reason)
        *reason = NULL;
    __try {
        if (!s_have)
            why = TR(L"Starting maps does not work with this game version", L"Karten starten geht mit dieser Spielversion nicht");
        else if (i < 0 || !k_maps[i].mi.startable)
            why = TR(L"This map cannot be started", L"Diese Karte kann nicht gestartet werden");
        else
            why = WhyNot(&restart);
        if (!why) {
            sprintf(path, "maps/%s/%s.ice", k_maps[i].mi.folder, k_maps[i].mi.folder);
            if (!pFileExists(path))
                why = TR(L"This map is not installed", L"Diese Karte ist nicht installiert");
            else if ((copy = _strdup(boot ? boot : "")) == NULL)
                why = TR(L"Not enough memory", L"Nicht genug Speicher");
        }
        if (!why) {
            free(s_boot);
            s_boot = copy;
            s_map = i;
            strcpy(s_path, path);
            s_diff = difficulty < 0 ? 0 : difficulty > 2 ? 2 : difficulty;
            s_team = team == 1 || team == 2 ? team : 0;
            s_leave = 0;
            s_t0 = GetTickCount();
            if (restart) {
                ig = RD(G_GAMEHANDLER);
                old = RD(G_MISSION) >= 0x10000 ? (const char *)RD(RD(G_MISSION) + 0x29B8) : NULL;
                Log("Map: start of %s wanted (difficulty %d, side %d, script %u bytes), closing %.60s first",
                    k_maps[i].mi.folder, s_diff, s_team, (unsigned)strlen(s_boot), old ? old : "?");
                s_restartGame = ig - 8;
                s_st = S_ASK_RESTART;
                ((IgVoid_t)RD(RD(ig) + 0x198))(ig, 0);
            } else {
                Log("Map: start of %s wanted from the main menu (difficulty %d, side %d, script %u bytes)",
                    k_maps[i].mi.folder, s_diff, s_team, (unsigned)strlen(s_boot));
                s_st = S_ASK_MENU;
            }
            return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Map: exception %08lX in Map_Start", GetExceptionCode());
        if (s_st == S_ASK_MENU || s_st == S_ASK_RESTART)
            s_st = S_IDLE;
        why = TR(L"Not possible right now", L"Gerade nicht möglich");
    }
    Log("Map: start of %.31s refused: %ls", folder ? folder : "?", why);
    if (reason)
        *reason = why;
    return 0;
}

/* a co-op game is hosted or joined from the main menu */
static int AskLan(int st, const wchar_t **reason)
{
    const wchar_t *why = NULL;
    DWORD app, sp;
    if (reason)
        *reason = NULL;
    __try {
        app = App();
        why = !s_have ? TR(L"Starting maps does not work with this game version", L"Karten starten geht mit dieser Spielversion nicht")
            : s_st != S_IDLE ? TR(L"A mission is already being loaded", L"Es wird schon eine Mission geladen")
            : !app || Mode(app, &sp) != 0 ? TR(L"Go to the main menu first", L"Geh zuerst ins Hauptmenü")
            : RD(app + APP_EVENT) != 0 ? TR(L"Not possible right now", L"Gerade nicht möglich") : NULL;
        if (!why && st == S_ASK_HOST && !pFileExists(s_path))
            why = TR(L"This map is not installed", L"Diese Karte ist nicht installiert");
        if (!why) {
            s_st = st;
            return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Map: exception %08lX in AskLan", GetExceptionCode());
        why = TR(L"Not possible right now", L"Gerade nicht möglich");
    }
    if (reason)
        *reason = why;
    return 0;
}

static int HostLan(const char *folder, int own, int difficulty, int team, const char *boot, const wchar_t **reason)
{
    int i = Map_Find(folder);
    char *copy = NULL;
    if (i < 0 || !(own ? k_maps[i].mi.startable : k_maps[i].mi.spData)) {
        if (reason)
            *reason = TR(L"This map cannot be started", L"Diese Karte kann nicht gestartet werden");
        return 0;
    }
    if (s_st == S_IDLE) {
        if (own && (copy = _strdup(boot)) == NULL) {
            if (reason)
                *reason = TR(L"Not enough memory", L"Nicht genug Speicher");
            return 0;
        }
        s_map = i;
        sprintf(s_path, "maps/%s/%s.ice", k_maps[i].mi.folder, k_maps[i].mi.folder);
        s_diff = difficulty < 0 ? 0 : difficulty > 3 ? 3 : difficulty;   /* 3 "very hard" */
        s_lanOwn = own;
        s_lan = 0;
        if (own) {
            free(s_boot);
            s_boot = copy;
            s_team = team == 1 || team == 2 ? team : 0;
        }
    }
    return AskLan(S_ASK_HOST, reason);
}

int Map_HostLan(const char *folder, int difficulty, const wchar_t **reason)
{
    return HostLan(folder, 0, difficulty, 0, NULL, reason);
}

int Map_HostOwn(const char *folder, int difficulty, int team, const char *boot, const wchar_t **reason)
{
    return HostLan(folder, 1, difficulty > 2 ? 2 : difficulty, team, boot, reason);
}

int Map_OwnSide(int i, int team) { return i < 0 || i >= NMAPS ? 0 : team == 2 ? TEAM_USSR : k_maps[i].west; }
int Map_BootDone(void) { return !s_lan || s_st == S_RUN; }

void Map_MateOwn(int map, int team)
{
    s_mateTeam = team;
    InterlockedExchange(&s_mateMap, map >= 0 && map < NMAPS ? map : -1);
}

int Map_JoinLan(const char *ip, const wchar_t **reason)
{
    if (s_st == S_IDLE) {
        const char *q = strchr(ip, ':');
        lstrcpynA(s_ip, ip, q ? min((int)(q - ip) + 1, (int)sizeof(s_ip)) : (int)sizeof(s_ip));
        s_joinPort = q ? (WORD)atoi(q + 1) : COOP_PORT;
    }
    return AskLan(S_ASK_JOIN, reason);
}

int Map_LanPending(void) { return s_st == S_ASK_HOST || s_st == S_ASK_JOIN; }

int Map_InMenu(void)
{
    DWORD app, sp;
    __try {
        app = App();
        return app && RD(app + APP_EVENT) == 0 && Mode(app, &sp) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int Map_IsCustom(void)
{
    return Ours();
}

int Map_Current(char *folder, int cap)
{
    DWORD app, m, mi;
    const char *s, *e;
    int n;
    if (folder && cap > 0)
        folder[0] = 0;
    if (!folder || cap < 2)
        return 0;
    __try {
        app = App();
        m = app ? RD(app + APP_MODE) : 0;
        mi = RD(G_MISSION);
        if (!m || RD(m) != VT_PLAYSTATE || mi < 0x10000)
            return 0;
        if (RDI(0x00EA9E30) > 0 || RDI(0x00EA9E34) > 0 || RDI(0x00EA9E38) > 0 || RDI(0x00EA9E3C) > 0)
            return 0;
        s = (const char *)RD(mi + 0x29B8);
        if (!s || _strnicmp(s, "maps/", 5) != 0 || (e = strchr(s + 5, '/')) == NULL)
            return 0;
        n = (int)(e - (s + 5));
        if (n <= 0 || n >= cap)
            return 0;
        memcpy(folder, s + 5, n);
        folder[n] = 0;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        folder[0] = 0;
        return 0;
    }
}

void Map_Leave(void)
{
    if (!Ours()) {
        Log("Map: Map_Leave ignored, no custom mission runs");
        return;
    }
    s_leave = 1;
}

void Map_LeaveCoop(void) { s_leaveCoop = s_coop; }

/* Our session is over or was never reached */
static void Ended(DWORD app, const char *how)
{
    Log("Map: %s after %.1f s", how, (GetTickCount() - s_t0) / 1000.0);
    if (s_diffSaved && RD(app + APP_ENTRY) == 0 && RDI(app + APP_DIFF) == s_diff)
        WRD(app + APP_DIFF, s_oldDiff);
    s_diffSaved = 0;
    s_st = S_IDLE;
    s_leave = 0;
    s_bootPending = 0;
    s_noSave = 0;
    if (s_lan)
        s_lanAway = 1;
    s_lan = 0;
}

static void RunBoot(void)
{
    char err[256];
    int ok;
    InterlockedExchange(&s_bootPending, 0);
    Log("Map: %s loaded in %.1f s, running the mission script (%u bytes)", s_path, (GetTickCount() - s_t0) / 1000.0,
        (unsigned)strlen(s_boot ? s_boot : ""));
    ok = !s_boot || !*s_boot || Py_Exec(s_boot, "mission script", err, sizeof(err));
    if (ok) {
        Log("Map: mission script started");
    } else {
        Log("Map: mission script failed: %.300s", err);
        Cheat_Msg(8000, TR(L"The mission script has an error (details in wicfix.log)",
                           L"Das Missionsskript hat einen Fehler (Details in wicfix.log)"));
    }
    s_st = S_RUN;
}

void Map_CoopLock(int on) { s_coop = (BYTE)(on != 0); }

static void LanDiffBack(void)
{
    DWORD app, sp;
    __try {
        app = App();
        if (!app || !RD(app + APP_MODE))
            return;
        if (Mode(app, &sp) != 0) {
            s_lanAway = 1;
        } else if (RD(app + APP_EVENT) == 0 && s_lanAway) {
            s_lanAway = 0;
            if (RDI(app + APP_DIFF) == s_lanDiff)
                WRD(app + APP_DIFF, s_lanOld);
            s_lanDiff = -1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_lanDiff = -1;
    }
}

void Map_Frame(void)
{
    DWORD app, sp, now;
    int mode;
    if (s_st == S_IDLE && s_lanDiff >= 0)
        LanDiffBack();
    if ((s_st == S_IDLE && !s_noSave && !s_diffSaved) || Map_LanPending())
        return;
    __try {
        app = App();
        if (!app)
            return;
        if (!RD(app + APP_MODE))
            return;
        if (s_st == S_IDLE) {   /* a restart failed */
            if (Mode(app, &sp) != 1 || RD(app + APP_ENTRY) != 0)
                Ended(app, "custom mission left after a failed restart");
            return;
        }
        now = GetTickCount();
        if (s_st == S_ASK_MENU || s_st == S_ASK_RESTART) {
            if (now - s_t0 > 10000) {
                if (s_st == S_ASK_RESTART && RD(G_GAME) == s_restartGame)
                    WRB(s_restartGame + GAME_RESTART, 0);
                Fail("the game did not react within 10 s");
            }
            return;
        }
        mode = Mode(app, &sp);
        if (mode != 1) {
            if (s_st == S_LOADING && RD(app + APP_EVENT) != 0)
                return;
            if (s_st == S_LOADING) {
                Ended(app, "loading failed, the game went back to the menu (its reason: debug log of the game)");
                Cheat_Msg(6000, TR(L"The mission could not be started (details in wicfix.log)",
                                   L"Die Mission konnte nicht gestartet werden (Details in wicfix.log)"));
            } else {
                Ended(app, "custom mission ended, main menu");
            }
            return;
        }
        if (!Ours()) {
            Ended(app, "another mission replaced the custom one");
            return;
        }
        s_noSave = 1;
        if (!s_lan)
            KeepMenuExit(app);
        if (RDB(sp + SP_LOADING)) {
            if (s_st == S_RUN) {
                Log("Map: the mission is restarted");
                s_st = S_LOADING;
                s_t0 = now;
            }
            s_loadedAt = 0;
            return;
        }
        if (s_st == S_RUN && !s_bootPending)
            return;
        s_st = S_LOADING;
        if (!s_loadedAt)
            s_loadedAt = now ? now : 1;
        if (s_bootPending && Py_Ready()) {
            RunBoot();
        } else if (now - s_loadedAt > 5000) {
            Log("Map: loaded, but the mission script could not be started (server module %s, interpreter %s)",
                s_srv ? "ours" : "missing", Py_Ready() ? "ready" : "not ready");
            InterlockedExchange(&s_bootPending, 0);
            s_st = S_RUN;
            s_leave = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static int s_err;
        if (s_err++ < 5)
            Log("Map: exception %08lX in Map_Frame", GetExceptionCode());
    }
}
