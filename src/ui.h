/* interface between menu and renderer */
#pragma once
#include <windows.h>

/* navigation */
enum { UIS_FAV, UIS_CHEATS, UIS_MISSIONS, UIS_WICFIX, UIS_COUNT };          /* sections of the left column */
enum { PG_FAV, PG_REINF, PG_UNITS, PG_TA, PG_COMBAT, PG_VIEW, PG_GAME,      /* cheats.c */
       PG_SURVIVAL, PG_EDITOR, PG_COOP,                                     /* survival.c, editor.c, coop.c */
       PG_GFX, PG_ENGINE, PG_LOG,                                           /* settings.c */
       PG_MENU,                                                             /* cheats.c */
       PG_INFO,                                                             /* settings.c */
       PG_COUNT };
enum { IC_NONE, IC_STAR, IC_CHUTE, IC_TANK, IC_TARGET, IC_BURST, IC_EYE, IC_CLOCK, IC_SHIELD /* survival */,
       IC_PENCIL /* editor */, IC_MONITOR /* graphics */, IC_CHIP, IC_DOC, IC_SLIDERS, IC_INFO, IC_CLOSE,
       IC_FLAG, IC_SPAWN, IC_PIN, IC_PATH /* world markers */,
       IC_CURSOR, IC_MAN, IC_TRUCK, IC_HELI, IC_GUN, IC_ZONE, IC_MSG, IC_CUP, IC_ATTACK, IC_WAVES, IC_PLUS, IC_MINUS, IC_PLAY,
       IC_UNDO, IC_CHECK, IC_SKULL /* editor on the map */, IC_COUNT };

/* rows */
enum { UR_HEAD,      /* group heading */
       UR_TOGGLE,    /* switch AN/AUS: URF_ON */
       UR_CHOICE,    /* < value >: pos of n */
       UR_SLIDER,
       UR_ACTION,    /* button, value = its caption */
       UR_KEY,       /* key binding, value = key name */
       UR_INFO,
       UR_LINK,      /* opens a sub page of the same page */
       UR_TEXT,      /* text field, value = text */
       UR_NOTE };    /* plain paragraph over the full width */
#define URF_ON          0x0001   /* switch is on / value differs from normal (highlight) */
#define URF_NA          0x0002
#define URF_NEW         0x0004   /* small "NEU" chip */
#define URF_RESTART     0x0008   /* tag "ab nächstem Start" */
#define URF_NEXTMISSION 0x0010   /* tag "ab nächster Mission" */
#define URF_FAVABLE     0x0020   /* shows a star */
#define URF_FAV         0x0040   /* star filled */
#define URF_CAPTURE     0x0080   /* UR_KEY / UR_TEXT: input goes to this row */
#define URF_DANGER      0x0100   /* action that deletes something / risk colour */
#define URF_ARMED       0x0200   /* CF_CONFIRM style action */
#define URF_DELETABLE   0x0400   /* UR_LINK list entry: shows a small x (UO_DELETE) */
typedef struct UiRow {
    int id;
    int kind;              /* UR_* */
    DWORD flags;           /* URF_* */
    wchar_t label[72];
    wchar_t value[64];
    wchar_t key[16];       /* hotkey chip ("" = none) */
    int pos, n;            /* UR_CHOICE / UR_SLIDER */
    float bar;             /* UR_INFO: 0..1, < 0 = none */
    wchar_t desc[200];     /* info strip: what it does */
    wchar_t risk[120];     /* info strip: warning (orange), "" = none */
} UiRow;
#define UI_MAXROWS 96

enum { UO_SET,      /* v = new toggle value / position */
       UO_STEP,
       UO_RUN,      /* button / link pressed */
       UO_KEY,      /* v = DirectInput code captured for a UR_KEY row */
       UO_TEXT,     /* text entered for a UR_TEXT row */
       UO_DELETE }; /* small x of a URF_DELETABLE row */

typedef struct UiPage {
    int id, section, icon;                  /* PG_*, UIS_*, IC_* */
    const wchar_t *name[2];                 /* { English, German } */
    int (*rows)(UiRow *out, int max);
    void (*act)(int id, int op, int v);
    int (*back)(void);                      /* optional: leave the sub page */
    const wchar_t *(*crumb)(void);
    int (*badge)(void);                     /* optional: number shown in the navigation */
} UiPage;

