/* screen to world and back */
#pragma once
#include <windows.h>
int  World_Install(void);
int  World_Ready(void);                                         /* 1 = mission with camera and map loaded */
int  World_OnWater(float x, float z);                           /* 1 = water there and no bridge */
int  World_ToScreen(const float w[3], float *x, float *y);      /* 0 = behind the camera / no mission */
int  World_FromScreen(int x, int y, float w[3]);                /* ground point under the pixel; 0 = none (sky, outside) */
int  World_Ground(float x, float z, float *y);                  /* terrain height */
int  World_MapRect(float *x0, float *z0, float *x1, float *z1); /* playable area */
int  World_Camera(float pos[3], float dir[3]);
int  World_LookAt(const float w[3]);                            /* moves the player's camera to look at that point */
