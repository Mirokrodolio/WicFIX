/* start any map with an own script */
#pragma once
#include <windows.h>
typedef struct MapInfo {
    char folder[32];            /* "seattle2" */
    const wchar_t *name[2];     /* { English, German } place name for the player */
    int spData;                 /* 1 = has single player data (reinforcement lists ...) */
    int startable;              /* 1 = Map_Start works with it */
    float sizeX, sizeZ;         /* metres, 0 = unknown */
} MapInfo;
int  Map_Install(void);                                 /* byte checks + hooks; 0 = not available */
int  Map_Count(void);
const MapInfo *Map_Get(int i);
int  Map_Find(const char *folder);                      /* index or -1 */
int  Map_Start(const char *folder, int difficulty, int team , const char *boot,
               const wchar_t **reason);
int  Map_Area(int i, float area[4]);
int  Map_AiSlots(int i, int ussr);
int  Map_IdleAi(int i);                     /* all 15 places are taken */
int  Map_CampaignSide(int i);
/* Co-op lobby, from the main menu only (input hook) */
#define COOP_PORT 48000
int  Map_HostLan(const char *folder, int difficulty, const wchar_t **reason);
int  Map_JoinLan(const char *ip, const wchar_t **reason);
int  Map_HostOwn(const char *folder, int difficulty, int team, const char *boot, const wchar_t **reason);
int  Map_OwnSide(int i, int team);
int  Map_BootDone(void);                                /* 0 = that game is loading or its boot text has not run yet */
void Map_MateOwn(int map, int team);
extern void (*g_mapPump)(DWORD app);
int  Map_LanPending(void);
int  Map_InMenu(void);                                  /* no game is running or being loaded */
int  Map_IsCustom(void);
int  Map_Current(char *folder, int cap);                /* folder of the running map; 0 = none */
void Map_Leave(void);
void Map_LeaveCoop(void);                               /* host of a co-op mission of the campaign */
void Map_CoopLock(int on);                              /* Esc menu: no saving and no loading (co-op mission) */
void Map_Frame(void);                                   /* called every frame from Input_Update */
