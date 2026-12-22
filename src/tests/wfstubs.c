/* stand-ins for wicfix.c (settings_int.h) so that framedump can link the real settings.c */
#include <windows.h>
#include "../settings_int.h"
static int s_v[WL_COUNT] = { 0, 0, 1, 0, 1, 0, WBR_WAIT, 5 };
int Wf_Get(int o) { return s_v[o]; }
int Wf_Can(int o) { (void)o; return 1; }
void Wf_Set(int o, int v) { s_v[o] = v; }
const char *Wf_Version(void) { return "2.1.0"; }
void Wf_Counts(int *ok, int *skipped) { *ok = 40; *skipped = 0; }
const char *Wf_LogDir(void) { return "Q:\\none\\"; }
int Wf_LogFallback(char *o, int cap) { (void)cap; o[0] = 0; return 0; }
int Wf_IniWritable(void) { return 1; }
int Wf_IsOldLog(const char *n, const char *p) { (void)n; (void)p; return 0; }
