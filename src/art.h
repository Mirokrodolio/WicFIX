/* pictures from the .sdf archives of the game */
#pragma once
#include <windows.h>
int  Art_Picture(const char *path);
int  Art_Mission(const char *folder);                  /* the painting of a map ("ustown4"), 2048 x 1024 */
int  Art_MissionSmall(const char *folder);
int  Art_Overview(const char *folder);                 /* the map from above, 256 x 256 */
int  Art_Skin(const char *prefab);
int  Art_Ready(int no);                                /* 1 = can be drawn, 0 = on its way, -1 = does not exist */
void Art_Size(int no, int *w, int *h);                 /* pixels, also before it is loaded; 0 x 0 = unknown number */
#define ART_LOBBYBG "ui/backgrounds/lobby_bg/lobby_bg.dds"
#define ART_LOGO    "ui/skins/mainmenu_logo_02.tga"
#define ART_FLAG_US "ui/skins/flag_us.tga"
#define ART_FLAG_SU "ui/skins/flag_ussr.tga"
#define ART_WARMAP  "maps/seattle2/prelude/pr_01_map_03.dds"

/* for overlay.c */
#define ART_MAXTEX 128
enum { ART_DXT1, ART_ARGB };
typedef struct { int tex; float x, y, w, h; float l, t, r, b; float fade; } ArtRef;   /* texture, place in it, borders, 0..1 fading in */
typedef struct { int w, h, fmt, levels; const BYTE *px; } ArtPix;                     /* levels one after the other, no padding */
int  Art_Use(int no, ArtRef *r);                       /* asks for it and marks it as in use */
void Art_TexSize(int tex, int *w, int *h);
int  Art_Pixels(int tex, ArtPix *p);                   /* 1 = loaded, waits for its texture */
void Art_Made(int tex, int ok);                        /* the texture exists */
int  Art_Idle(int tex);                                /* 1 = has a texture that nobody has drawn for a while */
void Art_Lost(int tex);
