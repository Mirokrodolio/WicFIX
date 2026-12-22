/* co-op interface */
#pragma once
#include <windows.h>
struct WmMission;
#define CR_ANYWHERE 1
#define CR_SAME 2
typedef struct CoopRules { int anywhere, orders, tanks, own, brief; } CoopRules;
typedef struct CoopInfo {
    int same;                               /* rule "like the host" possible */
    int have, on;                           /* hooks are in */
    int loading, running, lobby, hold;      /* the co-op mission hosted here */
    int waiting;
    int map, free;                          /* index in the map table, free places */
    int mates, ready, setUp;                /* partners seen */
    wchar_t name[32];
} CoopInfo;
/* coop.c, host */
int  Coop_Install(int tickOk);              /* byte checks + hooks + menu page */
int  Coop_Running(void);                    /* the mission hosted now is a co-op mission */
void Coop_Frame(int mainMenu);              /* every frame from Input_Update */
void Coop_Tick(DWORD game, DWORD p);        /* server tick while the mission runs */
int  Coop_Mates(void);                      /* human partners in the mission now */
int  Coop_MatePlayers(DWORD *ip, int max);  /* the ones who get the story, as IPlayer* */
void Coop_Info(CoopInfo *ci);
void Coop_SetHost(int on);
void Coop_Give(int tanks, int points);
void Coop_LobbySession(const CoopRules *r);
void Coop_OwnSession(const CoopRules *r);
int  Coop_Own(void);                        /* such a one is being loaded or runs here */
int  Coop_MateOwner(void);
void Coop_LobbyCancel(void);
void Coop_StartAlone(void);
const wchar_t *Coop_Line(void);
/* costory.c */
int  Story_Install(void);
void Story_Begin(void);
void Story_End(void);
void Story_Command(DWORD ip, const char *cmd);
void Story_Now(DWORD ip, const char *cmd);  /* leaves at once */
void Story_Replay(DWORD ip);
void Story_Part(DWORD ip, int part, int state);
void Story_Speed(void);                     /* host, every server tick: slow motion of a scene */   /* display of one partner: 1 orders, 2 aids */
void Sp_Enter(void);                        /* partner: single player for a moment */
void Sp_Leave(void);
void Mate_Expect(const char *folder, int side /* engine id 1..3 */, DWORD role, int rules, const wchar_t *name);   /* the lobby is about to join */
void Mate_Cancel(void);
void Mate_ExpectOwn(int team );
int  Mate_OnInit(DWORD ret, const char *path);
int  Mate_Running(void);
void Mate_Frame(int mainMenu);
const wchar_t *Mate_Line(void);
int  Count_Install(void);
void Count_Mate(int slot);
void Count_Ready(int slot);
void Count_Off(void);
void Count_Pause(int on);
const char *Count_Script(const char *folder);
/* coend.c: end of a mission, both sides */
int  End_Install(void);
void End_Begin(int host);                   /* a mission is being loaded, 1 = as host of a co-op mission */
void End_Frame(int mainMenu);
int  End_Mate(void);                        /* partner: the mission has come to its end */
void End_Again(void);
void End_Medals(DWORD bits);                /* partner: which medals the host's game has given */
/* cobrief.c: the briefing for both, before the mission */
int  Brief_Install(void);
int  Brief_Open(void);                      /* 1 = on the screen */
void Brief_Close(void);
int  Brief_Showing(void);
void Brief_Frame(int mate);
void Brief_Reset(void);
int  Brief_Clear(void);
void Brief_HisDone(int on);                 /* host: the partner has clicked */
const wchar_t *Brief_Line(int host);
void Brief_Order(DWORD no);                 /* partner: "wf!brief <number>", 0 = the mission starts */
void Brief_Wait(int hostDone);              /* partner: "wf!wait <0|1>" */
DWORD Brief_Answer(void);
/* cofilm.c: films run together */
int  Film_Install(void);
void Film_Tick(void);                       /* host, every server tick */
void Film_Sample(const char *c);            /* partner: where the host's film is */
void Film_MateFrame(void);
void Film_MateEnd(void);
/* comovie.c: the films the campaign shows before a mission */
int  Movie_Install(void);
int  Movie_Count(const char *folder);        /* how many belong before this mission */
int  Movie_Play(const char *folder);         /* from the main menu */
int  Movie_Running(void);
/* cosame.c */
int  Same_Install(void);                    /* 0 = not available: then everybody has his own branch */
void Same_Begin(int on);                    /* host: a mission begins, with or without this rule */
void Same_NewMate(int slot);
void Same_Part(DWORD part, DWORD state);
void Same_Tick(DWORD p, int slot, DWORD gp, DWORD ip, int cutscene);
void Same_Mate(int on);                     /* partner */
int  Same_Command(const char *c);
void Same_MateFrame(void);
int  Same_MateOn(void);
/* cocheat.c, host: cheats of the partner */
enum { MC_FREE, MC_DROP, MC_GOD, MC_TAKEN, MC_HEAL, MC_VET, MC_RANGE, MC_VIEW, MC_RATE, MC_SPEED, MC_POINTS, MC_AIDNOW, MC_NOCD, MC_DAMAGE,
       MC_ONEHIT, MC_MAP, MC_ZOOM, MC_CAMERA, MC_COUNT };   /* order of the menu; MC_HEAL counts the presses */