/* cheats.c */
void Menu_AddPage(const UiPage *pg);        /* at install time; pg stays referenced */
void Menu_Open(int page);
void Menu_Close(void);
int  Menu_IsOpen(void);
int  Menu_PageRows(int page, UiRow *out);        /* the rows of any page as they are now */
void Menu_PageAct(int page, int id, int op, int v);
void Menu_SetInput(const wchar_t *text);    /* what Menu_InputText() returns next */
enum { MW_NOWHERE, MW_MAIN /* the main menu of the game itself */, MW_SUB /* one of its sub menus */, MW_MISSION };
int  Menu_Where(void);
const wchar_t *Menu_KeyName(void);          /* the key that opens the menu, "ENDE" */
const wchar_t *Menu_InputText(void);        /* for UO_TEXT */
void Menu_SetDirty(void);                   /* a setting that needs a restart changed */
void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...);
void Cheat_Override(const char *iniKey, int value);
void Cheat_OverrideClear(void);
int  Cheat_AnyUsed(void);
void Menu_Pick(const wchar_t *prompt, int (*pick)(int x, int y, int cancelled));
int  Menu_Picking(void);
enum { UM_ICON, UM_LINE, UM_RING };
#define UMS_ARROW 1
#define UMS_DASH  2                         /* UM_LINE: broken line */
#define UMS_FILL  4                         /* UM_RING: the area is tinted */
#define UMS_FLAT  8
typedef struct UiMark {
    int kind;                               /* UM_* */
    int icon;                               /* IC_*, UM_ICON only */
    float x, y, x2, y2;                     /* overlay pixels; UM_LINE: both ends; UM_RING: see pts */
    float pts[24][2]; int npts;             /* UM_RING: projected circle, drawn as closed line */
    DWORD col;                              /* 0xAARRGGBB */
    int sel;                                /* selected: bigger / brighter */
    int style;                              /* UMS_* */
    wchar_t text[32];
    wchar_t sub[40];                        /* grey, behind the text */
} UiMark;
#define UI_MAXMARKS 176
void Menu_SetMarks(int (*marks)(UiMark *out, int max));   /* NULL = none */
void Menu_SetHud(const wchar_t *line1, const wchar_t *line2, float bar /* 0..1, < 0 = none */);
void Menu_ShowFps(int on);                  /* small frame rate in the top right corner */

enum { WI_FILL, WI_GRAD /* style = WG_* */, WI_BOX /* outline, 1 px */, WI_TEXT , WI_ICON /* style = WZ_*, x,y = middle */, WI_DISC /* style 1 = big; x,y = middle */,
       WI_RING, WI_HIT /* nothing to see */, WI_CLIP /* for all items behind it; w = 0: none */,
       WI_IMAGE ,
       WI_SKIN ,
       WI_RAMP };
enum { WP_STRETCH, WP_COVER /* fills the area, keeps the shape */, WP_FIT };
#define WS_FRAMEONLY 1   /* WI_SKIN, style: without the middle */
enum { WR_RIGHT, WR_LEFT, WR_DOWN, WR_UP };
#define WT_SHADOW 1      /* WI_TEXT, icon: dark shadow, for text on a picture */
enum { WF_TITLE, WF_ROW, WF_INFO, WF_VAL, WF_TXT, WF_KEY, WF_SMALL, WF_CHIP,               /* 29 20 19 18 17 16 15 13 px */
       WF_HEAD, WF_BIG, WF_SUB };                                                          /* 40 72 23 px: full screen pages */
enum { WG_TITLE, WG_SEL, WG_BTN, WG_BTN_HOT, WG_BAR, WG_ARMED, WG_GO, WG_GO_HOT, WG_GREY,
       WG_RUST, WG_RUST_HOT, WG_HEAD, WG_STILL, WG_STILL_HOT, WG_ON, WG_RED, WG_GREEN, WG_GOLD };   /* the look of the game */
