/* the editor in every state, for the pictures (editpics.c) */
static const char *const k_scene[] = { "neu", "neu_en", "neu_entwurf", "missionen", "umbenennen", "code", "code_da", "leer", "frei", "gruppe", "gruppe_mehr", "gruppe_wenn", "zone",
    "baustein", "patrouille2", "vorschau", "wenn", "sieg", "pruefen", "alles_ok", "menue", "ereignis", "bedingung", "aktion", "einheiten", "mission", "teilen", "tipp_oben", "tipp_karte",
    "tipp_plan", "ueberleben", "ueberleben_mission", "test", "voll", "frei_en", "vorschau_en" };
enum { S_NEU, S_NEUEN, S_ENTWURF, S_LISTE, S_NAME, S_CODE, S_CODEDA, S_LEER, S_FREI, S_GRUPPE, S_MEHR, S_GWENN, S_ZONE, S_BLOCK, S_PATR2, S_VOR, S_WENN, S_SIEG, S_PRUEF, S_FINE, S_MENU,
       S_EREIG, S_BED, S_AKT, S_UNITS, S_MISSION, S_TEILEN, S_TOBEN, S_TKARTE, S_TPLAN, S_UEB, S_UEBM, S_TEST, S_VOLL, S_FREIEN, S_VOREN, S_COUNT };
int Pic_Count(void) { return S_COUNT; }
const char *Pic_Name(int i) { return k_scene[i]; }
int Pic_Marks(UiMark *m, int max) { return t_ws && s_view == XV_MAP ? XMarks(m, max) : 0; }
int Pic_World(void) { return s_view != XV_PAGE; }
const UiWs *Pic_Ws(void) { return t_ws; }

static void At(float w[3], float x, float z) { w[0] = x; w[2] = z; w[1] = GY(x, z); }

static void Demo(void)
{
    float w[3];
    int zone, i, bridge;
    WmGroup *g;
    WmTrigger *t;
    Wm_Default(&s_m, "seattle3", WM_STORY);
    ToU(TR(L"Night over the bridge", L"Nacht über der Brücke"), s_m.name, sizeof(s_m.name));
    ToU(TR(L"Hold the bridge until help arrives. The enemy comes from the north.", L"Halte die Brücke, bis Hilfe kommt. Der Gegner kommt von Norden."), s_m.text, sizeof(s_m.text));
    PtOfKind(WP_START, 0);
    s_m.pts[0].x = 690;
    s_m.pts[0].z = 560;
    At(w, 905, 300);
    AddPoint(WP_ZONE, w);
    bridge = s_m.pts[s_m.npts - 1].id;
    Pt(bridge)->r = 95;
    ToU(TR(L"Bridge", L"Brücke"), Pt(bridge)->name, sizeof(Pt(bridge)->name));
    zone = bridge;
    s_side = WS_PLAYER;
    s_lastPre[WS_PLAYER] = PR_TANKS;
    At(w, 800, 470);
    PlaceGroup(WS_PLAYER, w);
    s_side = WS_ENEMY;
    s_lastPre[WS_ENEMY] = PR_TANKS;
    At(w, 1260, 170);
    PlaceGroup(WS_ENEMY, w);
    g = Gr(s_selId);
    ToU(TR(L"Tanks at the river", L"Panzer am Fluss"), g->name, sizeof(g->name));
    g->order = WO_ATTACK;
    g->target = zone;
    SetWhen(g, 1);
    SpawnTrig(g->id)->n = 90;
    s_time = 180;
    At(w, 560, 330);
    PlaceBlock(BL_PARA, w);
    s_side = WS_ALLY;
    s_time = 240;
    s_lastPre[WS_ALLY] = PR_SUPPLY;
    At(w, 420, 520);
    PlaceGroup(WS_ALLY, w);
    g = Gr(s_selId);
    g->order = WO_ATTACK;
    g->target = zone;
    SetWhen(g, 1);
    SpawnTrig(g->id)->n = 240;
    s_side = WS_ENEMY;
    s_time = 330;
    At(w, 1010, 460);
    PlaceBlock(BL_AIR, w);
    s_time = 0;
    At(w, 1130, 420);
    PlaceBlock(BL_AMBUSH, w);
    if (!TrigsFull()) {
        t = NewTrig(WC_START, 0, 10);
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"Hold the bridge, whatever it costs!", L"Haltet die Brücke, koste es, was es wolle!"));
        NameTrig(t, TR(L"Message", L"Nachricht"));
    }
    SetWin(WK_TIME, 0);
    EndTrig(WT_WIN, -1, -1)->n = 420;
    SetLose(1);
    for (i = 0; i < s_undoN; i++)
        ;
    s_side = WS_ENEMY;
    s_tool = TL_SEL;
    XSelect(SL_NONE, 0);
    lstrcpynW(s_file, W8(s_m.name), 64);
    s_savedRev = s_rev;
}

