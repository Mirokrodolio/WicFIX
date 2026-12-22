/* free text in the game's HUD */
#pragma once
#include <windows.h>
int  Gt_Install(void);                                  /* byte checks + 6 call patches; 0 = not available */
int  Gt_Message(const wchar_t *text, const wchar_t *speaker, const char *portrait, const char *sound, float secs, int id);
/* One line in the event feed */
int  Gt_Notice(const wchar_t *text, const char *icon);
/* Gives the objective key `name` a text */
int  Gt_Objective(const char *name, const wchar_t *title, const wchar_t *longText);
void Gt_Clear(void);                                    /* forget the texts (mission over) */
