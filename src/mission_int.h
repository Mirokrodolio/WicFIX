/* shared by mission.c, survival.c and editor.c */
#pragma once
#include "mission.h"

/* Default places of a map (mission.c, k_places) */
typedef struct WmPlace {
    const char *map;
    int west;
    int start[2];
    int hold[3];
    int nspawn;
    int spawn[4][2];
} WmPlace;
const WmPlace *Wm_Place(const char *map);                       /* NULL = unknown map */

typedef struct WmStatus {
    int playing;            /* loading or running */
    int phase;              /* 0 loading, 1 running, 2 won, 3 lost */
    int wave, waves, done;  /* done = waves beaten */
    int left;               /* enemies still to beat in this wave */
    int cheats;
    int secs;
    int seed;
    int duo;                /* a partner was there */
    int elite;              /* what is left of the elite units, in percent */
} WmStatus;
const WmStatus *Wm_Status(void);
const WmMission *Wm_Current(void);                              /* the mission of the last Wm_Play */

void Survival_Frame(void);                                      /* from Wm_Frame, every frame */
void Survival_Result(const WmMission *m, const WmStatus *st, int won);      /* a counted game is over */

/* for tests/missiontest.c */
int   Wm_FromText(WmMission *m, const char *text, int len, const wchar_t **err);
int   Wm_Lost(void);                    /* parts of the text Wm_FromText */
char *Wm_ToText(const WmMission *m, int *len);                  /* free() it; NULL = no memory */
char *Wm_ToBoot(const WmMission *m, int gt);
char *Wm_ToBootEx(const WmMission *m, int gt, int duo, int at); /* duo = for two players, at = see Wm_PlayAt */
int   Wm_CleanName(const wchar_t *in, wchar_t out[64]);         /* file name without path and extension; 0 = nothing left */
int   Wm_Example(int i, WmMission *m, const wchar_t **title);   /* built-in missions; 0 = there is no i-th */
