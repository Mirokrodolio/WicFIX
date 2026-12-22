/* writes the frames of the real menu pages */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static BOOL WINAPI FakeMem(MEMORYSTATUSEX *m)
{
    m->ullTotalVirtual = 4096ull << 20;
    m->ullAvailVirtual = (4096ull - 1229) << 20;
    return TRUE;
}
#define GlobalMemoryStatusEx FakeMem
#define main menutest_main
#define REAL_SETTINGS
#include "menutest.c"
#undef main
#include <math.h>
#include "framefile.h"
#include "../mission_int.h"
#include "../share.h"
#ifdef REAL_COOP
void CoopShot(int step);             /* coopshot.c */
#endif

#ifndef REAL_MISSIONS
int Py_Ready(void) { return 0; }
int Py_EvalInt(const char *expr, int def) { (void)expr; return def; }
#else
/* a custom map that starts at once and whose script answers */
static int d_serial;
static float d_cx, d_cz;
static char d_clip[16384];
int Clip_Set(const char *a) { lstrcpynA(d_clip, a, sizeof(d_clip)); return 1; }
wchar_t *Clip_Get(void)
{
    int i, n = (int)strlen(d_clip);
    wchar_t *w = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
    for (i = 0; i <= n; i++)
        w[i] = (unsigned char)d_clip[i];
    return w;
}
int Folder_Open(const wchar_t *d, const wchar_t *f) { (void)d; (void)f; return 1; }
void Real_SetDir(const wchar_t *dir);
/* letter widths of the real renderer, written by "frameshot metrics" */
static float d_adv[8][0x2200];
float Ui_TextW(int f, const wchar_t *s)
{
    float w = 0;
    for (; f >= 0 && f < 8 && s && *s; s++)
        w += d_adv[f][*s < 0x2200 ? *s : '?'];
    return w;
}
int Py_Ready(void) { return t_custom; }
int Py_EvalInt(const char *expr, int def) { return strstr(expr, "wf_ed") ? d_serial : def; }
int Py_EvalStr(const char *expr, char *out, int cap) { (void)expr; (void)cap; out[0] = 0; return 0; }
int Py_Module(const char *n, const char *s, char *e, int c) { (void)n; (void)s; (void)e; (void)c; return 1; }
int Py_ModuleLoading(const char *n, const char *s, char *e, int c) { (void)n; (void)s; (void)e; (void)c; return 0; }
int Py_Quote(const char *u, int uni, char *out, int cap) { (void)uni; _snprintf(out, cap, "'%s'", u); return 1; }
int Map_Start(const char *folder, int diff, int team, const char *boot, const wchar_t **why)
{
    const char *p = boot;
    (void)diff; (void)team; (void)why;
    while ((p = strstr(p, "wf_ed = ")) != NULL) {
        p += 8;
        if (atoi(p))
            d_serial = atoi(p);
    }
    lstrcpynA(t_map, folder, sizeof(t_map));
    t_custom = 1;
    return 1;
}
void Map_Leave(void) { t_custom = 0; }
int World_Ready(void) { return 1; }
int World_OnWater(float x, float z) { (void)x; (void)z; return 0; }
int World_Ground(float x, float z, float *y) { (void)x; (void)z; *y = 0.0f; return 1; }
int World_MapRect(float *a, float *b, float *c, float *d) { *a = *b = 0.0f; *c = *d = 1536.0f; return 1; }
int World_Camera(float p[3], float d[3]) { p[0] = d_cx; p[1] = 400.0f; p[2] = d_cz; d[0] = 0; d[1] = -1.0f; d[2] = 0; return 1; }
int World_LookAt(const float w[3]) { (void)w; return 1; }
int World_FromScreen(int x, int y, float w[3])
{
    const float h = 700.0f, back = 620.0f, f = 1250.0f * t_sh / 1080.0f;
    float l = (float)sqrt(h * h + back * back), sy = (t_sh * 0.52f - y) / f, dd = h * (back + sy * h) / (h - sy * back);
    float depth = (dd * back + h * h) / l;
    w[0] = d_cx + (x - t_sw * 0.5f) / f * depth;
    w[2] = d_cz + dd - back;
    w[1] = 0;
    return h - sy * back > 1.0f && w[0] > 0 && w[0] < 1536 && w[2] > 0 && w[2] < 1536;
}
int World_ToScreen(const float w[3], float *x, float *y)
{
    const float h = 700.0f, back = 620.0f, f = 1250.0f * t_sh / 1080.0f;
    float l = (float)sqrt(h * h + back * back), dx = w[0] - d_cx, dz = w[2] - d_cz, dy = w[1];
    float depth = (dz + back) * back / l - (dy - h) * h / l, up = (dz + back) * h / l + (dy - h) * back / l;
    if (depth < 10.0f)
        return 0;
    *x = t_sw * 0.5f + dx * f / depth;
    *y = t_sh * 0.52f - up * f / depth;
    return 1;
}
int Gt_Message(const wchar_t *t, const wchar_t *s, const char *p, const char *n, float f, int i) { (void)t; (void)s; (void)p; (void)n; (void)f; (void)i; return 1; }
int Gt_Notice(const wchar_t *t, const char *i) { (void)t; (void)i; return 1; }
int Gt_Objective(const char *n, const wchar_t *t, const wchar_t *l) { (void)n; (void)t; (void)l; return 1; }
void Gt_Clear(void) { }
#endif
int Py_Exec(const char *src, const char *what, char *err, int cap) { (void)src; (void)what; (void)cap; err[0] = 0; return 0; }

