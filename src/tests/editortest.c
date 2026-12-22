/* Test of the mission editor (editor.c) outside the game */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
static DWORD t_now = 100000;
#define GetTickCount() t_now
static DWORD FakeAttr(const wchar_t *path);
static BOOL FakeAttrEx(const wchar_t *path, WIN32_FILE_ATTRIBUTE_DATA *a), FakeMove(const wchar_t *a, const wchar_t *b), FakeCopy(const wchar_t *a, const wchar_t *b);
#ifndef REAL_MISSION
#define GetFileAttributesW(p) FakeAttr(p)
#define GetFileAttributesExW(p, l, a) FakeAttrEx(p, a)
#define MoveFileW(a, b) FakeMove(a, b)
#define CopyFileW(a, b, f) FakeCopy(a, b)
#endif
#include "../editor.c"
#ifdef REAL_MISSION
#include "../gametext.h"
#endif

int g_de = 1, g_noLaa;
char g_dir[MAX_PATH], g_ini[MAX_PATH];
static int t_ok, t_bad, t_verbose;

static void Check(int ok, const char *fmt, ...)
{
    va_list ap;
    if (ok) {
        t_ok++;
        return;
    }
    t_bad++;
    va_start(ap, fmt);
    printf("FAIL: ");
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

static const char *U(const wchar_t *w)   /* for printf */
{
    static char b[8][2400];
    static int i;
    i = (i + 1) % 8;
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, b[i], sizeof(b[i]), NULL, NULL))
        strcpy(b[i], "?");
    return b[i];
}

