/* Stand-ins for the parts of WicFix 2.0 that cheats.c calls */
#pragma once
static int t_custom, t_started, t_frames[4];   /* Map_IsCustom */
static char t_map[32], t_cfg[128];             /* running map; last Cfg_SetStr as "key=value" */
static const MapInfo t_mapInfo = { "seattle2", { L"Seattle harbor", L"Hafen von Seattle" }, 1, 1, 1500.0f, 1500.0f };
#ifndef REAL_SETTINGS   /* framedump.c links the real settings.c */
void Settings_Install(void) { }
void Settings_Frame(int inMission) { (void)inMission; t_frames[1]++; }
void Settings_MissionStarted(void) { t_started++; }
#endif
int Cfg_GetInt(const char *key, int def) { return (int)GetPrivateProfileIntA("WicFix", key, def, g_ini); }
void Cfg_SetInt(const char *key, int v) { _snprintf(t_cfg, sizeof(t_cfg) - 1, "%s=%d", key, v); }
void Cfg_SetStr(const char *key, const char *v)
{
    _snprintf(t_cfg, sizeof(t_cfg) - 1, "%s=%s", key, v);
    WritePrivateProfileStringA("WicFix", key, v, g_ini);
}
int Py_Install(void) { return 1; }
int Gt_Install(void) { return 1; }
static int t_front;                            /* the full screen pages (front.c) are open */
int Front_Key(void) { return t_front; }
void Front_Frame(void) { }
int World_Install(void) { return 1; }
int Map_Install(void) { return 1; }
#ifndef REAL_MISSIONS
int Map_Find(const char *folder) { return lstrcmpA(folder, t_mapInfo.folder) ? -1 : 0; }
const MapInfo *Map_Get(int i) { return i == 0 ? &t_mapInfo : NULL; }
#endif
int Map_IsCustom(void) { return t_custom; }
int Map_Current(char *folder, int cap) { lstrcpynA(folder, t_map, cap); return t_map[0] != 0; }
void Map_Frame(void) { t_frames[0]++; }
static int t_mate;
static DWORD t_allow;
static int t_localSpeed;
int Mate_Playing(void) { return t_mate; }
void Partner_LocalSpeed(DWORD p, int speed) { if (p) t_localSpeed = speed; }
#ifndef REAL_MISSIONS   /* share.c */
static const wchar_t *t_clip;
wchar_t *Clip_Get(void) { return t_clip ? _wcsdup(t_clip) : NULL; }
#endif
#ifndef REAL_COOP       /* framedump.c links coopshot.c */
DWORD Lobby_Allowed(void) { return t_allow; }
static int t_sp;
int Same_MateOn(void) { return 1; }
void Sp_Enter(void) { t_sp++; }
void Sp_Leave(void) { t_sp--; }
static int t_coop, t_coopTicks;
int Coop_Install(int tickOk) { (void)tickOk; return 1; }
int Coop_Running(void) { return t_coop; }
void Coop_Frame(int mainMenu) { (void)mainMenu; }
void Coop_Tick(DWORD game, DWORD p) { (void)game; (void)p; t_coopTicks++; }
static const wchar_t *t_line;
const wchar_t *Lobby_Line(void) { return t_line; }
static const wchar_t *t_cover;
const wchar_t *Lobby_Cover(void) { return t_cover; }
#endif
#ifndef REAL_MISSIONS   /* framedump.c links the real mission.c, survival.c, editor.c */
void Wm_Frame(void) { t_frames[2]++; }
void Survival_Install(void) { }
#ifndef OWN_EDITOR
void Editor_Install(void) { }
#endif
void Editor_Frame(void) { t_frames[3]++; }
#endif
