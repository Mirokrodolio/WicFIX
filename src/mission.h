/* custom missions */
#pragma once
#include <windows.h>
#define WM_MAXPTS    64
#define WM_MAXGROUPS 48
#define WM_MAXUNITS  6      /* different unit types per group */
#define WM_MAXTRIG   48
#define WM_MAXACT    4
enum { WS_PLAYER, WS_ALLY, WS_ENEMY, WS_COUNT };
/* points and circular areas on the map */
enum { WP_START,     /* player's start: camera + first units (exactly one) */
       WP_DROPZONE,  /* reinforcements of the player land here */
       WP_SPAWN,     /* groups / waves appear here */
       WP_ZONE,      /* area for goals and triggers ("hold the bridge") */
       WP_WAY,       /* way point */
       WP_COUNT };
typedef struct WmPoint { int id; int kind; char name[40]; float x, y, z, r; } WmPoint;        /* r in metres */
typedef struct WmUnit { char type[48]; int count; } WmUnit;                                   /* type = key in Wm_UnitTypes */
enum { WO_HOLD, WO_ATTACK /* move to the target, fight on the way */, WO_PATROL /* spawn <-> target */,
       WO_HUNT /* go for the player's units */, WO_FOLLOW /* follow the player (ally) */, WO_COUNT };
enum { WB_NORMAL, WB_AGGRESSIVE, WB_DEFENSIVE, WB_FLANK, WB_COUNT };
enum { WA_STAND /* there at once */, WA_AIRDROP, WA_COUNT };
typedef struct WmGroup { int id; char name[40]; int side, spawn /* point id */, target /* point id or 0 */, order, behave, arrive;
                         int atStart; /* 1 = exists from the beginning, 0 = only by an action */
                         int nunits; WmUnit units[WM_MAXUNITS]; } WmGroup;
enum { WC_START /* after n seconds */, WC_GROUP_DEAD /* ref = group, -1 = all enemies */, WC_GROUP_BELOW /* ref = group, n = % left */,
       WC_PLAYER_IN /* ref = zone */, WC_ENEMY_IN ,
       WC_PLAYER_HOLDS /* ref = zone, n = seconds */, WC_PLAYER_DEAD /* no units left for n seconds */,
       WC_WAVE_DONE /* n = wave */, WC_TRIGGER /* ref = other trigger fired, n = seconds later */,
       WC_GROUP_IN /* ref = group, n = zone id */, WC_COUNT };
enum { WT_SPAWN /* ref = group */, WT_ORDER /* ref = group, ref2 = point, n = WO_* */, WT_MESSAGE /* text */,
       WT_OBJECTIVE_ADD /* text, ref = zone or 0 */, WT_OBJECTIVE_DONE /* ref = trigger id whose OBJECTIVE_ADD it was */,
       WT_OBJECTIVE_FAIL, WT_POINTS /* n reinforcement points */, WT_TA_POINTS /* n */, WT_STRIKE , WT_TIMER /* countdown n seconds shown on screen */,
       WT_CAMERA /* ref = point */, WT_WIN, WT_LOSE, WT_COUNT };
typedef struct WmAction { int kind, ref, ref2, n; char text[200]; } WmAction;
typedef struct WmTrigger { int id; char name[40]; int cond, ref, n, repeat /* 0 = once */; int nact; WmAction act[WM_MAXACT]; } WmTrigger;
/* survival settings */
#define WK_INFANTRY 1
#define WK_VEHICLES 2
#define WK_TANKS    4
#define WK_AIR      8
#define WK_ARTILLERY 16
#define WX_PREVIEW  1       /* in the pause: what comes next and from where */
#define WX_BOSS     2       /* every fifth wave brings elite units */
enum { WM_STORY, WM_SURVIVAL };
typedef struct WmMission {
    int mode;                               /* WM_* */
    char name[64], author[40], text[400];   /* UTF-8 */
    char map[32];                           /* folder, e.g. "seattle2" */
    int team;                               /* engine ids: 1 US, 2 NATO, 3 USSR */
    int difficulty;                         /* 0..2 */
    int ap, apPerMin, ta;
    int allUnits, allTa;                    /* full choice in the menus (Cheat_Override) */
    /* WM_SURVIVAL */
    int waves;                              /* 0 = endless */
    int strength;                           /* 1..5 size of the first wave */
    int growth;                             /* % more per wave */
    int pause;                              /* seconds between waves */
    int kinds;                              /* WK_* */
    int holdZone;                           /* point id that must not be lost, 0 = only survive */
    int extras;                             /* WX_*, 0 = as before 2.3 */
    int seed;                               /* 0 = other waves in every game, else always the same ones */
    int npts; WmPoint pts[WM_MAXPTS];
    int ngroups; WmGroup groups[WM_MAXGROUPS];
    int ntrig; WmTrigger trig[WM_MAXTRIG];
} WmMission;
typedef struct WmUnitType { const char *key; const wchar_t *name[2]; int team /* engine ids: 1 US, 2 NATO, 3 USSR */; int kind /* WK_* */; int cost; } WmUnitType;

void Wm_Default(WmMission *m, const char *map, int mode);       /* empty valid mission */
int  Wm_Dir(wchar_t *out, int cap);                             /* <Documents>\World in Conflict\WicFix\Missions */
int  Wm_List(wchar_t (*names)[64], int max);                    /* *.wfm in that folder, without extension */
int  Wm_Load(WmMission *m, const wchar_t *name, const wchar_t **err);
int  Wm_Save(const WmMission *m, const wchar_t *name, const wchar_t **err);
int  Wm_Delete(const wchar_t *name);
int  Wm_Check(const WmMission *m, wchar_t *why, int cap);       /* 1 = playable; else the first problem in the menu language */
int  Wm_Play(const WmMission *m, const wchar_t **err);          /* starts map + script */
int  Wm_PlayAt(const WmMission *m, int sec, const wchar_t **err);
int  Wm_Playing(void);                                          /* 1 = a custom mission runs */
void Wm_Stop(void);
void Wm_Frame(void);                                            /* input hook, every frame: HUD text, results */
const WmUnitType *Wm_UnitTypes(int *n);
const WmUnitType *Wm_UnitType(const char *key);
void Survival_Install(void);                                    /* adds PG_SURVIVAL */
void Survival_Mission(WmMission *m);                            /* the game the survival page is set to */
int  Survival_Challenge(WmMission *m);                          /* the challenge of a friend that was pasted there, 0 = none */
void Editor_Install(void);                                      /* adds PG_EDITOR (editor.c) */
void Editor_Frame(void);
