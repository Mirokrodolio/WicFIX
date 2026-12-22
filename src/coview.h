/* the lobby as front.c sees it */
#pragma once
#include <windows.h>
enum { LV_OFF, LV_HOST, LV_SEARCH, LV_MATE };
enum { LS_LOBBY, LS_LOADING, LS_OPEN, LS_FILM };         /* what the host does */
#define LV_MISSIONS 24
typedef struct CoFound {
    wchar_t name[24], mission[64];                       /* mission "" = unknown */
    char ip[16], folder[32];
    int full, same;                                      /* same = the same version of WicFix */
} CoFound;
typedef struct CoView {
    int have;                                            /* 0 = not possible with this version of the game */
    int mode, state;                                     /* LV_*, LS_* */
    int linked;                                          /* the other one is there */
    int ready;                                           /* of the partner (on both sides) */
    int away;
    int failed;
    int inMenu;                                          /* the game shows its main menu */
    wchar_t me[24], other[24];
    wchar_t err[160];                                    /* "" = everything fine */
    wchar_t typed[64];                                   /* address or invitation as it was typed last */
    char mine[40], ip[16];                               /* own addresses; partner: address of the host */
    /* the mission */
    int nmaps, map;                                      /* campaign: number of missions, chosen one 0 */
    const char *folder[LV_MISSIONS];
    const wchar_t *name[LV_MISSIONS];
    BYTE soviet[LV_MISSIONS], won[LV_MISSIONS];
    int nwon;
    wchar_t special[64], specialSub[96];
    int kind, side;                                      /* 0 campaign, 1 survival, 2 own mission */
    char mapFolder[32];                                  /* map of whatever will be played */
    /* rules (partner: those of the host) */
    int diff, anywhere, orders, brief, films, own, canSame, tanks;
    int cheat; DWORD pick;                               /* 0 none, 1 all, 2 those in pick */
    int ncheats;                                         /* how many the partner may use */
    int role;                                            /* own branch 0..3: armour, infantry, support, air */
    CoFound found[8];
    int nfound;
} CoView;
void Lobby_View(CoView *v);
enum { LA_OPEN, LA_SEARCH /* v 1 on, 0 off */, LA_JOIN /* the typed text */, LA_FOUND /* v = place in found[] */, LA_CLOSE, LA_MAP, LA_DIFF,
       LA_ANYWHERE, LA_ORDERS, LA_BRIEF, LA_OWN, LA_TANKS, LA_CHEAT, LA_START, LA_READY /* v 0/1 */, LA_BRANCH, LA_AGAIN, LA_CAMPAIGN /* drop the special mission */, LA_FILMS };
void Lobby_Do(int what, int v);
enum { LT_NAME, LT_JOIN };
void Lobby_Text(int what, const wchar_t *t);             /* LT_JOIN: address, invitation code or answer code */
const wchar_t *Lobby_RoleName(int role);
int  Lobby_IsRule(int id, const wchar_t *head);          /* row of the page "Koop": 1 = belongs into the list of rules */
const wchar_t *Lobby_DiffName(int diff);
