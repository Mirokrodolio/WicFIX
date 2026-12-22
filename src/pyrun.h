/* runs source in the game's Python 2.4 */
#pragma once
#include <windows.h>
int  Py_Install(void);                                  /* checks the code bytes of every game function used */
int  Py_Ready(void);                                    /* interpreter initialised and usable now */
/* Executes a block of source in __main__ */
int  Py_Exec(const char *src, const char *what, char *err, int cap);
/* str(<expression>) -> out; returns 1 = ok */
int  Py_EvalStr(const char *expr, char *out, int cap);
int  Py_EvalInt(const char *expr, int def);
int  Py_Module(const char *name, const char *src, char *err, int cap);
int  Py_ModuleLoading(const char *name, const char *src, char *err, int cap);
int  Py_Quote(const char *utf8, int unicode, char *out, int cap);