static FILE *d_out;
static void Put1(const char *name)
{
    FrameRec *r = (FrameRec *)calloc(1, sizeof(FrameRec));
    int i;
    Frames(2);
    lstrcpynA(r->name, name, sizeof(r->name));
    r->f = t_f;
#ifndef REAL_MISSIONS
    for (i = 0; i < r->f.nnav; i++)
        if (r->f.nav[i].page == PG_EDITOR) {
            memmove(&r->f.nav[i + 1], &r->f.nav[i], (r->f.nnav - i) * sizeof(UiNav));
            r->f.nnav++;
            r->f.nav[i].page = PG_SURVIVAL;
            r->f.nav[i].icon = IC_SHIELD;
            lstrcpyW(r->f.nav[i].name, TR(L"Survival", L"Überleben"));
            break;
        }
#endif
    for (i = 0; i < UIS_COUNT; i++)
        if (t_f.section[i])
            lstrcpynW(r->section[i], t_f.section[i], 32);
    fwrite(r, sizeof(*r), 1, d_out);
    printf("%-12s open %d rows %d sel %d\n", name, t_f.open, t_f.nrows, t_f.sel);
    free(r);
}

#ifdef REAL_MISSIONS
static int Run(const wchar_t *label, int op, int v)
{
    int i, n = g_pages[PG_EDITOR]->rows(g_tmpRow, UI_MAXROWS);
    for (i = 0; i < n; i++)
        if (g_tmpRow[i].id >= 0 && !wcsncmp(g_tmpRow[i].label, label, wcslen(label))) {
            g_pages[PG_EDITOR]->act(g_tmpRow[i].id, op, v);
            Frames(40);
            return 1;
        }
    printf("row not found: %s\n", U(label));
    return 0;
}
static void Link(int k)
{
    int i, n = g_pages[PG_EDITOR]->rows(g_tmpRow, UI_MAXROWS);
    for (i = 0; i < n; i++)
        if ((g_tmpRow[i].flags & URF_DELETABLE) && !k--) {
            g_pages[PG_EDITOR]->act(g_tmpRow[i].id, UO_RUN, 0);
            break;
        }
    g_sel = 0;
    Frames(40);
}
static void Centre(void)
{
    WmMission m;
    const wchar_t *err;
    int i;
    if (!Wm_Load(&m, L"Beispiel: Brücke halten", &err) || !m.npts)
        return;
    for (i = 0; i < m.npts; i++) {
        d_cx += m.pts[i].x / m.npts;
        d_cz += m.pts[i].z / m.npts;
        printf("  %s %.0f %.0f r %.0f\n", m.pts[i].name, m.pts[i].x, m.pts[i].z, m.pts[i].r);
    }
}
static void Home(void) { while (g_pages[PG_EDITOR]->back()) ; Frames(2); }
static int At(const wchar_t *text, int nth, float *x, float *y)
{
    int i, n = t_f.ws.n;
    for (i = 0; i < 2 * n; i++) {
        const WsItem *it = &t_f.ws.it[i % n];
        const wchar_t *s = t_f.ws.text + it->txt;
        if (it->kind == WI_TEXT && (i < n ? !wcscmp(s, text) : !wcsncmp(s, text, wcslen(text))) && !nth--) {
            float tw = Ui_TextW(it->style, s);
            if (it->w > 0 && tw > it->w)
                tw = it->w;
            *x = it->align < 0 ? it->x + tw / 2 : it->align ? it->x + it->w - tw / 2 : it->x + it->w / 2;
            *y = it->y;
            return 1;
        }
    }
    printf("text not found: %s\n", U(text));
    return 0;
}
static void ClickAt(float x, float y) { Click(0, (int)x, (int)y); Frames(8); }
static void ClickOn(const wchar_t *text, int nth)
{
    float x, y;
    if (At(text, nth, &x, &y))           /* units -> pixels */
        ClickAt(x * Ws_Unit(t_sw, t_sh), y * Ws_Unit(t_sw, t_sh));
}
static void Pic(const char *name)
{
    Move(5, t_sh * 5 / 6);
    Put1(name);
}
static void ClickWorld(float wx, float wz)
{
    float w[3], x, y;
    w[0] = wx; w[1] = 0; w[2] = wz;
    if (World_ToScreen(w, &x, &y))
        ClickAt(x, y);
}
static void Type(const wchar_t *s)
{
    for (; *s; s++)
        WsKey(WSK_CHAR, *s);
    Frames(4);
}
static void DumpMissions(void)
{
    Centre();
    SetPage(PG_SURVIVAL);
    Draw();
    Put1("ueberleben");
    SetPage(PG_EDITOR);
    Draw();
    Put1("editor_0_anfang");
    Run(L"Öffnen", UO_RUN, 0);
    Frames(20);
    ClickOn(L"Bearbeiten", 0);
    ClickOn(L"Sicher", 0);
    Frames(300);
    ClickOn(L"Br\x00FC" L"cke halten", 0);
    ClickOn(L"Alles als Liste", 0);
    Frames(20);
    Home();
    Put1("editor_2_start");
    Run(L"1. Allgemein", UO_RUN, 0);
    Put1("editor_3_allgemein");
    Home();
    Run(L"2. Punkte", UO_RUN, 0);
    Put1("editor_4_punkte");
    Home();
    Run(L"3. Gruppen", UO_RUN, 0);
    Put1("editor_5_gruppen");
    Link(1);
    Put1("editor_6_gruppe");
    Home();
    Run(L"4. Abl", UO_RUN, 0);
    Put1("editor_7_ablaeufe");
    Link(2);
    Put1("editor_8_ablauf");
    Home();
    Run(L"5. Pr", UO_RUN, 0);
    Put1("editor_9_pruefen");
    Home();
    Run(L"Karte laden", UO_RUN, 0);
    if (!t_custom)
        Run(L"Karte laden", UO_RUN, 0);
    Frames(300);
    Menu_Open(PG_EDITOR);
    Frames(30);
    Run(L"2. Punkte", UO_RUN, 0);
    Put1("editor_punkte_geladen");
    Run(L"Zonen setzen", UO_RUN, 0);
    Frames(30);
    Put1("editor_karte");
}
#endif

