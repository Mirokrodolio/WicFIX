/* shared by wicfix.c and settings.c */
#pragma once
#include <windows.h>

enum { WL_MAXFPS,      /* frames per second, 0 = no limit */
       WL_SHOWFPS, WL_ALTENTER /* 1 = blocked */, WL_ALTTAB /* 1 = ignored */, WL_LOG, WL_MEMLOG,
       WL_BRIEF,       /* WB_* below */
       WL_KEEPLOGS,    /* used at the next start */
       WL_COUNT };
enum { WBR_WAIT, WBR_ORIGINAL, WBR_ATONCE };      /* after the briefing */

int  Wf_Get(int opt);
int  Wf_Can(int opt);                             /* 0 = the code bytes do not match: the row is greyed out */
void Wf_Set(int opt, int v);                      /* applies it now; does not write the ini */

const char *Wf_Version(void);                     /* "2.1.0" */
void Wf_Counts(int *ok, int *skipped);            /* patches applied / skipped */
const char *Wf_LogDir(void);                      /* folder of wicfix.log with trailing backslash */
int  Wf_LogFallback(char *out, int cap);          /* log folder when the game folder is not writable; 0 = none */
int  Wf_IniWritable(void);                        /* 0 = the last Cfg_Set* could not write wicfix.ini */

#define WF_OLDLOGS   "WicFix-Logs"                /* folder for old logs, next to wicfix.log */
#define WF_OLDLOGS_W L"WicFix-Logs"
#define WF_OLDLOGS_1 "WicFix-Protokolle"          /* its name up to 2.3.3 */
int  Wf_IsOldLog(const char *name, const char *prefix);