static void Press_(int hit) { XPress(hit, 0, (int)(s_vw * s_u / 2), (int)(s_vh * s_u / 2)); XDrag(0, 0, 1); }

static int FindGroup(const wchar_t *part)
{
    int i;
    for (i = 0; i < s_m.ngroups; i++)
        if (wcsstr(W8(s_m.groups[i].name), part))
            return s_m.groups[i].id;
    return 0;
}

static int t_tip;
int Pic_Hot(void) { return t_tip; }

static void Disk(void)
{
    static const wchar_t *const n[] = { L"Nacht über der Brücke", L"Konvoi nach Pine Valley", L"Hafen halten, zweiter Versuch", L"Wellen auf der Insel" };
    static const char *const map[] = { "seattle3", "ustown4", "seattle2", "seattle4" };
    const wchar_t *err = NULL;
    static WmMission m;
    int i;
    for (i = 0; i < 4; i++) {
        Wm_Default(&m, map[i], i == 3 ? WM_SURVIVAL : WM_STORY);
        ToU(n[i], m.name, sizeof(m.name));
        Check(Wm_Save(&m, n[i], &err), "sample file %d: %s", i, U(err ? err : L""));
    }
}

int Pic_Set(int sc, int W, int H, const char *dir)
{
    static int s_first;
    wchar_t d[MAX_PATH];
    float w[3], u = W * 3 < H * 4 ? W / 1440.0f : H / 1080.0f;
    int i;
    if (!s_first) {
        s_first = 1;
        Editor_Install();
        sprintf(g_ini, "%s\\test.ini", dir);
        _snwprintf(d, MAX_PATH, L"%hs\\docs\\WicFix\\Missions", dir);
        Real_SetDir(d);
        Disk();
    }
    (void)u;
    g_de = !getenv("FT_EN") && sc != S_NEUEN && sc != S_FREIEN && sc != S_VOREN;
    t_zx = W / 1536.0f;
    t_zy = H / 1536.0f * 1.62f;
    t_mouse = t_wsOk = 1;
    t_open = 0;
    t_tip = 0;
    memset(&s_draft, 0, sizeof(s_draft));
    memset(&s_imp, 0, sizeof(s_imp));
    s_have = s_undoN = s_undo0 = s_redoN = s_rev = s_revMax = s_savedRev = s_test = s_tab = s_menu = s_pane = s_unit = s_more = s_win = s_play = 0;
    s_tested = -1;
    s_etRev = -1;
    s_tf = -1;
    s_time = 0;
    s_ngh = 0;
    s_renFile[0] = s_file[0] = 0;
    s_wmRev = s_probRev = s_allOk = -1;
    s_mx = s_my = -1;
    s_hot = 0;
    s_drag.mode = DM_NONE;
    XSelect(SL_NONE, 0);
    s_tool = TL_SEL;
    s_side = WS_ENEMY;
    s_cardY = 0;
    s_vw = W / u;
    s_u = u;
    t_playing = 0;
    if (sc <= S_CODEDA) {
        s_ed = ED_NONE;
        t_map[0] = 0;
        t_custom = 0;
        t_world = 0;
        s_new.map = Map_Find("seattle3");
        s_new.kind = NK_CONVOY;
        s_new.diff = s_new.len = 1;
        XFromMenu(sc == S_LISTE || sc == S_NAME ? XW_OPEN : sc >= S_CODE ? XW_CODE : XW_NEW);
        s_new.map = Map_Find("seattle3");
        s_new.top = 0;
        if (sc == S_ENTWURF) {
            s_draft.have = 1;
            lstrcpyW(s_draft.when, TR(L"today, 14:32", L"heute, 14:32 Uhr"));
            lstrcpyW(s_draft.name, TR(L"Night over the bridge", L"Nacht über der Brücke"));
        }
        for (i = 0; i < 40; i++)
            MetaFrame();
        if (sc == S_NAME)
            for (i = 0; i < s_nfiles; i++)
                if (!lstrcmpW(s_files[i], L"Konvoi nach Pine Valley"))
                    WindowCmd(H(C_OREN, i), C_OREN, i);
        if (sc == S_CODEDA) {
            Demo();
            s_imp.m = s_m;
            ToU(L"Kai", s_imp.m.author, sizeof(s_imp.m.author));
            s_have = 0;
            s_imp.state = 1;
            ImpLine();
        }
        return 1;
    }
    /* on the map */
    strcpy(t_map, "seattle3");
    strcpy(s_edMap, "seattle3");
    t_custom = t_world = 1;
    s_ed = ED_ON;
    s_have = 1;
    if (sc == S_LEER) {
        Wm_Default(&s_m, "seattle3", WM_STORY);
        s_m.pts[0].x = 690;
        s_m.pts[0].z = 560;
        s_savedRev = s_rev;
    } else if (sc == S_UEB || sc == S_UEBM) {
        Generate(Map_Get(Map_Find("seattle3")), NK_SURVIVAL, 0, 1, 1);
        s_savedRev = s_rev;
    } else
        Demo();
    Sense();
    XShow(XV_MAP, XW_NONE);
    switch (sc) {
    case S_GRUPPE: case S_MEHR: case S_VOR: case S_VOREN: XSelect(SL_GROUP, FindGroup(TR(L"Tanks at", L"Panzer am"))); break;
    case S_GWENN:
        XSelect(SL_GROUP, FindGroup(TR(L"Para", L"Fallschirm")));
        SetWhen(Gr(s_selId), 2);
        break;
    case S_ZONE:   XSelect(SL_POINT, ZoneNow(0)); break;
    case S_BLOCK:
        Press_(H(C_BLOCK, BL_PATROL));
        break;
    case S_PATR2:
        Press_(H(C_BLOCK, BL_PATROL));
        At(w, 800, 250);
        WorldPress((int)(w[0] * t_zx), (int)(w[2] * t_zy));
        s_mx = (int)(1000 * t_zx);
        s_my = (int)(420 * t_zy);
        break;
    case S_WENN:   s_tab = TB_WHEN; break;
    case S_SIEG:   s_tab = TB_END; SetLose(2); SetLose(0); break;
    case S_PRUEF:
        CutPt(ZoneNow(0));
        s_tab = TB_CHECK;
        break;
    case S_FINE:     s_tab = TB_CHECK; s_tested = s_rev; break;
    case S_MENU:   s_menu = 1; break;
    case S_EREIG: case S_BED: case S_AKT:
        XSelect(SL_TRIG, s_m.trig[s_m.ntrig - 1].id);
        for (i = 0; i < s_m.ntrig; i++)
            if (s_m.trig[i].cond == WC_PLAYER_IN)
                XSelect(SL_TRIG, s_m.trig[i].id);
        s_pane = sc == S_BED ? PN_COND : sc == S_AKT ? PN_ACT : PN_MAIN;
        break;
    case S_UNITS:
        XSelect(SL_GROUP, FindGroup(TR(L"Tanks at", L"Panzer am")));
        GroupCmd(Gr(s_selId), C_USEL, 0);
        break;
    case S_MISSION: case S_UEBM: XSelect(SL_MISSION, 0); break;
    case S_TEILEN: OpenWin(XW_SHARE); break;
    case S_TOBEN:  t_tip = H(C_UNDO, 0); break;
    case S_TKARTE: XSelect(SL_GROUP, FindGroup(TR(L"Tanks at", L"Panzer am"))); t_tip = H(C_ORDER, WO_PATROL); break;
    case S_TPLAN:  t_tip = H(C_BAR, FindGroup(TR(L"Ambush", L"Hinterhalt"))); s_mx = W / 2; s_my = H - (int)(100 * u); break;
    case S_TEST:
        t_playing = 1;
        XShow(XV_TEST, XW_NONE);
        break;
    case S_VOLL:
        for (i = 0; s_m.ngroups < WM_MAXGROUPS && s_m.npts < WM_MAXPTS && s_m.ntrig < WM_MAXTRIG && i < 60; i++) {
            At(w, 380 + (i % 9) * 95.0f + (i % 4) * 11, 120 + (i / 9) * 90.0f);
            s_time = (float)(30 * (i % 14));
            s_side = i % 3 ? WS_ENEMY : WS_ALLY;
            PlaceBlock(i % 4, w);
        }
        s_time = 200;
        break;
    }
    if (sc == S_MEHR) {
        s_more = 1;
        s_cardY = 260;
    }
    if (sc == S_VOR || sc == S_VOREN) {
        s_time = 130;
        XSelect(SL_GROUP, FindGroup(TR(L"Tanks at", L"Panzer am")));
    }
    RunCheck();
    AskWm();
    AskAll();
    Ghosts();
    return 1;
}
