/* the real map table for lobbypeer.dll; starting is played there */
#define Map_InMenu Real_Map_InMenu
#define Map_LanPending Real_Map_LanPending
#define Map_HostLan Real_Map_HostLan
#define Map_JoinLan Real_Map_JoinLan
#include "../mapstart.c"
BOOL PatchCall(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
BOOL Cheat_JmpPatch(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
int Py_Exec(const char *src, const char *what, char *err, int cap) { (void)src; (void)what; (void)err; (void)cap; return 0; }
int Py_ModuleLoading(const char *name, const char *src, char *err, int cap) { (void)name; (void)src; (void)err; (void)cap; return 0; }
int Py_Ready(void) { return 0; }