void Log(const char *fmt, ...)
{
    va_list ap;
    if (!t_verbose)
        return;
    va_start(ap, fmt);
    printf("  log: ");
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

static const UiPage *t_page;
static wchar_t t_toast[256], t_text[64], t_prompt[256];
static int t_open = 1, t_mouse = 1, t_openPage = -1;
static int (*t_pick)(int, int, int);
static int (*t_marks)(UiMark *, int);
void Menu_AddPage(const UiPage *pg) { t_page = pg; }
void Menu_Open(int page) { t_open = 1; t_openPage = page; }
/* the other full screen pages and the lobby */
static int t_front = -1, t_where = MW_MAIN, t_lobbyNo, t_duo;
static WmMission t_lobby;
void Front_Open(int tab) { t_front = tab; }
void Front_Duo(void) { t_front = WTAB_COOP; t_duo++; }
int Front_IsOpen(void) { return 0; }
int Front_HeadPress(int hit)
{
    if (hit < WKH_TAB || hit > WKH_HEAD)
        return 0;
    t_front = hit == WKH_CLOSE ? WTAB_START : hit - WKH_TAB;
    return 1;
}
int Menu_Where(void) { return t_where; }
int Lobby_SetMission(const WmMission *m, const wchar_t **why)
{
    if (t_lobbyNo == 1)
        *why = L"In der Lobby läuft schon etwas.";
    if (t_lobbyNo)
        return 0;
    t_lobby = *m;
    return 1;
}
#ifndef PICS
/* pictures: a number for every name, all of them there */
static int ArtNo(const char *s) { int h = 7; while (*s) h = h * 31 + *s++; return (h & 0xFFFF) + 1; }
int Art_Picture(const char *p) { return ArtNo(p); }
int Art_Mission(const char *f) { return ArtNo(f); }
int Art_MissionSmall(const char *f) { return ArtNo(f); }
int Art_Overview(const char *f) { return ArtNo(f); }
int Art_Skin(const char *p) { return ArtNo(p); }
int Art_Ready(int no) { return no > 0; }
void Art_Size(int no, int *w, int *h) { *w = no ? 43 : 0; *h = no ? 21 : 0; }
#endif
#ifdef REAL_MISSION
/* games for two: missiontest.c plays them */
int Map_HostOwn(const char *f, int d, int t, const char *b, const wchar_t **r) { (void)f; (void)d; (void)t; (void)b; (void)r; return 0; }
int Coop_Own(void) { return 0; }
int Coop_MateOwner(void) { return -1; }
int Coop_MatePlayers(DWORD *ip, int max) { (void)ip; (void)max; return 0; }
int CoCheat_On(int k) { (void)k; return 0; }
void Story_Command(DWORD ip, const char *c) { (void)ip; (void)c; }
void Story_Now(DWORD ip, const char *c) { (void)ip; (void)c; }
void Sp_Enter(void) { }
void Sp_Leave(void) { }
void End_Again(void) { }
#endif
void Menu_Close(void) { t_open = 0; }
int Menu_IsOpen(void) { return t_open; }
const wchar_t *Menu_InputText(void) { return t_text; }
void Menu_SetMarks(int (*m)(UiMark *, int)) { t_marks = m; }
int Menu_Picking(void) { return t_pick != NULL; }
void Menu_Pick(const wchar_t *prompt, int (*fn)(int, int, int))
{
    if (!t_mouse)
        return;
    t_pick = fn;
    Check(lstrlenW(prompt) < 160, "prompt too long: %s", U(prompt));
    lstrcpynW(t_prompt, prompt, 256);
}
void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...)
{
    wchar_t b[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(b, 1023, fmt, ap);
    b[1023] = 0;
    va_end(ap);
    Check(ms > 0 && lstrlenW(b) < 160, "toast too long (%d): %s", lstrlenW(b), U(b));
    lstrcpynW(t_toast, b, 256);
    if (t_verbose)
        printf("  toast%s: %s\n", warn ? "!" : "", U(b));
}
/* picking as cheats.c does it */
static void Click(int x, int y)
{
    int (*fn)(int, int, int) = t_pick;
    if (fn && !fn(x, y, 0) && t_pick == fn)
        t_pick = NULL;
}
static void RightClick(void)
{
    int (*fn)(int, int, int) = t_pick;
    t_pick = NULL;
    if (fn)
        fn(-1, -1, 1);
}

static const UiWs *t_ws;
static const char *t_out = ".";
static int t_wsOk;
int Menu_WsOpen(const UiWs *w)
{
    if (!t_wsOk)
        return 0;
    t_ws = w;
    return 1;
}
void Menu_WsClose(void) { t_ws = NULL; }
int Menu_WsIsOpen(void) { return t_ws != NULL; }
#ifndef PICS
float Ui_TextW(int f, const wchar_t *s)
{
    static const float k[11] = { 29, 20, 19, 18, 17, 16, 15, 13, 40, 72, 23 };
    return s && f >= 0 && f < 11 ? lstrlenW(s) * k[f] * 0.56f : 0;
}
#endif
static char t_clip[SH_MAXTEXT];
static wchar_t t_folder[MAX_PATH];
int Clip_Set(const char *a) { lstrcpynA(t_clip, a, sizeof(t_clip)); return 1; }
wchar_t *Clip_Get(void)
{
    int i, n = (int)strlen(t_clip);
    wchar_t *w = n ? (wchar_t *)malloc((n + 1) * sizeof(wchar_t)) : NULL;
    for (i = 0; w && i <= n; i++)
        w[i] = (unsigned char)t_clip[i];
    return w;
}
int Folder_Open(const wchar_t *d, const wchar_t *f) { lstrcpynW(t_folder, f ? f : d, MAX_PATH); return 1; }

static char t_ovr[256];
void Cheat_Override(const char *k, int v) { if (strlen(t_ovr) < 200) sprintf(t_ovr + strlen(t_ovr), "%s=%d ", k, v); }
void Cheat_OverrideClear(void) { t_ovr[0] = 0; }
#ifndef PICS
static int t_W = 1920, t_H = 1080;
BOOL Ov_ScreenSize(int *W, int *H) { *W = t_W; *H = t_H; return TRUE; }
#endif

/* maps; pixel x,y = metre x,z; water in the strip x 900..1000 */
static MapInfo t_mi[] = {
#ifndef PICS
                                 { "seattle2", { L"Seattle, Harbour", L"Hafen von Seattle" }, 1, 1, 1380, 1190 },
                                 { "russia2", { L"Soviet Power Plant", L"Sowjetisches Kraftwerk" }, 1, 1, 1330, 1307 },
                                 { "europe1", { L"Castle Ruins", L"Burgruine" }, 0, 0, 0, 0 },
#endif
#ifdef PICS
#include "pics_maps.inc"
#elif defined(REAL_MISSION)
                                 { "seattle3", { L"Seattle, Suburb", L"Vorort von Seattle" }, 1, 1, 1380, 1190 },
                                 { "usfarmland1", { L"Farmland", L"Farmland" }, 1, 1, 1380, 1190 }, { "usdesert1", { L"Desert", L"Wüste" }, 1, 1, 1380, 1190 },
                                 { "berlin1", { L"Berlin", L"Berlin" }, 1, 1, 1500, 1500 }, { "do_apocalypse", { L"M1", L"M1" }, 1, 1, 1500, 1500 },
                                 { "do_studio", { L"M2", L"M2" }, 1, 1, 1500, 1500 }, { "do_tequila", { L"M3", L"M3" }, 1, 1, 1500, 1500 },
                                 { "europe2", { L"M4", L"M4" }, 1, 1, 1500, 1500 }, { "europe3", { L"M5", L"M5" }, 1, 1, 1500, 1500 },
                                 { "europe4", { L"M6", L"M6" }, 1, 1, 1500, 1500 }, { "europe5", { L"M7", L"M7" }, 1, 1, 1500, 1500 },
                                 { "newyork1", { L"M8", L"M8" }, 1, 1, 1500, 1500 }, { "norway1", { L"M9", L"M9" }, 1, 1, 1500, 1500 },
                                 { "russia1", { L"M10", L"M10" }, 1, 1, 1500, 1500 }, { "russia3", { L"M11", L"M11" }, 1, 1, 1500, 1500 },
                                 { "russia4", { L"M12", L"M12" }, 1, 1, 1500, 1500 }, { "seattle1", { L"M13", L"M13" }, 1, 1, 1500, 1500 },
                                 { "seattle4", { L"M14", L"M14" }, 1, 1, 1500, 1500 }, { "usdesert2", { L"M15", L"M15" }, 1, 1, 1500, 1500 },
                                 { "usfarmland2", { L"M16", L"M16" }, 1, 1, 1500, 1500 }, { "usfarmland3", { L"M17", L"M17" }, 1, 1, 1500, 1500 },
                                 { "usfarmland4", { L"M18", L"M18" }, 1, 1, 1500, 1500 }, { "usfarmland5", { L"M19", L"M19" }, 1, 1, 1500, 1500 },
                                 { "ustown1", { L"M20", L"M20" }, 1, 1, 1500, 1500 }, { "ustown3", { L"M21", L"M21" }, 1, 1, 1500, 1500 },
                                 { "ustown4", { L"M22", L"M22" }, 1, 1, 1500, 1500 },
#endif
                               };
static char t_map[32], t_boot[4096], t_startMap[32];
static int t_custom, t_started, t_startTeam, t_world, t_playing, t_stops, t_edReady, t_refuse, t_wide;
static float t_look[3];
int Map_Count(void) { return N(t_mi); }
const MapInfo *Map_Get(int i) { return i >= 0 && i < N(t_mi) ? &t_mi[i] : NULL; }
int Map_Find(const char *f)
{
    int i;
    for (i = 0; i < N(t_mi); i++)
        if (!strcmp(t_mi[i].folder, f))
            return i;
    return -1;
}
int Map_Area(int i, float a[4])
{
    if (i < 0 || i >= N(t_mi))
        return 0;
    if (t_wide)
        i = 3;
    a[0] = a[1] = i > 2 ? 0.0f : 100.0f;
    a[2] = i > 2 ? 1536.0f : 1400.0f;
    a[3] = i > 2 ? 1536.0f : 1300.0f;
    return 1;
}
int Map_IsCustom(void) { return t_custom; }
int Map_Current(char *f, int cap) { lstrcpynA(f, t_map, cap); return t_map[0] != 0; }
int Map_Start(const char *f, int diff, int team, const char *boot, const wchar_t **why)
{
    Check(diff >= 0 && diff <= 2 && (team == 1 || team == 2), "Map_Start arguments %d %d", diff, team);
    if (t_refuse || Map_Find(f) < 0) {
        *why = L"refused";
        return 0;
    }
    strcpy(t_startMap, f);
    lstrcpynA(t_boot, boot, sizeof(t_boot));
    t_startTeam = team;
    t_started++;
    t_map[0] = 0;
    t_custom = t_world = t_edReady = 0;
    return 1;
}
static void Loaded(void)
{
    const char *p = strstr(t_boot, "    wf_ed = ");
    strcpy(t_map, t_startMap);
    t_custom = t_world = 1;
    t_edReady = p ? atoi(p + 12) : 0;
}
int Py_EvalInt(const char *e, int def) { return !strcmp(e, "wf_ed") ? t_edReady : def; }
int Py_EvalStr(const char *e, char *o, int cap) { (void)e; lstrcpynA(o, "", cap); return 1; }
int World_Ready(void) { return t_world; }
int World_OnWater(float x, float z) { (void)z; return x > 900 && x < 1000; }
static float GY(float x, float z) { return 40 + 10 * sinf(x / 90) * cosf(z / 70); }
int World_Ground(float x, float z, float *y) { *y = GY(x, z); return t_world && x > 0 && z > 0 && x < 1536 && z < 1536; }
int World_MapRect(float *a, float *b, float *c, float *d) { *a = *b = 100; *c = 1400; *d = 1300; return 1; }
static float t_zx = 1, t_zy = 1;        /* pixels per metre */
int World_FromScreen(int x, int y, float w[3]) { w[0] = x / t_zx; w[2] = y / t_zy; w[1] = GY(w[0], w[2]); return y > 20; }
int World_ToScreen(const float w[3], float *x, float *y) { *x = w[0] * t_zx; *y = w[2] * t_zy; return w[0] > 120; }
#ifdef REAL_MISSION     /* pyrun.c */
BOOL PatchJmp(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
#endif
int World_LookAt(const float w[3]) { memcpy(t_look, w, 12); return 1; }

static int t_nd, t_failSave, t_all = 1;
#ifndef REAL_MISSION
/* some of the unit types of mission.c */
#define T3(en, de, kind, us, usn, usc, na, nan, nac, su, sun, suc) \
    { us, { en L" (" usn L")", de L" (" usn L")" }, 1, kind, usc }, { na, { en L" (" nan L")", de L" (" nan L")" }, 2, kind, nac }, \
    { su, { en L" (" sun L")", de L" (" sun L")" }, 3, kind, suc }
#define I3(en, de, suffix, cost) \
    { "US_" suffix, { en, de }, 1, WK_INFANTRY, cost }, { "NATO_" suffix, { en, de }, 2, WK_INFANTRY, cost }, { "USSR_" suffix, { en, de }, 3, WK_INFANTRY, cost }
static const WmUnitType t_ut[] = {
    I3(L"Infantry squad", L"Infanterie (Trupp)", "Squad_Infantry", 650),
    I3(L"Anti-tank squad", L"Panzerabwehr-Infanterie (Trupp)", "Squad_Mechanized", 800),
    I3(L"Sniper", L"Scharfschütze", "Sniper", 500),
    T3(L"Troop carrier", L"Truppentransporter", WK_VEHICLES, "US_HUMWEE", L"Humvee", 550, "NATO_LandRover", L"Land Rover", 550, "USSR_UAZ469", L"UAZ-469", 500),
    T3(L"Armored carrier", L"Transportwagen", WK_VEHICLES, "US_Bradley_APC", L"Bradley", 750, "NATO_Warrior_APC", L"Warrior", 750, "USSR_Bmp_3", L"BMP-3", 750),
    T3(L"Medium tank", L"Mittelschwerer Panzer", WK_TANKS, "US_M60A3", L"M60", 800, "NATO_Chieftain_MkV", L"Chieftain", 800, "USSR_T62", L"T-62", 800),
    T3(L"Heavy tank", L"Schwerer Panzer", WK_TANKS, "US_Tank_Abrahms", L"M1 Abrams", 1200, "NATO_Tank_Leopard2", L"Leopard 2", 1200, "USSR_T80U", L"T-80", 1200),
    T3(L"Heavy artillery", L"Schwere Artillerie", WK_ARTILLERY, "US_M270", L"M270", 1900, "NATO_LARS_SF_2", L"LARS", 1900, "USSR_2S7_Pion", L"2S7 Pion", 1900),
    T3(L"Medium attack helicopter", L"Mittelschwerer Kampfhubschrauber", WK_AIR, "US_AH1_Super_Cobra", L"Super Cobra", 900, "NATO_Gazelle_341", L"Gazelle", 900,
       "USSR_Mi28_Havoc", L"Mi-28", 900) };
#undef T3
#undef I3
const WmUnitType *Wm_UnitTypes(int *n) { *n = N(t_ut); return t_ut; }
const WmUnitType *Wm_UnitType(const char *k)
{
    int i;
    for (i = 0; i < N(t_ut); i++)
        if (!strcmp(t_ut[i].key, k))
            return &t_ut[i];
    return NULL;
}

static const WmPlace t_pl[2] = { { "seattle2", 1, { 714, 798 }, { 745, 600, 75 }, 4, { { 1044, 780 }, { 696, 150 }, { 156, 594 }, { 1344, 804 } } },
                                 { "russia2", 2, { 800, 700 }, { 823, 600, 80 }, 3, { { 1310, 540 }, { 1310, 800 }, { 708, 216 }, { 0, 0 } } } };
const WmPlace *Wm_Place(const char *m) { return !strcmp(m, "seattle2") ? &t_pl[0] : !strcmp(m, "russia2") ? &t_pl[1] : NULL; }
const WmStatus *Wm_Status(void) { static const WmStatus s = { 1, 1 }; return &s; }
void Map_Leave(void) { t_stops++; t_map[0] = 0; t_custom = t_world = 0; }
static WmMission t_drawer;
char *Wm_ToText(const WmMission *m, int *n) { char *s = (char *)malloc(64); t_drawer = *m; strcpy(s, "ticket for the drawer, as long as a text"); s[39] = 0; *n = 39; return s; }
static int t_lost;
int Wm_Lost(void) { return t_lost; }
int Wm_FromText(WmMission *m, const char *t, int n, const wchar_t **err)
{
    if (n != 39 || strncmp(t, "ticket", 6)) {
        *err = L"no text";
        return 0;
    }
    *m = t_drawer;
    return 1;
}
int Share_Encode(const char *t, int n, char **code) { *code = (char *)malloc(n + 6); strcpy(*code, "WIC1-"); memcpy(*code + 5, t, n); (*code)[n + 5] = 0; return n + 5; }
int Share_Decode(const wchar_t *w, char **t, int *n)
{
    int i;
    if (wcsncmp(w, L"WIC", 3))
        return SH_NOCODE;
    if (w[3] == L'2')
        return SH_NEWER;
    if (lstrlenW(w) != 44)
        return SH_BROKEN;
    *t = (char *)malloc(40);
    for (i = 0; i < 40; i++)
        (*t)[i] = (char)w[5 + i];
    *n = 39;
    return SH_OK;
}

#define DISK 300
static WmMission t_disk[DISK], t_played;
static wchar_t t_dname[DISK][64];
static int t_frames, t_dmax = 8;
static const wchar_t k_ex[2][64] = { L"Beispiel Halte die Brücke", L"Beispiel Konvoi" };
void Wm_Default(WmMission *m, const char *map, int mode)
{
    memset(m, 0, sizeof(*m));
    m->mode = mode;
    strcpy(m->name, g_de ? "Neue Mission" : "New mission");
    lstrcpynA(m->map, map, 32);
    m->team = 1;
    m->difficulty = 1;
    m->ap = 4000;
    m->apPerMin = 200;
    m->ta = 50;
    m->waves = 10;
    m->strength = 2;
    m->growth = 20;
    m->pause = 60;
    m->kinds = WK_INFANTRY | WK_VEHICLES | WK_TANKS;
    m->npts = 1;
    m->pts[0].id = 1;
    m->pts[0].kind = WP_START;
    strcpy(m->pts[0].name, "Start");
    m->pts[0].x = m->pts[0].z = 714;
    m->pts[0].r = 30;
    if (mode == WM_SURVIVAL && Wm_Place(map)) {
        const WmPlace *pl = Wm_Place(map);
        int i;
        for (i = 0; i <= pl->nspawn; i++) {
            m->pts[m->npts].id = m->npts + 1;
            m->pts[m->npts].kind = i ? WP_SPAWN : WP_ZONE;
            sprintf(m->pts[m->npts].name, "P%d", i);
            m->pts[m->npts].x = (float)(i ? pl->spawn[i - 1][0] : pl->hold[0]);
            m->pts[m->npts].z = (float)(i ? pl->spawn[i - 1][1] : pl->hold[1]);
            m->pts[m->npts++].r = 40;
        }
        m->holdZone = 2;
    }
}
int Wm_List(wchar_t (*n)[64], int max)
{
    int i, k;
    for (i = 0; i < t_nd && i < max - 2; i++)
        lstrcpyW(n[i], t_dname[i]);
    for (k = 0; k < 2 && i < max; k++)
        lstrcpyW(n[i++], k_ex[k]);
    return i;
}
int Wm_Dir(wchar_t *out, int cap) { lstrcpynW(out, L"C:\\Missions", cap); return 1; }
void Wm_Frame(void) { t_frames++; if (!t_custom) t_playing = 0; }
static int DiskFind(const wchar_t *n)
{
    int i;
    for (i = 0; i < t_nd; i++)
        if (!lstrcmpiW(n, t_dname[i]))
            return i;
    return -1;
}
static DWORD FakeAttr(const wchar_t *path)
{
    wchar_t n[64];
    Check(!wcsncmp(path, L"C:\\Missions\\", 12), "asks for a file outside the folder: %s", U(path));
    lstrcpynW(n, path + 12, 64);
    if (wcsstr(n, L".wfm"))
        *wcsstr(n, L".wfm") = 0;
    return DiskFind(n) >= 0 ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
static BOOL FakeAttrEx(const wchar_t *path, WIN32_FILE_ATTRIBUTE_DATA *a)
{
    memset(a, 0, sizeof(*a));
    GetSystemTimeAsFileTime(&a->ftLastWriteTime);
    return FakeAttr(path) != INVALID_FILE_ATTRIBUTES;
}
static void FakeName(const wchar_t *path, wchar_t n[64])
{
    FakeAttr(path);
    lstrcpynW(n, path + 12, 64);
    if (wcsstr(n, L".wfm"))
        *wcsstr(n, L".wfm") = 0;
}
static BOOL FakeMove(const wchar_t *a, const wchar_t *b)
{
    wchar_t x[64], y[64];
    int i, j;
    FakeName(a, x);
    FakeName(b, y);
    i = DiskFind(x);
    j = DiskFind(y);
    if (i < 0 || (j >= 0 && j != i) || t_failSave)
        return FALSE;
    lstrcpynW(t_dname[i], y, 64);
    return TRUE;
}
static BOOL FakeCopy(const wchar_t *a, const wchar_t *b)
{
    wchar_t x[64], y[64];
    int i;
    FakeName(a, x);
    FakeName(b, y);
    i = DiskFind(x);
    if (i < 0 || DiskFind(y) >= 0 || t_nd == t_dmax || t_failSave)
        return FALSE;
    t_disk[t_nd] = t_disk[i];
    lstrcpynW(t_dname[t_nd++], y, 64);
    return TRUE;
}
int Wm_Load(WmMission *m, const wchar_t *n, const wchar_t **err)
{
    int i = DiskFind(n);
    if (i < 0 && (!wcscmp(n, k_ex[0]) || !wcscmp(n, k_ex[1]))) {
        Wm_Default(m, "russia2", WM_STORY);
        strcpy(m->name, "Halte die Brücke");
        return 1;
    }
    if (i < 0) {
        *err = L"no file";
        return 0;
    }
    *m = t_disk[i];
    return 1;
}
int Wm_Save(const WmMission *m, const wchar_t *n, const wchar_t **err)
{
    int i = DiskFind(n);
    Check(wcscmp(n, k_ex[0]) && wcscmp(n, k_ex[1]), "saved over an example");
    Check(n[0] && lstrlenW(n) < 62 && !wcspbrk(n, L"\\/:*?\"<>|") && n[0] != L' ' && n[0] != L'.', "file name '%s'", U(n));
    if (t_failSave || (i < 0 && t_nd == t_dmax)) {
        *err = L"disk full";
        return 0;
    }
    if (i < 0) {
        i = t_nd++;
        lstrcpynW(t_dname[i], n, 64);
    }
    t_disk[i] = *m;
    return 1;
}
int Wm_Delete(const wchar_t *n)
{
    int i = DiskFind(n);
    Check(wcscmp(n, k_ex[0]) && wcscmp(n, k_ex[1]), "deletes an example");
    if (i < 0)
        return 0;
    t_nd--;
    memmove(&t_disk[i], &t_disk[i + 1], (t_nd - i) * sizeof(t_disk[0]));
    memmove(t_dname[i], t_dname[i + 1], (t_nd - i) * sizeof(t_dname[0]));
    return 1;
}
int Wm_Check(const WmMission *m, wchar_t *why, int cap)
{
    int i;
    why[0] = 0;
    for (i = 0; i < m->npts && m->pts[i].kind != WP_START; i++)
        ;
    if (i == m->npts)
        lstrcpynW(why, L"Es fehlt ein Startpunkt.", cap);
    for (i = 0; i < m->ntrig && !why[0]; i++)
        if (m->trig[i].cond == WC_GROUP_DEAD && m->trig[i].ref == REF_ALL && !t_all)
            lstrcpynW(why, L"Beim Block ist die Bedingung unvollständig", cap);
    return !why[0];
}
int Wm_Play(const WmMission *m, const wchar_t **err)
{
    if (t_refuse) {
        *err = L"refused";
        return 0;
    }
    t_played = *m;
    t_playing = t_custom = t_world = 1;
    strcpy(t_map, m->map);
    return 1;
}
static int t_playAt;
int Wm_PlayAt(const WmMission *m, int sec, const wchar_t **err) { t_playAt = sec; return Wm_Play(m, err); }
int Wm_Playing(void) { return t_playing; }
void Wm_Stop(void) { t_stops++; t_playing = 0; }
#else
int Py_Ready(void) { return 1; }
int Cheat_AnyUsed(void) { return 0; }
void Map_Leave(void) { t_stops++; t_map[0] = 0; t_custom = t_world = 0; }
void Menu_SetHud(const wchar_t *a, const wchar_t *b, float bar) { (void)a; (void)b; (void)bar; }
int Gt_Objective(const char *n, const wchar_t *t, const wchar_t *l) { (void)n; (void)t; (void)l; return 1; }
int Gt_Message(const wchar_t *t, const wchar_t *s, const char *p, const char *snd, float secs, int id) { (void)t; (void)s; (void)p; (void)snd; (void)secs; (void)id; return 1; }
void Gt_Clear(void) { }
void Real_SetDir(const wchar_t *dir);   /* out/b20_E/real_mission.c */
#endif

/* is the struct sound? (written apart from Repair) */
static int HasId(const int *first, int stride, int cnt, int v)
{
    int i;
    for (i = 0; i < cnt; i++)
        if (*(const int *)((const char *)first + i * stride) == v)
            return 1;
    return 0;
}

static int RefOk(const WmMission *m, int what, int id)
{
    return id == 0 || (what == 1 && HasId(&m->pts[0].id, sizeof(WmPoint), m->npts, id)) ||
           (what == 2 && HasId(&m->groups[0].id, sizeof(WmGroup), m->ngroups, id)) ||
           (what == 3 && HasId(&m->trig[0].id, sizeof(WmTrigger), m->ntrig, id));
}

static const char *Wrong(const WmMission *m)
{
    static const int cref[WC_COUNT] = { 0, 2, 2, 1, 1, 1, 0, 0, 3, 2 }, aref[WT_COUNT] = { 2, 2, 0, 1, 3, 3, 0, 0, 1, 0, 1, 0, 0 };
    static char e[120];
    int i, j, starts = 0, drops = 0;
#define BADIF(c, ...) if (c) { sprintf(e, __VA_ARGS__); return e; }
#define ENDS(s) (memchr(s, 0, sizeof(s)) != NULL)
    BADIF(!ENDS(m->name) || !ENDS(m->author) || !ENDS(m->text) || !ENDS(m->map), "string without end")
    BADIF(m->npts < 0 || m->npts > WM_MAXPTS || m->ngroups < 0 || m->ngroups > WM_MAXGROUPS || m->ntrig < 0 || m->ntrig > WM_MAXTRIG, "counts")
    BADIF(m->team < 1 || m->team > 3 || m->difficulty < 0 || m->difficulty > 2 || m->strength < 1 || m->strength > 5 || m->mode < 0 || m->mode > 1, "enums")
    BADIF((m->kinds & ~31) || !RefOk(m, 1, m->holdZone), "kinds / holdZone")
    for (i = 0; i < m->npts; i++) {
        const WmPoint *p = &m->pts[i];
        BADIF(p->id < 1 || p->kind < 0 || p->kind >= WP_COUNT || !ENDS(p->name) || !(p->r > 0) || !(p->x > -1e5 && p->x < 1e5), "point %d", i)
        starts += p->kind == WP_START;
        drops += p->kind == WP_DROPZONE;
        BADIF(HasId(&m->pts[0].id, sizeof(*p), i, p->id), "point id twice")
    }
    BADIF(starts > 1 || drops > 1, "two starts / drop zones")
    for (i = 0; i < m->ngroups; i++) {
        const WmGroup *g = &m->groups[i];
        BADIF(g->id < 1 || !ENDS(g->name) || g->side < 0 || g->side >= WS_COUNT || g->order < 0 || g->order >= WO_COUNT || g->behave < 0 ||
              g->behave >= WB_COUNT || g->arrive < 0 || g->arrive >= WA_COUNT || g->nunits < 0 || g->nunits > WM_MAXUNITS || (g->atStart & ~1), "group %d", i)
        BADIF(!RefOk(m, 1, g->spawn) || !RefOk(m, 1, g->target), "group %d: point dangles", i)
        for (j = 0; j < g->nunits; j++)
            BADIF(!ENDS(g->units[j].type) || !Wm_UnitType(g->units[j].type) || g->units[j].count < 1 || g->units[j].count > 24, "group %d unit %d", i, j)
        BADIF(HasId(&m->groups[0].id, sizeof(*g), i, g->id), "group id twice")
    }
    for (i = 0; i < m->ntrig; i++) {
        const WmTrigger *t = &m->trig[i];
        BADIF(t->id < 1 || !ENDS(t->name) || t->cond < 0 || t->cond >= WC_COUNT || t->nact < 0 || t->nact > WM_MAXACT || t->n < 0 || (t->repeat & ~1), "trigger %d", i)
        BADIF(!RefOk(m, cref[t->cond], t->ref) && !(t->ref == REF_ALL && t->cond == WC_GROUP_DEAD), "trigger %d: condition dangles", i)
        BADIF(t->cond == WC_GROUP_IN && !RefOk(m, 1, t->n), "trigger %d: zone dangles", i)
        for (j = 0; j < t->nact; j++) {
            const WmAction *a = &t->act[j];
            BADIF(a->kind < 0 || a->kind >= WT_COUNT || !ENDS(a->text) || a->n < 0, "trigger %d action %d", i, j)
            BADIF(!RefOk(m, aref[a->kind], a->ref) || !RefOk(m, a->kind == WT_ORDER ? 1 : 0, a->ref2), "trigger %d action %d dangles", i, j)
            BADIF((a->kind == WT_ORDER && a->n >= WO_COUNT) || (a->kind == WT_STRIKE && a->n > 2), "trigger %d action %d: n", i, j)
        }
        BADIF(HasId(&m->trig[0].id, sizeof(*t), i, t->id), "trigger id twice")
    }
    return NULL;
}

/* driving the page */
static UiRow R[UI_MAXROWS];
static int nR;

static void Frame(void)
{
    static UiMark m[UI_MAXMARKS + 1];
    const wchar_t *c;
    int i, j, n;
    t_now += 16;
#ifdef REAL_MISSION
    Wm_Frame();
#endif
    Editor_Frame();
    memset(R, 0xEE, sizeof(R));
    nR = t_page->rows(R, UI_MAXROWS);
    c = t_page->crumb();
    Check(!c || (c[0] && lstrlenW(c) < 96), "crumb");
    Check(nR > 0 && nR <= UI_MAXROWS, "row count %d", nR);
    for (i = 0; i < nR; i++) {
        const UiRow *r = &R[i];
        Check(wmemchr(r->label, 0, 72) && wmemchr(r->value, 0, 64) && wmemchr(r->desc, 0, 200) && wmemchr(r->risk, 0, 120) && wmemchr(r->key, 0, 16), "row %d: text without end", i);
        Check(r->kind >= UR_HEAD && r->kind <= UR_NOTE && (r->id >= 0) == (r->kind != UR_HEAD && r->kind != UR_NOTE), "row %d: kind / id", i);
        Check((r->kind != UR_CHOICE && r->kind != UR_SLIDER) || (r->n > 0 && r->pos >= 0 && r->pos < r->n), "row %d: position", i);
        for (j = 0; r->id >= 0 && j < i; j++)
            if (R[j].id == r->id)
                Check(0, "row id %d twice (%s)", r->id, U(r->label));
    }
    if (t_marks) {
        m[UI_MAXMARKS].kind = 12345;
        n = t_marks(m, UI_MAXMARKS);
        Check(n >= 0 && n <= UI_MAXMARKS && m[UI_MAXMARKS].kind == 12345, "marks %d", n);
        for (i = 0; i < n; i++)
            Check(m[i].kind >= 0 && m[i].kind <= UM_RING && wmemchr(m[i].text, 0, 32) && m[i].npts >= 0 && m[i].npts <= 24, "mark %d", i);
    }
}

static int Find(const wchar_t *label)
{
    int i;
    for (i = 0; i < nR; i++)
        if (R[i].id >= 0 && wcsstr(R[i].label, label))
            return i;
    return -1;
}

static DWORD Flags(const wchar_t *label)
{
    int i;
    Frame();
    i = Find(label);
    Check(i >= 0, "row '%s' is missing", U(label));
    return i < 0 ? 0 : R[i].flags;
}

static int Do(const wchar_t *label, int op, int v)
{
    int i;
    const char *w;
    Frame();
    i = Find(label);
    if (i < 0 && Cur()->pg == P_HOME && label[1] == L'.') {
        Do(L"Alles als Liste", UO_RUN, 0);
        i = Find(label);
    }
    Check(i >= 0, "row '%s' is missing on page %d", U(label), Cur()->pg);
    if (i < 0)
        return 0;
    Check(!(R[i].flags & URF_NA), "row '%s' is grey: %s", U(label), U(R[i].desc));
    t_now += 4000;
    t_page->act(R[i].id, op, v);
    w = s_have ? Wrong(&s_m) : NULL;
    Check(!w, "after '%s': %s", U(label), w);
    Frame();
    return 1;
}

static int Press(const wchar_t *label) { return Do(label, UO_RUN, 0); }
static void Again(const wchar_t *label)
{
    int i;
    Frame();
    i = Find(label);
    if (i >= 0)
        t_page->act(R[i].id, UO_RUN, 0);
    Frame();
}
static int Type(const wchar_t *label, const wchar_t *text) { lstrcpynW(t_text, text, 64); return Do(label, UO_TEXT, 0); }
static void GoHome(void) { while (t_page->back()) ; }
static const wchar_t *Value(const wchar_t *label)
{
    int i;
    Frame();
    i = Find(label);
    return i < 0 ? L"(missing)" : R[i].value;
}
static void Is(const wchar_t *got, const wchar_t *want, const char *what) { Check(!lstrcmpW(got, want), "%s: '%s' instead of '%s'", what, U(got), U(want)); }
static void Undo_(void) { Press(L"Rückgängig"); }
static void Wait(int frames) { while (frames-- > 0) Frame(); }

static void ShowPage(void)
{
    static const char *const k[] = { "##", "[ ]", "<c>", "=o=", "(b)", "key", "i", ">", "T", "" };
    int i;
    const wchar_t *c;
    Frame();
    c = t_page->crumb();
    printf("\n=== %s ===\n", c ? U(c) : "(start page)");
    for (i = 0; i < nR; i++) {
        const UiRow *r = &R[i];
        printf("%-3s %s%s%s%s\n", k[r->kind], U(r->label), r->value[0] ? "  |  " : "", U(r->value), r->flags & URF_ON ? " *" : "");
        if (r->desc[0])
            printf("        %s%s\n", r->flags & URF_NA ? "(grey) " : "", U(r->desc));
        if (r->risk[0])
            printf("        ! %s\n", U(r->risk));
    }
}

static void Reset(void)
{
    s_have = s_undoN = s_undo0 = s_depth = s_rev = s_savedRev = s_ed = s_test = 0;
    s_file[0] = s_replace[0] = s_renFile[0] = 0;
    s_time = 0;
    s_redoN = s_play = s_menu = s_tab = s_side = s_pane = s_block = s_blkStep = s_mine = s_goCoop = s_openTop = s_evTop = s_prTop = 0;
    s_tested = -1;
    memset(&s_draft, 0, sizeof(s_draft));
    DraftMark(0);
    s_draftRev = -1;
    s_draftTick = t_now;
    t_front = -1;
    t_where = MW_MAIN;
    t_lobbyNo = 0;
    s_wmRev = s_probRev = s_allOk = -1;
    t_all = 1;
    memset(&s_m, 0, sizeof(s_m));
    memset(&s_pk, 0, sizeof(s_pk));
    t_map[0] = t_ovr[0] = 0;
    t_custom = t_world = t_playing = t_nd = t_refuse = t_failSave = 0;
    t_pick = NULL;
    t_open = t_mouse = 1;
}

/* the sample mission, built with clicks only */
static void BuildMission(void)
{
    int i = t_started;
    Press(L"Neue Mission");
    Press(L"Hafen von Seattle");
    Check(t_started == i + 1 && !strcmp(t_startMap, "seattle2") && t_startTeam == 1 && !t_open, "new mission loads its map");
    Wait(20);
    Check(!t_open && s_ed == ED_WAIT, "waits while the map is loading");
    Loaded();
    Wait(40);
    Check(t_open && t_openPage == PG_EDITOR && s_ed == ED_ON, "editor comes back on the empty map");
    Check(strstr(t_ovr, "RevealMap=1") && strstr(t_ovr, "FreeCamera=1") && strstr(t_ovr, "CameraZoom=4"), "free view: %s", t_ovr);
    Press(L"1. Allgemein");
    Type(L"Name der Mission", L"  Hafen in Gefahr ");
    Is(W8(s_m.name), L"Hafen in Gefahr", "name without spaces at the ends");
    Type(L"Gemacht von", L"Käpt'n Blaubär");
    Type(L"Beschreibung", L"Die Sowjets sind im Hafen gelandet. Halte das Lagerhaus, bis");
    Type(L"Beschreibung, Zeile 2", L"die Verstärkung kommt.");
    Is(W8(s_m.text), L"Die Sowjets sind im Hafen gelandet. Halte das Lagerhaus, bis die Verstärkung kommt.", "two lines make one text");
    Do(L"Verstärkungspunkte am Anfang", UO_SET, 6);
    Check(s_m.ap == 3000, "points %d", s_m.ap);
    Do(L"Alle Einheiten zur Auswahl", UO_SET, 1);
    t_page->back();
    Press(L"2. Punkte und Zonen");
    Check(s_m.npts == 1 && s_m.pts[0].kind == WP_START, "a new mission has its start");
    Press(L"Start setzen");
    Check(t_pick != NULL, "picking");
    Click(500, 10);     /* sky */
    Click(50, 400);     /* outside */
    Check(t_pick && s_m.pts[0].x == 714, "bad places are refused");
    Click(950, 400);    /* water */
    Check(t_pick && s_m.pts[0].x == 714 && wcsstr(t_toast, L"Wasser"), "water is refused");
    Click(400, 400);
    Check(!t_pick && s_m.npts == 1 && s_m.pts[0].x == 400, "start moved, picking over");
    Press(L"Auftauchpunkte setzen");
    Click(1200, 300);
    Click(1250, 900);
    RightClick();
    Press(L"Zonen setzen");
    Click(950, 500);
    RightClick();
    Press(L"Wegpunkte setzen");
    Click(700, 450);
    RightClick();
    Check(s_m.npts == 5 && !t_pick, "%d points", s_m.npts);
    Press(L"Zone 1");
    Type(L"Name", L"Lagerhaus");
    Do(L"Größe", UO_SET, 10);
    Check(s_m.pts[3].r == 100.0f, "radius %.0f", s_m.pts[3].r);
    GoHome();
    Press(L"3. Gruppen");
    Press(L"Neue Einheiten für dich");
    Type(L"Name", L"Deine Panzer");
    Press(L"Einheiten hinzufügen");
    Check(Find(L"M1 Abrams") >= 0 && Find(L"T-80") < 0, "only units of the own side");
    Press(L"M1 Abrams");
    Do(L"M1 Abrams", UO_SET, 2);
    t_page->back();
    t_page->back();
    Press(L"Neue Gegner");
    Type(L"Name", L"Panzer Nord");
    Press(L"Einheiten hinzufügen");
    Press(L"T-80");
    t_page->back();
    Press(L"Einheiten hinzufügen");
    Do(L"Anzeigen", UO_SET, 1);
    Check(Find(L"T-80") < 0, "filter by kind");
    Press(L"Infanterie (Trupp)");
    t_page->back();
    Do(L"Auftrag", UO_SET, 1);
    Press(L"Ziel");
    Press(L"Lagerhaus (Zone)");
    Do(L"Von Anfang an da", UO_SET, 0);
    Press(L"Wann kommt sie?");
    Check(s_m.ntrig == 1 && s_m.trig[0].act[0].ref == 2, "event that calls the group");
    GoHome();
    Press(L"4. Ereignisse");
    Press(L"Neues Ereignis");
    Press(L"Nach einer Zeit");
    Press(L"Eine Gruppe ist zerstört");
    Press(L"Was passiert?");
    Press(L"Nachricht zeigen");
    Type(L"Text", L"Die Panzer im Norden sind erledigt. Gut gemacht!");
    t_page->back();
    Press(L"Noch etwas passiert");
    Press(L"Verstärkungspunkte geben");
    GoHome();
    Press(L"4. Ereignisse");
    Press(L"Fertige Vorlagen");
    Press(L"Sieg, wenn alle Gegner");
    t_page->back();
    Press(L"Fertige Vorlagen");
    Press(L"Niederlage, wenn eine Zone");
    Check(!t_pick && s_m.trig[3].ref == 4, "takes the zone that is there");
    GoHome();
}

#ifndef REAL_MISSION
static void TestBuild(void)
{
    const WmGroup *g;
    int i;
    Reset();
    BuildMission();
    Check(!Wrong(&s_m), "mission: %s", Wrong(&s_m));
    g = &s_m.groups[1];
    Check(s_m.ngroups == 2 && g->side == WS_ENEMY && g->order == WO_ATTACK && g->target == 4 && g->spawn == 2 && !g->atStart && g->nunits == 2, "enemy group");
    Check(!strcmp(g->units[0].type, "USSR_T80U") && !strcmp(g->units[1].type, "USSR_Squad_Infantry"), "units %s %s", g->units[0].type, g->units[1].type);
    Check(s_m.groups[0].spawn == 1 && s_m.groups[0].units[0].count == 3, "own group at the start");
    Press(L"4. Ereignisse");
    Is(Value(L"Nach 1 Minute"), L"kommt Gruppe Panzer Nord", "sentence 1");
    Check(!wcsncmp(Value(L"Wenn Gruppe Panzer Nord zerstört ist,"), L"dann Nachricht: „Die Panzer", 26), "sentence 2: %s", U(Value(L"Wenn Gruppe Panzer Nord zerstört ist,")));
    Is(FullSentence(&s_m.trig[1]), L"Wenn Gruppe Panzer Nord zerstört ist, dann Nachricht: „Die Panzer im Norden sind erledigt. Gut gemacht!“ und bekommst du 1000 Verstärkungspunkte.", "full sentence");
    Is(Value(L"Wenn alle Gegner zerstört sind,"), L"dann hast du gewonnen", "sentence 3");
    Is(Value(L"Wenn der Gegner allein in Zone Lagerhaus ist (15 Sekunden lang),"), L"dann hast du verloren", "sentence 4");
    GoHome();
    Is(Value(L"Prüfen"), L"alles gut", "check");
    /* save, test run, back */
    Frame();
    Is(R[0].value, L"ungespeichert", "state before saving");
    Press(L"Speichern");
    Check(t_nd == 1 && !lstrcmpW(t_dname[0], L"Hafen in Gefahr") && !memcmp(&t_disk[0], &s_m, sizeof(s_m)), "saved under the mission's name");
    Is(R[0].value, L"gespeichert", "state after saving");
    Press(L"Testen");
    Check(t_playing && !t_open && !memcmp(&t_played, &s_m, sizeof(s_m)) && !t_ovr[0], "test run gets the mission, no free view of ours");
    t_open = 1;
    i = t_started;
    Press(L"Test beenden und weiter");
    Check(t_started == i + 1 && !t_playing && !t_open && !s_test, "test over, empty map again");
    Loaded();
    Wait(40);
    Check(t_open && s_ed == ED_ON && s_m.npts == 5, "back in the editor");
    Press(L"1. Allgemein");
    Do(L"Schwierigkeit", UO_SET, 2);
    GoHome();
    Press(L"Testen");
    Check(DiskFind(L"Automatische Sicherung") >= 0 && t_playing, "autosave before a test");
    Wm_Stop();
    t_map[0] = 0;
    t_custom = t_world = 0;   /* main menu */
    Frame();
    Check(Find(L"Karte laden") >= 0 && s_m.npts == 5 && Dirty(), "mission is still there in the main menu");
}

static void TestRefs(void)
{
    WmTrigger *t;
    int i;
    Reset();
    BuildMission();
    Step(L"test", 0);
    s_m.holdZone = 4;
    t = &s_m.trig[1];
    t->nact = 4;
    t->act[2].kind = WT_STRIKE;
    t->act[2].ref = 4;
    t->act[3].kind = WT_ORDER;
    t->act[3].n = WO_ATTACK;
    t->act[3].ref = 2;
    t->act[3].ref2 = 4;
    Check(!Wrong(&s_m), "prepared mission: %s", Wrong(&s_m));
    Press(L"2. Punkte und Zonen");
    Do(L"Lagerhaus", UO_DELETE, 0);
    Check(s_m.npts == 4 && !s_m.holdZone && !s_m.groups[1].target && !t->act[2].ref && !t->act[3].ref2 && !s_m.trig[3].ref && t->act[3].ref == 2, "point deleted: references cleared");
    Check(wcsstr(t_toast, L"5 Stellen") != NULL, "told: %s", U(t_toast));
    Undo_();
    Check(s_m.npts == 5 && s_m.holdZone == 4 && s_m.groups[1].target == 4 && s_m.trig[3].ref == 4, "undo brings the references back");
    Press(L"Lagerhaus");
    Do(L"Art", UO_SET, 1);
    Check(s_m.pts[3].kind == WP_ZONE && wcsstr(t_toast, L"Wasser"), "no spawn point on water: %s", U(t_toast));
    s_m.pts[3].x = 800;
    Frame();
    Check(R[Find(L"Art")].n == 4, "no second start to choose: %d kinds", R[Find(L"Art")].n);
    Do(L"Art", UO_SET, 3);
    Check(s_m.pts[3].kind == WP_WAY && !s_m.holdZone && !s_m.trig[3].ref && s_m.groups[1].target == 4 && t->act[2].ref == 4, "zone -> way point");
    Undo_();
    Check(s_m.pts[3].kind == WP_ZONE && s_m.trig[3].ref == 4, "undo");
    GoHome();
    Press(L"3. Gruppen");
    Do(L"Panzer Nord", UO_DELETE, 0);
    Check(s_m.ngroups == 1 && !s_m.trig[0].act[0].ref && !s_m.trig[1].ref && !t->act[3].ref && s_m.trig[2].ref == REF_ALL, "group deleted, 'all enemies' stays");
    GoHome();
    Press(L"Prüfen");
    Check(s_nErr == 3 && s_nTip >= 1 && Find(L"Welche Gruppe kommt?") >= 0 && Find(L"Es gibt keine Gegner") >= 0, "check names the places (%d, %d)", s_nErr, s_nTip);
    Press(L"Welche Gruppe kommt?");
    Check(Cur()->pg == P_ACT && s_nav[s_depth - 1].pg == P_TRIG && s_nav[s_depth - 2].pg == P_CHECK, "jump to the action");
    Undo_();
    Check(s_m.ngroups == 2 && Cur()->pg == P_ACT, "undo inside a sub page");
    GoHome();
    /* goals */
    Press(L"4. Ereignisse");
    Press(L"Neues Ereignis");
    Press(L"Was passiert?");
    Press(L"Neues Ziel");
    Type(L"Text", L"Halte das Lagerhaus");
    t_page->back();
    t_page->back();
    Press(L"Neues Ereignis");
    Press(L"Was passiert?");
    Press(L"Ziel geschafft");
    i = s_m.ntrig - 1;
    Check(s_m.trig[i].act[0].ref == s_m.trig[i - 1].id, "finds the goal by itself");
    Is(ActText(&s_m.trig[i].act[0]), L"ist das Ziel „Halte das Lagerhaus“ geschafft", "goal sentence");
    GoHome();
    Go(P_TRIG, s_m.trig[i - 1].id, 0, 0);
    Do(L"neues Ziel", UO_DELETE, 0);
    Check(s_m.trig[i - 1].nact == 0 && s_m.trig[i].act[0].ref == 0, "goal removed: nobody ticks it off any more");
    Undo_();
    Press(L"Ereignis löschen");
    Check(s_m.trig[i - 1].act[0].ref == 0 && s_m.ntrig == i && Cur()->pg == P_HOME, "event with the goal deleted");
    /* a chain that bites its tail */
    GoHome();
    Step(L"x", 0);
    s_m.trig[0].cond = WC_TRIGGER;
    s_m.trig[0].ref = s_m.trig[1].id;
    s_m.trig[1].cond = WC_TRIGGER;
    s_m.trig[1].ref = s_m.trig[0].id;
    Press(L"Prüfen");
    Check(Find(L"wartet auf sich selbst") >= 0, "endless chain found");
    /* sides */
    GoHome();
    Press(L"1. Allgemein");
    Do(L"Deine Seite", UO_SET, 2);
    Check(s_m.team == 3 && !strcmp(s_m.groups[0].units[0].type, "USSR_T80U") && !strncmp(s_m.groups[1].units[0].type, "US_", 3), "side changed: %s %s", s_m.groups[0].units[0].type, s_m.groups[1].units[0].type);
    GoHome();
    Press(L"3. Gruppen");
    Press(L"Panzer Nord");
    Do(L"Seite", UO_SET, 1);
    Check(s_m.groups[1].side == WS_ALLY && !strncmp(s_m.groups[1].units[0].type, "USSR_", 5), "enemy -> ally: %s", s_m.groups[1].units[0].type);
    Do(L"Auftrag", UO_SET, 4);
    Check(s_m.groups[1].order == WO_FOLLOW && !s_m.groups[1].target && Find(L"Ziel") < 0, "follow needs no target");
}

static void TestUndo(void)
{
    static WmMission snap[40];
    int i;
    Reset();
    BuildMission();
    s_undoN = 0;
    Press(L"1. Allgemein");
    for (i = 0; i < 30; i++) {
        snap[i] = s_m;
        Press(L"Alle Hilfswaffen");
    }
    for (i = 29; i >= 10; i--) {
        Undo_();
        Check(!memcmp(&s_m, &snap[i], sizeof(s_m)), "undo to state %d", i);
    }
    Check(Flags(L"Rückgängig") & URF_NA, "20 steps, then nothing more");
    /* a slider drag is one step */
    snap[0] = s_m;
    Frame();
    for (i = 0; i < 10; i++) {
        t_now += 50;
        t_page->act(R[Find(L"Hilfspunkte am Anfang")].id, UO_SET, i);
    }
    Check(s_undoN == 1, "drag = %d steps", s_undoN);
    Undo_();
    Check(!memcmp(&s_m, &snap[0], sizeof(s_m)), "drag undone at once");
    /* saved state and undo */
    GoHome();
    Press(L"Speichern");
    Check(!Dirty(), "saved");
    Press(L"1. Allgemein");
    Press(L"Alle Hilfswaffen");
    Check(Dirty(), "changed");
    Undo_();
    Check(!Dirty(), "undo leads back to the saved state");
    Press(L"Alle Hilfswaffen");
    GoHome();
    Press(L"Speichern");
    Undo_();
    Check(Dirty(), "older than the file = not saved");
    Press(L"Neue Mission");
    Press(L"Sowjetisches Kraftwerk");
    Check(!strcmp(s_m.map, "seattle2"), "first press only asks: %s", U(t_toast));
    Again(L"Sowjetisches Kraftwerk");
    Check(!strcmp(s_m.map, "russia2") && !s_file[0], "second press: new mission");
    Type(L"Speichern unter", L"Zweite");
    Is(s_file, L"Zweite", "saved as");
    Undo_();
    Check(!strcmp(s_m.map, "seattle2"), "undo to the mission before");
    Is(s_file, L"Hafen in Gefahr", "with its own file");
    Check(t_nd == 2, "%d files", t_nd);
}

static void TestFiles(void)
{
    static const struct { const wchar_t *in, *out; } k[] = {
        { L"Brücke: Teil 1/2?", L"Brücke Teil 12" }, { L"  ..versteckt. ", L"versteckt" }, { L"NUL", L"_NUL" }, { L"com1.txt", L"_com1.txt" },
        { L"Computer", L"Computer" }, { L"Nullpunkt", L"Nullpunkt" }, { L"con", L"_con" }, { L"\\\\:::", L"" }, { L"LPT", L"LPT" } };
    wchar_t n[64];
    int i;
    for (i = 0; i < N(k); i++) {
        FileName(k[i].in, n);
        Is(n, k[i].out, "file name");
    }
    Reset();
    BuildMission();
    Press(L"Speichern");
    Press(L"1. Allgemein");
    Type(L"Name der Mission", L"Anders");
    GoHome();
    Type(L"Speichern unter", L"Zwei");
    Check(t_nd == 2, "two files");
    Type(L"Speichern unter", L"Hafen in Gefahr");
    Check(s_replace[0] && !lstrcmpW(s_file, L"Zwei") && !strcmp(t_disk[0].name, "Hafen in Gefahr"), "does not overwrite without asking");
    Press(L"„Hafen in Gefahr“ ersetzen");
    Check(!s_replace[0] && !strcmp(t_disk[0].name, "Anders"), "replaced");
    Press(L"Öffnen");
    Press(L"Zwei");
    Is(s_file, L"Zwei", "opened");
    Check(!Dirty() && Cur()->pg == P_HOME, "opened = saved state");
    Press(L"1. Allgemein");
    Type(L"Name der Mission", L"Drei");
    GoHome();
    Press(L"Öffnen");
    Press(L"Hafen");
    Is(s_file, L"Zwei", "unsaved: asks first");
    Again(L"Hafen");
    Is(s_file, L"Hafen in Gefahr", "second click opens");
    Press(L"Öffnen");
    Do(L"Hafen", UO_DELETE, 0);
    Check(t_nd == 1 && !s_file[0] && Dirty() && s_have, "file deleted, mission stays");
    GoHome();
    t_failSave = 1;
    Press(L"Speichern");
    Check(!s_file[0] && Dirty(), "saving fails: %s", U(t_toast));
    t_failSave = 0;
    GoHome();
    s_savedRev = s_rev;
    Press(L"Öffnen");
    Check(!(Flags(k_ex[0]) & URF_DELETABLE) && (Flags(L"Zwei") & URF_DELETABLE), "only own files have the x");
    i = t_nd;
    t_page->act(R[Find(k_ex[0])].id, UO_DELETE, 0);
    Check(t_nd == i, "an example cannot be deleted");
    Press(k_ex[0]);
    Check(!strcmp(s_m.map, "russia2") && !s_file[0] && !Dirty(), "example opened: nothing to save yet");
    Type(L"Speichern unter", k_ex[0]);
    Check(t_nd == i && Find(L"ersetzen") < 0 && s_have, "its name is refused: %s", U(t_toast));
    strcpy(s_m.name, "Beispiel Halte die Brücke");
    Press(L"Speichern");
    Check(t_nd == i + 1 && s_file[0] && !Dirty(), "saved as an own mission");
    Is(s_file, L"Beispiel Halte die Brücke 2", "with a name of its own");
    /* broken files: whatever mission.c lets through */
    for (i = 0; i < 4; i++) {
        memset(&t_disk[0], i == 0 ? 0xA5 : i == 1 ? 0x01 : i == 2 ? 0x7F : 0xFF, sizeof(t_disk[0]));
        GoHome();
        s_savedRev = s_rev;
        Press(L"Öffnen");
        Press(L"Zwei");
        Check(s_have && !Wrong(&s_m) && Cur()->pg == P_HOME, "garbage %d is repaired: %s", i, Wrong(&s_m));
        Wait(3);
        Press(L"Prüfen");
    }
}

static void TestLimits(void)
{
    static WmMission full;
    static const wchar_t *const u[] = { L"", L"", L"UAZ-469", L"BMP-3", L"T-62", L"Mi-28" };
    wchar_t lab[32];
    int i, j, k;
    Reset();
    BuildMission();
    Press(L"2. Punkte und Zonen");
    Press(L"Zonen setzen");
    for (i = 0; i < 80 && t_pick; i++)
        Click(200 + i * 5, 700);
    Check(s_m.npts == 64 && !t_pick, "%d points, then it stops", s_m.npts);
    Check((Flags(L"Zonen setzen") & URF_NA) && !(Flags(L"Start setzen") & URF_NA) && nR < UI_MAXROWS, "%d rows; the start can still be moved", nR);
    printf("64 points: %d rows\n", nR);
    GoHome();
    Press(L"3. Gruppen");
    for (i = 0; i < 46; i++) {
        Press(i & 1 ? L"Neue Gegner" : L"Neue Freunde");
        t_page->back();
    }
    Check(s_m.ngroups == 48 && (Flags(L"Neue Gegner") & URF_NA) && nR < UI_MAXROWS, "%d groups, %d rows", s_m.ngroups, nR);
    Press(L"Panzer Nord");
    Check(Flags(L"Gruppe verdoppeln") & URF_NA, "no copy when full");
    for (k = s_m.groups[1].nunits; k < 6; k++) {
        Press(L"Einheiten hinzufügen");
        Press(u[k]);
        t_page->back();
    }
    Check(s_m.groups[1].nunits == 6 && (Flags(L"Einheiten hinzufügen") & URF_NA), "6 kinds of units");
    GoHome();
    Press(L"4. Ereignisse");
    for (i = s_m.ntrig; i < 48; i++) {
        Press(L"Neues Ereignis");
        t_page->back();
    }
    Check(s_m.ntrig == 48 && (Flags(L"Neues Ereignis") & URF_NA) && (Flags(L"Fertige Vorlagen") & URF_NA) && nR < UI_MAXROWS, "%d events, %d rows", s_m.ntrig, nR);
    Press(L"Wenn Gruppe Panzer Nord");
    for (i = s_m.trig[1].nact; i < 4; i++) {
        Press(L"Noch etwas passiert");
        Press(L"Nachricht zeigen");
        for (k = 0; k < 12; k++) {
            _snwprintf(lab, 32, k ? L"Text, Zeile %d" : L"Text", k + 1);
            Frame();
            if (Find(lab) < 0)
                break;
            Type(lab, L"Überall fährt die größte Übung des Jahres, äußerst mühselig ok");
        }
        t_page->back();
    }
    i = (int)strlen(s_m.trig[1].act[3].text);
    Check(i < 200 && i > 150 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s_m.trig[1].act[3].text, -1, NULL, 0) > 0, "long message: %d bytes, cut between letters", i);
    Check(Flags(L"Noch etwas passiert") & URF_NA, "4 actions");
    GoHome();
    Press(L"Prüfen");
    Check(nR <= UI_MAXROWS, "%d rows of problems", nR);
    full = s_m;
    for (i = 0; i < s_m.npts; i++)
        memset(s_m.pts[i].name, 'W', 39);
    for (i = 0; i < s_m.ngroups; i++)
        memset(s_m.groups[i].name, 'W', 39);
    for (i = 0; i < s_m.ntrig; i++)
        memset(s_m.trig[i].name, 'W', 39);
    Repair();
    for (k = 0; k < 2; k++) {
        g_de = k;
        s_rev = ++s_revMax;
        for (i = P_HOME; i <= P_REF; i++)
            for (j = 0; j < (i == P_REF ? 7 : 1); j++) {
                GoHome();
                if (i)
                    Go(i, 2, 0, j);
                Frame();
            }
    }
    g_de = 1;
    Check(!Wrong(&s_m), "full mission: %s", Wrong(&s_m));
    s_m = full;
}

static void TestPick(void)
{
    static UiMark m[UI_MAXMARKS];
    int i, n, lines;
    Reset();
    BuildMission();
    Press(L"3. Gruppen");
    Press(L"Panzer Nord");
    Press(L"Taucht auf bei");
    Press(L"Neuen Punkt setzen");
    Click(1100, 1100);
    Check(!t_pick && s_m.npts == 6 && s_m.groups[1].spawn == s_m.pts[5].id && s_m.pts[5].kind == WP_SPAWN && Cur()->pg == P_GRP, "new spawn point taken at once");
    Undo_();
    Check(s_m.npts == 5 && s_m.groups[1].spawn == 2, "one step back");
    GoHome();
    Press(L"2. Punkte und Zonen");
    Press(L"Auftauchpunkt 1");
    n = t_marks ? t_marks(m, UI_MAXMARKS) : 0;
    Check(n == 0, "marks only together with the page");
    Frame();
    t_page->crumb();
    n = t_marks ? t_marks(m, UI_MAXMARKS) : 0;
    for (i = lines = 0; i < n; i++)
        lines += m[i].kind == UM_LINE;
    Check(n > 6 && m[0].sel && m[0].kind == UM_ICON && m[0].icon == IC_SPAWN && m[0].col == COL_ENEMY && m[1].kind == UM_RING && m[1].sel && m[1].npts == 24 && lines == 1, "marks: selected point first, its ring, %d in all, %d lines", n, lines);
    Press(L"Verschieben");
    Click(1300, 1200);
    Check(s_m.pts[1].x == 1300 && s_m.pts[1].z == 1200, "moved");
    Press(L"Auf der Karte zeigen");
    Check(t_look[0] == 1300 && t_pick, "camera and view without the panel");
    Click(10, 900);
    Check(t_pick != NULL, "click beside the symbols goes on");
    Click(400, 400 - 24);
    Check(!t_pick && Cur()->pg == P_PT && Cur()->id == 1, "click on the flag opens the start");
    /* templates that ask for a place */
    GoHome();
    Press(L"2. Punkte und Zonen");
    Do(L"Lagerhaus", UO_DELETE, 0);
    GoHome();
    Press(L"4. Ereignisse");
    Press(L"Fertige Vorlagen");
    Press(L"Sieg, wenn du eine Zone");
    Check(t_pick != NULL, "asks for the zone");
    RightClick();
    Check(s_m.trig[s_m.ntrig - 1].ref == 0 && Cur()->pg == P_TRIG, "cancelled: event stays without zone");
    t_page->back();
    Press(L"Fertige Vorlagen");
    Press(L"Niederlage, wenn eine Zone");
    Click(600, 600);
    Check(!t_pick && Pt(s_m.trig[s_m.ntrig - 1].ref) && Pt(s_m.trig[s_m.ntrig - 1].ref)->kind == WP_ZONE, "zone placed for the event");
    t_page->back();
    Press(L"Fertige Vorlagen");
    Press(L"Gegner greifen nach 60");
    Check(s_m.ngroups == 3 && !strcmp(s_m.groups[2].name, "Angreifer") && s_m.groups[2].nunits == 2 && s_m.groups[2].spawn && !s_m.groups[2].atStart, "attack: new group because the other one has its event");
    Is(FullSentence(&s_m.trig[s_m.ntrig - 1]), L"Nach 1 Minute kommt Gruppe Angreifer und Nachricht: „Der Gegner greift an!“.", "attack sentence");
    /* the map goes away while placing */
    GoHome();
    Press(L"2. Punkte und Zonen");
    Press(L"Zonen setzen");
    t_map[0] = 0;
    t_world = 0;
    i = s_m.npts;
    Click(500, 500);
    Check(!t_pick && s_m.npts == i, "map gone: picking ends");
    Frame();
    Check(!t_marks, "no marks without the map");
    Check(Flags(L"Zonen setzen") & URF_NA, "grey without the map");
    t_page->act(R[Find(L"Zonen setzen")].id, UO_RUN, 0);
    Check(!t_pick, "grey row does nothing");
    /* no mouse in the menu */
    strcpy(t_map, "seattle2");
    t_world = 1;
    t_mouse = 0;
    Press(L"Zonen setzen");
    Check(!s_pk.mode, "no mouse: nothing hangs");
    t_mouse = 1;
    t_custom = 0;
    strcpy(t_map, "russia2");
    GoHome();
    i = t_started;
    Press(L"Karte laden");
    Check(t_started == i && wcsstr(t_toast, L"laufende Mission"), "asks first: %s", U(t_toast));
    Check(Flags(L"Karte laden") & URF_ARMED, "button waits");
    Again(L"Karte laden");
    Check(t_started == i + 1, "second press loads");
    Loaded();
    t_edReady = 0;
    Wait(1200);
    Check(s_ed == ED_ON, "goes on without the script's answer");
    t_refuse = 1;
    t_custom = 0;
    strcpy(t_map, "russia2");
    Press(L"Karte laden");
    Again(L"Karte laden");
    Is(t_toast, L"refused", "reason shown");
}

/* a mission.c that knows single groups only */
static void TestNoAll(void)
{
    int i;
    Reset();
    t_all = 0;
    BuildMission();
    Check(s_allOk == 0 && s_m.trig[2].cond == WC_GROUP_DEAD && s_m.trig[2].ref == 2, "template takes the only enemy group: %d", s_m.trig[2].ref);
    Press(L"4. Ereignisse");
    Press(L"Wenn Gruppe Panzer Nord zerstört ist,");
    Press(L"Eine Gruppe ist zerstört");
    Check(Find(L"Alle Gegner") < 0, "no such condition");
    GoHome();
    Press(L"3. Gruppen");
    Press(L"Neue Gegner");
    GoHome();
    Press(L"4. Ereignisse");
    Press(L"Fertige Vorlagen");
    Check(Flags(L"Sieg, wenn alle Gegner") & URF_NA, "two enemy groups: grey with a reason");
    i = s_m.trig[2].ref;
    s_m.trig[2].ref = REF_ALL;   /* from a file */
    s_rev = ++s_revMax;
    GoHome();
    Check(!wcsstr(Value(L"Prüfen"), L"alles gut"), "the check tells it");
    s_m.trig[2].ref = i;
}

static void TestTexts(void)
{
    int l, i, j, k, cuts = 0, rows = 0;
    for (l = 0; l < 2; l++) {
        g_de = 1;
        Reset();
        BuildMission();
        strcpy(s_m.trig[1].act[0].text, "Gut gemacht!");
        g_de = l;
        s_m.mode = WM_SURVIVAL;
        for (i = P_HOME; i <= P_REF; i++)
            for (j = 0; j < (i == P_REF ? 7 : i == P_TRIG || i == P_GRP ? WC_COUNT : i == P_ACT ? WT_COUNT : 1); j++) {
                if (i == P_ACT) {
                    s_m.trig[1].act[0].kind = j;
                    s_m.trig[1].act[0].ref = k_act[j].ref == RT_GROUP ? 2 : k_act[j].ref == RT_POINT || k_act[j].ref == RT_ZONE ? 4 : 0;
                }
                if (i == P_TRIG) {
                    s_m.trig[1].cond = j;
                    s_m.trig[1].ref = k_cond[j].ref == RT_GROUP ? 2 : k_cond[j].ref == RT_ZONE ? 4 : k_cond[j].ref == RT_TRIG ? 1 : 0;
                    s_m.trig[1].n = j == WC_GROUP_IN ? 4 : 90;
                }
                if (i == P_GRP) {
                    s_m.groups[1].side = j % 3;
                    s_m.groups[1].order = j % WO_COUNT;
                    s_m.groups[1].behave = j % WB_COUNT;
                }
                s_rev = ++s_revMax;
                GoHome();
                if (i)
                    Go(i, i == P_PT ? 4 : 2, 0, j);
                Frame();
                for (k = 0; k < nR; k++) {
                    const UiRow *r = &R[k];
                    int n = lstrlenW(r->desc);
                    rows++;
                    if (wcschr(r->label, 0x2026) || (wcschr(r->value, 0x2026) && i != P_TRIGS) || wcschr(r->risk, 0x2026) || (n && r->desc[n - 1] == 0x2026)) {
                        cuts++;
                        printf("cut (%s, page %d/%d): %s | %s | %s\n", l ? "de" : "en", i, j, U(r->label), U(r->value), U(r->desc));
                    }
                    if (!l && (wcspbrk(r->label, L"äöüßÄÖÜ„") || wcspbrk(r->desc, L"äöüßÄÖÜ„") || wcspbrk(r->value, L"äöüßÄÖÜ„")) &&
                        !wcsstr(r->value, L"Käpt") && !wcsstr(r->value, L"Verst") && !wcsstr(r->value, L"Wenn") && !wcsstr(r->label, L"Undo") && !wcsstr(r->label, L"Beispiel"))
                        Check(0, "German in the English page %d: %s / %s / %s", i, U(r->label), U(r->value), U(r->desc));
                }
            }
    }
    g_de = 1;
    Check(!cuts, "%d texts are too long", cuts);
    printf("texts: %d rows looked at\n", rows);
}

#else
static int c_both, c_none, c_ours, c_theirs;
static void Compare(void)
{
    static wchar_t seen[12][200];
    static int nseen;
    wchar_t why[200];
    int ok, i, k;
    s_probRev = -1;
    RunCheck();
    ok = Wm_Check(&s_m, why, 200);
    if (ok && !s_nErr)
        c_none++;
    else if (!ok && s_nErr)
        c_both++;
    else if (s_nErr) {
        c_ours++;
        for (i = 0; i < s_nProb && s_prob[i].tip; i++)
            ;
        if (c_ours < 6)
            printf("only the editor complains: %s\n", U(s_prob[i].text));
    } else {
        c_theirs++;
        for (k = 0; k < nseen && wcsncmp(seen[k], why, 9); k++)
            ;
        if (k == nseen && nseen < 12) {
            wcscpy(seen[nseen++], why);
            printf("only mission.c complains: %s\n", U(why));
        }
    }
}

static void SaveText(const char *file, const char *t)
{
    FILE *f = fopen(file, "wb");
    if (f) {
        fwrite(t, strlen(t), 1, f);
        fclose(f);
    }
}

static void TestReal(const char *out)
{
    static WmMission a;
    wchar_t why[200];
    char *x, *y, path[MAX_PATH];
    int i, n;
    Reset();
    BuildMission();
    printf("mission.c knows 'all enemies': %s\n", s_allOk == 1 ? "yes" : "no");
    RunCheck();
    Check(Wm_Check(&s_m, why, 200) && !s_nErr, "the mission built by clicks can be played: %s", U(why));
    Press(L"Speichern");
    Check(s_file[0] && !Dirty(), "saved: %s", U(t_toast));
    a = s_m;
    x = Wm_ToText(&a, &n);
    Press(L"Neue Mission");
    Press(L"Sowjetisches Kraftwerk");
    Loaded();
    Wait(40);
    Press(L"Öffnen");
    Press(L"Hafen in Gefahr");
    y = Wm_ToText(&s_m, &n);
    Check(x && y && !strcmp(x, y) && !strcmp(s_m.map, "seattle2"), "saved and read again: the same mission");
    free(x);
    free(y);
    Loaded();
    Wait(40);
    x = Wm_ToBoot(&s_m, 1);
    Check(x != NULL, "boot text");
    sprintf(path, "%s\\boot_ed.py", out);
    if (x)
        SaveText(path, x);
    free(x);
    Press(L"Testen");
    Check(!t_open && !Wm_Playing(), "test asked for: %s", U(t_toast));
    Wait(5);
    Loaded();
    Wait(40);
    Check(Wm_Playing() && strstr(t_ovr, "DropZoneAnywhere") && !strstr(t_ovr, "FreeCamera"), "test runs: %s", t_ovr);
    t_open = 1;
    Press(L"Test beenden");
    Check(!Wm_Playing() && !t_ovr[0] && !t_open, "test over at once");
    Loaded();
    Wait(40);
    Check(t_open && s_ed == ED_ON && !Wm_Playing() && strstr(t_ovr, "FreeCamera"), "back on the empty map: %s", t_ovr);
    Press(L"Testen");
    Loaded();
    Wait(40);
    Check(Wm_Playing(), "second test");
    Map_Leave();
    Wait(5);
    Check(!Wm_Playing() && Find(L"Karte laden") >= 0, "left to the main menu");
    /* examples */
    for (i = 0; ; i++) {
        const wchar_t *t;
        if (!Wm_Example(i, NULL, &t))
            break;
        s_savedRev = s_rev;
        GoHome();
        Press(L"Öffnen");
        Press(t);
        RunCheck();
        Check(Wm_Check(&s_m, why, 200) && !s_nErr && !s_file[0] && !Dirty() && !Wrong(&s_m), "example %s: %s", U(t), U(why));
        for (n = 0; n < s_nProb; n++)
            printf("example %s, hint: %s\n", U(t), U(s_prob[n].text));
        Press(L"4. Ereignisse");
        ShowPage();
        GoHome();
        Press(L"Speichern");
        Check(s_file[0] && lstrcmpW(s_file, t), "changed example saved as %s", U(s_file));
        GoHome();
    }
    Check(i > 0, "%d examples", i);
}
#endif

/* random clicks */
static unsigned t_seed = 1;
static int Rnd(int n)
{
    t_seed = t_seed * 1103515245u + 12345u;
    return (int)((t_seed >> 8) & 0x7FFFFF) % n;
}

static void RandomText(void)
{
    static const wchar_t k[] = L"aZ 9äß„“…€%\\/:\"'=[]\t\x1F" L"600?s%n";
    int i, n = Rnd(4) ? Rnd(20) : Rnd(64);
    for (i = 0; i < n; i++)
        t_text[i] = Rnd(40) ? k[Rnd(N(k) - 1)] : (wchar_t)(1 + Rnd(0xFFFE));
    t_text[n] = 0;
}

static void Fuzz(int n, unsigned seed)
{
    int i, k, acts = 0, maxP = 0, maxG = 0, maxT = 0, plays = 0, visits[P_REF + 1] = { 0 };
    const char *w;
    Reset();
    g_de = 1;
    t_seed = seed;
    for (i = 0; i < n && t_bad < 20; i++) {
        Frame();
        visits[Cur()->pg]++;
        t_now += Rnd(1500);
        plays += Wm_Playing();
        if (t_pick && Rnd(10)) {
            if (Rnd(12))
                Click(Rnd(1600) - 20, Rnd(1400) - 20);
            else
                RightClick();
        } else if (!Rnd(400)) {
            k = Rnd(5);
            if (k == 0) {
                t_map[0] = 0;
                t_custom = t_world = t_playing = 0;
            } else if (k == 1 || k == 2) {
                strcpy(t_map, s_have && k == 2 && Map_Find(s_m.map) >= 0 ? s_m.map : t_mi[Rnd(3)].folder);
                t_world = 1;
                t_custom = Rnd(2);
                t_playing = 0;
            } else if (k == 3) {
                g_de = !g_de;
                t_failSave = !Rnd(4);
                t_refuse = !Rnd(6);
            } else if (t_started && !t_map[0])
                Loaded();
        } else if (s_have && !Rnd(300)) {
            Go(Rnd(P_REF + 1), Rnd(60), Rnd(5), Rnd(8));
        } else if (!Rnd(60)) {
            t_page->back();
        } else if (!Rnd(50)) {
            t_page->act(Rnd(2) ? Rnd(400000) - 100 : R[Rnd(nR)].id, Rnd(8) - 1, Rnd(400) - 200);
        } else {
            const UiRow *r = &R[Rnd(nR)];
            int op, v = 0;
            if (r->id < 0)
                continue;
            if (wcsstr(r->label, TR(L"Undo", L"Rückgängig")) && Rnd(4))
                continue;
            RandomText();
            op = r->kind == UR_TEXT ? UO_TEXT : r->kind == UR_TOGGLE ? UO_SET : r->kind == UR_CHOICE || r->kind == UR_SLIDER ? (Rnd(2) ? UO_SET : UO_STEP) :
                 (r->flags & URF_DELETABLE) && !Rnd(12) ? UO_DELETE : UO_RUN;
            if (op == UO_SET)
                v = r->kind == UR_TOGGLE ? Rnd(2) : Rnd(r->n);
            else if (op == UO_STEP)
                v = Rnd(2) ? 1 : -1;
            if ((wcsstr(r->value, TR(L"Delete", L"Löschen")) || Cur()->pg == P_NEW || Cur()->pg == P_OPEN) && Rnd(8))
                continue;
            t_page->act(r->id, op, v);
            acts++;
            t_open = 1;
            if (t_started && !t_map[0] && Rnd(3))
                Loaded();
        }
        w = s_have ? Wrong(&s_m) : NULL;
        Check(!w, "step %d (seed %u): %s", i, seed, w);
#ifdef REAL_MISSION
        if (s_have && !(i % 50))
            Compare();
#endif
        Check(s_depth >= 0 && s_depth < MAXNAV && s_undoN >= 0 && s_undoN <= NUNDO, "step %d: depth %d, undo %d", i, s_depth, s_undoN);
        maxP = s_m.npts > maxP ? s_m.npts : maxP;
        maxG = s_m.ngroups > maxG ? s_m.ngroups : maxG;
        maxT = s_m.ntrig > maxT ? s_m.ntrig : maxT;
    }
    printf("fuzz (seed %u): %d steps, %d clicks on rows, up to %d points, %d groups, %d events, %d steps during a test run; visits per page:", seed, i, acts, maxP, maxG, maxT, plays);
    for (k = 0; k <= P_REF; k++)
        printf(" %d", visits[k]);
    printf("\n");
    for (k = 0; k <= P_REF; k++)
        Check(visits[k] > 0 || n < 50000, "page %d never seen", k);
    g_de = 1;
}

#ifndef PICS
#include "maptest.inc"
static void MapTests(int fuzz)
{
    TestGen();
    TestGoThere();
    TestNames();
    TestMapFlow();
    TestRedo();
    TestBlocks();
    TestPlan();
    TestEdge();
    TestShare();
    TestOpen();
    TestKeep();
    TestPage();
    TestDraft();
    TestCoop();
    TestCheck();
    TestWaves();
    TestLook();
    printf("map tests: %d checks ok, %d failed\n", t_ok, t_bad);
    fflush(stdout);
    {
        unsigned k;
        for (k = 1; k <= 8; k++)
            FuzzMap(fuzz, k * 7 + (unsigned)fuzz % 97);
    }
}
#endif

#ifndef REAL_MISSION
static void Dump(int de)
{
    int i;
    g_de = 1;
    Reset();
    g_de = de;
    ShowPage();
    g_de = 1;
    BuildMission();
    Press(L"Speichern");
    g_de = de;
    s_rev = ++s_revMax;
    ShowPage();
    ReadFiles();
    for (i = P_NEW; i <= P_REF; i++) {
        GoHome();
        Go(i, i == P_PT ? 4 : 2, 0, RF_COND);
        ShowPage();
    }
}

static void Frames(const char *file)
{
    static const struct { int pg, id, sub, what; } k[] = { { P_HOME, 0, 0, 0 }, { P_PTS, 0, 0, 0 }, { P_GRP, 2, 0, 0 }, { P_TRIGS, 0, 0, 0 }, { P_TRIG, 2, 0, 0 },
        { P_CHECK, 0, 0, 0 }, { P_GEN, 0, 0, 0 }, { P_CONDK, 2, 0, 0 }, { P_UNITADD, 2, 0, 0 }, { P_TEMPL, 0, 0, 0 }, { P_ACT, 2, 0, 0 }, { P_GRPS, 0, 0, 0 } };
    FILE *f = fopen(file, "wb");
    int i, l;
    wchar_t c[96];
    for (l = 1; f && l >= 0; l--) {
        g_de = 1;
        Reset();
        BuildMission();
        Step(L"x", 0);
        s_m.groups[0].nunits = 0;
        s_m.trig[3].ref = 0;
        g_de = l;
        for (i = 0; i < N(k); i++) {
            GoHome();
            if (k[i].pg)
                Go(k[i].pg, k[i].id, k[i].sub, k[i].what);
            Frame();
            memset(c, 0, sizeof(c));
            if (t_page->crumb())
                lstrcpynW(c, t_page->crumb(), 96);
            fwrite(&l, 4, 1, f);
            fwrite(c, sizeof(c), 1, f);
            fwrite(&nR, 4, 1, f);
            fwrite(R, sizeof(UiRow), UI_MAXROWS, f);
        }
    }
    if (f)
        fclose(f);
}

#endif

/* a crash says where (needs the .pdb: et_only.cmd) */
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
static LONG CALLBACK Crash(EXCEPTION_POINTERS *e)
{
    static char b[sizeof(SYMBOL_INFO) + 200];
    SYMBOL_INFO *s = (SYMBOL_INFO *)b;
    STACKFRAME64 f;
    CONTEXT c = *e->ContextRecord;
    HANDLE p = GetCurrentProcess();
    int i;
    if (e->ExceptionRecord->ExceptionCode < 0xC0000000)
        return EXCEPTION_CONTINUE_SEARCH;
    printf("CRASH %08lX\n", e->ExceptionRecord->ExceptionCode);
    SymInitialize(p, NULL, TRUE);
    SymSetOptions(SYMOPT_LOAD_LINES);
    memset(&f, 0, sizeof(f));
    f.AddrPC.Offset = c.Eip;
    f.AddrFrame.Offset = c.Ebp;
    f.AddrStack.Offset = c.Esp;
    f.AddrPC.Mode = f.AddrFrame.Mode = f.AddrStack.Mode = AddrModeFlat;
    for (i = 0; i < 14 && StackWalk64(IMAGE_FILE_MACHINE_I386, p, GetCurrentThread(), &f, &c, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL); i++) {
        IMAGEHLP_LINE64 l;
        DWORD d = 0;
        DWORD64 o = 0;
        memset(&l, 0, sizeof(l));
        l.SizeOfStruct = sizeof(l);
        s->SizeOfStruct = sizeof(*s);
        s->MaxNameLen = 190;
        if (SymFromAddr(p, f.AddrPC.Offset, &o, s))
            printf("  %s %s:%lu\n", s->Name, SymGetLineFromAddr64(p, f.AddrPC.Offset, &d, &l) ? strrchr(l.FileName, '\\') + 1 : "?", l.LineNumber);
    }
    fflush(stdout);
    ExitProcess(99);
}

#ifdef PICS
#include "editscene.inc"
#else
static void NoIni(void) { DeleteFileA(g_ini); }
int main(int argc, char **argv)
{
    AddVectoredExceptionHandler(1, Crash);
    SetConsoleOutputCP(CP_UTF8);
    GetModuleFileNameA(NULL, g_ini, MAX_PATH - 30);
    sprintf(strrchr(g_ini, '\\') + 1, "edtest_%lu.ini", GetCurrentProcessId());
    atexit(NoIni);
    setvbuf(stdout, NULL, argc > 1 ? _IONBF : _IOFBF, 1 << 16);
    Editor_Install();
#ifdef REAL_MISSION
    if (argc > 1) {
        wchar_t d[MAX_PATH];
        sprintf(g_ini, "%s\\test.ini", argv[1]);
        _snwprintf(d, MAX_PATH, L"%hs\\docs\\WicFix\\Missions", argv[1]);
        Real_SetDir(d);
        t_out = argv[1];
        TestReal(argv[1]);
        fflush(stdout);
        MapTests(argc > 3 ? atoi(argv[3]) : 20000);
        fflush(stdout);
        Fuzz(100000, argc > 2 ? (unsigned)atoi(argv[2]) : 1);
        printf("same opinion: %d can be played, %d not; only the editor complains: %d, only mission.c: %d\n", c_none, c_both, c_ours, c_theirs);
        printf("RESULT %d checks ok, %d failed\n", t_ok, t_bad);
    }
    return t_bad;
#else
    if (argc > 1 && !strcmp(argv[1], "dump")) {
        Dump(argc > 2 ? atoi(argv[2]) : 1);
        return t_bad;
    }
    if (argc > 2 && !strcmp(argv[1], "frames")) {
        Frames(argv[2]);
        return t_bad;
    }
    if (argc > 2 && !strcmp(argv[1], "boot")) {
        FILE *f = fopen(argv[2], "wb");
        Reset();
        BuildMission();
        if (f) {
            fwrite(t_boot, strlen(t_boot), 1, f);
            fclose(f);
        }
        return t_bad;
    }
    if (argc > 1 && !strcmp(argv[1], "fuzz")) {
        Fuzz(argc > 2 ? atoi(argv[2]) : 100000, argc > 3 ? (unsigned)atoi(argv[3]) : 1);
        printf("RESULT %d checks ok, %d failed\n", t_ok, t_bad);
        return t_bad;
    }
    if (argc > 1 && !strcmp(argv[1], "map")) {
        MapTests(argc > 2 ? atoi(argv[2]) : 20000);
        printf("RESULT %d checks ok, %d failed\n", t_ok, t_bad);
        return t_bad;
    }
    t_verbose = argc > 1 && !strcmp(argv[1], "v");
    TestBuild();
    TestRefs();
    TestUndo();
    TestFiles();
    TestLimits();
    TestPick();
    TestNoAll();
    TestTexts();
    printf("sizes: mission %u bytes, undo %u KB\n", (unsigned)sizeof(WmMission), (unsigned)(sizeof(s_undo) / 1024));
    printf("page tests: %d checks ok, %d failed\n", t_ok, t_bad);
    fflush(stdout);
    Fuzz(100000, 1);
    MapTests(20000);
    printf("RESULT %d checks ok, %d failed\n", t_ok, t_bad);
    return t_bad;
#endif
}
#endif
