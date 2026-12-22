/* settings pages */
#pragma once
#include <windows.h>
void Settings_Install(void);            /* pages, live hooks */
void Settings_Frame(int inMission);     /* every frame from the input hook (main menu too) */
void Settings_MissionStarted(void);     /* SP mission (also custom) */
int  Cfg_GetInt(const char *key, int def);
void Cfg_SetInt(const char *key, int v);
void Cfg_SetStr(const char *key, const char *v);
