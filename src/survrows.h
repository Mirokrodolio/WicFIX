/* survival rows for front.c */
#pragma once
/* row ids: never renumber (wicfix.ini keys of favourites) */
enum { SR_MAP = 1, SR_SIDE, SR_DIFF, SR_BEST, SR_PRESET, SR_WAVES, SR_STRENGTH, SR_GROWTH, SR_PAUSE, SR_KIND0 /* .. +4 */,
       SR_GOAL = SR_KIND0 + 5, SR_AP, SR_FULL, SR_START, SR_QUIT, SR_STATE, SR_TA,
       SR_PREVIEW, SR_BOSS, SR_BESTDUO, SR_LAST, SR_COPY, SR_PASTE, SR_CHAL, SR_CHALSTART, SR_CHALDROP, SR_DUO };
int Survival_Best(int map, int *secs);      /* waves of the best game on that map */