enum { WZ_NAV, WZ_MARK, WZ_SEL, WZ_BIG };                                                  /* 22 19 25 36 px */
#define WSH_PANEL (-1)
#define WSH_GAME  (-2)   /* stays the game's (minimap) */
typedef struct WsItem {
    BYTE kind, style, icon;
    signed char align;                      /* -1 left, 0 centre, 1 right */
    float x, y, w, h;
    DWORD col;
    int hit;
    int txt;                                /* WI_TEXT: place in text[]; WI_IMAGE, WI_SKIN: number */
    float fx, fy;                           /* WP_COVER: 0..1, 0.5 = middle */
} WsItem;
#define WS_MAXITEMS 1000
#define WS_MAXTEXT  24000
typedef struct WsFrame {
    float vw, vh;                           /* in: size of the screen in units */
    int hot;                                /* in: hit number under the mouse */
    int world;
    float now;                              /* in: seconds, for things that move or fade */
    int back;                               /* out: 1 = stays visible behind the menu panel */
    int toastY;                             /* out: where a message may appear, 0 = the usual place */
    int n, ntext;
    WsItem it[WS_MAXITEMS];
    wchar_t text[WS_MAXTEXT];
} WsFrame;
#define WSS_TYPING 1
#define WSS_ESC    2                        /* state(): Esc has something to do here */
enum { WSK_ESC, WSK_ENTER, WSK_BACK, WSK_DEL, WSK_UNDO, WSK_SAVE, WSK_PASTE, WSK_CHAR /* ch */ };
typedef struct UiWs {
    void (*build)(WsFrame *w);                              /* render hook: no game functions, no files */
    int  (*press)(int hit, int right, int x, int y);        /* x,y: overlay pixels */
    void (*drag)(int x, int y, int end);                    /* end 1 = released there, -1 = broken off */
    void (*hover)(int hit, int x, int y);                   /* every frame; x < 0: no mouse */
    void (*wheel)(int hit, int notches);                    /* + = away from you; only over our widgets */
    int  (*state)(void);                                    /* WSS_* */
    void (*key)(int k, wchar_t ch);                         /* WSK_* */
} UiWs;
int  Menu_WsOpen(const UiWs *ws);           /* 0 = the menu has no mouse: not possible */
void Menu_WsClose(void);
int  Menu_WsIsOpen(void);
/* real pixels per unit of the workspace */
static __inline float Ws_Unit(int W, int H)
{
    float u = (float)H / 1080.0f, v = (float)W / 1500.0f;
    u = (float)(int)((u < v ? u : v) * 256.0f) / 256.0f;
    return u < 0.4f ? 0.4f : u;
}
float Ui_TextW(int font, const wchar_t *s); /* overlay.c: width in draft pixels (WF_*) */

/* what overlay.c draws */
#define UNF_ACTIVE 1
#define UNF_HOT    2
#define UNF_NA     4
typedef struct { int page, section, icon, badge; DWORD flags; wchar_t name[32]; } UiNav;
typedef struct { int id; DWORD flags; wchar_t text[40]; wchar_t key[16]; } UiBtn;   /* quick bar; flags UNF_* (ACTIVE = on) */
typedef struct UiFrame {
    int open;                               /* 1 = draw the panel */
    float scale, opacity;                   /* 0.8..1.3, 0.6..1.0 */
    float fx, fy;                           /* panel place 0..1 of the free space, < 0 = default */
    int dock;
    wchar_t title[40], sub[64];
    int nstat; struct { wchar_t label[20], value[40]; } stat[5];
    wchar_t notice[96];                     /* right end of the status strip, orange */
    const wchar_t *section[UIS_COUNT];      /* headings of the navigation, NULL = no heading */
    int nnav; UiNav nav[PG_COUNT + 2];
    wchar_t crumb[96];
    int nrows; UiRow rows[UI_MAXROWS];
    int sel;                                /* index into rows, -1 = none */
    int hotRow, hotPart;                    /* row index / UP_* under the mouse, -1 = none */
    int nbtn; UiBtn btn[5];
    wchar_t help[160];                      /* small key help line, may be "" */
    wchar_t toast[160]; int toastWarn;      /* "" = none; also while the panel is closed */
    wchar_t status[160];
    wchar_t pick[160];                      /* point picking: hint strip, "" = not picking */
    wchar_t hud1[64], hud2[96]; float hudBar;
    int nmarks; UiMark marks[UI_MAXMARKS];
    wchar_t fps[16];                        /* top right corner, "" = none */
    wchar_t cover[2][96];
    WsFrame ws;                             /* ws.n = 0: no workspace */
} UiFrame;
const UiFrame *Menu_Frame(void);
int Menu_TakeScrollRows(void);

/* overlay.c: hit test against the last drawn frame */
enum { UZ_NONE, UZ_PANEL, UZ_TITLE, UZ_CLOSE, UZ_NAV, UZ_BACK, UZ_ROW, UZ_BTN, UZ_SCROLL };
enum { UP_BODY, UP_STAR, UP_LEFT, UP_RIGHT, UP_TRACK, UP_BUTTON, UP_KEY, UP_DELETE };
typedef struct { int zone; int id; /* UZ_NAV page, UZ_ROW row index, UZ_BTN button id */ int part; float frac; /* 0..1 in a track / scroll bar */ } UiHit;
void Ui_Hit(int x, int y, UiHit *h);
float Ui_TrackFrac(int rowIndex, int x);    /* 0..1 along the slider of that row, clamped */
void Ui_EnsureVisible(int rowIndex);        /* scroll so that the row is shown (keyboard navigation) */
void Ui_ScrollTo(float frac);               /* drag of the scroll bar */
float Ui_ScrollFrac(int y);
BOOL Ov_ScreenSize(int *W, int *H);         /* back buffer size of the last frame */