void CoCheat_Tick(DWORD game, DWORD p, DWORD gp, DWORD ip);
void CoCheat_Off(void);
int  CoCheat_On(int k);
/* cheats.c */
const char *Cheat_McId(int k);              /* stable name, for ini and log */
int  Cheat_McLabel(int k, wchar_t *out, int cap);
int  Cheat_McMax(int k);                    /* number of values, 0 = not available in this game */
int  Cheat_TaValue(void);
void Partner_Core(int god, int drop, int noCooldown);
void Cheat_MateWant(BYTE *v);
int  Mate_Playing(void);
DWORD Lobby_Allowed(void);                  /* colobby.c, partner: bits the host allows */
int  Lobby_PartnerCheats(BYTE *v);          /* host: what the partner wants and may; 0 = nobody there */
/* mission.c: survival and own missions for two */
int  Wm_HostLan(const struct WmMission *m, const wchar_t **why);   /* host: Map_HostOwn with the script for two */
void Wm_MateBegin(DWORD ip);
void Wm_MateRestart(void);
int  Wm_MateCommand(const char *c);
void Wm_MateEnd(void);
/* colobby.c */
void Lobby_Install(int have);
void Lobby_Frame(int mainMenu);
void Lobby_Ended(int won);
int  Lobby_Next(int mission);
void Lobby_Go(int what);                    /* host, last screen */
const wchar_t *Lobby_Line(void);            /* any of the three lines, for the overlay */
/* What the host starts */
int  Lobby_SetMission(const struct WmMission *m, const wchar_t **why);
int  Lobby_MateBriefed(DWORD no);
int  Coop_Cover(void);
int  Mate_Cover(void);
const wchar_t *Lobby_Cover(void);           /* on the way from one mission to the next */
/* the menus of the host for cosame.c */
int  Units_AllOn(void);                     /* mod_limits.c, host */
int  Units_NoLimit(void);
int  Units_MateReady(void);                 /* partner */
void Units_MateSet(DWORD p, int all, int anew);
void Units_MateTick(DWORD p);
void Units_MateEnd(void);
int  Aids_MateReady(void);                  /* mod_support.c, partner */
int  Aids_MateSet(DWORD p, const DWORD *hash, const int *cat, int n);
void Aids_MateEnd(void);
int  Cheat_MateFree(int slot, int on);      /* cheats.c, host: orders of this partner cost nothing */
void Cheat_MateToldFree(int on);
int  Cheat_FreeOrders(void);                /* cheats.c, host: "free reinforcements" */
int  Cheat_AidPoints(void);                 /* "tactical aid points at n", -1 = off */
/* mod_limits.c */
int  Dz_CoopInstall(void);
void Dz_Coop(int on);                       /* the partner may drop anywhere */
