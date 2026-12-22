/* shared declarations */
#pragma once
#include <windows.h>

/* wicfix.c */
extern char g_dir[MAX_PATH];
extern char g_ini[MAX_PATH];
extern int g_de;
extern int g_noLaa;
#define TR(en, de) (g_de ? (de) : (en))
void Log(const char *fmt, ...);
BOOL WriteMem(void *dst, const void *src, SIZE_T n);
BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what);
BOOL PatchJmp(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what);
BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what);

void Cheats_Install(void);
void __stdcall Ov_Hook9(void *renderer, void *device);   /* before IDirect3DDevice9::EndScene */
void __stdcall Ov_Hook10(void *renderer, void *screen);  /* before IDXGISwapChain::Present */

/* overlay.c: place of the menu panel in overlay pixels */
BOOL Ov_MenuRect(RECT *panel, int *W, int *H);   /* FALSE if nothing was drawn for 1 s */
