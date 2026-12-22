/* widgets for the full screen pages */
#pragma once
#include "ui.h"
#include "art.h"
#define WK_WHITE 0xFFFFFFFF
#define WK_TEXT  0xFFDCD9D4
#define WK_GREY  0xFFC8C8C8
#define WK_SOFT  0xFF9C9995
#define WK_LIME  0xFFAEFF00
#define WK_RUST  0xFFF0A27C      /* small headings, links */
#define WK_RED   0xFFFF5A3C      /* enemies, warnings */
#define WK_BLUE  0xFF5CB4FF      /* the player */
#define WK_GOLD  0xFFFFD24A      /* events */
#define WK_LINE  0xFF59575A      /* thin edge of a field */
#define WK_EDGE  0xFFD8D4CE      /* bright edge */
#define WK_PLATE 0xCF070708      /* usual ground of a plate */
#define WK_SOLID 0xF50B0B0C

void Wk_Begin(WsFrame *w);
void Wk_Fade(float a);                                              /* 0..1 for everything that follows; Wk_Begin sets 1 */
WsItem *Wk_It(int kind, float x, float y, float w, float h, DWORD col, int hit);
void Wk_Fill(float x, float y, float w, float h, DWORD col);
void Wk_Box(float x, float y, float w, float h, DWORD col);         /* 1 px edge */
void Wk_Grad(float x, float y, float w, float h, int style, float a);
void Wk_Ramp(float x, float y, float w, float h, int style, DWORD col);   /* WR_* */
void Wk_Hit(float x, float y, float w, float h, int hit);
void Wk_Clip(float x, float y, float w, float h);                   /* w = 0: off */
float Wk_Text(int font, int align, float x, float y, float w, DWORD col, const wchar_t *s);
float Wk_TextS(int font, int align, float x, float y, float w, DWORD col, const wchar_t *s);   /* with a shadow, on pictures */
int  Wk_Para(int font, float x, float y, float w, float lh, int maxLines, DWORD col, const wchar_t *s);
void Wk_Upper(wchar_t *out, int cap, const wchar_t *s);
void Wk_Img(int no, float x, float y, float w, float h, float fx, float fy, DWORD tint);        /* fills the area (WP_COVER) */
void Wk_Fit(int no, float x, float y, float w, float h, DWORD tint);                            /* whole picture, centred */
void Wk_Skin(const char *prefab, float x, float y, float w, float h, DWORD tint);               /* stretched */
void Wk_Icon(const char *prefab, float cx, float cy, float h, DWORD tint);                      /* centred, h high */
void Wk_Plate(float x, float y, float w, float h, DWORD ground);    /* plate with the worn frame */
void Wk_Frame(float x, float y, float w, float h, DWORD tint);      /* only the frame */
void Wk_Rule(float x, float y, float w);                            /* worn horizontal line, 2 px */
float Wk_Glow(int hit);
int  Wk_Hot(int hit);
enum { WB_RUST, WB_MAIN /* the one important button of the page */, WB_STILL, WB_ON /* chosen */, WB_NA /* grey, no hit */, WB_ARMED /* "sure?" */ };
float Wk_Button(float x, float y, float w, float h, int kind, const char *prefab, const wchar_t *text, int hit);
void Wk_Seg(float x, float y, float w, float h, int n, const wchar_t *const *text, int sel, int hit, DWORD na);
float Wk_Key(float x, float y, const wchar_t *name);                /* key cap, y = middle; returns its width */
void Wk_Field(float x, float y, float w, float h, const wchar_t *text, const wchar_t *ghost, int typing, int hit);
void Wk_Scroll(float x, float y, float w, float h, float pos, float part, int hit);   /* pos 0..1, part = share that is visible */
/* explanation at a widget: title, text, hint in rust */
void Wk_Tip(float x, float y, float w, const wchar_t *title, const wchar_t *text, const wchar_t *hint);

enum { WTAB_START, WTAB_COOP, WTAB_SURVIVAL, WTAB_EDITOR, WTAB_SETTINGS, WTAB_COUNT };
#define WKH_TAB   0x7F00         /* + WT_* */
#define WKH_CLOSE 0x7F10
#define WKH_HEAD  0x7F20         /* the bar itself */
#define WK_HEADH  64
void Wk_Head(int tab, const wchar_t *out, const wchar_t *key);
void Wk_Back(int picture, float fx, float fy, DWORD tint);          /* picture over the whole screen */

/* front.c */
void Front_Install(void);
void Front_Open(int tab);
int  Front_IsOpen(void);
void Front_Duo(void);                                                  /* Lobby_SetMission has taken a mission */
int  Front_HeadPress(int hit);                                      /* a press on WKH_*: does it; 0 = none of ours */
void Front_Frame(void);                                             /* every frame from the input hook */
int  Front_Key(void);                                               /* the menu key was pressed: 1 = opened or closed the pages */
/* editor.c: the page behind the tab "Missionseditor" */
void Editor_OpenTab(void);
