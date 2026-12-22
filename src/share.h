/* missions as a text code */
#pragma once
#include <windows.h>
enum { SH_OK, SH_NOCODE /* no code in the text */, SH_BROKEN /* cut off or changed */, SH_NEWER /* made by a newer WicFix */,
       SH_NOMEM };
#define SH_MAXTEXT (128 * 1024)     /* biggest mission text a code may hold */
#define SH_DISCORD 2000             /* letters that fit into one message there */
int Share_Encode(const char *txt, int len, char **code);        /* length of *code (free() it), 0 = not possible */
int Share_Decode(const wchar_t *text, char **txt, int *len);    /* SH_*; finds the code inside other words; free(*txt) */
int Share_Pack(const char *tag, const BYTE *data, int n, char *out, int cap);          /* length, 0 = does not fit */
int Share_Unpack(const char *tag, const wchar_t *text, BYTE *out, int n);              /* SH_*; finds it inside other words; exactly n bytes */
int      Clip_Set(const char *ascii);                           /* main thread; 0 = another program holds the clipboard */
wchar_t *Clip_Get(void);                                        /* free() it; NULL = no text there */
int      Folder_Open(const wchar_t *dir, const wchar_t *file);