#ifdef REAL_MISSIONS
static void DumpMap(void)
{
    const WmPlace *p;
    const wchar_t *k_kind[5];
    int i;
    k_kind[0] = TR(L"Hold a position", L"Stellung halten");
    k_kind[1] = TR(L"Attack", L"Angreifen");
    k_kind[2] = TR(L"Protect", L"Konvoi");
    k_kind[3] = TR(L"Raid", L"Überfall");
    k_kind[4] = TR(L"Survival", L"Überleben");
    while (g_pages[PG_EDITOR]->back())
        ;
    Key(0x01);
    t_custom = 0;
    Menu_WsClose();
    SetPage(PG_EDITOR);
    Frames(40);
    Put1("karte_00_menue");
    Run(TR(L"New mission", L"Neue Mission"), UO_RUN, 0);
    Frames(20);
    Pic("karte_01_neu");
    for (i = 0; i < 5; i++) {
        char n[40];
        if (i)
            Run(TR(L"New mission", L"Neue Mission"), UO_RUN, 0);
        Frames(10);
        ClickOn(k_kind[i], 0);
        if (i == 1) {
            ClickOn(TR(L"long", L"lang"), 0);
            ClickOn(TR(L"hard", L"schwer"), 0);
        }
        ClickOn(TR(L"Let's go", L"Loslegen"), 0);
        ClickOn(TR(L"Sure", L"Sicher"), 0);
        Frames(300);
        p = Wm_Place(t_map);
        if (p) {
            d_cx = (float)p->hold[0];
            d_cz = (float)p->hold[1];
        }
        Frames(10);
        sprintf(n, "karte_1%d_fertig", i);
        Pic(n);
        if (!i) {
            ClickOn(TR(L"Enemies", L"Gegner"), 0);
            Move(700, 420);
            Put1("karte_20_werkzeug");
            ClickAt(700, 420);
            Pic("karte_21_gruppe");
            ClickOn(TR(L"Tanks", L"Panzer"), 0);
            Pic("karte_22_panzer");
            ClickOn(TR(L"another unit", L"andere Einheit"), 0);
            Pic("karte_22b_einheiten");
            Key(0x01);
            ClickOn(TR(L"when ...", L"wenn ..."), 0);
            ClickOn(TR(L"when \x2026", L"wenn \x2026"), 0);
            Pic("karte_22c_wenn");
            ClickOn(TR(L"More settings", L"Mehr Einstellungen"), 0);
            Pic("karte_23_mehr");
            ClickOn(TR(L"Message", L"Nachricht"), 0);
            Type(L"Achtung, sie kommen!");
            Pic("karte_24_nachricht");
            Key(0x1C);
            ClickWorld(d_cx, d_cz);
            Pic("karte_25_zone");
            ClickOn(TR(L"Victory", L"Sieg"), 0);
            Pic("karte_26_sieg");
            ClickOn(TR(L"Hold a position: ", L"Stellung halten: "), 0);
            Pic("karte_27_mission");
            ClickOn(TR(L"Share", L"Teilen"), 0);
            Frames(20);
            Pic("karte_30_teilen");
            ClickOn(TR(L"Copy the code", L"Code kopieren"), 0);
            ClickOn(TR(L"Paste a code", L"Code einf"), 0);
            Frames(20);
            Pic("karte_31_einfuegen");
            {
                char *txt = NULL, *code = NULL, *more;
                wchar_t *w = Clip_Get();
                int n = 0;
                if (w && Share_Decode(w, &txt, &n) == SH_OK && (more = (char *)malloc(n + 80)) != NULL) {
                    memcpy(more, txt, n);
                    n += sprintf(more + n, "[point]\r\nid=999\r\nkind=moon\r\n[laser]\r\n[party]\r\n");
                    if (Share_Encode(more, n, &code))
                        Clip_Set(code);
                    free(more);
                    free(code);
                }
                free(txt);
                free(w);
            }
            ClickOn(TR(L"Paste a code", L"Code einf"), 0);
            Frames(20);
            Pic("karte_31b_weggelassen");
            Key(0x01);
            ClickOn(TR(L"Open", L"Öffnen"), 0);
            Frames(20);
            Pic("karte_32_oeffnen");
            Key(0x01);
            ClickOn(TR(L"new", L"neu"), 0);
            Pic("karte_33_neuer_ablauf");
        } else if (i == 4) {
            ClickOn(TR(L"Survival: ", L"\x00DC" L"berleben: "), 0);
            Pic("karte_34_wellen");
            ClickOn(TR(L"Test", L"Testen"), 0);
            Frames(200);
            Pic("karte_35_testen");
        }
        t_custom = 0;
        Menu_WsClose();
        SetPage(PG_EDITOR);
        Frames(40);
    }
}
#endif

