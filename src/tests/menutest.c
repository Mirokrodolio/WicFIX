/* Test harness for the WicFix 2.0 menu (cheats.c, interface ui.h) outside the game */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
static DWORD t_now = 100000;
static BYTE t_key[256], t_btn[3], t_caps;
static POINT t_cur = { 5, 5 };
static SHORT T_Async(int vk);
#define ASYNCKEY(vk) T_Async(vk)
#define GetTickCount() t_now
#define GetForegroundWindow() ((HWND)RD(G_HWND))
#define IsIconic(h) 0
#define IsChild(a, b) 1
#define GetCursorPos(p) (*(p) = t_cur, 1)
#define ScreenToClient(h, p) 1
#define MapWindowPoints(a, b, p, n) ((void)0)
static int t_sw = 1920, t_sh = 1080;
#define GetClientRect(h, r) (SetRect(r, 0, 0, t_sw, t_sh), 1)
#define GetSystemMetrics(i) ((i) == SM_SWAPBUTTON ? t_swap : 4)
#define GetKeyState(vk) ((vk) == VK_CAPITAL ? t_caps : 0)
static int t_swap;
#include "../cheats.c"

char g_dir[MAX_PATH], g_ini[MAX_PATH];
int g_de, g_noLaa;
static char s_log[1 << 17];
static int s_verbose;

void Log(const char *fmt, ...)
{
    char line[512];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(line, sizeof(line) - 1, fmt, a);
    line[sizeof(line) - 1] = 0;
    va_end(a);
    if (s_verbose || strstr(line, "exception"))
        printf("  log: %s\n", line);
    if (strlen(s_log) + strlen(line) + 2 < sizeof(s_log)) {
        strcat(s_log, line);
        strcat(s_log, "\n");
    }
}
BOOL WriteMem(void *dst, const void *src, SIZE_T n) { (void)dst; (void)src; (void)n; return TRUE; }
BOOL PatchCode(DWORD va, const BYTE *expect, SIZE_T n, const BYTE *repl, SIZE_T m, const char *what) { return memcmp((void *)va, expect, n) == 0; }
BOOL PatchJmp(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return TRUE; }
BOOL PatchCall(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return TRUE; }
void __stdcall Ov_Hook9(void *r, void *d) { (void)r; (void)d; }
void __stdcall Ov_Hook10(void *r, void *s) { (void)r; (void)s; }
int ModSave_HideOverlay(void) { return 0; }
#ifndef REAL_MISSIONS
#define OWN_EDITOR
#endif
#include "partstubs.h"

/* fake renderer: panel 1200 x 900 on 1920 x 1080 */
#define PW 1200
#define PH 900
#define RX 250
#define VIS 20
static UiFrame t_f;
static int t_drawn, t_top, t_want = -1, t_ensured, t_scrollTo = -1;
static int t_px, t_py;

static void Draw(void)
{
    const UiFrame *f = Menu_Frame();
    int max;
    t_drawn = f != NULL;
    if (!f) {
        memset(&t_f, 0, sizeof(t_f));
        return;
    }
    t_f = *f;
    if (!f->open)
        return;
    t_px = f->fx < 0 ? 360 : (int)(f->fx * (1920 - PW) + 0.5f);
    t_py = f->fy < 0 ? 90 : (int)(f->fy * (1080 - PH) + 0.5f);
    t_top += Menu_TakeScrollRows();
    if (t_want >= 0) {
        t_ensured = t_want;
        if (t_want < t_top)
            t_top = t_want;
        if (t_want >= t_top + VIS)
            t_top = t_want - VIS + 1;
        t_want = -1;
    }
    max = f->nrows > VIS ? f->nrows - VIS : 0;
    if (t_top > max)
        t_top = max;
    if (t_top < 0)
        t_top = 0;
}

BOOL Ov_ScreenSize(int *w, int *h) { *w = t_sw; *h = t_sh; return TRUE; }
BOOL Ov_MenuRect(RECT *p, int *w, int *h)
{
    if (!t_f.open)
        return FALSE;
    if (p)
        SetRect(p, t_px, t_py, t_px + PW, t_py + PH);
    if (w)
        *w = 1920;
    if (h)
        *h = 1080;
    return TRUE;
}
static int t_scaled;
float Ui_TrackFrac(int row, int x)
{
    float s = t_scaled ? t_f.scale : 1.0f, f = (float)(x - t_px - RX - 720 * s) / (160.0f * s);
    (void)row;
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}
float Ui_ScrollFrac(int y) { float f = (y - t_py - 100) / 600.0f; return f < 0 ? 0 : f > 1 ? 1 : f; }
void Ui_EnsureVisible(int row) { t_want = row; }
void Ui_ScrollTo(float frac) { t_scrollTo = (int)(frac * 100.0f + 0.5f); }
void Ui_Hit(int x, int y, UiHit *h)
{
    int i;
    memset(h, 0, sizeof(*h));
    h->id = h->part = -1;
    x -= t_px;
    y -= t_py;
    if (!t_f.open || x < 0 || y < 0 || x >= PW || y >= PH)
        return;
    h->zone = UZ_PANEL;
    if (y < 50) {
        h->zone = x >= PW - 50 ? UZ_CLOSE : UZ_TITLE;
    } else if (y >= PH - 60) {
        i = x / 200;
        if (i < t_f.nbtn) {
            h->zone = UZ_BTN;
            h->id = t_f.btn[i].id;
        }
    } else if (x < 240 && y >= 100) {
        i = (y - 100) / 40;
        if (i < t_f.nnav) {
            h->zone = UZ_NAV;
            h->id = t_f.nav[i].page;
        }
    } else if (x >= 1180) {
        h->zone = UZ_SCROLL;
        h->frac = Ui_ScrollFrac(y + t_py);
    } else if (y >= 70 && y < 100 && t_f.crumb[0] && x >= RX) {
        h->zone = UZ_BACK;
    } else if (y >= 100 && y < 100 + VIS * 30 && x >= RX && (i = t_top + (y - 100) / 30) < t_f.nrows && t_f.rows[i].id >= 0) {
        const UiRow *r = &t_f.rows[i];
        x -= RX;
        h->zone = UZ_ROW;
        h->id = i;
        h->part = UP_BODY;
        if (x >= 20 && x < 40 && (r->flags & URF_FAVABLE))
            h->part = UP_STAR;
        else if (x >= 905 && x < 925 && (r->flags & URF_DELETABLE))
            h->part = UP_DELETE;
        else if (r->kind == UR_CHOICE || r->kind == UR_SLIDER)
            h->part = x >= 700 && x < 720 ? UP_LEFT : x >= 720 && x < 880 ? UP_TRACK : x >= 880 && x < 900 ? UP_RIGHT : UP_BODY;
    }
}

/* copy of the module items (mod_*.c, in Cheats_Install's module order) */
static int s_actions;
static void FakeAction(DWORD game, DWORD p) { s_actions++; }
static const wchar_t *const f_factor[][2] = { { L"1x (normal)", L"1x (normal)" }, { L"2x", L"2x" }, { L"3x", L"3x" },
                                              { L"5x", L"5x" }, { L"10x", L"10x" } };
