/* interface for the cheat modules (mod_*.c) */
#pragma once
#include "wicfix.h"

/* shared game addresses */
#define G_GAME        0x00E30D70   /* EXG_Game* (local server: SP and MP host) */
#define G_PLAYER      0x00E30B00   /* EXP_Player* local human */
#define G_GAMEHANDLER 0x00E30B04   /* EXCO_IGame* */
#define G_UNITS       0x00E30D74   /* EXG_UnitContainer*, unit = [c+0x74+id*4], id < 0x200 */
#define G_PLAYERINFO  0x00E30D78   /* player records, id*0x274: +4 type (0 human), +0x234 team */
#define G_TEAMS       0x00E30D80   /* WICO_Team* {int teamId[2]} */
#define G_NOW         0x00E17CE4   /* float MI_Time::ourCurrentTime */

#define RD(a)  (*(volatile DWORD *)(DWORD)(a))
#define RDI(a) (*(volatile int *)(DWORD)(a))
#define RDF(a) (*(volatile float *)(DWORD)(a))
#define RDB(a) (*(volatile BYTE *)(DWORD)(a))
#define RDW(a) (*(volatile WORD *)(DWORD)(a))

/* provided by cheats.c */
extern BYTE g_cheatActive;
DWORD Cheat_SpGame(void);
DWORD Cheat_Player(void);           /* local EXP_Player* if Cheat_SpGame() != 0, else 0 */
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what);
/* short on-screen message */
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...);

/* co-op: cheats of the partner (cocheat.c) */
__declspec(selectany) DWORD g_mateP = 0;    /* host: his IPlayer, 0 = no cheats for a partner */
__declspec(selectany) BYTE g_viewOn = 0;    /* the camera cheats may work */
int Partner_Heal(DWORD game, DWORD p);                              /* mod_units.c: number of units, < 0 = not possible */
void Partner_Vet(DWORD game, DWORD p);
void Partner_Damage(int oneHit, int factor, int taken);             /* mod_damage.c, positions of the choices */
void Partner_Boost(DWORD game, DWORD p, int range, int view, int rof, int speed);   /* mod_unitboost.c */
void Partner_BoostOff(void);
void Partner_LocalSpeed(DWORD p, int speed);
void Partner_Ta(int on);                                            /* mod_ta.c */

/* one menu entry */
enum { CK_TOGGLE, CK_CHOICE, CK_ACTION };
enum { CG_POINTS, CG_UNITS, CG_COMBAT, CG_ENEMY, CG_GAME, CG_NONE };
/* CheatItem.flags */
#define CF_CONFIRM   0x01
#define CF_MPOK      0x02
#define CF_CLOSEMENU 0x04   /* CK_ACTION: the menu closes before action() runs */

typedef struct CheatItem {
    const char *iniKey;               /* wicfix.ini [Cheats] key (English, ASCII) */
    const wchar_t *label[2];          /* menu label { English, German */
    int group;                        /* CG_POINTS, CG_UNITS, CG_COMBAT or CG_GAME */
    int kind;                         /* CK_TOGGLE (0/1), CK_CHOICE (index), CK_ACTION (button) */
    const wchar_t *const (*choices)[2];   /* CK_CHOICE: value names { English, German } */
    int nChoices;
    int (*install)(void);             /* returns 1 if the item works */
    void (*set)(int value);           /* optional */
    void (*tick)(DWORD game, DWORD p);    /* optional */
    void (*action)(DWORD game, DWORD p);  /* CK_ACTION */
    void (*reset)(void);              /* optional */
    /* optional, added in 1.8 (leave out = 0) */
    DWORD flags;                      /* CF_* */
    const char *keyIni;
    BYTE keyDef;                      /* its default DIK code */
    const wchar_t *shortLbl[2];       /* status-line name { English, German } */
} CheatItem;
#define LBL(it)    ((it)->label[g_de])           /* label in the menu language */
#define CHO(it, v) ((it)->choices[v][g_de])      /* name of choice v in the menu language */

int ModDamage_Items(const CheatItem **items);    /* mod_damage.c : one-hit kills, damage multiplier */
int ModUnits_Items(const CheatItem **items);     /* mod_units.c : heal/repair all, max veterancy */
int ModLimits_Items(const CheatItem **items);    /* mod_limits.c : no unit limits when ordering */
int ModSupport_Items(const CheatItem **items);   /* mod_support.c : all tactical aid unlocked */
int ModCamera_Items(const CheatItem **items);    /* mod_camera.c : camera zoom range, free camera */
int ModUnitBoost_Items(const CheatItem **items); /* mod_unitboost.c */
int ModVision_Items(const CheatItem **items);    /* mod_vision.c : reveal map, light */
DWORD ModVision_Lights(void);                    /* mod_vision.c */
int ModTa_Items(const CheatItem **items);        /* mod_ta.c : instant tactical aid */
int ModSave_Items(const CheatItem **items);      /* mod_save.c : quicksave / quickload */
int ModSave_HideOverlay(void);                   /* mod_save.c: 1 while a quicksave takes its thumbnail */