int main(int argc, char **argv)
{
    static const struct { int page; const char *name; } k[] = { { PG_FAV, "favoriten" }, { PG_REINF, "verstaerkung" },
        { PG_UNITS, "einheiten" }, { PG_TA, "hilfswaffen" }, { PG_COMBAT, "kampf" }, { PG_VIEW, "ansicht" }, { PG_GAME, "spiel" },
        { PG_GFX, "grafik" }, { PG_ENGINE, "engine" }, { PG_LOG, "protokoll" }, { PG_MENU, "menue" }, { PG_INFO, "info" } };
    int i;
    if ((DWORD)g_space > 0x00500000 || argc < 2)
        return 1;
    d_out = fopen(argv[1], "wb");
    if (!d_out)
        return 2;
    GetFullPathNameA("framedump.ini", MAX_PATH, g_ini, NULL);
    lstrcpyA(g_dir, g_ini);
    *strrchr(g_dir, '\\') = 0;
    strcat(g_dir, "\\");
    DeleteFileA(g_ini);
    WritePrivateProfileStringA("WicFix", "ViewObjects", "200", g_ini);
    WritePrivateProfileStringA("WicFix", "ViewUnits", "200", g_ini);
    WritePrivateProfileStringA("WicFix", "ViewTrees", "200", g_ini);
    WritePrivateProfileStringA("WicFix", "ViewShadows", "200", g_ini);
    WritePrivateProfileStringA("WicFix", "ViewHorizon", "150", g_ini);
    s_extra = 0;
    g_de = argc > 2 ? atoi(argv[2]) : 1;
    Setup();
    Cheats_Install();
    Mission();
    Frames(80);
    Key(0xCF);
    Frames(80);
    for (i = 0; i < (int)(sizeof(k) / sizeof(k[0])); i++) {
        SetPage(k[i].page);
        Draw();
        Put1(k[i].name);
    }
    if (getenv("FD_PHOTO")) {
        static const int on[][2] = { { 0, 1 }, { 1, 1 }, { 3, 1 }, { 5, 4 } };
        const UiPage *was = g_pages[PG_EDITOR];
        g_pages[PG_EDITOR] = NULL;
        SetPage(PG_FAV);
        Draw();
        for (i = 0; i < (int)(sizeof(on) / sizeof(on[0])); i++)
            Menu_PageAct(PG_FAV, t_f.rows[on[i][0]].id, UO_SET, on[i][1]);
        g_hotRow = -1;
        if (!g_de)
            lstrcpyW((wchar_t *)g_keyName, L"END");
        Frames(400);
        Put1("foto");
        g_pages[PG_EDITOR] = was;
    }
#ifdef REAL_COOP
    {
        static const char *const k_shot[] = { "koop_1_anfang", "koop_2_suche", "koop_3_host_wartet", "koop_4_host_bereit", "koop_5_mitspieler",
                                              "koop_6_mission_wartet", "koop_7_mission_laeuft" };
        for (i = 0; i < 7; i++) {
            CoopShot(i);
            SetPage(PG_COOP);
            Draw();
            Put1(k_shot[i]);
        }
        CoopShot(0);
    }
#endif
#ifdef REAL_MISSIONS
    {
        FILE *f = fopen("metrics.bin", "rb");
        wchar_t dir[MAX_PATH];
        if (!f || fread(d_adv, sizeof(d_adv), 1, f) != 1)
            return 3;
        fclose(f);
        GetFullPathNameW(L"missionen", MAX_PATH, dir, NULL);
        CreateDirectoryW(dir, NULL);
        Real_SetDir(dir);
    }
    if (argc > 4) {
        t_sw = atoi(argv[3]);
        t_sh = atoi(argv[4]);
    } else
        DumpMissions();
    DumpMap();
#endif
    fclose(d_out);
    DeleteFileA(g_ini);
    return 0;
}