static const wchar_t *const f_taken[][2] = { { L"normal", L"normal" }, { L"1/2", L"1/2" }, { L"1/4", L"1/4" }, { L"1/10", L"1/10" } };
static const wchar_t *const f_cam[][2] = { { L"normal", L"normal" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" }, { L"3x", L"3x" },
                                           { L"5x", L"5x" } };
static const wchar_t *const f_boost[][2] = { { L"normal", L"normal" }, { L"1.25x", L"1,25x" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" } };
static const wchar_t *const f_rof[][2] = { { L"normal", L"normal" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" }, { L"3x", L"3x" } };
static const wchar_t *const f_slow[][2] = { { L"normal", L"normal" }, { L"0.75x", L"0,75x" }, { L"0.5x", L"0,5x" }, { L"0.25x", L"0,25x" } };
static const wchar_t *const f_rep[][2] = { { L"off", L"aus" }, { L"slow", L"langsam" }, { L"normal", L"normal" }, { L"fast", L"schnell" } };
static const wchar_t *const f_ally[][2] = { { L"normal", L"normal" }, { L"half", L"halb" }, { L"none", L"keiner" } };
static const wchar_t *const f_light[][2] = { { L"as in the mission", L"wie in der Mission" }, { L"clear", L"klar" }, { L"gloomy", L"düster" },
                                             { L"night", L"Nacht" }, { L"after the bomb", L"nach der Bombe" } };
static const wchar_t *const f_auto[][2] = { { L"off", L"aus" }, { L"5 min", L"5 min" }, { L"10 min", L"10 min" }, { L"15 min", L"15 min" } };
static DWORD t_lights = ~0u;
DWORD ModVision_Lights(void) { return t_lights; }
static int s_autoTicks;
static void Auto_Tick(DWORD g, DWORD p) { (void)g; (void)p; s_autoTicks++; }
#define NOFN NULL, NULL, NULL, NULL, NULL
static const CheatItem f_items[] = {
    /* units */
    { NULL, { L"Heal/repair all own units", L"Alle eigenen Einheiten heilen/reparieren" }, CG_UNITS, CK_ACTION, NULL, 0,
      NULL, NULL, NULL, FakeAction, NULL, CF_MPOK, "HealKey", 0 },
    { "SelfRepair", { L"Own units repair themselves", L"Eigene Einheiten reparieren sich selbst" }, CG_UNITS, CK_CHOICE, f_rep, 4,
      NOFN, CF_MPOK, NULL, 0, { L"Self-repair %s", L"Selbstreparatur %s" } },
    { "MaxVeterancy", { L"Own units: highest veterancy", L"Eigene Einheiten: höchste Erfahrungsstufe" }, CG_UNITS, CK_TOGGLE, NULL, 0,
      NOFN, CF_MPOK },
    /* limits */
    { "NoUnitLimits", { L"No unit limits", L"Keine Einheiten-Limits" }, CG_UNITS, CK_TOGGLE, NULL, 0, NOFN },
    { "AllUnits", { L"All unit types (like MP)", L"Alle Einheiten (wie MP)" }, CG_UNITS, CK_TOGGLE, NULL, 0, NOFN },
    { "DropZoneAnywhere", { L"Drop zone anywhere", L"Absetzzone überall" }, CG_UNITS, CK_TOGGLE, NULL, 0, NOFN },
    /* damage */
    { "OneHitKills", { L"Enemies die from one hit", L"Gegner sterben mit einem Treffer" }, CG_COMBAT, CK_TOGGLE, NULL, 0, NOFN, CF_MPOK },
    { "DamageMultiplier", { L"Damage of own units", L"Schaden eigener Einheiten" }, CG_COMBAT, CK_CHOICE, f_factor, 5, NOFN, CF_MPOK },
    { "DamageTaken", { L"Own units take less damage", L"Eigene Einheiten nehmen weniger Schaden" }, CG_UNITS, CK_CHOICE, f_taken, 4,
      NOFN, CF_MPOK, NULL, 0, { L"Damage taken %s", L"Erlittener Schaden %s" } },
    { "AllyProtection", { L"Damage to allied units", L"Schaden an Verbündeten" }, CG_COMBAT, CK_CHOICE, f_ally, 3,
      NOFN, CF_MPOK, NULL, 0, { L"Damage to allies %s", L"Verbündeten-Schaden %s" } },
    { "EnemyDamage", { L"Enemies hit harder", L"Gegner treffen härter" }, CG_ENEMY, CK_CHOICE, f_boost, 4,
      NOFN, CF_MPOK, NULL, 0, { L"Enemy damage %s", L"Gegner-Schaden %s" } },
    /* support */
    { "AllTacticalAid", { L"Unlock all tactical aid (TA)", L"Alle Hilfs-Waffen (TA) freischalten" }, CG_COMBAT, CK_TOGGLE, NULL, 0, NOFN },
    { "TacticalAidTabs", { L"Tactical aid menu: all tabs (like MP)", L"Hilfs-Waffen-Menü: alle Reiter (wie MP)" }, CG_COMBAT, CK_TOGGLE,
      NULL, 0, NOFN },
    { "TacticalAidMenuAlways", { L"Tactical aid menu always available", L"Hilfs-Waffen-Menü immer verfügbar" }, CG_COMBAT, CK_TOGGLE,
      NULL, 0, NOFN },
    { "ReinforcementMenuAlways", { L"Reinforcement menu always available", L"Verstärkungsmenü immer verfügbar" }, CG_UNITS, CK_TOGGLE,
      NULL, 0, NOFN },
    /* camera */
    { "CameraZoom", { L"Camera zoom (further out)", L"Kamera-Zoom (weiter raus)" }, CG_GAME, CK_CHOICE, f_cam, 5, NOFN, CF_MPOK },
    { "FreeCamera", { L"Free camera (photo mode)", L"Freie Kamera (Fotomodus)" }, CG_GAME, CK_TOGGLE, NULL, 0, NOFN, CF_MPOK, NULL, 0,
      { L"Free camera", L"Freie Kamera" } },
    /* unit boost */
    { "UnitRange", { L"Own units: weapon range", L"Eigene Einheiten: Waffenreichweite" }, CG_UNITS, CK_CHOICE, f_boost, 4, NOFN,
      CF_MPOK, NULL, 0, { L"Range %s", L"Reichweite %s" } },
    { "UnitViewRange", { L"Own units: view range", L"Eigene Einheiten: Sichtweite" }, CG_UNITS, CK_CHOICE, f_boost, 4, NOFN,
      CF_MPOK, NULL, 0, { L"View %s", L"Sicht %s" } },
    { "UnitFireRate", { L"Own units: fire rate", L"Eigene Einheiten: Feuerrate" }, CG_UNITS, CK_CHOICE, f_rof, 4, NOFN,
      CF_MPOK, NULL, 0, { L"Fire rate %s", L"Feuerrate %s" } },
    { "UnitSpeed", { L"Own units: speed", L"Eigene Einheiten: Geschwindigkeit" }, CG_UNITS, CK_CHOICE, f_boost, 4, NOFN,
      CF_MPOK, NULL, 0, { L"Unit speed %s", L"Einheitentempo %s" } },
    { "EnemySpeed", { L"Enemies slower", L"Gegner langsamer" }, CG_ENEMY, CK_CHOICE, f_slow, 4, NOFN,
      CF_MPOK, NULL, 0, { L"Enemies %s", L"Gegner %s" } },
    { "EnemyViewRange", { L"Enemies see farther", L"Gegner sehen weiter" }, CG_ENEMY, CK_CHOICE, f_boost, 3, NOFN,
      CF_MPOK, NULL, 0, { L"Enemy view %s", L"Gegner-Sicht %s" } },
    { NULL, { L"Freeze enemies (can block missions!)", L"Gegner einfrieren (Mission kann hängen!)" }, CG_ENEMY, CK_TOGGLE, NULL, 0,
      NOFN, CF_MPOK, NULL, 0, { L"Enemies frozen", L"Gegner eingefroren" } },
    /* vision */
    { "RevealMap", { L"Reveal map (show all units)", L"Karte aufdecken (alle Einheiten zeigen)" }, CG_GAME, CK_TOGGLE, NULL, 0,
      NOFN, CF_MPOK, NULL, 0, { L"Map revealed", L"Karte offen" } },
    { "MissionLight", { L"Light of the map", L"Licht der Karte" }, CG_GAME, CK_CHOICE, f_light, 5,
      NOFN, CF_MPOK, NULL, 0, { L"Light: %s", L"Licht: %s" } },
    /* instant TA */
    { "InstantTacticalAid", { L"Tactical aid hits instantly", L"Hilfswaffen schlagen sofort ein" }, CG_COMBAT, CK_TOGGLE, NULL, 0,
      NOFN, CF_MPOK, NULL, 0, { L"Instant TA", L"TA sofort" } },
    /* save */
    { NULL, { L"Quicksave", L"Schnellspeichern" }, CG_GAME, CK_ACTION, NULL, 0, NULL, NULL, NULL, FakeAction, NULL,
      CF_CLOSEMENU, "QuickSaveKey", 0x57 },
    { NULL, { L"Quickload", L"Schnellladen" }, CG_GAME, CK_ACTION, NULL, 0, NULL, NULL, NULL, FakeAction, NULL,
      CF_CONFIRM | CF_CLOSEMENU, "QuickLoadKey", 0x58 },
    { "AutoSave", { L"Save automatically", L"Automatisch speichern" }, CG_GAME, CK_CHOICE, f_auto, 4,
      NULL, NULL, Auto_Tick, NULL, NULL, 0 },
};
#define NFAKE ((int)(sizeof(f_items) / sizeof(f_items[0])))
static const CheatItem f_extra[] = {
    { "XEnemy", { L"Unknown enemy item", L"Unbekannt Gegner" }, CG_ENEMY, CK_TOGGLE, NULL, 0, NOFN, CF_MPOK },
    { "XPoints", { L"Unknown points item", L"Unbekannt Punkte" }, CG_POINTS, CK_TOGGLE, NULL, 0, NOFN, CF_MPOK },
};

static int x_val, x_sets, x_ticks;
static void X_Set(int v) { x_val = v; x_sets++; }
static void X_Tick(DWORD g, DWORD p) { (void)g; (void)p; x_ticks++; }
static const CheatItem x_items[] = {
    { "XSet", { L"Told item", L"Gemeldet" }, CG_GAME, CK_CHOICE, f_boost, 4, NULL, X_Set, X_Tick, NULL, NULL, 0 },
};
int ModUnits_Items(const CheatItem **i) { *i = f_items; return NFAKE; }
static int s_extra = 1;          /* 0 = only the real items (framedump.c) */
int ModLimits_Items(const CheatItem **i) { *i = f_extra; return s_extra ? 2 : 0; }
int ModDamage_Items(const CheatItem **i) { *i = x_items; return s_extra; }
int ModSupport_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModCamera_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModUnitBoost_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModVision_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModTa_Items(const CheatItem **i) { *i = NULL; return 0; }
int ModSave_Items(const CheatItem **i) { *i = NULL; return 0; }

static wchar_t e_name[64] = L"Alt";
static int e_key, e_restart, e_open = -1, e_items = 30, e_deleted = -1, e_picks, e_cancel, e_px, e_py, e_more, e_crash;
static int E_Rows(UiRow *o, int max)
{
    int i, n = 0;
    if (e_crash)
        *(volatile int *)0 = 1;
    if (e_open >= 0) {
        MRow(&o[n++], 100, UR_TEXT, 0, L"Name", e_name, L"");
        MRow(&o[n++], 101, UR_INFO, 0, L"Nummer", L"x", L"");
        return n;
    }
    n += HeadRow(&o[n], L"Kopf");
    MRow(&o[n++], 1, UR_TEXT, URF_FAVABLE, L"Text", e_name, L"");
    MRow(&o[n++], 2, UR_KEY, 0, L"Taste", e_key ? L"x" : L"", L"");
    MRow(&o[n++], 3, UR_TOGGLE, URF_FAVABLE | URF_RESTART | (e_restart ? URF_ON : 0), L"Neustart", L"", L"");
    MRow(&o[n++], 4, UR_ACTION, URF_NA, L"Grau", L"Los", L"Geht hier nicht.");
    for (i = 0; i < e_items && n < max; i++)
        MRow(&o[n++], 10 + i, UR_LINK, URF_DELETABLE, L"Eintrag", L"", L"");
    return n;
}
static int E_Pick(int x, int y, int cancelled)
{
    if (cancelled) {
        e_cancel++;
        return 0;
    }
    e_picks++;
    e_px = x;
    e_py = y;
    return e_more;
}
static void E_Act(int id, int op, int v)
{
    if (op == UO_TEXT)
        lstrcpynW(e_name, Menu_InputText(), 64);
    else if (op == UO_KEY)
        e_key = v;
    else if (id == 3 && op == UO_SET) {
        e_restart = v;
        Menu_SetDirty();
    } else if (op == UO_DELETE) {
        e_deleted = id;
        e_items--;
    } else if (id >= 10 && op == UO_RUN)
        e_open = id - 10;
}
static int E_Back(void) { if (e_open < 0) return 0; e_open = -1; return 1; }
static const wchar_t *E_Crumb(void) { return e_open >= 0 ? e_name : NULL; }
static const UiPage e_page = { PG_EDITOR, UIS_WICFIX, IC_PENCIL, { L"Mission editor", L"Missionseditor" }, E_Rows, E_Act,
                               E_Back, E_Crumb, NULL };
#ifndef REAL_MISSIONS
void Editor_Install(void) { Menu_AddPage(&e_page); }
#endif

/* fake memory (linked at /BASE:0x300000, as lantest.c) */
static BYTE g_space[0xB80000];
static BYTE f_game[0x52600], f_p[0x13000], f_info[0x3000], f_gm[0x20], f_gp[0x200], f_mi[0x100], f_esc[0x200];
static BYTE f_kb[0x120], f_ms[0x120], f_krec[256 * 0x108], f_mrec[3 * 0x108], f_axes[3 * 0x114];
static BYTE f_app[0x1200], f_state[0x20], f_gui[6][0x80], f_text[0x80];
static DWORD f_guis[6];
#define W32(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define B8(a) (*(volatile BYTE *)(DWORD)(a))
#define F32(a) (*(volatile float *)(DWORD)(a))
#define GAME ((DWORD)f_game)
#define P ((DWORD)f_p)
static float t_wheel;
static int g_sawKey[256], g_sawBtn[3];
static float g_sawWheel;

static SHORT T_Async(int vk)
{
    int d;
    if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON)
        return t_btn[vk == VK_LBUTTON ? 0 : vk == VK_RBUTTON ? 1 : 2] ? -32768 : 0;
    if (vk == VK_SHIFT)
        return t_key[0x2A] || t_key[0x36] ? -32768 : 0;
    if (vk == VK_MENU)
        return t_key[0x38] || t_key[0xB8] ? -32768 : 0;
    if (vk == VK_CONTROL)
        return t_key[0x1D] || t_key[0x9D] ? -32768 : 0;
    for (d = 1; d < 256; d++)
        if (t_key[d] && (int)MapVirtualKeyW((d & 0x7F) | ((d & 0x80) ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX) == vk)
            return -32768;
    return 0;
}

static void Frame(void)
{
    int i;
    t_now += 16;
    for (i = 0; i < 256; i++)
        f_krec[i * 0x108 + 0x103] = t_key[i];
    for (i = 0; i < 3; i++)
        f_mrec[i * 0x108 + 0x103] = t_btn[i];
    F32(f_axes + 2 * 0x114 + 0x100) = t_wheel;
    t_wheel = 0.0f;
    Input_Update((DWORD)f_mi);
    for (i = 0; i < 256; i++)
        g_sawKey[i] = f_krec[i * 0x108 + 0x103];
    for (i = 0; i < 3; i++)
        g_sawBtn[i] = f_mrec[i * 0x108 + 0x103];
    g_sawWheel = F32(f_axes + 2 * 0x114 + 0x100);
    Draw();
}
static void Frames(int n) { while (n-- > 0) Frame(); }
static int s_seen;
static void Key(int dik)
{
    t_key[dik] = 1;
    Frame();
    s_seen = g_sawKey[dik];
    Frame();
    s_seen |= g_sawKey[dik];
    t_key[dik] = 0;
    Frames(4);
}
static int s_wm;
static void Down(int b)
{
    s_wm = b == 2 ? 0 : Mouse_WmButton((HWND)RD(G_HWND), b == 0 ? WM_LBUTTONDOWN : WM_RBUTTONDOWN, MAKELPARAM(t_cur.x, t_cur.y));
    t_btn[b] = 1;
    Frame();
    s_seen = g_sawBtn[b];
}
static void Up(int b)
{
    if (b != 2)
        Mouse_WmButton((HWND)RD(G_HWND), b == 0 ? WM_LBUTTONUP : WM_RBUTTONUP, MAKELPARAM(t_cur.x, t_cur.y));
    t_btn[b] = 0;
    Frames(5);
}
static void Move(int x, int y) { t_cur.x = x; t_cur.y = y; Frames(2); }
static void Click(int b, int x, int y) { Move(x, y); Down(b); Frame(); Up(b); }
static int RowOf(const wchar_t *label)
{
    int i;
    for (i = 0; i < t_f.nrows; i++)
        if (!lstrcmpW(t_f.rows[i].label, label))
            return i;
    return -1;
}
static int RowId(int id)
{
    int i;
    for (i = 0; i < t_f.nrows; i++)
        if (t_f.rows[i].id == id)
            return i;
    return -1;
}
static int s_row;
static void ClickRowAt(int b, int row, int dx)
{
    s_row = row;
    Click(b, t_px + RX + dx, t_py + 100 + (row - t_top) * 30 + 15);
}
static void Nav(int page)
{
    int i;
    for (i = 0; i < t_f.nnav && t_f.nav[i].page != page; i++)
        ;
    Click(0, t_px + 50, t_py + 100 + i * 40 + 20);
}
static void Btn(int id)
{
    int i;
    for (i = 0; i < t_f.nbtn && t_f.btn[i].id != id; i++)
        ;
    Click(0, t_px + i * 200 + 50, t_py + PH - 30);
}

/* worlds */
static void Mission(void)
{
    W32(G_GAME, GAME);
    W32(GAME, VT_EXG_GAME);
    B8(GAME + 0xC) = 1;
    W32(G_GAMEHANDLER, GAME + 8);
    W32(GAME + 0x5256C, (DWORD)f_gm);
    W32(f_gm + 0x10, 1);
    W32(G_PLAYER, P);
    W32(P, VT_EXP_PLAYER);
    W32(P + 8, (DWORD)f_info);
    W32(P + 0x11034, (DWORD)f_esc);
    W32(f_info + 0x234, 2);
    W32(G_PLAYERINFO, (DWORD)f_info);
    W32(GAME + 0x1007C, (DWORD)f_gp);
    W32(f_gp, VT_EXG_PLAYER);
    W32(f_gp + 0x1C, P);
    W32(f_state, 0x00CFBF70);   /* EX_PlayState */
    lstrcpyA(t_map, "seattle2");
}
static void NoMission(void)
{
    W32(G_GAME, 0);
    W32(G_PLAYER, 0);
    t_map[0] = 0;
}
static void MainMenu(void)
{
    NoMission();
    W32(f_state, VT_IDLESTATE);
}

static int s_bad, s_n;
static void Res(const char *what, const char *got, const char *exp)
{
    s_n++;
    if (strcmp(got, exp))
        s_bad++;
    printf("RESULT %s: %s (exp %s)\n", what, got, exp);
}
static char s_got[512];
static const char *G(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnprintf(s_got, sizeof(s_got) - 1, fmt, a);
    s_got[sizeof(s_got) - 1] = 0;
    va_end(a);
    return s_got;
}
static const char *U(const wchar_t *w)
{
    static char b[8][400];
    static int k;
    k = (k + 1) & 7;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, b[k], 400, NULL, NULL);
    return b[k];
}
static const char *Ini(const char *sec, const char *key)
{
    static char b[8][400];
    static int k;
    k = (k + 1) & 7;
    GetPrivateProfileStringA(sec, key, "-", b[k], 400, g_ini);
    return b[k];
}
static int Ent(const char *id) { return EntryById(id); }
static int Val(const char *id) { return g_ent[EntryById(id)].value; }
static void Put(DWORD va, const char *hex) { BYTE *p = (BYTE *)va; for (; *hex; hex += 2) { unsigned v; sscanf(hex, "%2x", &v); *p++ = (BYTE)v; } }

static void Setup(void)
{
    int i;
    /* the code bytes Cheats_Install compares */
    Put(0x009FC737, "68602DCF00"); Put(0x00A2D7D5, "A128F0E100"); Put(0x00A3AAB3, "8BD08B4204"); Put(0x00B2E2D3, "8B35600BE300");
    Put(0x0070D686, "E8F5FAFFFF"); Put(0x0070DFD4, "578B5424186AFF"); Put(0x008D730C, "0F88AB000000"); Put(0x008D7355, "014D4483465401");
    Put(0x008D7486, "8B4424142B4424102B4424187824"); Put(0x0071E640, "8B54240453"); Put(0x00751BF7, "F30F104034F30F105030");
    Put(0x007008CA, "F30F59C2F30F11462C"); Put(0x00A003BF, "385F1CD84F20"); Put(FN_GAMEOVER, "558BEC83E4F8");
    W32(G_HWND, 0x1234);
    B8(G_NEWMOUSE) = 1;
    W32(f_mi + 0x90, 2);
    W32(f_mi + 0x10, (DWORD)f_kb);
    W32(f_mi + 0x14, (DWORD)f_ms);
    W32(f_kb + 0x10C, (DWORD)f_krec);
    W32(f_kb + 0x110, 256);
    W32(f_ms + 0x118, 1);
    W32(f_ms + 0x10C, (DWORD)f_mrec);
    W32(f_ms + 0x110, 3);
    W32(f_ms + 0x104, (DWORD)f_axes);
    W32(f_ms + 0x108, 3);
    F32(f_axes + 2 * 0x114 + 0x108) = 0.001f;
    lstrcpyW((wchar_t *)(f_krec + 0xCF * 0x108), L"ENDE");
    lstrcpyW((wchar_t *)(f_krec + 0x19 * 0x108), L"P");
    lstrcpyW((wchar_t *)(f_krec + 0x57 * 0x108), L"F11");
    lstrcpyW((wchar_t *)(f_krec + 0x58 * 0x108), L"F12");
    lstrcpyW((wchar_t *)(f_krec + 0x42 * 0x108), L"F8");
    W32(G_APP, f_app);
    W32(G_APP2, f_app);
    W32(f_app + APP_STATE, f_state);
    W32(f_app + APP_ROOT + 4, 5);
    W32(f_app + APP_ROOT + 0x10, f_guis);
    for (i = 0; i < 5; i++) {
        static const char *const nm[5] = { "Menu_Main", "Menu_Background", "Loading", "OptionsControlsPopup", "Singleplayer_StartNew" };
        W32(f_gui[i], VT_MG_GUI);
        W32(f_gui[i] + 0x5C, Adler(nm[i]));
        f_guis[i] = (DWORD)f_gui[i];
    }
    W32(f_text, VT_TEXTINPUT);
    W32(f_text + 0x14, (DWORD)f_gui[4]);
}

static const char *const k_pgn[PG_COUNT] = { "FAV", "REINF", "UNITS", "TA", "COMBAT", "VIEW", "GAME", "SURVIVAL", "EDITOR", "COOP", "GFX",
                                             "ENGINE", "LOG", "MENU", "INFO" };

static void Dump(void)
{
    int p, i;
    Mission();
    Frames(80);
    Key(0xCF);
    for (p = 0; p < PG_COUNT; p++) {
        if (!g_pages[p])
            continue;
        SetPage(p);
        Draw();
        printf("\n== %s: %s", k_pgn[p], U(t_f.title));
        printf(" / %s   badge %d\n", U(g_pages[p]->name[g_de]), PageBadge(p));
        for (i = 0; i < t_f.nrows; i++) {
            const UiRow *r = &t_f.rows[i];
            if (r->kind == UR_HEAD || r->kind == UR_NOTE)
                printf("%s%s\n", r->kind == UR_HEAD ? "-- " : "   ", U(r->label));
            else
                printf("   [%d] %-45s %-14s %s%s %d/%d\n        %s%s%s\n", r->id, U(r->label), U(r->value), U(r->key),
                       (r->flags & URF_FAV) ? " *" : "", r->pos, r->n, U(r->desc), r->risk[0] ? " !! " : "", U(r->risk));
        }
    }
    printf("\nnav:");
    for (i = 0; i < t_f.nnav; i++)
        printf(" %s", U(t_f.nav[i].name));
    printf("\nbuttons:");
    for (i = 0; i < t_f.nbtn; i++)
        printf(" %s[%s]", U(t_f.btn[i].text), U(t_f.btn[i].key));
    printf("\nstat:");
    for (i = 0; i < t_f.nstat; i++)
        printf(" %s=%s", U(t_f.stat[i].label), U(t_f.stat[i].value));
    printf("\nhelp: %s\n", U(t_f.help));
}

static void ModelTests(void)
{
    int i, p, n, bad = 0, total = 0, sum = 0;
    char s[400];
    for (g_de = 0; g_de < 2; g_de++)
        for (p = PG_FAV; p <= PG_MENU; p++) {
            if (!g_pages[p])
                continue;
            n = PageRows(p, g_tmpRow);
            for (i = 0; i < n; i++) {
                const UiRow *r = &g_tmpRow[i];
                total++;
                if (!r->label[0] || lstrlenW(r->label) >= 71 || lstrlenW(r->desc) >= 199 || lstrlenW(r->risk) >= 119 ||
                    (r->kind != UR_HEAD && r->kind != UR_NOTE && p != PG_EDITOR && g_ent[0].it && !r->desc[0] &&
                     wcsncmp(r->label, L"Un", 2) && wcscmp(r->label, L"Told item") && wcscmp(r->label, L"Gemeldet"))) {
                    printf("  row %d of page %d: '%s' desc '%s'\n", i, p, U(r->label), U(r->desc));
                    bad++;
                }
            }
        }
    g_de = 1;
    for (i = 0; i < NPLACE; i++) {
        int j, hit = 0;
        for (j = 0; j < g_nEnt; j++)
            hit += g_ent[j].pl == &k_place[i];
        if (hit != 1) {
            printf("  k_place row %d (%s) matches %d items\n", i, k_place[i].id, hit);
            bad++;
        }
    }
    Res("texts complete and short enough, every table row has its item", G("%d", bad), "0");
    for (p = PG_REINF; p <= PG_GAME; p++)
        for (i = 0; i < g_nEnt; i++)
            sum += g_ent[i].page == p;
    Res("entries on the cheat pages / all", G("%d %d", sum, g_nEnt), "42 46");
    s[0] = 0;
    for (p = PG_REINF; p <= PG_GAME; p++) {
        n = PageRows(p, g_tmpRow);
        for (i = 0; i < n; i++)
            if (g_tmpRow[i].kind == UR_HEAD) {
                strcat(s, U(g_tmpRow[i].label));
                strcat(s, "|");
            }
    }
    Res("headings in order", s, "Bestellen|Auswahl|Weiteres|Schutz|Werte|Punkte und Wirkung|Auswahl|Eigene Seite|Gegner|Herausforderung|Weiteres|"
        "Karte und Kamera|Ablauf|Spielstand|Weiteres|");
    Res("hotkeys", G("%02X %02X %02X %s %s", g_ent[Ent("TacticalPause")].key, g_ent[Ent("QuickSave")].key,
        g_ent[Ent("QuickLoad")].key, U(g_ent[Ent("QuickSave")].keyName), U(g_keyName)), "19 57 58 DIK 57 Ende");
}

static void MenuTests(void)
{
    int i, a, b;
    Key(0xCF);
    Res("no mission, no main menu: End does nothing, goes to the game", G("%d %d", g_menuOpen, s_seen), "0 1");
    Mission();
    {
        static UiPage own;
        const UiPage *was = g_pages[PG_EDITOR];
        int ctx = g_ctx;
        g_ctx = CTX_MISSION;
        own = e_page;
        own.section = UIS_MISSIONS;
        g_pages[PG_EDITOR] = &own;
        i = PageShown(PG_EDITOR) * 10 + PageShown(PG_COMBAT);
        g_custom = 1;
        a = PageShown(PG_EDITOR);
        g_custom = 0;
        g_ctx = CTX_MAIN;
        b = PageShown(PG_EDITOR);
        g_ctx = ctx;
        g_pages[PG_EDITOR] = was;
        Res("pages for own missions: campaign, own mission, main menu", G("%d %d %d", i, a, b), "1 1 1");
    }
    Frame();
    Res("mission: hint", U(t_f.toast), "WicFix: ENDE öffnet das Menü");
    Res("settings told of the mission, other parts get frames", G("%d %d", t_started, t_frames[0] > 3 && t_frames[0] == t_frames[1] &&
        t_frames[1] == t_frames[2] && t_frames[2] == t_frames[3]), "1 1");
    Key(0xCF);
    Res("End opens, hidden from the game, page favourites", G("%d %d %d %d", g_menuOpen, s_seen, t_f.open, g_page), "1 0 1 0");
    {
        char s[400] = "";
        for (i = 0; i < t_f.nrows; i++)
            if (t_f.rows[i].id >= 0) {
                strcat(s, U(t_f.rows[i].label));
                strcat(s, t_f.rows[i].kind == UR_SLIDER ? "(S)|" : t_f.rows[i].kind == UR_ACTION ? "(A)|" : "|");
            }
        Res("default favourites", s, "Verstärkung kostenlos|Eigene Einheiten unverwundbar|Eigene Einheiten heilen und reparieren(A)|"
            "Hilfspunkte auf 999|Keine Abklingzeiten|Spieltempo(S)|Taktische Pause|Schnellspeichern(A)|");
    }
    Res("first row selected", G("%d", t_f.sel), "0");
    Key(DIK_DOWN);
    Key(DIK_ENTER);
    Res("Down, Enter: Invulnerable on, stub flag, ini, game saw no Enter", G("%d %d %s %d", Val("Invulnerable"), g_godOn,
        Ini("Cheats", "Invulnerable"), s_seen), "1 1 1 0");
    Key(DIK_LEFT);
    Res("Left switches the toggle back", G("%d %s", Val("Invulnerable"), Ini("Cheats", "Invulnerable")), "0 0");
    Key(DIK_UP);
    Key(DIK_UP);
    Res("Up wraps to the last row (the note is skipped)", G("%d %s", t_f.sel, U(t_f.rows[t_f.sel].label)), "7 Schnellspeichern");
    Key(DIK_NEXT);
    Res("Page Down: next page", G("%d", g_page), "1");
    Key(DIK_PRIOR);
    Key(DIK_PRIOR);
    Res("2x Page Up wraps to the last page", G("%d", g_page - PG_MENU), "0");
    t_key[0x2A] = 1;
    Key(DIK_TAB);
    t_key[0x2A] = 0;
    Res("Shift+Tab: back to the editor page", G("%d", g_page), "8");
    Key(DIK_TAB);
    Key(DIK_TAB);
    Res("Tab twice: favourites, row remembered", G("%d %d", g_page, t_f.sel), "0 7");
    t_key[DIK_UP] = 1;
    Frames(40);   /* 640 ms: first press + repeats after 400 ms */
    t_key[DIK_UP] = 0;
    Frames(4);
    Res("held Up repeats", G("%d", t_f.sel < 4), "1");
    Key(DIK_ESC);
    Res("Esc closes, the game sees nothing", G("%d %d", g_menuOpen, s_seen), "0 0");
    Key(DIK_ESC);
    Res("Esc with the menu closed goes to the game", G("%d", s_seen), "1");
    Key(DIK_UP);
    Res("arrow keys with the menu closed go to the game", G("%d", s_seen), "1");

    /* mouse */
    Key(0xCF);
    Nav(PG_UNITS);
    Res("click on a page, hidden from the game (DirectInput, window message)", G("%d %d %d", g_page, s_seen, s_wm), "2 0 1");
    ClickRowAt(0, RowOf(L"Unverwundbar"), 300);
    Res("click on a switch", G("%d %d", Val("Invulnerable"), t_f.sel == s_row), "1 1");
    ClickRowAt(1, RowOf(L"Unverwundbar"), 300);
    Res("right click switches back, still on the page", G("%d %d", Val("Invulnerable"), g_page), "0 2");
    a = RowOf(L"Waffenreichweite");
    ClickRowAt(0, a, 300);
    ClickRowAt(0, a, 890);
    b = Val("UnitRange");
    ClickRowAt(0, a, 710);
    Res("choice: click, right arrow, left arrow", G("%d %d", b, Val("UnitRange")), "2 1");
    ClickRowAt(1, a, 300);
    ClickRowAt(1, a, 300);
    Res("choice: right click twice wraps back", G("%d", Val("UnitRange")), "3");
    ClickRowAt(0, a, 890);
    Res("choice: right arrow stops at the end", G("%d", Val("UnitRange")), "3");
    Key(DIK_RIGHT);
    Key(DIK_ENTER);
    Res("choice: key Right stops, Enter wraps", G("%d", Val("UnitRange")), "0");
    Move(t_px + RX + 300, t_py + 100 + RowOf(L"Feuerrate") * 30 + 10);
    Res("hover selects", U(t_f.rows[t_f.sel].label), "Feuerrate");
    Key(DIK_DOWN);
    Res("the keys still move with a still mouse", U(t_f.rows[t_f.sel].label), "Geschwindigkeit");
    ClickRowAt(0, RowOf(L"Alle heilen und reparieren"), 800);
    Res("action runs once, menu stays open", G("%d %d", s_actions, g_menuOpen), "1 1");
    Click(0, 20, 20);
    Res("click beside the panel goes to the game", G("%d %d %d", s_seen, s_wm, g_menuOpen), "1 0 1");
    Move(20, 20);
    t_wheel = 0.12f;
    Frame();
    Res("wheel beside the panel stays with the game", G("%.2f", g_sawWheel), "0.12");

    Nav(PG_GAME);
    a = RowOf(L"Spieltempo");
    Res("game speed is a slider at 1x", G("%d %d %d %s", t_f.rows[a].kind == UR_SLIDER, t_f.rows[a].pos, t_f.rows[a].n,
        U(t_f.rows[a].value)), "1 3 8 1x");
    Move(t_px + RX + 878, t_py + 100 + a * 30 + 15);
    Down(0);
    Frame();
    b = Val("GameSpeed");
    Move(t_px + RX + 722, 1000);
    Res("slider: press at the right end, drag to the left end", G("%d %d %.2f %s", b, Val("GameSpeed"), g_speedEff,
        Ini("Cheats", "GameSpeed")), "7 0 0.10 0.10");
    Up(0);
    Move(t_px + RX + 800, t_py + 100 + a * 30 + 15);
    Res("slider: released, no more dragging", G("%d %d", Val("GameSpeed"), g_drag), "0 0");
    t_wheel = 0.12f;
    Frame();
    Res("wheel over the slider: one step, hidden from the game", G("%d %.2f", Val("GameSpeed"), g_sawWheel), "1 0.00");
    ClickRowAt(1, a, 300);
    ClickRowAt(1, a, 300);
    Res("slider: right click steps back, no wrap", G("%d", Val("GameSpeed")), "0");
    Btn(BT_OFF);
    Res("all cheats off", G("%d %d %s", Val("GameSpeed"), ActiveCount(), U(t_f.toast)), "3 0 Alle Cheats aus (1)");
    Btn(BT_PAUSE);
    Res("pause button", G("%d %.1f %d", Val("TacticalPause"), g_speedEff, (t_f.btn[0].flags & UNF_ACTIVE) != 0), "1 0.0 1");
    Btn(BT_PAUSE);
    ClickRowAt(0, RowOf(L"Mission gewinnen"), 800);
    Res("win mission asks first", G("%s %d %d", U(t_f.rows[s_row].value), (t_f.rows[s_row].flags & URF_ARMED) != 0,
        RDI(f_gm + 0x10)), "Sicher? 1 1");
    Key(DIK_UP);
    Key(DIK_DOWN);
    Res("another row selected: it forgets the first press", G("%d", (t_f.rows[RowOf(L"Mission gewinnen")].flags & URF_ARMED) != 0), "0");
    a = s_actions;
    Btn(BT_SAVE);
    Res("save button: runs, menu closes (CF_CLOSEMENU)", G("%d %d", s_actions - a, g_menuOpen), "1 0");

    /* stars, favourites list */
    Key(0xCF);
    Nav(PG_TA);
    ClickRowAt(0, RowOf(L"Schlagen sofort ein"), 30);
    Nav(PG_EDITOR);
    ClickRowAt(0, RowId(3), 30);
    ClickRowAt(0, RowId(1), 30);
    Nav(PG_UNITS);
    ClickRowAt(0, RowOf(L"Unverwundbar"), 30);
    Res("stars saved", Ini("Menu", "Favorites"),
        "FreeReinforcements,Heal,TacticalAidPoints,NoCooldowns,GameSpeed,TacticalPause,QuickSave,InstantTacticalAid,Editor.3,Editor.1");
    Nav(PG_FAV);
    a = RowOf(L"Neustart");
    ClickRowAt(0, a, 300);
    Res("a favourite of another page: forwarded, tag kept", G("%d %d", e_restart, (t_f.rows[a].flags & (URF_RESTART | URF_ON)) ==
        (URF_RESTART | URF_ON)), "1 1");
    Res("restart notice", U(t_f.notice), "1 Änderung wirkt nach einem Neustart");
    Nav(PG_EDITOR);
    ClickRowAt(0, RowId(3), 300);
    Res("set back on its own page: notice gone", G("%d [%s]", e_restart, U(t_f.notice)), "0 []");
    Nav(PG_FAV);
    Move(t_px + RX + 300, t_py + 100 + RowOf(L"Neustart") * 30 + 10);
    t_key[0x2A] = 1;
    Key(DIK_ENTER);
    t_key[0x2A] = 0;
    Frames(3);
    Res("Shift+Enter removes the favourite", G("%d %d", RowOf(L"Neustart"), e_restart), "-1 0");

    Nav(PG_EDITOR);
    ClickRowAt(0, RowId(1), 300);
    Res("text row waits", G("%d %s", (t_f.rows[s_row].flags & URF_CAPTURE) != 0, U(t_f.rows[s_row].value)), "1 Alt");
    for (i = 0; i < 3; i++)
        Key(DIK_BACK);
    t_key[0x2A] = 1;
    Key(0x1A);
    t_key[0x2A] = 0;
    Key(0x30);          /* b */
    a = s_seen;
    Key(0x27);          /* oe */
    Key(0x39);
    Key(0x19);
    Key(0x0C);          /* sz */
    t_key[0xB8] = 1;
    Key(0x10);          /* AltGr+Q = @ */
    t_key[0xB8] = 0;
    Key(0x4F);
    if (HIWORD((DWORD)GetKeyboardLayout(0)) == 0x0407)
        Res("typed (German layout)", U(t_f.rows[s_row].value), "Übö pß@");
    else
        printf("RESULT typed (layout %08lX, for reading): %s\n", (DWORD)GetKeyboardLayout(0), U(t_f.rows[s_row].value));
    Res("typed: length, the game saw nothing, pause untouched", G("%d %d %d", lstrlenW(t_f.rows[s_row].value) >= 5, a, Val("TacticalPause")),
        "1 0 0");
    Key(DIK_ESC);
    Res("Esc: old text, menu stays", G("%s %d", U(e_name), g_menuOpen), "Alt 1");
    Key(DIK_ENTER);
    for (i = 0; i < 5; i++)
        Key(DIK_BACK);
    t_clip = L"  192.168.1.20 \r\nzweite Zeile";
    t_key[0x1D] = 1;
    Key((int)(MapVirtualKeyW('V', MAPVK_VK_TO_VSC) & 0xFF));
    t_key[0x1D] = 0;
    Res("Ctrl+V: first line, without blanks around it", U(t_f.rows[s_row].value), "192.168.1.20");
    t_clip = NULL;
    Key(DIK_ESC);
    Key(DIK_ENTER);
    Key(0x1E);
    Key(DIK_ENTER);
    Res("Enter starts and ends", G("%s %d", U(e_name), g_cap), "Alta 0");
    ClickRowAt(0, RowId(1), 300);
    for (i = 0; i < 70; i++)
        Key(0x1E);
    ClickRowAt(0, RowId(3), 300);
    Res("click elsewhere: text taken (63 at most), and the click counts", G("%d %d %d", lstrlenW(e_name), g_cap, e_restart), "63 0 1");
    lstrcpyW(e_name, L"Alt");
    ClickRowAt(0, RowId(2), 800);
    Res("key row waits", G("%s", U(t_f.rows[s_row].value)), "Taste drücken");
    Key(0x57);
    Res("F11 is quicksave's: refused, still waiting", G("%d %d %s", e_key, g_cap, U(t_f.toast)), "0 1 F11 ist schon belegt: Schnellspeichern");
    Key(0x1D);
    Key(0x42);
    Res("F8 taken (Ctrl alone ignored), the game saw nothing", G("%02X %d %d", e_key, g_cap, s_seen), "42 0 0");
    Key(DIK_ENTER);
    Key(DIK_DELETE);
    Res("Del = no key", G("%d %d", e_key, g_cap), "0 0");
    Move(t_px + RX + 300, t_py + 700);
    Move(t_px + RX + 300, t_py + 120);
    ClickRowAt(0, RowId(4), 300);
    Res("grey row says why", U(t_f.toast), "Geht hier nicht.");
    ClickRowAt(0, RowId(12), 915);
    Res("small x: first press only asks", G("%d %d", e_deleted, (t_f.rows[RowId(12)].flags & URF_ARMED) != 0), "-1 1");
    ClickRowAt(0, RowId(12), 915);
    Res("second press deletes", G("%d %d", e_deleted, e_items), "12 29");
    e_deleted = -1;
    ClickRowAt(0, RowId(12), 915);
    t_now += 5000;
    ClickRowAt(0, RowId(12), 915);
    Res("second press too late: asks again", G("%d", e_deleted), "-1");
    ClickRowAt(0, RowId(11), 300);
    Res("link opens the sub page", G("%d %s %s", e_open, U(t_f.crumb), U(t_f.rows[t_f.sel].label)), "1 Alt Name");
    Key(DIK_ENTER);
    Key(0x1E);
    Key(DIK_DOWN);
    Key(DIK_ENTER);
    Res("renamed on the sub page: title and selection follow", G("%s %d", U(t_f.crumb), t_f.rows[t_f.sel].id), "Alta 100");
    Key(DIK_BACK);
    Res("Backspace: back, row remembered, hidden", G("%d %d %d", e_open, t_f.rows[t_f.sel].id, s_seen), "-1 11 0");
    Key(DIK_BACK);
    Res("Backspace without a sub page goes to the game", G("%d", s_seen), "1");
    ClickRowAt(0, RowId(11), 300);
    Click(1, t_px + RX + 300, t_py + 600);
    Res("right click on nothing: back", G("%d", e_open), "-1");
    ClickRowAt(0, RowId(11), 300);
    Click(0, t_px + RX + 20, t_py + 80);
    Res("back arrow", G("%d", e_open), "-1");
    t_top = 0;
    Move(t_px + RX + 300, t_py + 300);
    t_wheel = -0.12f;
    Frame();
    Frames(2);
    Res("wheel scrolls 3 rows, the row under the mouse is selected", G("%d %d %.2f", t_top, t_f.sel, g_sawWheel), "3 9 0.00");
    for (i = 0; i < 12; i++)
        Key(DIK_DOWN);
    Res("keys scroll the selection into view", G("%d %d", t_f.sel, t_top <= t_f.sel && t_f.sel < t_top + VIS), "21 1");
    Move(t_px + 1190, t_py + 100);
    Down(0);
    a = t_scrollTo;
    Move(t_px + 1190, t_py + 400);
    b = t_scrollTo;
    Move(t_px + 1190, t_py + 1200);
    Up(0);
    Res("scroll bar: press, drag, past the end", G("%d %d %d", a, b, t_scrollTo), "0 50 100");

    /* title bar, close */
    Move(t_px + 300, t_py + 20);
    Down(0);
    Move(t_cur.x - 100, t_cur.y + 45);
    Move(t_cur.x - 80, t_cur.y + 45);
    Up(0);
    Res("drag by the title", G("%d %d %s %s", t_px, t_py, Ini("Cheats", "MenuX"), Ini("Cheats", "MenuY")), "180 180 0.2500 1.0000");
    Click(0, t_px + 300, t_py + 20);
    Click(0, t_px + 300, t_py + 20);
    Res("double click on the title resets", G("%d %s", t_px, Ini("Cheats", "MenuX")), "360 -1");
    Click(1, t_px + PW - 20, t_py + 20);
    a = g_menuOpen;
    Click(0, t_px + PW - 20, t_py + 20);
    Res("X: right click nothing, left click closes", G("%d %d %d", a, g_menuOpen, s_seen), "1 0 0");
    t_swap = 1;
    Key(0xCF);
    Nav(PG_UNITS);
    Move(t_px + RX + 300, t_py + 100 + RowOf(L"Unverwundbar") * 30 + 15);
    Mouse_WmButton((HWND)RD(G_HWND), WM_LBUTTONDOWN, MAKELPARAM(t_cur.x, t_cur.y));
    t_btn[1] = 1;
    Frames(2);
    t_btn[1] = 0;
    Frames(5);
    Res("swapped mouse buttons: the primary one clicks", G("%d", Val("Invulnerable")), "1");
    t_swap = 0;
    Key(0xCF);

    /* closed menu: status line, pause, hotkeys */
    t_now += 20000;
    Frame();
    Res("status line", U(t_f.status), "Unverwundbar");
    Key(0x19);
    Res("hotkey P: pause, hidden from the game", G("%d %d %s | %s", Val("TacticalPause"), s_seen, U(t_f.toast), U(t_f.status)),
        "1 0 TAKTISCHE PAUSE - Befehle geben, P spielt weiter | PAUSE · Unverwundbar");
    Key(0x19);
    B8(f_esc + 0x26) = 1;
    Key(0x19);
    Res("Esc menu of the game open: P goes to the game", G("%d %d", Val("TacticalPause"), s_seen), "0 1");
    B8(f_esc + 0x26) = 0;

    /* co-op mission */
#ifndef REAL_COOP
    {
        int sp = Val("GameSpeed"), old = s_actions;
        SetValue(&g_ent[Ent("GameSpeed")], 7);
        Frame();
        Res("before co-op: 4x", G("%.1f", g_speedEff), "4.0");
        t_coop = 1;
        Frame();
        Res("co-op: normal tempo, setting kept", G("%.1f %d", g_speedEff, Val("GameSpeed")), "1.0 7");
        Key(0x19);
        Res("co-op: P goes to the game (chat)", G("%d %d %.1f", Val("TacticalPause"), s_seen, g_speedEff), "0 1 1.0");
        Key(0x57);
        Res("co-op: no quicksave", G("%d %s", s_actions - old, U(t_f.toast)), "0 Schnellspeichern: in einer Koop-Mission gesperrt");
        Res("co-op: other cheats stay", G("%d %d", g_godOn, g_inMission), "1 1");
        CheatTick(Cheat_SpGame());
        Res("co-op: gets the server tick", G("%d", t_coopTicks), "1");
        g_msgUntil = 0;
        t_line = L"Warte auf deinen Mitspieler";
        Key(0xCF); Key(0xCF);
        Frame();
        Res("co-op: line of the lobby stays on the screen", G("%d %d %s %d", Menu_Visible(), t_f.open, U(t_f.toast), t_f.toastWarn), "1 0 Warte auf deinen Mitspieler 0");
        t_line = NULL;
        t_coop = 0;
        Frame();
        Res("after co-op: 4x again", G("%.1f", g_speedEff), "4.0");
        SetValue(&g_ent[Ent("GameSpeed")], sp);
        t_now += 20000;
        Frame();
    }
#endif
    a = s_actions;
    Key(0x58);
    b = s_actions;
    Res("hotkey quickload asks first", G("%d %s", b - a, U(t_f.toast)), "0 F12 nochmal drücken: Schnellladen");
    Key(0x58);
    Res("second press runs it", G("%d", s_actions - a), "1");
}

static void MoreTests(void)
{
    int a, i;
    /* page "Menü" */
    Key(0xCF);
    Nav(PG_MENU);
    t_scaled = 1;
    Move(t_px + RX + 878, t_py + 100 + (RowId(MR_SIZE) - t_top) * 30 + 15);
    Down(0);
    Frames(12);
    a = g_size;
    i = (int)(t_f.scale * 100.0f + 0.5f);
    Up(0);
    Res("size slider held: one value, new size after the release", G("%d %d %d %.1f", a, i, g_size, t_f.scale), "130 100 130 1.3");
    t_scaled = 0;
    Menu_ShowFps(1);
    Draw();
    a = g_frame.fps[0] == 0;
    for (i = 0; i < 12; i++) { Sleep(50); Draw(); }
    i = t_drawn && _wtoi(t_f.fps) >= 10 && _wtoi(t_f.fps) <= 21 && wcsstr(t_f.fps, L" FPS");   /* 50 ms each */
    Menu_ShowFps(0);
    Draw();
    Res("frame rate: first no number, then counted, then off", G("%d %d %d", a, i, g_frame.fps[0]), "1 1 0");
    ClickRowAt(0, RowId(MR_SIZE), 878);
    ClickRowAt(0, RowId(MR_OPACITY), 722);
    Res("size and opacity", G("%.1f %.1f %s %s", t_f.scale, t_f.opacity, Ini("Menu", "Size"), Ini("Menu", "Opacity")), "1.3 0.6 130 60");
    ClickRowAt(0, RowId(MR_LANG), 890);
    Res("language: automatic -> Deutsch", G("%d %s", g_de, t_cfg), "1 Language=de");
    ClickRowAt(0, RowId(MR_LANG), 890);
    Res("English at once", G("%d %s | %s | %s", g_de, t_cfg, U(t_f.nav[1].name), U(t_f.rows[0].label)),
        "0 Language=en | Reinforcements | Look");
    ClickRowAt(1, RowId(MR_LANG), 300);
    ClickRowAt(0, RowId(MR_KEYSAVE), 800);
    Key(0x42);
    Res("quicksave key F8", G("%02X %s %s", g_ent[Ent("QuickSave")].key, Ini("Cheats", "QuickSaveKey"), U(t_f.rows[RowId(MR_KEYSAVE)].value)),
        "42 0x42 F8");
    ClickRowAt(0, RowId(MR_KEYMENU), 800);
    Key(DIK_DELETE);
    Res("the menu keeps a key", G("%02X %s", g_menuKey, U(t_f.toast)), "CF Das Menü braucht eine Taste");
    ClickRowAt(0, RowId(MR_KEYMENU), 800);
    Key(0x57);
    Res("F11 is free now: menu key", G("%02X %s %s", g_menuKey, Ini("Cheats", "MenuKey"), U(t_f.btn[t_f.nbtn - 1].key)), "57 0x57 F11");
    Key(0x57);
    a = g_menuOpen;
    Key(0x42);
    Res("new keys work", G("%d %d", a, s_seen), "0 0");
    Key(0x57);
    Res("menu remembers its page", G("%d", g_page - PG_MENU), "0");
    ClickRowAt(0, RowId(MR_KEYMENU), 800);
    Key(0xCF);
    ClickRowAt(0, RowId(MR_RESTORE), 300);
    Res("restore cheats off", Ini("Menu", "RestoreCheats"), "0");
    Cheats_Install();
    Res("next start without cheats, ini kept", G("%d %d %s", Val("Invulnerable"), Val("StatusLine"), Ini("Cheats", "Invulnerable")), "0 1 1");
    WritePrivateProfileStringA("Menu", "RestoreCheats", "1", g_ini);
    Cheats_Install();
    Res("next start with cheats", G("%d %d", Val("Invulnerable"), g_ent[Ent("QuickSave")].key), "1 66");
    Key(0xCF);

    /* values set by a custom mission */
    t_custom = 1;
    a = x_sets;
    Cheat_Override("XSet", 2);
    Cheat_Override("Invulnerable", 0);
    Cheat_Override("AllUnits", 1);
    Frame();
    Res("override: module told, stub flag off, own value kept", G("%d %d %d %d %d", x_val, x_sets - a, g_godOn, Val("Invulnerable"), ActiveCount()),
        "2 1 0 1 0");
    if (!g_menuOpen)
        Key(0xCF);
    Nav(PG_REINF);
    ClickRowAt(0, RowOf(L"Alle Einheiten (wie Mehrspieler)"), 300);
    Res("locked by the mission", G("%s %d %s %s", U(t_f.rows[s_row].value), (t_f.rows[s_row].flags & URF_NA) != 0, U(t_f.toast),
        Ini("Cheats", "AllUnits")), "AN 1 Alle Einheiten (wie Mehrspieler): von dieser Mission festgelegt -");
    Btn(BT_SAVE);
    Res("no quicksave in a custom mission", U(t_f.toast), "In eigenen Missionen geht Speichern und Laden nicht");
    Cheat_OverrideClear();
    Frame();
    Res("override taken back", G("%d %d %d", x_val, g_godOn, g_ent[Ent("AllUnits")].ovr), "0 1 0");
    Res("cheats used", G("%d", Cheat_AnyUsed()), "1");
    Menu_SetHud(L"Welle 3", L"Noch 12 Gegner", 0.5f);
    W32(f_gm + 0x10, 2);
    if (g_menuOpen)
        Key(0xCF);
    Frame();
    Menu_Open(PG_EDITOR);
    Frame();
    Res("end of a custom mission: menu open, cheats grey", G("%d %d %d %s", g_inMission, t_f.open, (t_f.nav[1].flags & UNF_NA) != 0,
        U(t_f.hud1)), "0 1 1 Welle 3");
    CORE(C_GOD).value = 0;
    W32(f_gm + 0x10, 1);
    Frame();
    Res("new mission without cheats: none used", G("%d", Cheat_AnyUsed()), "0");
    Menu_SetHud(NULL, NULL, -1.0f);

    /* picking points */
    if (!g_menuOpen)
        Key(0xCF);
    e_more = 1;
    Menu_Pick(L"Wähle einen Punkt", E_Pick);
    Frame();
    Res("pick: panel hidden, prompt", G("%d %s", t_f.open, U(t_f.pick)), "0 Wähle einen Punkt");
    Click(0, 700, 500);
    Res("pick: point, click hidden", G("%d %d %d %d %d", e_picks, e_px, e_py, s_seen, s_wm), "1 700 500 0 1");
    Key(DIK_UP);
    i = s_seen;
    t_wheel = 0.12f;
    Frame();
    Res("pick: arrow keys and wheel move the camera", G("%d %.2f", i, g_sawWheel), "1 0.12");
    e_more = 0;
    Click(0, 800, 500);
    Res("pick: last point, the panel is back", G("%d %d %d", e_picks, Menu_Picking(), t_f.open), "2 0 1");
    Menu_Pick(L"", E_Pick);
    Frame();
    Click(1, 700, 500);
    Res("pick: right click cancels", G("%d %d", e_cancel, Menu_Picking()), "1 0");
    Menu_Pick(L"", E_Pick);
    Frame();
    Key(DIK_ESC);
    Res("pick: Esc cancels, menu stays", G("%d %d %d", e_cancel, s_seen, g_menuOpen), "2 0 1");
    Menu_Pick(L"", E_Pick);
    t_custom = 0;

    /* main menu of the game */
    NoMission();
    Frame();
    Res("mission left: pick cancelled, menu closed", G("%d %d", e_cancel, g_menuOpen), "3 0");
    Menu_Open(PG_EDITOR);
    Res("Menu_Open while nothing is there: waits", G("%d", g_menuOpen), "0");
    MainMenu();
    Frame();
    Res("idle state without a screen: closed", G("%d %d", g_ctx, g_menuOpen), "0 0");
    B8(f_gui[0] + 0x6D) = 1;
    Frame();
    Res("main menu: opens as wished", G("%d %d %d", g_ctx, g_menuOpen, g_page), "2 1 8");
    Nav(PG_UNITS);
    Res("main menu: cheats can be set in advance", G("%d %d %d", (t_f.rows[RowOf(L"Höchste Erfahrungsstufe")].flags & URF_NA) != 0,
        (t_f.nav[2].flags & UNF_NA) != 0, !wcsncmp(t_f.rows[RowOf(L"Höchste Erfahrungsstufe")].desc, L"Gilt in der nächsten Mission. Alle", 34)), "0 0 1");
    ClickRowAt(0, RowOf(L"Höchste Erfahrungsstufe"), 300);
    Res("click: on, kept in the ini, nothing runs", G("%d %s %d %d %d", Val("MaxVeterancy"), Ini("Cheats", "MaxVeterancy"), g_cheatActive, g_godOn,
        (t_f.rows[RowOf(L"Höchste Erfahrungsstufe")].flags & URF_ON) != 0), "1 1 0 0 1");
    Res("only \"all cheats off\" and \"close\" at the bottom", G("%d %d %d", t_f.nbtn, t_f.btn[0].id == BT_OFF, (t_f.btn[0].flags & UNF_NA) != 0), "2 1 0");
    Btn(BT_OFF);
    Res("all off in the main menu", G("%d %s %d", Val("MaxVeterancy"), Ini("Cheats", "MaxVeterancy"), (t_f.btn[0].flags & UNF_NA) != 0), "0 0 1");
    Nav(PG_GAME);
    {
        int k, na = 0, act = 0, open = 0;
        for (k = 0; k < t_f.nrows; k++)
            if (t_f.rows[k].kind == UR_ACTION) {
                act++;
                na += (t_f.rows[k].flags & URF_NA) != 0;
            } else if (t_f.rows[k].kind == UR_TOGGLE || t_f.rows[k].kind == UR_CHOICE || t_f.rows[k].kind == UR_SLIDER) {
                open += !(t_f.rows[k].flags & URF_NA);
            }
        Res("actions still need a mission", G("%d %d", act > 0 && na == act, open > 0), "1 1");
        Res("the tactical pause too", G("%d", EntryWhy(&CORE(C_PAUSE)) != NULL), "1");
    }
    SetValue(&g_ent[g_coreEnt[C_GOD]], 1);
    Mission();
    Frame();
    Res("switched on before: counts in the next mission", G("%d %d", g_cheatActive, g_godOn), "1 1");
    SetValue(&g_ent[g_coreEnt[C_GOD]], 0);
    NoMission();
    MainMenu();
    B8(f_gui[0] + 0x6D) = 1;
    Frame();
    Menu_Open(PG_UNITS);
    Frame();
    Nav(PG_MENU);
    Key(0xCF);
    Key(0xCF);
    Res("main menu remembers its own page", G("%d %d", g_menuOpen, g_page - PG_MENU), "1 0");
    Key(0xCF);
    W32(f_app + APP_ROOT + 0xA4, f_text);
    B8(f_gui[0] + 0x6D) = 0;
    B8(f_gui[1] + 0x6D) = 1;
    B8(f_gui[4] + 0x6D) = 1;
    Key(0xCF);
    Res("text field focused: End belongs to it", G("%d %d", g_menuOpen, s_seen), "0 1");
    B8(f_gui[4] + 0x6D) = 0;
    Key(0xCF);
    Res("its screen is closed: the menu opens", G("%d %d", g_menuOpen, s_seen), "1 0");
    B8(f_gui[2] + 0x6D) = 1;
    Frame();
    Res("loading screen: closed", G("%d", g_menuOpen), "0");
    B8(f_gui[2] + 0x6D) = 0;
    B8(f_gui[3] + 0x6D) = 1;
    Key(0xCF);
    Res("the game waits for a key to bind: End is its", G("%d %d", g_menuOpen, s_seen), "0 1");
    B8(f_gui[3] + 0x6D) = 0;
    W32(G_MGMSG, 0x123456);
    Key(0xCF);
    Res("Massgate login: closed", G("%d", g_menuOpen), "0");
    W32(G_MGMSG, 0);
    W32(f_app + APP_EVENT, 4);
    Key(0xCF);
    Res("a mission is about to start: closed", G("%d", g_menuOpen), "0");
    W32(f_app + APP_EVENT, 0);

    Key(0xCF);
    Nav(PG_EDITOR);
    e_crash = 1;
    Frames(3);
    Res("a page that crashes shows no rows, the menu lives", G("%d %d", t_f.open, t_f.nrows), "1 0");
    e_crash = 0;
    Frame();
    Res("and comes back", G("%d", t_f.nrows > 5), "1");
    Key(0xCF);
    Mission();
    Frame();

    DeleteFileA(g_ini);
    WritePrivateProfileStringA("Cheats", "Verstaerkungspunkte", "1", g_ini);
    WritePrivateProfileStringA("Cheats", "Spieltempo", "2.0", g_ini);
    WritePrivateProfileStringA("Cheats", "AlleHilfswaffen", "1", g_ini);
    WritePrivateProfileStringA("Cheats", "AllTacticalAid", "0", g_ini);   /* English wins */
    WritePrivateProfileStringA("Cheats", "MenueTaste", "0x44", g_ini);
    WritePrivateProfileStringA("Cheats", "MenuX", "0.25", g_ini);
    WritePrivateProfileStringA("Cheats", "MenuY", "7", g_ini);
    Cheats_Install();
    Res("old German keys", G("%d %d %d %02X", Val("FreeReinforcements"), Val("GameSpeed"), Val("AllTacticalAid"), g_menuKey), "1 5 0 44");
    SetValue(&CORE(C_SPEED), 6);
    Res("saved under the name in the file", G("%s %s", Ini("Cheats", "Spieltempo"), Ini("Cheats", "GameSpeed")), "3.00 -");
    Res("menu place clamped", G("%.2f %.2f", g_menuFX, g_menuFY), "0.25 1.00");
    WritePrivateProfileStringA("Cheats", "Enabled", "0", g_ini);
    memset(g_ent, 0, sizeof(g_ent));
    memset((void *)g_pages, 0, sizeof(g_pages));
    g_nEnt = 0;
    g_pageOf[CTX_MISSION] = PG_FAV;
    Cheats_Install();
    Frames(2);
    Key(0x44);
    Res("Enabled=0: the menu without the cheat pages", G("%d %d %d %d %d", g_menuOpen, t_f.nnav, g_page, t_f.nbtn, g_godOn), "1 2 8 1 0");
    Nav(PG_MENU);
    Res("Enabled=0: page Menue", G("%d", t_f.nrows > 5 && RowId(MR_LAN) < 0), "1");
    Key(DIK_ESC);
    Res("Enabled=0: Esc closes", G("%d", g_menuOpen), "0");
}

static char w_log[256];
static int w_world = 1, w_state, w_take, w_fault;
static void W_Add(const char *fmt, ...)
{
    size_t n = strlen(w_log);
    va_list a;
    va_start(a, fmt);
    _vsnprintf(w_log + n, sizeof(w_log) - n - 1, fmt, a);
    va_end(a);
}
static void W_Item(WsFrame *w, float x, float y, float cx, float cy, int hit)
{
    WsItem *i = &w->it[w->n++];
    memset(i, 0, sizeof(*i));
    i->x = x; i->y = y; i->w = cx; i->h = cy; i->hit = hit;
}
static void W_Build(WsFrame *w)
{
    if (w_fault)
        *(volatile int *)4 = 1;
    w->world = w_world;
    W_Item(w, 100, 100, 200, 100, 5);
    W_Item(w, 150, 120, 50, 20, 6);
    W_Item(w, 0, 900, 200, 180, WSH_GAME);       /* minimap */
}
static int W_Press(int hit, int right, int x, int y) { W_Add("%c%d@%d,%d ", right ? 'r' : 'p', hit, x, y); return w_take; }
static void W_Drag(int x, int y, int end) { if (end) W_Add("e%d@%d,%d ", end, x, y); else if (!strchr(w_log, 'd')) W_Add("d "); }
static int w_hot, w_x;
static void W_Hover(int hit, int x, int y) { (void)y; w_hot = hit; w_x = x; }
static void W_Wheel(int hit, int n) { W_Add("w%d:%d ", hit, n); }
static int W_State(void) { return w_state; }
static void W_Key(int k, wchar_t ch) { if (k == WSK_CHAR) W_Add("'%c' ", (char)ch); else W_Add("k%d ", k); }
static const UiWs w_ws = { W_Build, W_Press, W_Drag, W_Hover, W_Wheel, W_State, W_Key };
static const char *W_Take(void)
{
    static char r[256];
    lstrcpyA(r, w_log);
    w_log[0] = 0;
    return r;
}

static void WsTests(void)
{
    int n;
    if (t_f.open)
        Menu_Close();
    Mission();
    Frames(4);
    n = Menu_WsOpen(&w_ws);
    Res("workspace opens", G("%d %d", n, Menu_WsIsOpen()), "1 1");
    Frames(3);
    Res("it is drawn, the panel is not", G("%d %d", t_f.ws.n, t_f.open), "3 0");
    Click(0, 110, 110);
    Res("click on a widget", G("%s| game %d, message ours %d", W_Take(), s_seen, s_wm), "p5@110,110 | game 0, message ours 1");
    Click(0, 160, 130);
    Res("the one on top counts", G("%s", W_Take()), "p6@160,130 ");
    Click(0, 800, 500);
    Res("click on the world is ours too", G("%s| game %d", W_Take(), s_seen), "p0@800,500 | game 0");
    Click(1, 800, 500);
    Res("right click", G("%s| game %d", W_Take(), s_seen), "r0@800,500 | game 0");
    Click(0, 50, 950);
    Res("the minimap stays the game's", G("%s| game %d, message ours %d", W_Take(), s_seen, s_wm), "| game 1, message ours 0");
    Click(2, 800, 500);
    Res("the middle button stays the game's", G("%s| game %d", W_Take(), s_seen), "| game 1");
    w_world = 0;
    Frames(2);
    Click(0, 800, 500);
    Res("test run: the world stays the game's", G("%s| game %d", W_Take(), s_seen), "| game 1");
    Click(0, 110, 110);
    Res("test run: the bar is ours", G("%s| game %d", W_Take(), s_seen), "p5@110,110 | game 0");
    w_world = 1;
    Frames(2);
    /* drag */
    w_take = 1;
    Move(800, 500);
    Down(0);
    Frames(2);
    Move(900, 600);
    Up(0);
    Res("drag and let go", G("%s", W_Take()), "p0@800,500 d e1@900,600 ");
    Move(800, 500);
    Down(0);
    Frames(2);
    Move(850, 500);
    Key((int)g_menuKey);
    Res("menu opens during a drag: broken off", G("%s| open %d, workspace %d", W_Take(), t_f.open, t_f.ws.n), "p0@800,500 d e-1@850,500 | open 1, workspace 0");
    Up(0);
    w_take = 0;
    Click(0, 110, 110);
    Res("behind the menu it gets nothing", G("%s", W_Take()), "");
    Key((int)g_menuKey);
    Frames(3);
    Res("menu closed: it is back", G("%d %d", t_f.open, t_f.ws.n), "0 3");
    /* wheel */
    Move(110, 110);
    t_wheel = 0.12f;
    Frame();
    Res("wheel over a widget", G("%s| game %.2f", W_Take(), g_sawWheel), "w5:1 | game 0.00");
    Move(800, 500);
    t_wheel = 0.12f;
    Frame();
    Res("wheel over the world zooms", G("%s| game %.2f", W_Take(), g_sawWheel), "| game 0.12");
    /* keys */
    Key(0x11);
    Res("W moves the camera", G("%s| game %d", W_Take(), s_seen), "| game 1");
    Key(0x01);
    Res("Esc without a use is the game's", G("%s| game %d", W_Take(), s_seen), "| game 1");
    w_state = WSS_ESC;
    Key(0x01);
    Res("Esc with a use", G("%s| game %d", W_Take(), s_seen), "k0 | game 0");
    w_state = 0;
    Key(0xD3);
    Res("Delete", G("%s| game %d", W_Take(), s_seen), "k3 | game 0");
    w_state = WSS_TYPING | WSS_ESC;
    Frames(3);
    Key(0x1E);
    Key(0x1F);
    Res("typing: letters, nothing for the game", G("%s| game %d", W_Take(), s_seen), "'a' 's' | game 0");
    Key(0x0E);
    Key(0x1C);
    Res("typing: back and enter", G("%s", W_Take()), "k2 k1 ");
    Key(0x44);
    Res("typing: F10 is no letter and not the game's", G("%s| game %d", W_Take(), s_seen), "| game 0");
    w_state = 0;
    Frames(3);
    t_key[0x1D] = 1;
    Key(MapVirtualKeyW('Z', MAPVK_VK_TO_VSC));
    t_key[0x1D] = 0;
    Frames(3);
    Res("Ctrl+Z", G("%s| game %d", W_Take(), s_seen), "k4 | game 0");
    /* the game's own menu */
    B8(f_esc + 0x26) = 1;
    Frames(3);
    Click(0, 110, 110);
    Res("the game's menu is open: away", G("%s| %d drawn, game %d", W_Take(), t_f.ws.n, s_seen), "| 0 drawn, game 1");
    B8(f_esc + 0x26) = 0;
    Frames(3);
    Res("and back", G("%d", t_f.ws.n), "3");
    w_fault = 1;
    Frames(12);
    w_fault = 0;
    Res("keeps crashing: closed", G("%d, %d drawn, panel %d", Menu_WsIsOpen(), t_f.ws.n, t_f.open), "0, 0 drawn, panel 0");
    Menu_WsOpen(&w_ws);
    Frames(2);
    Menu_WsClose();
    Frames(2);
    Click(0, 110, 110);
    Res("closed: every click is the game's", G("%s| game %d", W_Take(), s_seen), "| game 1");
}

/* the partner of a co-op mission (coop.h, MC_*) */
static int RowNa(const wchar_t *label) { int i = RowOf(label); return i < 0 ? -1 : (t_f.rows[i].flags & URF_NA) != 0; }
static void MateTests(void)
{
    BYTE v[MC_COUNT];
    int i, n = 0;
    if (g_menuOpen)
        Menu_Close();
    NoMission();
    DeleteFileA(g_ini);
    Cheats_Install();
    Frames(3);
    for (i = 0; i < g_nEnt; i++)
        n += g_ent[i].mc >= 0;
    Res("every cheat for a partner has its entry", G("%d", n), "18");
    AllOff();
    i = Ent("Invulnerable");
    SetValue(&g_ent[i], 1);
    Cheat_MateWant(v);
    Res("not the partner: nothing is wanted", G("%d", v[MC_GOD]), "0");
    Mission();
    W32(G_GAME, 0);
    W32(G_GAMEHANDLER, 0);
    t_mate = 1; t_allow = 0; g_msgUntil = 0;
    Frames(3);
    Cheat_MateWant(v);
    Res("partner, nothing allowed: no mission of his own, all off", G("%d %d %d %d %d", g_mateIn, g_inMission, g_cheatActive, Val("Invulnerable"), v[MC_GOD]), "1 0 0 0 0");
    Key(0xCF);
    Res("the menu opens all the same", G("%d %s", g_menuOpen, U(t_f.sub)), "1 Koop-Mission");
    Nav(PG_UNITS);
    Res("locked and why", G("%d %d", RowNa(L"Unverwundbar"), wcsstr(t_f.rows[RowOf(L"Unverwundbar")].desc, L"Vom Host nicht erlaubt.") != NULL), "1 1");
    t_allow = 1u << MC_GOD | 1u << MC_HEAL | 1u << MC_DAMAGE | 1u << MC_SPEED | 1u << MC_ZOOM | 1u << MC_NOCD;
    Frame();
    Res("the host allows some: told", U(t_f.toast), "Der Host erlaubt dir 6 Cheats: Ende öffnet das Menü");
    Res("only those are free", G("%d %d %d", RowNa(L"Unverwundbar"), RowNa(L"Geschwindigkeit"), RowNa(L"Feuerrate")), "0 0 1");
    CheatAct(Ent("Invulnerable"), UO_SET, 1);
    CheatAct(Ent("UnitFireRate"), UO_SET, 2);
    CheatAct(Ent("UnitSpeed"), UO_SET, 3);
    CheatAct(Ent("DamageMultiplier"), UO_SET, 4);
    CheatAct(Ent("NoCooldowns"), UO_SET, 1);
    i = s_actions;
    CheatAct(Ent("Heal"), UO_RUN, 0); CheatAct(Ent("Heal"), UO_RUN, 0);
    t_now += 300; Frames(2);
    Cheat_MateWant(v);
    Res("his switches for the host", G("god %d rate %d speed %d damage %d heal %d", v[MC_GOD], v[MC_RATE], v[MC_SPEED], v[MC_DAMAGE], v[MC_HEAL]), "god 1 rate 0 speed 3 damage 4 heal 2");
    Res("nothing happens in his own game except display and speed of a group", G("%d %d %d %d %d", g_godOn, g_cdOn, s_actions - i, g_viewOn, t_localSpeed), "0 1 0 1 3");
    Res("nothing is saved", G("%s %s", Ini("Cheats", "DamageMultiplier"), Ini("Cheats", "UnitSpeed")), "- -");
    Menu_Close(); g_msgUntil = g_hintUntil = 0; Frame();
    Res("status line", G("%d", wcsstr(t_f.status, L"Unverwundbar") != NULL || wcsstr(t_f.status, L"unverwundbar") != NULL), "1");
    Key(0x57);
    Res("quicksave key: said why", G("%d %s", s_actions - i, U(t_f.toast)), "0 Schnellspeichern: Sache des Hosts");
    Cheat_MateToldFree(1); Frames(2); Res("free reinforcements: the host says so", G("%d %d %d", g_freeTold, t_sp, g_freeOn), "1 0 0");
    Cheat_MateToldFree(0); Frames(2); Res("... and no longer", G("%d", g_freeTold), "0"); Cheat_MateToldFree(1); Frames(2);
    t_allow = 0; Frames(2); Cheat_MateWant(v);
    Res("the host takes it back: at once", G("%d %d %d %d", v[MC_GOD], v[MC_SPEED], g_cdOn, ActiveCount()), "0 0 0 0");
    t_allow = 1u << MC_GOD; Frames(2); Cheat_MateWant(v);
    Res("and allows it again", G("%d %d", v[MC_GOD], v[MC_SPEED]), "1 0");
    t_mate = 0; NoMission(); Frames(3); Cheat_MateWant(v);
    Res("mission over: free is over", G("%d %d", g_freeTold, g_freeWant), "0 0");
    Res("mission over: his own settings are back", G("%d %d %d %d", g_mateIn, Val("Invulnerable"), Val("UnitSpeed"), v[MC_GOD]), "0 1 0 0");
    SetValue(&g_ent[Ent("Invulnerable")], 0);
}

static int h_hit;
static float h_x0;
static __declspec(naked) void L_God(void) { __asm { pop ebx } __asm { mov h_hit, 1 } __asm { ret 0x1C } }
static __declspec(naked) void L_Xmm(void) { __asm { movss h_x0, xmm0 } __asm { ret } }
static int God(DWORD unit)
{
    h_hit = 0;
    __asm { push 7 } __asm { push 6 } __asm { push 5 } __asm { push 4 } __asm { push 3 } __asm { push 2 } __asm { push 1 }
    __asm { mov eax, unit } __asm { call Stub_God }
    return h_hit;
}
static float Drop(DWORD spawner, DWORD gp) { __asm { push edi } __asm { mov eax, spawner } __asm { mov edi, gp } __asm { call Stub_Drop } __asm { pop edi } return h_x0; }
static float Abil(DWORD unit)
{
    static float ab[20], cd = 8.0f, one = 1.0f;
    DWORD a = (DWORD)ab;
    __asm { push esi } __asm { mov esi, a } __asm { mov ecx, unit } __asm { movss xmm0, cd } __asm { movss xmm2, one } __asm { call Stub_Abil } __asm { pop esi }
    return ab[0x2C / 4];
}
static float Cload(DWORD unit)
{
    static float cd = 8.0f;
    __asm { mov ecx, unit } __asm { movss xmm0, cd } __asm { call Stub_Cload }
    return h_x0;
}
static __declspec(naked) void L_Cost(void) { __asm { mov eax, 500 } __asm { ret 4 } }
static __declspec(naked) void L_Ret(void) { __asm { ret } }
static __declspec(naked) void L_Yes(void) { __asm { mov h_hit, 1 } __asm { ret } }
static __declspec(naked) void L_No(void) { __asm { mov h_hit, 0 } __asm { ret } }
static __declspec(naked) void L_Cred(void) { __asm { pop h_hit } __asm { pop edi } __asm { ret } }
static __declspec(naked) void C_Cost(void) { __asm { push 77 } __asm { jmp Stub_OrderCost } }
static int Cost(DWORD spw, DWORD who) { int r; __asm { push esi } __asm { push edi } __asm { mov esi, spw } __asm { mov edi, who } __asm { call C_Cost } __asm { mov r, eax } __asm { pop edi } __asm { pop esi } return r; }
static int Credit(DWORD spw) { __asm { push ebx } __asm { mov ebx, spw } __asm { call Stub_DropCredit } __asm { pop ebx } return h_hit; }
static int Cart(int rest) { __asm { mov edx, rest } __asm { call Stub_CartAp } return h_hit; }
static DWORD q_ui, q_entry, q_price;
static __declspec(naked) void C_Sum(void) { __asm { push esi } __asm { push ebp } __asm { mov ecx, q_price } __asm { mov esi, q_entry } __asm { mov ebp, q_ui } __asm { call Stub_CartAdd } __asm { pop ebp } __asm { pop esi } __asm { ret } }
static int CartSum(int price)
{
    static DWORD ui[0x20], e[0x20];
    ui[0x44 / 4] = e[0x54 / 4] = 0;
    q_ui = (DWORD)ui; q_entry = (DWORD)e; q_price = price;
    C_Sum();
    return (int)ui[0x44 / 4] * 10 + (int)e[0x54 / 4];
}
static int Grey(int ap, int price, int cart)
{
    __asm { push cart } __asm { push ap } __asm { push price } __asm { sub esp, 12 } __asm { call Stub_GreyAp } __asm { add esp, 24 }
    return h_hit;
}
/* orders that cost nothing */
static const char *RowT(const char *id)
{
    static char b[4][300];
    static int k;
    int i = RowId(Ent(id));
    k = (k + 1) & 3;
    sprintf(b[k], "%s=%s", i < 0 ? "?" : U(t_f.rows[i].label), i < 0 ? "?" : U(t_f.rows[i].value));
    return b[k];
}
static void NewTests(void)
{
    static const char *const k_new[] = { "SelfRepair", "AllyProtection", "EnemyDamage", "EnemyViewRange", "MissionLight", "AutoSave" };
    int i, k, a, na;
    char t[400];
    if (g_menuOpen)
        Menu_Close();
    NoMission();
    t_mate = t_allow = 0;
    DeleteFileA(g_ini);
    Cheats_Install();
    Mission();
    Frames(80);
    for (i = k = a = na = 0; i < 6; i++) {
        const Entry *e = &g_ent[Ent(k_new[i])];
        k += e->value == e->normal && !e->normal;
        a += e->pl != NULL && e->pl->desc[0] && e->pl->desc[1] && lstrlenW(e->pl->desc[0]) < 170 && lstrlenW(e->pl->desc[1]) < 170;
        na += EntryWhy(e) != NULL;
    }
    Res("new cheats: off by default, described, usable in a mission", G("%d %d %d", k, a, na), "6 6 0");
    Res("new keys: none by default", G("%d %d %d %d", g_ent[Ent("Heal")].key, CORE(C_SPDOWN).key, CORE(C_SPUP).key, CORE(C_SPNORM).key), "0 0 0 0");

    /* slider */
    Key(0xCF);
    Nav(PG_TA);
    Res("points: default", RowT("TacticalAidPointsValue"), "Höhe der Hilfspunkte=999");
    CheatAct(Ent("TacticalAidPoints"), UO_SET, 1);
    CheatAct(Ent("TacticalAidPointsValue"), UO_SET, 5);
    Refresh(); Frames(2);
    Res("points: slider moved, works at once, saved", G("%d %d %s | %s | %s", g_taValue, Cheat_AidPoints(), Ini("Cheats", "TacticalAidPointsValue"),
        RowT("TacticalAidPointsValue"), RowT("TacticalAidPoints")), "100 100 100 | Höhe der Hilfspunkte=100 | Hilfspunkte auf 100=AN");
    Res("points: the amount is no cheat of its own", G("%d %d", ActiveCount(), CountsAsOn(&g_ent[Ent("TacticalAidPointsValue")])), "1 0");
    AllOff();
    Res("all off: the amount stays", G("%d %d", g_taValue, Val("TacticalAidPoints")), "100 0");
    WritePrivateProfileStringA("Cheats", "TacticalAidPointsValue", "820", g_ini);
    WritePrivateProfileStringA("Cheats", "AutoSave", "2", g_ini);
    WritePrivateProfileStringA("Cheats", "SelfRepair", "3", g_ini);
    WritePrivateProfileStringA("Cheats", "EnemyDamage", "9", g_ini);
    WritePrivateProfileStringA("Menu", "RestoreCheats", "0", g_ini);
    Cheats_Install();
    Refresh(); Frames(2);
    Res("points: a number of one's own stays", G("%d %s", g_taValue, RowT("TacticalAidPointsValue")), "820 Höhe der Hilfspunkte=820");
    Res("start without cheats: settings stay, cheats do not", G("%d %d %s", Val("AutoSave"), Val("SelfRepair"), Ini("Cheats", "SelfRepair")), "2 0 3");
    WritePrivateProfileStringA("Menu", "RestoreCheats", "1", g_ini);
    Cheats_Install();
    Res("start with cheats; a value that does not exist is off", G("%d %d", Val("SelfRepair"), Val("EnemyDamage")), "3 0");
    CheatAct(Ent("TacticalAidPointsValue"), UO_STEP, 1);
    Res("points: next step", G("%d %s", g_taValue, Ini("Cheats", "TacticalAidPointsValue")), "999 999");
    AllOff();
    g_cheated = 0;
    CheatAct(Ent("EnemyDamage"), UO_SET, 3); CheatAct(Ent("EnemyViewRange"), UO_SET, 2); CheatAct(Ent("MissionLight"), UO_SET, 1);
    Res("a harder game and the light do not spoil a high score", G("%d", Cheat_AnyUsed()), "0");
    CheatAct(Ent("AllyProtection"), UO_SET, 2);
    Res("protected allies do", G("%d", Cheat_AnyUsed()), "1");
    {
        wchar_t w[200];
        StatusText(w, 200);
        Res("status line", U(w), "Verbündeten-Schaden keiner · Gegner-Schaden 2x · Gegner-Sicht 1,5x · Licht: klar");
    }
    AllOff();

    /* light: only what the map has */
    t_lights = 1 | 2 | 1 << 3;
    t[0] = 0;
    for (i = 0; i < 4; i++) {
        CheatAct(Ent("MissionLight"), UO_SET, (Val("MissionLight") + 1) % 5);
        sprintf(t + strlen(t), "%d ", Val("MissionLight"));
    }
    for (i = 0; i < 4; i++) {
        CheatAct(Ent("MissionLight"), UO_SET, (Val("MissionLight") + 4) % 5);
        sprintf(t + strlen(t), "%d ", Val("MissionLight"));
    }
    Res("light: missing ones are left out, both ways", t, "1 3 0 1 0 3 1 0 ");
    SetValue(&g_ent[Ent("MissionLight")], 4);
    Nav(PG_VIEW);
    Res("light from another mission: said", U(t_f.rows[RowId(Ent("MissionLight"))].risk), "Diese Karte hat dieses Licht nicht.");
    t_lights = ~0u;
    SetValue(&g_ent[Ent("MissionLight")], 0);

    Nav(PG_MENU);
    for (i = 0; i < 4; i++) {
        static const int row[4] = { MR_KEYHEAL, MR_KEYSPDOWN, MR_KEYSPUP, MR_KEYSPNORM };
        Ui_EnsureVisible(RowId(row[i])); Draw();
        ClickRowAt(0, RowId(row[i]), 800);
        Key(0x3F + i);   /* F5 .. F8 */
    }
    Res("four keys set", G("%s %s %s %s", Ini("Cheats", "HealKey"), Ini("Cheats", "SpeedDownKey"), Ini("Cheats", "SpeedUpKey"), Ini("Cheats", "SpeedNormalKey")),
        "0x3F 0x40 0x41 0x42");
    Ui_EnsureVisible(RowId(MR_KEYSPUP)); Draw();
    ClickRowAt(0, RowId(MR_KEYSPUP), 800);
    Key(0x40);
    Res("a key used twice is refused, with the name", G("%s | %d", strstr(U(t_f.toast), "ist schon belegt: ") + 18, CORE(C_SPUP).key), "Spiel langsamer | 65");
    Key(DIK_ESC);
    Menu_Close();
    Frames(2);
    a = s_actions; g_cheated = 0;
    Key(0x41);
    Res("faster", G("%d %.1f %s | %d", Val("GameSpeed"), g_speedEff, U(t_f.toast), s_seen), "4 1.5 Spieltempo: 1,5x | 0");
    Res("a faster game does not spoil a high score", G("%d", Cheat_AnyUsed()), "0");
    Key(0x40); Key(0x40);
    Res("slower", G("%d %.1f %s", Val("GameSpeed"), g_speedEff, U(t_f.toast)), "2 0.5 Spieltempo: 0,5x");
    for (i = 0; i < 5; i++) Key(0x40);
    k = Val("GameSpeed");
    for (i = 0; i < 12; i++) Key(0x41);
    Res("the ends hold", G("%d %d", k, Val("GameSpeed")), "0 7");
    Key(0x42);
    Res("normal", G("%d %s", Val("GameSpeed"), Ini("Cheats", "GameSpeed")), "3 1.00");
    Key(0x3F);
    Res("heal with a key", G("%d %d", s_actions - a, g_cheated), "1 1");
    g_cheated = 0;

    CheatAct(Ent("AutoSave"), UO_SET, 1);
    s_autoTicks = 0; CheatTick(GAME); a = s_autoTicks;
    g_custom = 1; CheatTick(GAME); k = s_autoTicks - a;
    Res("autosave: ticks in the campaign, not in custom missions", G("%d %d %d", a, k, EntryWhy(&g_ent[Ent("AutoSave")]) != NULL), "1 0 1");
    g_custom = 0;
    g_coop = 1; CheatTick(GAME);
    Res("... nor in co-op, speed keys locked there", G("%d %d %d", s_autoTicks - a, EntryWhy(&g_ent[Ent("AutoSave")]) != NULL, EntryWhy(&CORE(C_SPUP)) != NULL), "0 1 1");
    Res("co-op: the other new ones work for the host", G("%d %d %d %d %d", EntryWhy(&g_ent[Ent("SelfRepair")]) == NULL, EntryWhy(&g_ent[Ent("AllyProtection")]) == NULL,
        EntryWhy(&g_ent[Ent("EnemyDamage")]) == NULL, EntryWhy(&g_ent[Ent("EnemyViewRange")]) == NULL, EntryWhy(&g_ent[Ent("MissionLight")]) == NULL), "1 1 1 1 1");
    g_coop = 0;
    g_lanMode = 1; CheatTick(GAME);
    Res("... nor against bots; the rest works there", G("%d %d %d %d", s_autoTicks - a, EntryWhy(&g_ent[Ent("AutoSave")]) != NULL,
        EntryWhy(&g_ent[Ent("EnemyDamage")]) == NULL, EntryWhy(&CORE(C_SPUP)) == NULL), "0 1 1 1");
    g_lanMode = 0;
    g_mateIn = 1; g_mateAllow = ~0u;
    for (i = k = 0; i < 6; i++)
        k += EntryWhy(&g_ent[Ent(k_new[i])]) != NULL;
    Res("for the partner all new ones are up to the host", G("%d %d %d", k, EntryWhy(&CORE(C_TAVAL)) != NULL, EntryWhy(&CORE(C_SPUP)) != NULL), "6 1 1");
    g_mateIn = 0; g_mateAllow = 0;
    DeleteFileA(g_ini);
    Cheats_Install();
    Frames(3);
}

static void FreeTests(void)
{
    static DWORD ip[4][0x40], gp[4][8], sp[4][0x20];
    int i, c;
    char t[200];
    DWORD keep = RD(G_PLAYER);
    p_cost = (DWORD)L_Cost; r_cost = r_cartAdd = (DWORD)L_Ret; r_dropCr = (DWORD)L_Cred;
    r_cartOk = r_greyOk = (DWORD)L_Yes; r_cartNo = r_greyNo = (DWORD)L_No;
    *((BYTE *)ip[1] + 0xC) = 4; *((BYTE *)ip[2] + 0xC) = 1; *((BYTE *)ip[3] + 0xC) = 0xFF;
    for (i = 0; i < 4; i++) { gp[i][0x1C / 4] = (DWORD)ip[i]; sp[i][0x70 / 4] = (DWORD)gp[i]; }
    W32(G_PLAYER, (DWORD)ip[0]);
    for (c = 0; c < 5; c++) {
        g_cheatActive = g_freeOn = c == 1 || c == 3;
        Cheat_MateFree(4, c == 0 ? -1 : c >= 2 && c < 4);
        t[0] = 0;
        for (i = 0; i < 4; i++) {
            int k = Cost((DWORD)sp[i], (DWORD)ip[i]);
            sp[i][0x38 / 4] = 0;
            sprintf(t + strlen(t), "%s%d/%d", i ? " " : "", k, Credit((DWORD)sp[i]));
        }
        Res(c == 0 ? "price and value of a unit: nothing on" : c == 1 ? "free for the host" : c == 2 ? "free for the partner" : c == 3 ? "free for both" : "off again: what is in the air stays free", t,
            c == 0 ? "500/-1 500/-1 500/-1 500/-1" : c == 1 ? "0/0 500/-1 500/-1 500/-1" : c == 2 ? "500/-1 0/0 500/-1 500/-1" : c == 3 ? "0/0 0/0 500/-1 500/-1" : "500/-1 500/0 500/-1 500/-1");
    }
    Cheat_MateFree(4, 1); sp[1][0x38 / 4] = 500; Res("a paid order keeps its value", G("%d", Credit((DWORD)sp[1])), "-1");
    *((BYTE *)sp[1] + 0x76) = 1; Res("a drop of the script keeps the game's price", G("%d", Cost((DWORD)sp[1], (DWORD)ip[1])), "500"); *((BYTE *)sp[1] + 0x76) = 0;
    Cheat_MateFree(4, -1); Cheat_MateFree(0, 1); Cheat_MateFree(16, 1); Res("only slots of partners", G("%d %d", g_mateFree[0], Cost((DWORD)sp[1], (DWORD)ip[1])), "0 500");
    g_cheatActive = g_freeOn = 0;
    Res("order menu of the partner, as always", G("%d %d %d %d %d", Cart(5), Cart(-5), CartSum(300), Grey(1000, 900, 0), Grey(1000, 900, 200)), "1 0 3001 1 0");
    g_freeTold = 1;
    Res("... and when the host says free", G("%d %d %d %d %d", Cart(5), Cart(-5), CartSum(300), Grey(1000, 900, 0), Grey(1000, 900, 200)), "1 1 1 1 1");
    g_freeTold = 0;
    W32(G_PLAYER, keep);
}

static void StubTests(void)
{
    static DWORD u[4][0x40], gp[3][8], sp[16];
    int i, host;
    char t[200];
    DWORD keep = RD(G_PLAYER);
    r_god = (DWORD)L_God; r_drop = r_abil = r_cload = (DWORD)L_Xmm;
    F32(0x00E17CE4) = 0.0f;
    ((float *)sp)[0x34 / 4] = 20.0f; ((float *)sp)[0x30 / 4] = 5.0f;
    W32(G_PLAYER, 0x1000);
    u[0][0xC8 / 4] = gp[0][0x1C / 4] = 0x1000; u[1][0xC8 / 4] = gp[1][0x1C / 4] = 0x2000; u[2][0xC8 / 4] = gp[2][0x1C / 4] = 0x3000;
    for (host = 0; host < 4; host++) {
        g_godOn = g_dropOn = g_cdOn = host & 1;
        g_mateP = host & 2 ? 0x2000 : 0;
        Partner_Core(host & 2, host & 2, host & 2);
        t[0] = 0;
        for (i = 0; i < 4; i++)
            sprintf(t + strlen(t), "%s%d/%g/%g/%g", i ? " " : "", God((DWORD)u[i]), i < 3 ? Drop((DWORD)sp, (DWORD)gp[i]) : 0.0f, Abil((DWORD)u[i]), Cload((DWORD)u[i]));
        Res(host == 0 ? "hooks, nothing on" : host == 1 ? "the host's cheats" : host == 2 ? "the partner's cheats" : "both", t,
            host == 0 ? "1/20/8/8 1/20/8/8 1/20/8/8 1/0/8/8" : host == 1 ? "0/1/0.1/0.1 1/20/8/8 1/20/8/8 1/0/8/8"
            : host == 2 ? "1/20/8/8 0/1/0.1/0.1 1/20/8/8 1/0/8/8" : "0/1/0.1/0.1 0/1/0.1/0.1 1/20/8/8 1/0/8/8");
    }
    Partner_Core(1, 1, 1); g_mateP = 0; g_godOn = g_dropOn = g_cdOn = 0;
    Res("he has left: nobody's units are his", G("%d %d", God((DWORD)u[1]), God((DWORD)u[3])), "1 1");
    Partner_Core(0, 0, 0);
    W32(G_PLAYER, keep);
}

int main(int argc, char **argv)
{
    DWORD lo = (DWORD)g_space, hi = lo + sizeof(g_space);
    if (lo > 0x00500000 || hi < 0x00E40000) {
        printf("RESULT menutest fake memory: %08lX-%08lX (exp covers 500000-E40000; link with /BASE:0x300000)\n", lo, hi);
        return 1;
    }
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, NULL, _IONBF, 0);
    GetFullPathNameA("menutest.ini", MAX_PATH, g_ini, NULL);
    lstrcpyA(g_dir, g_ini);
    *strrchr(g_dir, '\\') = 0;
    strcat(g_dir, "\\");
    DeleteFileA(g_ini);
    g_de = 1;
    Setup();
    Cheats_Install();
    if (argc > 1 && !strcmp(argv[1], "dump")) {
        g_de = argc > 2 ? atoi(argv[2]) : 1;
        Dump();
        DeleteFileA(g_ini);
        return 0;
    }
    s_verbose = argc > 1;
    ModelTests();
    MenuTests();
    MoreTests();
    WsTests();
    MateTests();
    NewTests();
    StubTests();
    FreeTests();
    Res("exceptions in the menu code (2 rows() faults are wanted)", G("%d", strstr(s_log, "Menu input: exception") != NULL ||
        strstr(s_log, "Menu mouse: exception") != NULL), "0");
    printf("RESULT menutest mismatches: %d of %d (exp 0)\n", s_bad, s_n);
    DeleteFileA(g_ini);
    return s_bad != 0;
}
