/* the editor on the map and the page "Missionseditor" */

/* the host */
static WsFrame T;
static int t_maxN, t_maxText, t_maxMarks, t_maxRest, t_maxBase;
static int t_strict = 1;

static int InFont(wchar_t c)
{
    static const wchar_t k[] = { 0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026, 0x2039, 0x203A, 0x20AC, 0x2122, 0x0152, 0x0153,
                                 0x0160, 0x0161, 0x0178, 0x017D, 0x017E, 0 };
    return (c >= 32 && c < 0x7F) || (c >= 0xA0 && c < 0x100) || wcschr(k, c) != NULL;
}

static void Draw(void)
{
    static UiMark m[UI_MAXMARKS + 1];
    int i, n;
    memset(&T, 0x77, sizeof(T));
    T.n = T.ntext = T.world = T.toastY = T.back = 0;
    T.vw = (float)t_W;
    T.vh = (float)t_H;
    T.hot = s_hot;
    T.now = t_now * 0.001f;
    t_ws->build(&T);
    Check(T.n > 0 && T.n < WS_MAXITEMS, "items %d (view %d window %d tab %d sel %d)", T.n, s_view, s_win, s_tab, s_sel);
    Check(T.ntext >= 0 && T.ntext < WS_MAXTEXT, "text %d", T.ntext);
    for (i = 0; i < T.n; i++) {
        const WsItem *it = &T.it[i];
        Check(it->kind <= WI_RAMP && it->x > -5000 && it->x < 5000 && it->y > -9000 && it->y < 9000 && it->w >= -1 && it->h >= -1, "item %d kind %d: %.0f %.0f %.0f %.0f",
              i, it->kind, it->x, it->y, it->w, it->h);
        Check(it->kind != WI_ICON || (it->icon > IC_NONE && it->icon < IC_COUNT && it->style <= WZ_BIG), "icon of item %d", i);
        if (it->kind == WI_TEXT) {
            const wchar_t *s;
            if (it->txt < 0 || it->txt >= T.ntext || it->style > WF_SUB || !T.text[it->txt]) {
                Check(0, "text of item %d", i);
                continue;
            }
            s = T.text + it->txt;
            Check(lstrlenW(s) <= 110, "the renderer cuts this line at 110 letters: %s", U(s));
            for (; t_strict && *s; s++)
                if (!InFont(*s) || *s == 0x2014)
                    Check(0, "letter %04X in: %s", *s, U(T.text + it->txt));
        }
    }
    t_maxN = T.n > t_maxN ? T.n : t_maxN;
    t_maxText = T.ntext > t_maxText ? T.ntext : t_maxText;
    if (s_view == XV_MAP) {
        t_maxRest = T.n - s_symN > t_maxRest ? T.n - s_symN : t_maxRest;
        n = T.n - s_symN - (s_tab == TB_PLAN ? 3 * s_nbar : 0);
        t_maxBase = n > t_maxBase ? n : t_maxBase;
        Check(n < PLATE_ITEMS, "the plates need %d items", n);
        m[UI_MAXMARKS].kind = 4711;
        n = XMarks(m, UI_MAXMARKS);
        Check(n >= 0 && n <= UI_MAXMARKS && m[UI_MAXMARKS].kind == 4711, "lines and rings %d", n);
        t_maxMarks = n > t_maxMarks ? n : t_maxMarks;
    }
}

static void XF(void)                     /* one frame */
{
    Frame();
    if (t_ws && !t_open) {
        t_ws->hover(0, 700, 500);
        Draw();
    }
}

static int HitXY(float x, float y)
{
    const WsItem *clip = NULL;
    int i, hit = T.world ? 0 : WSH_GAME;
    for (i = 0; i < T.n; i++) {
        const WsItem *it = &T.it[i];
        if (it->kind == WI_CLIP) {
            clip = it->w > 0 ? it : NULL;
            continue;
        }
        if (!it->hit || x < it->x || y < it->y || x >= it->x + it->w || y >= it->y + it->h ||
            (clip && (x < clip->x || y < clip->y || x >= clip->x + clip->w || y >= clip->y + clip->h)))
            continue;
        hit = it->hit;
    }
    return hit;
}

static int Where(int hit, float *x, float *y)
{
    int i, a, b;
    for (i = T.n - 1; i >= 0; i--)
        if (T.it[i].hit == hit)
            for (a = 1; a < 10; a++)
                for (b = 1; b < 10; b++) {
                    *x = T.it[i].x + T.it[i].w * a / 10;
                    *y = T.it[i].y + T.it[i].h * b / 10;
                    if (*x >= 0 && *y >= 0 && *x < T.vw && *y < T.vh && HitXY(*x, *y) == hit)
                        return 1;
                }
    return 0;
}

static int CanTap(int hit)
{
    float x, y;
    int k, part;
    if (!t_ws || t_open)
        return 0;
    Draw();
    if (Where(hit, &x, &y))
        return 1;
    for (part = 0; part < (s_view == XV_MAP ? 2 : 1); part++) {
        t_ws->hover(0, part ? t_W / 2 : t_W - 200, part ? t_H - 100 : 400);
        for (k = 0; k < 60; k++) {
            t_ws->wheel(0, 1);
            if (!(k % 8))
                Draw();
        }
        for (k = 0; k < 90; k++) {
            Draw();
            if (Where(hit, &x, &y))
                return 1;
            t_ws->wheel(0, -1);
        }
    }
    return 0;
}

static int s_taps;
static void Tap_(int hit, int line)
{
    float x = 0, y = 0;
    if (!CanTap(hit)) {
        Check(0, "line %d: widget %d/%d cannot be clicked (view %d window %d tab %d sel %d pane %d)", line, hit >> 16, hit & 0xFFFF, s_view, s_win, s_tab, s_sel, s_pane);
        return;
    }
    Where(hit, &x, &y);
    s_taps++;
    t_ws->hover(hit, (int)x, (int)y);
    Draw();
    if (t_ws->press(hit, 0, (int)x, (int)y) && t_ws)
        t_ws->drag((int)x, (int)y, 1);
    XF();
    if (s_have)
        Check(!Wrong(&s_m), "line %d: %s", line, Wrong(&s_m));
}
#define Tap(c, a) Tap_(H(c, a), __LINE__)
#define MenuTap(i) (Tap(C_MENU, 0), Tap(C_MI, i))

static void Map_(int x, int y, int line)
{
    Draw();
    Check(HitXY((float)x, (float)y) == 0, "line %d: %d,%d is not the map (%d/%d)", line, x, y, HitXY((float)x, (float)y) >> 16, HitXY((float)x, (float)y) & 0xFFFF);
    s_taps++;
    t_ws->hover(0, x, y);
    if (t_ws->press(0, 0, x, y) && t_ws)
        t_ws->drag(x, y, 1);
    XF();
    Check(!Wrong(&s_m), "line %d: %s", line, Wrong(&s_m));
}
#define MapTap(x, y) Map_(x, y, __LINE__)

static void Pull(int hit, int x0, int y0, int x1, int y1)
{
    int i;
    if (!t_ws->press(hit, 0, x0, y0)) {
        Check(0, "nothing to drag at %d,%d", x0, y0);
        return;
    }
    for (i = 1; i <= 5; i++) {
        t_ws->drag(x0 + (x1 - x0) * i / 5, y0 + (y1 - y0) * i / 5, 0);
        XF();
    }
    t_ws->drag(x1, y1, 1);
    XF();
}

static void PullW(int hit, int dx, int dy)
{
    float x = 0, y = 0;
    if (!CanTap(hit) || !Where(hit, &x, &y)) {
        Check(0, "widget %d/%d cannot be dragged", hit >> 16, hit & 0xFFFF);
        return;
    }
    Pull(hit, (int)x, (int)y, (int)x + dx, (int)y + dy);
}

static void Key(int k) { t_ws->key(k, 0); XF(); }
static void Keys(const wchar_t *t)
{
    Check(t_ws->state() & WSS_TYPING, "not typing");
    while (*t)
        t_ws->key(WSK_CHAR, *t++);
    t_ws->key(WSK_ENTER, 0);
    XF();
}
static void NewText(const wchar_t *t)
{
    int i;
    for (i = 0; i < 90; i++)
        t_ws->key(WSK_BACK, 0);
    Keys(t);
}

static int Near_(float a, float b) { return fabsf(a - b) < 3.0f; }

static int HasText(const wchar_t *part)
{
    int i;
    Draw();
    for (i = 0; i < T.n; i++)
        if (T.it[i].kind == WI_TEXT && wcsstr(T.text + T.it[i].txt, part))
            return 1;
    return 0;
}

static void StartWs(void)
{
    Reset();
    t_W = 1920;
    t_H = 1080;
    t_ws = NULL;
    t_wsOk = 1;
    t_clip[0] = 0;
    s_view = s_win = s_tool = s_sel = s_selId = s_more = s_unit = s_xArm = 0;
    s_tf = -1;
    s_drag.mode = DM_NONE;
    s_imp.state = 0;
    s_new.map = -1;
    s_new.kind = s_new.sov = 0;
    s_new.len = s_new.diff = 1;
    s_lastPre[WS_ENEMY] = s_lastPre[WS_ALLY] = s_lastPre[WS_PLAYER] = PR_TANKS;
}

static void MapLoads(void)
{
    Loaded();
    Wait(40);
}

static void NewBy(int map, int kind)
{
    int i = t_started;
    Frame();
    Press(L"Neue Mission");
    Check(t_ws && !t_open && s_view == XV_PAGE && s_win == XW_NEW, "the page opens");
    if (!t_ws)
        return;
    XF();
    Tap(C_NMAP, map);
    Tap(C_NKIND, kind);
    Tap(C_NGO, 0);
    if (t_ws && Armed(H(C_NGO, 0)))
        Tap(C_NGO, 0);
    Check(t_started == i + 1 && !t_ws && !strcmp(t_startMap, t_mi[map].folder), "the map of the mission loads: %s", t_startMap);
    MapLoads();
    Check(t_ws && !t_open && s_view == XV_MAP && !s_win && s_ed == ED_ON, "the editor opens on the map");
    XF();
}

/* what a player does */
static void TestMapFlow(void)
{
    const WmGroup *g;
    const WmTrigger *t;
    int id, i, n, z, zone, taps;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    RunCheck();
    for (i = 0; i < s_nProb; i++)
        printf("hold, hint: %s\n", U(s_prob[i].text));
    Check(!s_nErr && Wm_Check(&s_m, s_wmWhy, 200), "playable at once");
    Check(s_have && !Dirty() && s_m.ngroups == 6 && EndTrig(WT_WIN, WC_START, -1) && LoseTrig(0) && LoseTrig(1), "complete mission: %d groups, %d events", s_m.ngroups, s_m.ntrig);
    zone = s_m.trig[0].ref;
    if (Pt(zone)->z > 700)
        Pt(zone)->z = 640;
    s_taps = 0;
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_TILE, PR_TANKS);
    n = s_m.ngroups;
    i = s_m.npts;
    MapTap(600, 300);
    Check(s_m.ngroups == n + 1 && s_m.npts == i + 1 && s_sel == SL_GROUP && s_tool == TL_ENEMY, "group placed, the next click would place one more");
    Tap(C_WHEN, 1);
    taps = s_taps;
    g = Gr(s_selId);
    id = g->id;
    t = SpawnTrig(id);
    Check(g->side == WS_ENEMY && Near_(Pt(g->spawn)->x, 600) && Near_(Pt(g->spawn)->z, 300) && g->target == zone && g->order == WO_ATTACK && !g->atStart && t && t->cond == WC_START &&
          PresetOf(g) == PR_TANKS && !strncmp(g->name, "Panzer", 6), "tanks that come later (%s)", g->name);
    Check(taps <= 4, "%d clicks for a group", taps);
    MapTap(420, 200);
    Check(s_m.ngroups == n + 2 && s_selId != id, "one more with the next click");
    t_ws->press(0, 1, 420, 300);         /* right click: done */
    XF();
    Check(s_tool == TL_SEL && s_m.ngroups == n + 2, "right click puts the troop away");
    Key(WSK_UNDO);
    Check(s_m.ngroups == n + 1 && Gr(id), "only the last one is taken back");
    XSelect(SL_GROUP, id);
    XF();
    i = SpawnTrig(id)->n;
    Tap(C_N, 2 * 2 + 1);
    Check(SpawnTrig(id)->n > i && SpawnTrig(id)->n <= i + 60, "time %d -> %d", i, SpawnTrig(id)->n);
    i = Gr(id)->units[0].count;
    Tap(C_UPLUS, 0);
    Check(Gr(id)->units[0].count == i + 1 && PresetOf(Gr(id)) < 0, "one more");
    Tap(C_USEL, 99);
    Check(s_unit == -1, "unit list");
    {
        int cnt, k;
        const WmUnitType *all = Wm_UnitTypes(&cnt);
        for (k = 0; k < cnt && !(all[k].team == 3 && all[k].kind == WK_AIR); k++)
            ;
        Tap(C_TAKE, k);
        Check(!s_unit && Gr(id)->nunits == 3 && !strcmp(Gr(id)->units[2].type, all[k].key), "helicopter added");
    }
    /* target shown on the map */
    Tap(C_PICK, SLOT_TARGET);
    Check(s_tool == TL_PICK, "picking");
    MapTap(1100, 700);
    Check(Pt(Gr(id)->target)->kind == WP_WAY && Near_(Pt(Gr(id)->target)->x, 1100) && s_tool == TL_SEL, "new way point as the target");
    n = s_m.npts;
    Tap(C_PICK, SLOT_TARGET);
    MapTap(1200, 620);
    Check(s_m.npts == n && Near_(Pt(Gr(id)->target)->x, 1200), "the same point moves");
    Tap(C_PICK, SLOT_TARGET);
    MapTap((int)Pt(zone)->x, (int)Pt(zone)->z);
    Check(s_m.npts == n - 1 && Gr(id)->target == zone, "back to the zone, the way point is gone");
    /* drag the symbol */
    Pull(0, 600, 300, 500, 250);
    Check(Near_(Pt(Gr(id)->spawn)->x, 500) && Near_(Pt(Gr(id)->spawn)->z, 250), "moved to %.0f %.0f", Pt(Gr(id)->spawn)->x, Pt(Gr(id)->spawn)->z);
    Key(WSK_UNDO);
    Check(Near_(Pt(Gr(id)->spawn)->x, 600), "one step back for the whole drag");
    Pull(0, 600, 300, 950, 250);
    Check(Pt(Gr(id)->spawn)->x < 900, "not on water: %.0f", Pt(Gr(id)->spawn)->x);
    n = (int)Pt(Gr(id)->spawn)->x;
    t_ws->press(0, 0, n, (int)Pt(Gr(id)->spawn)->z);
    t_ws->drag(700, 400, 0);
    t_ws->drag(700, 400, -1);
    Check(Near_(Pt(Gr(id)->spawn)->x, (float)n), "broken off: back where it was, %.0f", Pt(Gr(id)->spawn)->x);
    for (i = 0; i < s_m.ngroups; i++)
        for (z = i + 1; z < s_m.ngroups; z++)
            if (s_m.groups[i].spawn && s_m.groups[i].spawn == s_m.groups[z].spawn) {
                static Sym sy[MAXSYM];
                int k, ns = Syms(sy), gid = s_m.groups[z].id, old = s_m.groups[z].spawn;
                for (k = 0; k < ns && !(sy[k].kind == SL_GROUP && sy[k].id == gid); k++)
                    ;
                if (k < ns && HitXY(sy[k].x, sy[k].y) == 0) {
                    Pull(0, (int)sy[k].x, (int)sy[k].y, 640, 460);
                    Check(Gr(gid)->spawn != old && Pt(old) && Near_(Pt(Gr(gid)->spawn)->x, 640), "shared place: the dragged one gets its own");
                    i = z = 99;
                }
            }
    /* the rare settings */
    XSelect(SL_GROUP, id);
    XF();
    Tap(C_MORE, 0);
    Tap(C_BEH, WB_DEFENSIVE);
    Tap(C_ARR, WA_AIRDROP);
    Check(Gr(id)->behave == WB_DEFENSIVE && Gr(id)->arrive == WA_AIRDROP, "behaviour and arrival");
    Tap(C_SIDE, WS_ALLY);
    Check(Gr(id)->side == WS_ALLY && !Wrong(&s_m), "changes sides");
    for (i = 0; i < Gr(id)->nunits; i++)
        Check(Wm_UnitType(Gr(id)->units[i].type)->team == s_m.team, "with units of that side: %s", Gr(id)->units[i].type);
    Key(WSK_UNDO);
    Check(Gr(id)->side == WS_ENEMY, "and back");
    /* double */
    n = s_m.ngroups;
    i = s_m.ntrig;
    Tap(C_DUP, 0);
    Check(s_m.ngroups == n + 1 && s_selId != id && Gr(s_selId)->nunits == Gr(id)->nunits && Gr(s_selId)->spawn != Gr(id)->spawn, "copied with a place of its own");
    Check(s_m.ntrig == i + 1 && SpawnTrig(s_selId) && SpawnTrig(s_selId) != SpawnTrig(id) && SpawnTrig(s_selId)->n == SpawnTrig(id)->n, "and comes at the same time by an event of its own");
    Key(WSK_UNDO);
    Check(s_m.ngroups == n && s_m.ntrig == i, "one step back");
    XSelect(SL_GROUP, id);
    XF();
    n = s_m.npts;
    i = s_m.ntrig;
    Tap(C_DEL, 0);
    Check(!Gr(id) && s_m.npts == n - 1 && s_m.ntrig == i - 1 && s_sel == SL_NONE, "deleted with its place and its event");
    RunCheck();
    Check(!s_nErr, "still playable");
    Tap(C_UNDO, 0);
    Check(Gr(id) && s_m.npts == n, "undo brings all of it back");
    Tap(C_REDO, 0);
    Check(!Gr(id) && s_m.npts == n - 1, "redo deletes it again");
    Tap(C_UNDO, 0);
    /* message: typed at once */
    Tap(C_SIDETAB, WS_PLAYER);
    Tap(C_BLOCK, BL_MSG);
    Keys(L"Achtung, sie kommen \x00FC" L"ber den Fluss!");
    t = Tr(s_selId);
    Check(s_sel == SL_TRIG && t && t->act[0].kind == WT_MESSAGE && !strcmp(t->act[0].text, "Achtung, sie kommen \xC3\xBC" "ber den Fluss!"), "message %s", t ? t->act[0].text : "?");
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_BLOCK, BL_AIR);
    MapTap(800, 400);
    t = Tr(s_selId);
    Check(t && t->act[0].kind == WT_STRIKE && t->act[0].n == 2 && Pt(t->act[0].ref)->kind == WP_WAY, "air strike");
    Tap(C_NSET, 6 << 4 | 1);
    Check(Tr(s_selId)->act[0].n == 1, "artillery instead");
    Key(WSK_ESC);
    Check(s_sel == SL_NONE, "Esc closes the card");
    t = EndTrig(WT_WIN, -1, -1);
    id = t->id;
    {
        const WmTrigger *b;
        int sec = t->n, zid;
        char was[200];
        strcpy(was, GoalText(&zid));
        PullW(H(C_TIME, id), -200, 0);
        Check(Tr(id)->n < sec && Tr(id)->n % 5 == 0, "earlier: %d -> %d", sec, Tr(id)->n);
        b = Tr(Tr(id)->act[0].ref);
        Check(b && !strcmp(b->act[1].text, GoalText(&zid)) && strcmp(was, b->act[1].text) && b->act[2].kind == WT_TIMER && b->act[2].n == Tr(id)->n, "goal and countdown follow: %s (was %s), %d",
              b ? b->act[1].text : "?", was, b ? b->act[2].n : 0);
        Tap(C_TIME, id);
        Check(s_sel == SL_TRIG && s_selId == id, "a click without moving selects");
    }
    Tap(C_TAB, TB_END);
    Tap(C_WINK, WK_HOLD);
    t = EndTrig(WT_WIN, -1, -1);
    Check(t->cond == WC_PLAYER_HOLDS && t->ref == zone && !strncmp(Tr(t->act[0].ref)->act[1].text, "Stellung einnehmen", 18), "other victory, other goal: %s", Tr(t->act[0].ref)->act[1].text);
    Tap(C_WINK, WK_ALL);
    Tap(C_LOSEK, 1);
    Check(!LoseTrig(1), "no defeat by the zone any more");
    Tap(C_LOSEK, 2);
    Check(LoseTrig(2) != NULL, "defeat by a group");
    Tap(C_TAB, TB_WHEN);
    Tap(C_EVNEW, 0);
    Check(s_sel == SL_TRIG && Tr(s_selId)->cond == WC_GROUP_DEAD && !Tr(s_selId)->nact, "new event");
    Tap(C_PANE, PN_ACT);
    Tap(C_ACTADD, WT_POINTS);
    Check(!s_pane && Tr(s_selId)->act[0].kind == WT_POINTS, "points");
    Tap(C_PANE, PN_COND);
    Tap(C_COND, WC_PLAYER_IN);
    Check(!s_pane && Tr(s_selId)->ref == zone && Tr(s_selId)->act[0].kind == WT_POINTS, "you reach the zone: points");
    Tap(C_PANE, PN_ACT);
    Tap(C_ACTADD, WT_CAMERA);
    Check(s_tool == TL_PICK, "where does the camera look?");
    MapTap(1200, 600);
    Check(Pt(Tr(s_selId)->act[1].ref) && s_tool == TL_SEL, "camera point");
    Tap(C_ACTDEL, 1);
    Check(Tr(s_selId)->nact == 1, "taken off");
    n = s_selId;
    Key(WSK_ESC);
    Tap(C_EV, n);
    Check(s_sel == SL_TRIG && s_selId == n, "chosen in the list");
    /* zone card */
    MapTap((int)Pt(zone)->x, (int)Pt(zone)->z);
    Check(s_sel == SL_POINT && s_selId == zone, "zone selected");
    Tap(C_TXT, TF_POINT);
    NewText(L"Br\x00FC" L"cke");
    Check(!strcmp(Pt(zone)->name, "Br\xC3\xBC" "cke"), "name %s", Pt(zone)->name);
    Tap(C_ZUSE, 0);
    Check(ZoneUse(zone, 0), "win by holding it");
    i = EndTrig(WT_WIN, -1, -1)->n;
    Tap(C_ZTIME, 1);
    Check(EndTrig(WT_WIN, -1, -1)->n > i, "longer");
    Tap(C_ZUSE, 2);
    Check(ZoneUse(zone, 2), "lose with it");
    i = (int)Pt(zone)->r;
    Tap(C_ZR, 1);
    Check((int)Pt(zone)->r > i, "wider");
    /* mission card */
    Tap(C_NAME, 0);
    Check(s_sel == SL_MISSION, "card of the mission");
    Tap(C_TXT, TF_NAME);
    NewText(L"Mein Test");
    i = s_m.ap;
    Tap(C_MVAL, MV_AP * 2 + 1);
    Check(s_m.ap > i, "more points");
    Tap(C_TEAM, 3);
    Check(s_m.team == 3 && EnemyTeam() != 3, "sides changed");
    /* the state at the top */
    Tap(C_STATUS, 0);
    Check(!Dirty() && !lstrcmpW(s_file, L"Mein Test"), "saved as %s", U(s_file));
    s_file[0] = 0;
    Key(WSK_SAVE);
    Check(!lstrcmpW(s_file, L"Mein Test 2"), "saved as %s", U(s_file));
    /* test run and the way back */
    n = t_started;
    Tap(C_TEST, 0);
#ifdef REAL_MISSION
    Check(t_started == n + 1, "test asked for: %s", U(t_toast));
    Loaded();
#endif
    Wait(40);
    Check(Wm_Playing() && t_ws && s_view == XV_TEST, "test runs, small bar");
    if (!t_ws)
        return;
    Draw();
    Check(!T.world && HitXY(700, 500) == WSH_GAME && t_ws->state() == 0, "the mission gets its clicks");
    n = t_started;
    Tap(C_BACK, 0);
    Check(t_started == n + 1 && !t_ws, "empty map again");
    MapLoads();
    Check(t_ws && s_view == XV_MAP && !strcmp(s_m.name, "Mein Test") && StepDone(3), "back in the editor, step 4 is ticked");
    /* leave */
    n = t_stops;
    Tap(C_MENU, 0);
    Tap(C_MI, MI_LEAVE);
    Check(t_ws && t_stops == n, "first press only asks");
    Tap(C_MI, MI_LEAVE);
    Check(!t_ws && t_stops == n + 1, "second press leaves");
}

static void TestRedo(void)
{
    static WmMission snap[NUNDO + 1];
    int i;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    s_undoN = 0;
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_TILE, PR_INF);
    for (i = 0; i < 10; i++) {
        snap[i] = s_m;
        t_now += 4000;
        MapTap(360 + 55 * i, 260 + 40 * (i & 1));
        Check(s_undoN == i + 1, "one step per group: %d", s_undoN);
    }
    snap[10] = s_m;
    for (i = 9; i >= 0; i--) {
        Key(WSK_UNDO);
        Check(!memcmp(&s_m, &snap[i], sizeof(s_m)), "undo to state %d", i);
    }
    Check(!s_undoN && s_redoN == 10, "%d steps back, %d forward", s_undoN, s_redoN);
    for (i = 1; i <= 6; i++) {
        Tap(C_REDO, 0);
        Check(!memcmp(&s_m, &snap[i], sizeof(s_m)), "redo to state %d", i);
    }
    Check(s_undoN == 6 && s_redoN == 4, "%d steps back, %d forward", s_undoN, s_redoN);
    Tap(C_TILE, PR_INF);
    Tap(C_TILE, PR_INF);
    MapTap(1100, 200);
    Check(!s_redoN, "a new change: nothing to do again");
    Check(!CanTap(H(C_REDO, 0)) || (Tap(C_REDO, 0), s_undoN == 7), "a grey button does nothing");
    /* saved state */
    Key(WSK_SAVE);
    Check(!Dirty(), "saved");
    Key(WSK_UNDO);
    Check(Dirty(), "one back: not what is in the file");
    Tap(C_REDO, 0);
    Check(!Dirty(), "and forward: saved again");
}

/* ready-made blocks: for every side that has them */
static void BlockScript(void);
static void TestBlocks(void)
{
    static WmMission was;
    static const int k_sd[3] = { WS_ENEMY, WS_ALLY, WS_PLAYER };
    BYTE bl[BL_COUNT];
    int s, i, n, seen = 0;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    for (s = 0; s < 3; s++) {
        Tap(C_SIDETAB, k_sd[s]);
        n = Blocks(k_sd[s], bl);
        for (i = 0; i < n; i++) {
            const WmGroup *g;
            const WmTrigger *t;
            int undo = s_undoN, ng = s_m.ngroups, nt = s_m.ntrig;
            if (bl[i] == BL_MSG)
                continue;
            was = s_m;
            t_now += 4000;
            Tap(C_BLOCK, bl[i]);
            Check(!memcmp(&was, &s_m, sizeof(was)) && BlockOn(bl[i]), "choosing block %d changes nothing yet", bl[i]);
            Check(HasText(k_bl[bl[i]].t[1]), "it is explained");
            if (bl[i] == BL_PATROL) {
                MapTap(620, 250);
                Check(s_blkStep == 1 && !memcmp(&was, &s_m, sizeof(was)), "the first click only marks the beginning");
                MapTap(622, 252);
                Check(s_blkStep == 1 && !memcmp(&was, &s_m, sizeof(was)), "too close: asks again");
            }
            MapTap(840, 300);
            seen |= 1 << bl[i];
            Check(s_tool == TL_SEL && s_undoN == undo + 1, "block %d of side %d: %d steps", bl[i], k_sd[s], s_undoN - undo);
            g = s_m.ngroups > ng ? &s_m.groups[ng] : NULL;
            t = s_m.ntrig > nt ? &s_m.trig[nt] : NULL;
            switch (bl[i]) {
            case BL_AMBUSH:
                Check(g && t && g->side == k_sd[s] && g->atStart && g->order == WO_HOLD && Pt(t->ref)->kind == WP_ZONE && Near_(Pt(t->ref)->x, 840) &&
                      t->cond == (s ? WC_ENEMY_IN : WC_PLAYER_IN) && t->act[0].kind == WT_ORDER && t->act[0].ref == g->id && t->act[0].n == WO_HUNT && t->act[1].kind == WT_MESSAGE, "ambush");
                break;
            case BL_PARA:
                Check(g && t && g->arrive == WA_AIRDROP && !g->atStart && SpawnTrig(g->id) == t && t->cond == WC_START && t->n == 120, "paratroopers");
                break;
            case BL_PATROL:
                Check(g && !t && g->order == WO_PATROL && Near_(Pt(g->spawn)->x, 620) && Near_(Pt(g->target)->x, 840) && g->atStart, "patrol");
                break;
            case BL_AIR:
                Check(!g && t && t->act[0].kind == WT_STRIKE && t->act[0].n == 2 && Near_(Pt(t->act[0].ref)->x, 840), "air strike");
                break;
            case BL_ZONE: case BL_DROP:
                Check(!g && !t && s_sel == SL_POINT && Pt(s_selId)->kind == (bl[i] == BL_ZONE ? WP_ZONE : WP_DROPZONE), "place");
                break;
            }
            RunCheck();
            Check(!s_nErr && Wm_Check(&s_m, s_wmWhy, 200), "block %d of side %d is playable at once: %s", bl[i], k_sd[s], U(s_nErr ? s_prob[0].text : s_wmWhy));
            Key(WSK_UNDO);
            Check(!memcmp(&was, &s_m, sizeof(was)), "one undo takes block %d back", bl[i]);
        }
    }
    Check(seen == (1 << BL_AMBUSH | 1 << BL_PARA | 1 << BL_PATROL | 1 << BL_AIR | 1 << BL_ZONE | 1 << BL_DROP), "blocks seen: %x", seen);
    /* at the white line */
    Tap(C_SIDETAB, WS_ENEMY);
    s_time = 200;
    XF();
    Tap(C_BLOCK, BL_AIR);
    MapTap(840, 300);
    Check(Tr(s_selId)->n == 200, "it happens at the white line: %d", Tr(s_selId)->n);
    /* no room: says so, changes nothing */
    s_time = 0;
    while (s_m.ngroups < WM_MAXGROUPS) {
        s_m.groups[s_m.ngroups] = s_m.groups[0];
        s_m.groups[s_m.ngroups].id = NewGrId();
        s_m.ngroups++;
    }
    s_rev = ++s_revMax;
    was = s_m;
    Tap(C_BLOCK, BL_AMBUSH);
    MapTap(840, 340);
    Check(!memcmp(&was, &s_m, sizeof(was)) && s_tool == TL_SEL, "full: %s", U(t_toast));
#ifdef REAL_MISSION
    BlockScript();
#endif
}

#ifdef REAL_MISSION
/* every ready-made block, placed by clicks, as a script for the simulator */
static void BlockScript(void)
{
    static const struct { int side, block, x, y; } k_b[] = { { WS_ENEMY, BL_AMBUSH, 500, 300 }, { WS_ENEMY, BL_PATROL, 1100, 560 },
        { WS_ENEMY, BL_PARA, 1200, 300 }, { WS_ENEMY, BL_AIR, 700, 420 }, { WS_ALLY, BL_AMBUSH, 1100, 600 } };
    char path[MAX_PATH], *x;
    int i;
    StartWs();
    NewBy(Map_Find("usfarmland5"), NK_EMPTY);
    if (!t_ws)
        return;
    Tap(C_SIDETAB, WS_PLAYER);
    Tap(C_TILE, PR_TANKS);
    MapTap(900, 200);
    Key(WSK_ESC);
    for (i = 0; i < N(k_b); i++) {
        Tap(C_SIDETAB, k_b[i].side);
        Tap(C_BLOCK, k_b[i].block);
        if (k_b[i].block == BL_PATROL)
            MapTap(700, 560);
        MapTap(k_b[i].x, k_b[i].y);
    }
    RunCheck();
    Check(!s_nErr && Wm_Check(&s_m, s_wmWhy, 200), "all blocks together: %s", U(s_wmWhy));
    x = Wm_ToBoot(&s_m, 1);
    sprintf(path, "%s\\boot_blocks.py", t_out);
    if (x)
        SaveText(path, x);
    free(x);
}
#endif

/* time plan: white line, preview, bars, "test from here" */
static void TestPlan(void)
{
    const Ghost *h;
    int id, i, zone, own, n;
    float d0, d1, x, y;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    zone = s_m.trig[0].ref;
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_TILE, PR_TANKS);
    MapTap(1300, 200);
    Tap(C_TILE, PR_TANKS);
    id = s_selId;
    Check(Gr(id)->atStart && Gr(id)->target == zone && !s_ngh, "a group that drives to the zone, no preview yet");
    Key(WSK_ESC);
    n = s_rev;
    PullW(H(C_NEEDLE, 0), 60, 0);
    Check(s_time >= 5 && s_rev == n && s_ngh == s_m.ngroups, "white line at %.0f s changes nothing in the mission", s_time);
    s_time = 20;
    XF();
    h = GhostOf(id);
    Check(h && h->state == GH_AWAY && h->sure, "on its way");
    d0 = Flat(Pt(Gr(id)->spawn), Pt(zone));
    d1 = sqrtf((h->x - Pt(zone)->x) * (h->x - Pt(zone)->x) + (h->z - Pt(zone)->z) * (h->z - Pt(zone)->z));
    Check(fabsf(d0 - d1 - 20 * GrSpeed(Gr(id))) < 3, "20 seconds further: %.0f of %.0f m", d0 - d1, 20 * GrSpeed(Gr(id)));
    Check(HasText(L"0:20") && HasText(L"Geschätzt"), "the map says from when it is, and that it is a guess");
    Check(GhostScreen(h, &x, &y, 0) && HitXY(x, y) == 0, "it can be clicked");
    MapTap((int)x, (int)y);
    Check(s_sel == SL_GROUP && s_selId == id && Near_(Pt(Gr(id)->spawn)->x, 1300), "a click there chooses the group");
    s_time = 7000;
    XF();
    h = GhostOf(id);
    Check(h && Near_(h->x, Pt(zone)->x) && Near_(h->z, Pt(zone)->z), "arrived");
    s_time = 0;
    Tap(C_PLAY, 0);
    Check(s_play, "runs");
    x = s_time;
    for (i = 0; i < 60; i++)
        XF();
    Check(s_time > x && s_play, "the line moves: %.1f", s_time);
    Tap(C_PLAY, 0);
    Check(!s_play && s_time > 0, "stops where it is");
    Tap(C_PLAY, 0);
    for (i = 0; i < 2600 && s_play; i++)
        XF();
    Check(!s_play && s_time == s_tT, "stops at the end: %.0f of %d", s_time, s_tT);
    s_time = 0;
    Key(WSK_ESC);
    n = s_m.ntrig;
    PullW(H(C_BAR, id), 150, 0);
    Check(!Gr(id)->atStart && SpawnTrig(id) && SpawnTrig(id)->n >= 5 && s_m.ntrig == n + 1, "it comes after %d seconds", SpawnTrig(id) ? SpawnTrig(id)->n : -1);
    i = SpawnTrig(id)->n;
    Key(WSK_UNDO);
    Check(Gr(id)->atStart && s_m.ntrig == n, "one step back");
    Tap(C_REDO, 0);
    PullW(H(C_TIME, SpawnTrig(id)->id), 80, 0);
    Check(SpawnTrig(id)->n > i, "later: %d -> %d", i, SpawnTrig(id)->n);
    Key(WSK_ESC);
    XSelect(SL_GROUP, id);
    XF();
    Tap(C_WHEN, 2);
    Check(SpawnTrig(id)->cond != WC_START && WhenOf(Gr(id)) == 2, "comes when something happens");
    Key(WSK_ESC);
    Check(CanTap(H(C_EV, SpawnTrig(id)->id)), "and stands in the plan");
    Tap(C_EV, SpawnTrig(id)->id);
    Check(s_sel == SL_GROUP && s_selId == id, "a click there chooses the group");
    /* test from the white line */
    for (own = i = 0; i < s_m.ngroups; i++)
        own += s_m.groups[i].side == WS_PLAYER;
    Check(own > 0, "own units");
    s_time = 130;
    XF();
    Check(HasText(L"2:10"), "the button names the time");
#ifndef REAL_MISSION
    t_playAt = 0;
    Tap(C_TESTAT, 0);
    Wait(40);
    Check(t_playAt == 130 && t_playing && s_view == XV_TEST, "test from second %d", t_playAt);
    t_playAt = 0;
    Tap(C_AGAIN, 0);
    Check(t_playAt == 130, "again from there: %d", t_playAt);
    Wait(40);
    Tap(C_BACK, 0);
    MapLoads();
    Check(t_ws && s_view == XV_MAP, "and back");
#endif
}

static void TestEdge(void)
{
    int zone, n;
    float r, x;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    zone = s_m.trig[0].ref;
    s_m.pts[0].x = s_m.pts[0].x;
    Pt(zone)->x = 700;
    Pt(zone)->z = 450;
    Pt(zone)->r = 80;
    s_rev = ++s_revMax;
    XF();
    n = s_undoN;
    Check(EdgeNear(780, 450) == zone && !EdgeNear(740, 450), "the edge is where the line is");
    Pull(0, 780, 450, 830, 450);
    Check(fabsf(Pt(zone)->r - 130) < 3 && Near_(Pt(zone)->x, 700) && s_undoN == n + 1, "wider: %.0f m", Pt(zone)->r);
    r = Pt(zone)->r;
    t_ws->press(0, 0, 700 + (int)r, 450);
    t_ws->drag(760, 450, 0);
    t_ws->drag(760, 450, -1);
    Check(Pt(zone)->r == r, "broken off: %.0f", Pt(zone)->r);
    Pull(0, 700 + (int)r, 450, 702, 450);
    Check(Pt(zone)->r >= 5, "never smaller than nothing: %.0f", Pt(zone)->r);
    Key(WSK_UNDO);
    x = Pt(zone)->x;
    Pull(0, (int)x, 450, (int)x + 60, 500);
    Check(Near_(Pt(zone)->x, x + 60) && Near_(Pt(zone)->z, 500) && Pt(zone)->r == r, "moved, as wide as before");
}

static void TestShare(void)
{
    static WmMission a;
    int i;
    StartWs();
    NewBy(0, NK_CONVOY);
    if (!t_ws)
        return;
    Tap(C_SHARE, 0);
    Check(s_win == XW_SHARE && s_share.code && s_share.len > 20, "code of %d letters", s_share.len);
    Tap(C_TXT, TF_AUTHOR);
    Keys(L"Robin");
    Check(!strcmp(s_m.author, "Robin"), "author");
    Tap(C_COPY, 0);
    Check(!strncmp(t_clip, "WIC1-", 5), "clipboard: %.20s", t_clip);
    a = s_m;
    Tap(C_FILE, 0);
    Check(t_folder[0] && s_file[0], "saved and shown: %s", U(t_folder));
    Tap(C_PAGE, XW_CODE);
    Check(s_view == XV_PAGE && s_win == XW_CODE, "the page for a code");
    Tap(C_PASTE, 0);
    Check(s_imp.state == 1 && !strcmp(s_imp.m.name, a.name) && s_imp.m.ngroups == a.ngroups, "pasted: state %d %s", s_imp.state, U(s_imp.why));
    Check(wcsstr(s_imp.line, L"Robin") && wcsstr(s_imp.line, L"Konvoi"), "line: %s", U(s_imp.line));
    Check(!memcmp(&s_m, &a, sizeof(a)), "the open mission is untouched");
    Tap(C_IKEEP, 0);
    Check(!s_imp.state && s_win == XW_OPEN && wcsstr(t_toast, L" 2"), "kept: %s", U(t_toast));
    Tap(C_PAGE, XW_CODE);
    Key(WSK_PASTE);
    Check(s_imp.state == 1, "Ctrl+V does it too");
    Tap(C_IEDIT, 0);
    Check(s_have && !strcmp(s_m.name, a.name) && Dirty() && !s_file[0], "opened in the editor");
    if (!t_ws)
        MapLoads();
    Tap(C_SHARE, 0);
    Tap(C_PAGE, XW_CODE);
    Tap(C_PASTE, 0);
    Tap(C_IPLAY, 0);
#ifdef REAL_MISSION
    Loaded();
#endif
    Wait(40);
    Check(Wm_Playing() && !t_ws && !s_test, "played, without the test bar");
    /* nonsense in the clipboard */
    StartWs();
    Frame();
    Press(L"Mission von einem Freund");
    Check(t_ws && s_view == XV_PAGE && s_win == XW_CODE && !s_have, "from the main menu");
    XF();
    for (i = 0; i < 5; i++) {
        static const char *const k[5] = { "", "hallo", "WIC1-", "WIC1-AAAAAAAAAAAAAAAAAAAAAAAAAAAA", "WIC2-AAAA" };
        strcpy(t_clip, k[i]);
        Tap(C_PASTE, 0);
        Check(s_imp.state == 3 && s_imp.why[0], "'%s': state %d", k[i], s_imp.state);
        Draw();
    }
    Key(WSK_ESC);
    Check(!t_ws && t_front == WTAB_START, "back to the start page");
}

static int FileNo(const wchar_t *n)
{
    int f;
    for (f = 0; f < s_nfiles && lstrcmpiW(s_files[f], n); f++)
        ;
    return f;
}

static void TestOpen(void)
{
    StartWs();
    NewBy(1, NK_EMPTY);
    if (!t_ws)
        return;
    Check(s_side == WS_PLAYER, "an empty map begins with your own troops");
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_TILE, PR_TANKS);
    MapTap(600, 300);
    Tap(C_TILE, PR_TANKS);
    RunCheck();
    Check(!s_nErr, "empty map + one group = playable");
    MenuTap(MI_SAVE);
    Check(!Dirty() && s_file[0], "saved");
    Tap(C_UPLUS, 0);
    Check(Dirty(), "changed");
    MenuTap(MI_OPEN);
    Check(s_view == XV_PAGE && s_win == XW_OPEN && s_nfiles > 0, "%d files", s_nfiles);
    Tap(C_OEDIT, FileNo(s_file));
    if (!t_ws)
        MapLoads();
    Check(t_ws && s_view == XV_MAP && !s_win && !Dirty() && PresetOf(&s_m.groups[0]) == PR_TANKS, "opened again, as it was saved");
    {
        wchar_t kept[64];
        _snwprintf(kept, 63, L"%s (gesichert)", W8(s_m.name));
        Check(FileThere(kept) == 1, "the changed one is kept as %s", U(kept));
    }
    MenuTap(MI_OPEN);
    Tap(C_WX, 0);
    Check(!s_win && s_view == XV_MAP && t_ws, "back to the map");
    t_map[0] = 0;
    t_custom = t_world = 0;
    Frame();
    Check(!t_ws && s_have, "nothing hangs over the main menu");
}

/* nothing of one's own is ever written over */
static void TestKeep(void)
{
#ifndef REAL_MISSION
    static WmMission own;
    int i;
    StartWs();
    NewBy(0, NK_CONVOY);
    if (!t_ws)
        return;
    Tap(C_SHARE, 0);
    Tap(C_COPY, 0);
    t_dmax = DISK;
    t_nd = 0;
    for (i = 0; i < 280; i++) {
        if (i < 250)
            _snwprintf(t_dname[i], 63, L"Datei %03d", i);
        else
            _snwprintf(t_dname[i], 63, i == 250 ? L"%s" : L"%s %d", W8(s_m.name), i - 249);
        t_disk[i] = s_m;
        t_disk[i].ap = 100 + i;
    }
    t_nd = 280;
    Tap(C_PAGE, XW_CODE);
    Tap(C_PASTE, 0);
    Tap(C_IKEEP, 0);
    for (i = 0; i < 280 && t_disk[i].ap == 100 + i; i++)
        ;
    Check(i == 280 && t_nd == 281, "full folder: file %d was written over, %d files", i, t_nd);
    t_nd = 0;
    Tap(C_WX, 0);
    s_m.ap = 1234;
    s_rev = ++s_revMax;
    own = s_m;
    for (i = 0; i < 2; i++) {
        Tap(C_SHARE, 0);
        Tap(C_PAGE, XW_CODE);
        Tap(C_PASTE, 0);
        Tap(C_IEDIT, 0);
        if (!t_ws)
            MapLoads();
    }
    Check(t_nd == 2, "two codes in a row: %d files kept", t_nd);
    for (i = 0; i < t_nd && memcmp(&t_disk[i], &own, sizeof(own)); i++)
        ;
    Check(i < t_nd, "the own work is still there");
    t_failSave = 1;
    s_m.ap = 4321;
    s_rev = ++s_revMax;
    Tap(C_SHARE, 0);
    Tap(C_PAGE, XW_CODE);
    t_drawer.ap = 777;
    Tap(C_PASTE, 0);
    Tap(C_IEDIT, 0);
    Check(s_m.ap == 4321 && s_imp.state == 1, "stays when it cannot be kept: %s", U(t_toast));
    Tap(C_IEDIT, 0);
    Check(s_m.ap != 4321, "the second click goes on");
    t_failSave = 0;
    /* parts left out are told */
    if (!t_ws)
        MapLoads();
    Tap(C_SHARE, 0);
    Tap(C_PAGE, XW_CODE);
    t_lost = 3;
    Tap(C_PASTE, 0);
    Check(s_imp.state == 1 && s_imp.lost == 3 && HasText(L"3 Teile"), "left out parts are shown");
    t_lost = 0;
    Tap(C_PASTE, 0);
    Check(!s_imp.lost && HasText(L"Geprüft"), "and nothing when all is there");
    printf("keep: ran to the end\n");
    t_dmax = 8;
    t_nd = 0;
#endif
}

/* the page "Missionseditor" */
static void TestPage(void)
{
#ifndef REAL_MISSION
    int i, n, f;
    StartWs();
    Wm_Default(&t_disk[0], "seattle2", WM_STORY);
    strcpy(t_disk[0].name, "Alpha");
    lstrcpyW(t_dname[0], L"Alpha");
    t_disk[1] = t_disk[0];
    strcpy(t_disk[1].name, "Beta");
    lstrcpyW(t_dname[1], L"Beta");
    t_nd = 2;
    Editor_OpenTab();
    Check(t_ws && s_view == XV_PAGE && s_win == XW_NEW, "the tab opens the page");
    XF();
    Check(!T.world && t_ws->state() & WSS_ESC, "no map behind it, Esc leads out");
    for (i = 0; i < Map_Count(); i++)
        Check(CanTap(H(C_NMAP, i)) == t_mi[i].startable, "map %d can be chosen", i);
    for (i = 0; i < NK_COUNT; i++)
        Tap(C_NKIND, i);
    Tap(C_PAGE, XW_OPEN);
    Wait(6);
    XF();
    Check(s_nfiles == 4 && HasText(L"Alpha") && HasText(L"Beispiel"), "own missions and examples: %d", s_nfiles);
    Check(HasText(L"Hafen von Seattle"), "with their maps");
    f = FileNo(L"Alpha");
    /* another name */
    Tap(C_OREN, f);
    Check(t_ws->state() & WSS_TYPING, "types at once");
    NewText(L"Gamma: Teil 1?");
    Check(t_nd == 2 && DiskFind(L"Alpha") < 0 && DiskFind(L"Gamma Teil 1") >= 0 && !strcmp(t_disk[DiskFind(L"Gamma Teil 1")].name, "Gamma: Teil 1?"), "another name, in the file too: %s", U(t_toast));
    Tap(C_OREN, FileNo(L"Gamma Teil 1"));
    NewText(L"Beta");
    Check(t_nd == 2 && DiskFind(L"Beta") >= 0 && !strcmp(t_disk[DiskFind(L"Beta")].name, "Beta") && DiskFind(L"Beta 2") >= 0, "a name that is taken gets a number");
    Tap(C_OREN, FileNo(L"Beta 2"));
    NewText(L"beta 2");
    Check(t_nd == 2 && !lstrcmpW(t_dname[DiskFind(L"Beta 2")], L"beta 2"), "only small letters: %s", U(t_dname[DiskFind(L"Beta 2")]));
    Tap(C_OREN, FileNo(L"Beta"));
    NewText(L"\\/:*?");
    Check(t_nd == 2 && DiskFind(L"Beta") >= 0, "no name left: nothing happens");
    Tap(C_OREN, FileNo(L"Beta"));
    Key(WSK_ESC);
    Check(t_ws && s_win == XW_OPEN && !s_renFile[0] && DiskFind(L"Beta") >= 0, "Esc: the old name stays");
    t_lost = 2;
    t_disk[DiskFind(L"Beta")].ap = 999;
    Tap(C_OREN, FileNo(L"Beta"));
    NewText(L"Delta");
    Check(DiskFind(L"Delta") >= 0 && t_disk[DiskFind(L"Delta")].ap == 999 && !strcmp(t_disk[DiskFind(L"Delta")].name, "Beta"), "moved as it is");
    t_lost = 0;
    /* a copy */
    n = t_nd;
    Tap(C_ODUP, FileNo(L"Delta"));
    Check(t_nd == n + 1 && DiskFind(L"Delta Kopie") >= 0 && t_disk[DiskFind(L"Delta Kopie")].ap == 999, "copy: %s", U(t_toast));
    /* deleted with two presses */
    f = FileNo(L"Delta Kopie");
    Tap(C_ODEL, f);
    Check(t_nd == n + 1 && Armed(H(C_ODEL, f)) && HasText(L"Wirklich?"), "asks first");
    Tap(C_ODEL, f);
    Check(t_nd == n && DiskFind(L"Delta Kopie") < 0, "gone");
    f = FileNo(L"Delta");
    Tap(C_ODEL, f);
    t_now += 5000;
    Tap(C_ODEL, f);
    Check(t_nd == n, "a second press after a while only asks again");
    t_now += 5000;
    f = FileNo(k_ex[0]);
    Check(CanTap(H(C_OPLAY, f)) && !CanTap(H(C_ODEL, f)) && !CanTap(H(C_OREN, f)) && !CanTap(H(C_ODUP, f)), "an example can only be played and changed");
    /* a disk that refuses */
    t_failSave = 1;
    Tap(C_OREN, FileNo(L"Delta"));
    NewText(L"Epsilon");
    Check(DiskFind(L"Delta") >= 0 && DiskFind(L"Epsilon") < 0, "not renamed: %s", U(t_toast));
    Tap(C_ODUP, FileNo(L"Delta"));
    Check(t_nd == n, "no copy: %s", U(t_toast));
    t_failSave = 0;
    Tap(C_OEDIT, FileNo(L"Delta"));
    MapLoads();
    Check(s_have && !lstrcmpW(s_file, L"Delta"), "open: %s", U(s_file));
    Tap(C_NAME, 0);
    Tap(C_MVAL, MV_AP * 2 + 1);
    Key(WSK_SAVE);
    MenuTap(MI_OPEN);
    Tap(C_OREN, FileNo(L"Delta"));
    Check(s_undoN > 0, "something to undo");
    NewText(L"Zeta");
    Check(!strcmp(s_undo[(s_undo0 + s_undoN - 1) % NUNDO].m.name, "Zeta") || lstrcmpW(s_undo[(s_undo0 + s_undoN - 1) % NUNDO].file, L"Zeta"), "undo keeps the new name");
    Check(!lstrcmpW(s_file, L"Zeta") && !strcmp(s_m.name, "Zeta") && !Dirty(), "the open one follows: %s", U(s_file));
    Tap(C_FOLDER, 0);
    Check(!lstrcmpW(t_folder, L"C:\\Missions"), "folder %s", U(t_folder));
    Tap(C_WX, 0);
    MenuTap(MI_LEAVE);
    Tap(C_MI, MI_LEAVE);
    /* the head of the page */
    Frame();
    Editor_OpenTab();
    XF();
    Check(HasText(L"Zeta"), "the open mission can be gone on with");
    for (i = 0; i < WTAB_COUNT; i++) {
        t_front = -1;
        Check(CanTap(WKH_TAB + i), "tab %d", i);
        Tap_(WKH_TAB + i, __LINE__);
        Check(t_front == i, "tab %d leads to %d", i, t_front);
    }
    t_nd = 0;
    StartWs();
#endif
}

/* the draft: every two minutes and before a test */
static void TestDraft(void)
{
#ifndef REAL_MISSION
    static WmMission file, work;
    int i, d;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    strcpy(s_m.name, "Wichtig");
    s_rev = ++s_revMax;
    Key(WSK_SAVE);
    Check(t_nd == 1 && !lstrcmpW(t_dname[0], L"Wichtig"), "saved");
    file = t_disk[0];
    Tap(C_NAME, 0);
    Tap(C_MVAL, MV_AP * 2 + 1);
    t_now += 60000;
    XF();
    Check(t_nd == 1, "one minute: nothing yet");
    t_now += 61000;
    XF();
    d = DiskFind(AutoName());
    Check(t_nd == 2 && d >= 0 && !memcmp(&t_disk[d], &s_m, sizeof(s_m)) && Dirty(), "two minutes: the draft is written, the mission counts as not saved");
    Check(!memcmp(&t_disk[DiskFind(L"Wichtig")], &file, sizeof(file)), "the file of the user is as it was");
    Tap(C_MVAL, MV_TA * 2 + 1);
    Tap(C_TEST, 0);
    Check(t_playing && !memcmp(&t_disk[DiskFind(AutoName())], &s_m, sizeof(s_m)), "and before a test");
    Check(!memcmp(&t_disk[DiskFind(L"Wichtig")], &file, sizeof(file)), "the file of the user is as it was");
    work = s_m;
    /* the game crashes */
#define CRASH() (i = t_nd, s_have = s_undoN = s_redoN = s_draftMine = s_test = s_ed = t_playing = t_custom = t_world = 0, t_map[0] = 0, s_draftRev = -1, \
                 memset(&s_m, 0, sizeof(s_m)), t_ws = NULL, s_mine = 0, Frame())
    CRASH();
    Editor_OpenTab();
    XF();
    Check(s_draft.have && HasText(L"wiederherstellen?") && HasText(L"Wichtig") && HasText(L"heute"), "the page offers it: %s, %s", U(s_draft.name), U(s_draft.when));
    Tap(C_DRAFT, 0);
    Check(s_have && !memcmp(&s_m, &work, sizeof(work)) && Dirty() && !s_file[0], "everything is back, nothing is written over");
    MapLoads();
    Check(t_ws && s_view == XV_MAP && !s_draft.have, "on its map");
    Key(WSK_SAVE);
    Check(DiskFind(AutoName()) < 0, "saved: the draft does not stand among the missions");
    Check(!lstrcmpW(s_file, L"Wichtig 2") && !memcmp(&t_disk[DiskFind(L"Wichtig")], &file, sizeof(file)), "saved beside the old one: %s", U(s_file));
    CRASH();
    Editor_OpenTab();
    XF();
    Check(!s_draft.have, "saved: nothing to offer");
    s_have = 0;
    StartWs();
    t_nd = 0;
    NewBy(0, NK_HOLD);
    strcpy(s_m.name, "Erste");
    s_rev = ++s_revMax;
    t_now += 130000;
    XF();
    Check(DiskFind(AutoName()) >= 0, "first draft");
    CRASH();
    NewBy(1, NK_RAID);
    strcpy(s_m.name, "Zweite");
    s_rev = ++s_revMax;
    t_now += 130000;
    XF();
    d = DiskFind(L"Erste (gesichert)");
    Check(d >= 0 && !strcmp(t_disk[d].name, "Erste") && !strcmp(t_disk[DiskFind(AutoName())].name, "Zweite"), "the older one is kept under its name");
    /* thrown away with two presses */
    CRASH();
    Editor_OpenTab();
    XF();
    Tap(C_DRAFTX, 0);
    Check(s_draft.have && DiskFind(AutoName()) >= 0, "asks first");
    Tap(C_DRAFTX, 0);
    Check(!s_draft.have && DiskFind(AutoName()) < 0 && DiskFind(L"Erste (gesichert)") >= 0, "gone, the others stay");
    /* the disk refuses: building goes on */
    StartWs();
    NewBy(0, NK_HOLD);
    s_rev = ++s_revMax;
    t_failSave = 1;
    t_now += 130000;
    XF();
    Check(t_ws && Dirty(), "no draft, no harm");
    t_failSave = 0;
    t_now += 130000;
    XF();
    Check(DiskFind(AutoName()) >= 0, "draft");
    s_rev = ++s_revMax;
    t_failSave = 1;
    MenuTap(MI_LEAVE);
    Tap(C_MI, MI_LEAVE);
    Check(t_ws != NULL, "not kept: stays");
    Tap(C_MI, MI_LEAVE);
    if (t_ws)
        Tap(C_MI, MI_LEAVE);
    Check(!t_ws, "goes on");
    t_failSave = 0;
    Frame();
    Editor_OpenTab();
    XF();
    Check(s_draft.have && DiskFind(AutoName()) >= 0, "the draft is offered");
    t_nd = 0;
    StartWs();
#endif
}

/* "play together": the mission goes to the lobby */
static void TestCoop(void)
{
    static WmMission was;
    int n;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    memset(&t_lobby, 0, sizeof(t_lobby));
    was = s_m;
    t_lobbyNo = 1;
    MenuTap(MI_COOP);
    Check(t_ws && !t_lobby.npts && wcsstr(t_toast, L"In der Lobby"), "refused: %s", U(t_toast));
    t_lobbyNo = 0;
    t_front = -1;
    n = t_duo;
    MenuTap(MI_COOP);
    Check(!memcmp(&t_lobby, &was, sizeof(was)), "the lobby has the mission");
    Wait(3);
    Check(t_front == WTAB_COOP && t_duo == n + 1, "and its page opens (%d)", t_front);
    StartWs();
    NewBy(0, NK_HOLD);
    n = EndTrig(WT_WIN, -1, -1)->id;
    CutTr(n);
    for (n = s_m.ntrig - 1; n >= 0; n--)
        CutTr(s_m.trig[n].id);
    s_m.ngroups = 0;
    s_m.npts = 0;
    s_rev = ++s_revMax;
    Repair();
    memset(&t_lobby, 0, sizeof(t_lobby));
    MenuTap(MI_COOP);
    Check(t_ws && !t_lobby.map[0] && s_tab == TB_CHECK, "not playable: the list of what is missing opens");
}

/* "Prüfen": every line leads to its place */
static void TestCheck(void)
{
    int i, n;
    StartWs();
    NewBy(0, NK_HOLD);
    if (!t_ws)
        return;
    Tap(C_TAB, TB_WHEN);
    Tap(C_EVNEW, 0);                     /* does nothing yet */
    Key(WSK_ESC);
    s_m.groups[1].nunits = 0;
    s_rev = ++s_revMax;
    XF();
    Check(s_nErr >= 1, "%d problems", s_nErr);
    Check(HasText(L"Bring mich hin"), "the plate on the right names the first one");
    Tap(C_STATUS, 0);
    Check(s_tab == TB_CHECK && Dirty(), "the state at the top opens the list instead of saving");
    n = s_nProb;
    for (i = 0; i < n; i++) {
        Key(WSK_ESC);
        Tap(C_TAB, TB_CHECK);
        Tap(C_PROB, i);
        Check(s_sel != SL_NONE || s_tab == TB_END || s_tool != TL_SEL, "line %d leads somewhere: %s", i, U(s_prob[i].text));
    }
}

static void TestWaves(void)
{
    int n, k;
    StartWs();
    t_wide = 1;
    NewBy(1, NK_SURVIVAL);
    if (!t_ws)
        return;
    RunCheck();
    for (n = 0; n < s_nProb; n++)
        printf("survival, hint: %s\n", U(s_prob[n].text));
    Check(!s_nErr && s_m.mode == WM_SURVIVAL && s_m.holdZone, "survival at once");
    Tap(C_WAVE, 2);
    Check(s_sel == SL_MISSION, "a wave in the time plan leads to the settings");
    k = s_m.kinds;
    Tap(C_KIND, 2);
    Check(s_m.kinds != k, "a kind of wave less");
    n = s_m.waves;
    Tap(C_MVAL, MV_WAVES * 2 + 1);
    Check(s_m.waves > n || !s_m.waves, "more waves");
    k = s_m.extras;
    Tap(C_MTOG, MT_PREVIEW);
    Tap(C_MTOG, MT_BOSS);
    Check(s_m.extras == (k ^ WX_PREVIEW ^ WX_BOSS), "both switches");
    Key(WSK_ESC);
    Tap(C_SIDETAB, WS_ENEMY);
    Tap(C_BLOCK, BL_WAVE);
    n = s_m.npts;
    MapTap(600, 300);
    Check(s_m.npts == n + 1 && s_m.pts[n].kind == WP_SPAWN, "one more place they come from");
    MapTap(480, 200);
    Check(s_m.npts == n + 2, "and one more");
    t_ws->press(0, 1, 480, 300);
    XF();
    Tap(C_SIDETAB, WS_ALLY);
    Tap(C_TILE, PR_TANKS);
    MapTap(1040, 560);
    Check(s_m.ngroups > 0 && s_m.groups[s_m.ngroups - 1].side == WS_ALLY, "friends in survival");
    RunCheck();
    Check(!s_nErr, "still playable");
#ifndef REAL_MISSION
    s_time = WaveTime(4);
    XF();
    t_playAt = 0;
    Tap(C_TESTAT, 0);
    Check(t_playAt == 4000, "test from wave 4: %d", t_playAt);
#endif
    t_wide = 0;
}

#ifndef REAL_MISSION
static void TestNames(void)
{
    int i, a, b, d;
    wchar_t was[64];
    StartWs();
    Generate(&t_mi[0], NK_RAID, 0, 2, 1);
    s_rev = ++s_revMax;
    NewSession(L"");
    for (i = a = b = 0; i < s_m.ntrig; i++)
        for (d = 0; d < s_m.trig[i].nact; d++) {
            const WmAction *x = &s_m.trig[i].act[d];
            a += x->kind == WT_OBJECTIVE_ADD;
            b += x->kind == WT_OBJECTIVE_DONE && Tr(x->ref) && ActOf(Tr(x->ref), WT_OBJECTIVE_ADD) >= 0;
        }
    Check(a >= 1 && a == b, "raid: %d goals, %d of them are ticked off", a, b);
    strcpy(s_m.name, "Original");
    s_rev = ++s_revMax;
    Check(XSave() && !lstrcmpW(s_file, L"Original"), "saved as %s", U(s_file));
    s_m.ap = 1234;
    s_rev = ++s_revMax;
    Check(XSave() && !lstrcmpW(s_file, L"Original") && t_disk[DiskFind(L"Original")].ap == 1234, "same name: same file");
    strcpy(s_m.name, "Variante");
    s_m.ap = 4321;
    s_rev = ++s_revMax;
    Check(XSave() && !lstrcmpW(s_file, L"Variante") && t_disk[DiskFind(L"Original")].ap == 1234 && t_disk[DiskFind(L"Variante")].ap == 4321,
          "another name: a file of its own (%s), the original stays", U(s_file));
    s_rev = ++s_revMax;
    Check(XSave() && !lstrcmpW(s_file, L"Variante"), "and from then on that one");
    s_m.ap = 5000;
    s_rev = ++s_revMax;
    d = t_nd;
    KeepOld();
    KeepOld();
    Check(t_nd == d + 1, "kept once, not twice (%d)", t_nd - d);
    s_win = XW_OPEN;
    ListFiles();
    i = FileNo(L"Original");
    lstrcpynW(was, i < s_nfiles ? s_files[i] : L"?", 64);
    lstrcpyW(t_dname[t_nd], L"AAA neu dazu");
    t_disk[t_nd++] = s_m;
    s_m.ap = 5001;
    s_rev = ++s_revMax;
    WindowCmd(H(C_OEDIT, i), C_OEDIT, i);
    if (lstrcmpW(s_file, was)) {
        printf("  toast: %s\n", U(t_toast));
        WindowCmd(H(C_OEDIT, i), C_OEDIT, i);
    }
    Check(!lstrcmpW(s_file, was) && s_m.ap == 1234, "opened %s, its file is %s", U(was), U(s_file));
    s_win = XW_NONE;
    t_nd = 0;
    StartWs();
}
#else
static void TestNames(void) { }
#endif

static void TestGoThere(void)
{
    int i, m = Map_Find("seattle2"), ok = 1, n = 0;
    StartWs();
    Generate(&t_mi[m < 0 ? 0 : m], NK_CONVOY, 0, 1, 1);
    s_rev = ++s_revMax;
    Repair();
    for (i = 0; i < s_m.ngroups; i++) {
        const WmPoint *p = Pt(s_m.groups[i].spawn);
        if (!p)
            continue;
        n++;
        t_look[0] = -1.0f;
        XSelect(SL_GROUP, s_m.groups[i].id);
        GoThere();
        ok &= t_look[0] == p->x && t_look[2] == p->z;
    }
    Check(ok && n > 1, "camera: to the start of every group (%d)", n);
    for (i = 0; i < s_m.npts; i++) {
        t_look[0] = -1.0f;
        XSelect(SL_POINT, s_m.pts[i].id);
        GoThere();
        ok &= t_look[0] == s_m.pts[i].x;
    }
    Check(ok, "camera: to every point");
    for (i = 0; i < s_m.ntrig; i++) {
        XSelect(SL_TRIG, s_m.trig[i].id);
        GoThere();
    }
    t_look[0] = -1.0f;
    XSelect(SL_MISSION, 0);
    GoThere();
    XSelect(SL_GROUP, 9999);
    GoThere();
    Check(t_look[0] == -1.0f, "camera: stays when there is no place");
}

/* every kind x length x difficulty x side: complete, right, playable */
static void TestGen(void)
{
    static const wchar_t *const k_n[NK_COUNT] = { L"hold", L"attack", L"convoy", L"raid", L"survival", L"empty" };
    int m, k, v, i, n = 0, maxT = 0, maxG = 0, maxP = 0;
    wchar_t why[200];
    StartWs();
    t_wide = 1;
#ifdef REAL_MISSION
    for (m = 0; m < N(t_mi); m++)
        t_mi[m].startable = 1;
#endif
    for (m = 0; m < N(t_mi); m++)
        for (k = 0; k < NK_COUNT && t_mi[m].startable; k++)
            for (v = 0; v < 18; v++) {
                Generate(&t_mi[m], k, v / 9, v % 3, v / 3 % 3);
                s_rev = ++s_revMax;
                s_allOk = 1;
                if (Wrong(&s_m)) {
                    Check(0, "%s %s %d: %s", t_mi[m].folder, U(k_n[k]), v, Wrong(&s_m));
                    continue;
                }
                Repair();
                RunCheck();
                for (i = 0; i < s_nProb; i++)
                    if (!s_prob[i].tip || (k != NK_EMPTY && Wm_Place(t_mi[m].folder)))
                        Check(0, "%s %s %d: %s", t_mi[m].folder, U(k_n[k]), v, U(s_prob[i].text));
                Check(Wm_Check(&s_m, why, 200), "%s %s %d: %s", t_mi[m].folder, U(k_n[k]), v, U(why));
                maxT = s_m.ntrig > maxT ? s_m.ntrig : maxT;
                maxG = s_m.ngroups > maxG ? s_m.ngroups : maxG;
                maxP = s_m.npts > maxP ? s_m.npts : maxP;
                n++;
            }
#ifdef REAL_MISSION
    for (k = 0; k < NK_COUNT; k++) {
        char path[MAX_PATH], *x;
        Generate(&t_mi[Map_Find("usfarmland5")], k, 0, 0, 1);
        sprintf(path, "%s\\boot_gen%ls.py", t_out, k_n[k]);
        x = Wm_ToBoot(&s_m, 1);
        if (x)
            SaveText(path, x);
        free(x);
        for (v = 0; v < 6; v++) {
            int len = 0;
            g_de = v & 1;
            Generate(&t_mi[Map_Find(v < 2 ? "usfarmland5" : v < 4 ? "seattle2" : "europe1")], k, v >> 1 & 1, v / 2, 1);
            x = Wm_ToText(&s_m, &len);
            sprintf(path, "%s\\gen%ls%d.wfm", t_out, k_n[k], v);
            if (x)
                SaveText(path, x);
            free(x);
        }
        g_de = 1;
    }
#endif
#ifdef REAL_MISSION
    t_mi[Map_Find("europe1")].startable = 0;
#endif
    t_wide = 0;
    printf("generated: %d missions, up to %d events, %d groups, %d places\n", n, maxT, maxG, maxP);
}

static int t_tips, t_states;
static void LookAt_(const char *what)
{
    static BYTE seen[2][C_COUNT];
    int i, k, c;
    Tip o;
    s_hot = 0;
    Draw();
    t_states++;
    for (i = 0; i < T.n; i++) {
        const WsItem *it = &T.it[i];
        if (it->hit <= 0 || (it->hit >= WKH_TAB && it->hit <= WKH_HEAD))
            continue;
        c = it->hit >> 16;
        Check(c > C_NONE && c < C_COUNT, "%s: number %d/%d of a widget", what, c, it->hit & 0xFFFF);
        if (c <= C_NONE || c >= C_COUNT || c == C_BAR)
            ;
        Check(it->x + it->w > 0 && it->y + it->h > -4000 && it->x < T.vw + 1 && it->w <= T.vw + 1, "%s: widget %d/%d outside: %.0f %.0f %.0f %.0f", what, c, it->hit & 0xFFFF, it->x, it->y, it->w, it->h);
        k = TipOf(it->hit, &o);
        t_tips++;
        if (!k && (c == C_SCROLL || (c == C_MENU && (it->hit & 0xFFFF) == 1)))
            continue;
        if (!k || !o.t || !o.t[0] || !o.d || !o.d[0]) {
            if (!seen[g_de][c]++)
                Check(0, "%s: widget %d/%d has no explanation (%s | %s)", what, c, it->hit & 0xFFFF, U(o.t ? o.t : L"-"), U(o.d ? o.d : L"-"));
            continue;
        }
        Check(lstrlenW(o.t) < 70 && lstrlenW(o.d) < 230 && lstrlenW(o.h ? o.h : L"") < 120, "%s: explanation of %d/%d is too long: %s", what, c, it->hit & 0xFFFF, U(o.d));
        Check(!wcschr(o.t, 0x2014) && !wcschr(o.d, 0x2014), "%s: dash in the explanation of %d", what, c);
        if (!g_de && (wcspbrk(o.d, L"äöüßÄÖÜ") || wcspbrk(o.t, L"äöüßÄÖÜ")) && !wcsstr(o.t, L"Br\x00FC"))
            Check(0, "%s: German in the English explanation of %d: %s | %s", what, c, U(o.t), U(o.d));
    }
}

static void LookTip(int hit)
{
    int n;
    Draw();
    n = T.n;
    s_hot = hit;
    Draw();
    t_now += 700;
    Draw();
    Check(T.n > n, "the explanation of %d/%d appears", hit >> 16, hit & 0xFFFF);
    s_hot = 0;
    t_now += 100;
    Draw();
}

static void Fill_(void)
{
    int i;
    while (s_m.npts < WM_MAXPTS) {
        WmPoint *p = &s_m.pts[s_m.npts];
        *p = s_m.pts[0];
        p->id = NewPtId();
        p->kind = s_m.npts % 5 == 4 ? WP_ZONE : WP_SPAWN;
        p->r = 40;
        p->x = (float)(150 + s_m.npts * 37 % 740);
        p->z = (float)(110 + s_m.npts * 53 % 1100);
        memset(p->name, 'W', sizeof(p->name) - 1);
        p->name[sizeof(p->name) - 1] = 0;
        s_m.npts++;
    }
    for (i = 0; s_m.ngroups < WM_MAXGROUPS; i++) {
        WmGroup *g = &s_m.groups[s_m.ngroups];
        *g = s_m.groups[0];
        g->id = NewGrId();
        g->side = i % 3;
        g->spawn = s_m.pts[1 + i % (WM_MAXPTS - 1)].id;
        g->target = s_m.pts[1 + (i * 7 + 3) % (WM_MAXPTS - 1)].id;
        g->order = g->side == WS_PLAYER ? WO_HOLD : WO_ATTACK;
        FillPreset(g, i % NPRE, 100);
        g->atStart = i & 1;
        memset(g->name, 'W', sizeof(g->name) - 1);
        s_m.ngroups++;
    }
    for (i = 0; s_m.ntrig < WM_MAXTRIG; i++) {
        WmTrigger *t = &s_m.trig[s_m.ntrig];
        memset(t, 0, sizeof(*t));
        t->id = NewTrId();
        t->cond = i % 3 ? WC_START : WC_GROUP_DEAD;
        t->ref = i % 3 ? 0 : s_m.groups[i % WM_MAXGROUPS].id;
        t->n = i % 3 ? 10 + i * 11 : 0;
        memset(t->name, 'W', sizeof(t->name) - 1);
        t->nact = WM_MAXACT;
        t->act[0].kind = WT_SPAWN;
        t->act[0].ref = s_m.groups[i % WM_MAXGROUPS].id;
        t->act[1].kind = WT_MESSAGE;
        memset(t->act[1].text, 'W', sizeof(t->act[1].text) - 1);
        t->act[2].kind = WT_STRIKE;
        t->act[2].ref = s_m.pts[2].id;
        t->act[3].kind = WT_ORDER;
        t->act[3].ref = t->act[0].ref;
        t->act[3].ref2 = s_m.pts[5].id;
        t->act[3].n = WO_ATTACK;
        s_m.ntrig++;
    }
    s_rev = ++s_revMax;
    Repair();
}

static void TestLook(void)
{
    static const int size[3][2] = { { 1920, 1080 }, { 1500, 1125 }, { 2580, 1080 } };
    static const char *const k_size[3] = { "1920", "1024", "3440" };
    char w[80];
    int l, s, i, j, kind;
    for (l = 0; l < 2; l++)
        for (s = 0; s < 3; s++) {
            StartWs();
            g_de = 1;
            for (kind = 0; kind < 3; kind++) {
                static const int k_nk[3] = { NK_HOLD, NK_SURVIVAL, NK_EMPTY };
                if (kind)
                    StartWs();
                g_de = 1;
                t_wide = 1;
                NewBy(kind == 1 ? 1 : 0, k_nk[kind]);
                t_wide = 0;
                if (!t_ws)
                    return;
                g_de = l;
                Generate(&t_mi[kind == 1 ? 1 : 0], k_nk[kind], 0, 1, 1);
                s_rev = ++s_revMax;
                t_W = size[s][0];
                t_H = size[s][1];
#define LOOK(what) (sprintf(w, "%s %s %d %s", k_size[s], l ? "de" : "en", kind, what), XF(), LookAt_(w))
                for (i = 0; i < TB_COUNT; i++) {
                    s_tab = i;
                    LOOK("tab");
                }
                s_tab = TB_PLAN;
                for (i = 0; i < WS_COUNT; i++) {
                    BYTE bl[BL_COUNT];
                    int n;
                    s_side = i;
                    LOOK("side");
                    s_tool = SideTool(i);
                    LOOK("troop chosen");
                    n = Blocks(i, bl);
                    for (j = 0; j < n; j++) {
                        s_tool = bl[j] == BL_ZONE ? TL_ZONE : bl[j] == BL_DROP ? TL_DROP : bl[j] == BL_WAVE ? TL_WAVE : TL_BLOCK;
                        s_block = bl[j];
                        if (bl[j] != BL_MSG)
                            LOOK("block chosen");
                    }
                    s_tool = TL_SEL;
                }
                s_time = 100;
                LOOK("preview");
                s_time = 0;
                for (i = 0; i < s_m.ngroups; i++) {
                    XSelect(SL_GROUP, s_m.groups[i].id);
                    LOOK("group");
                    s_more = 1;
                    LOOK("group, more");
                    s_unit = -1;
                    LOOK("units");
                }
                for (i = 0; i < s_m.npts; i++) {
                    XSelect(SL_POINT, s_m.pts[i].id);
                    LOOK("point");
                }
                for (i = 0; i < s_m.ntrig; i++) {
                    XSelect(SL_TRIG, s_m.trig[i].id);
                    LOOK("event");
                    s_pane = PN_COND;
                    LOOK("condition");
                    s_pane = PN_ACT;
                    LOOK("action");
                }
                if (s_m.ntrig && s_m.ngroups) {
                    WmTrigger *t = &s_m.trig[0];
                    int zone = FirstRef(RT_ZONE, 0, 0), gr = s_m.groups[0].id;
                    XSelect(SL_TRIG, t->id);
                    for (i = 0; i < WC_COUNT; i++) {
                        t->cond = i;
                        t->ref = k_cond[i].ref == RT_GROUP ? gr : k_cond[i].ref == RT_ZONE ? zone : k_cond[i].ref == RT_TRIG ? s_m.trig[s_m.ntrig - 1].id : 0;
                        t->n = i == WC_GROUP_IN ? zone : k_cond[i].n;
                        s_rev = ++s_revMax;
                        s_tab = TB_WHEN;
                        LOOK("every condition");
                    }
                    for (i = 0; i < WT_COUNT; i++) {
                        t->nact = 1;
                        memset(&t->act[0], 0, sizeof(t->act[0]));
                        t->act[0].kind = i;
                        t->act[0].ref = k_act[i].ref == RT_GROUP ? gr : k_act[i].ref == RT_POINT || k_act[i].ref == RT_ZONE ? zone : 0;
                        s_rev = ++s_revMax;
                        LOOK("every action");
                    }
                    s_tab = TB_PLAN;
                }
                XSelect(SL_MISSION, 0);
                LOOK("mission");
                XSelect(SL_NONE, 0);
                s_menu = 1;
                LOOK("menu");
                s_menu = 0;
                OpenWin(XW_SHARE);
                LOOK("share");
                for (i = XW_NEW; i <= XW_CODE; i++) {
                    OpenWin(i);
                    LOOK("page");
                    s_draft.have = 1;
                    lstrcpyW(s_draft.name, L"ABC");
                    lstrcpyW(s_draft.when, L"today, 12:00");
                    LOOK("page, draft");
                    s_draft.have = 0;
                }
                XShow(XV_MAP, XW_NONE);
                for (i = 0; i < 2; i++)
                    LookTip(i ? H(C_TEST, 0) : H(C_TILE, PR_TANKS));
                LookTip(H(C_NEEDLE, 0));
                if (!kind) {
                    Fill_();
                    Check(!Wrong(&s_m), "full mission: %s", Wrong(&s_m));
                    s_time = 200;
                    for (i = 0; i < TB_COUNT; i++) {
                        s_tab = i;
                        XSelect(i == 1 ? SL_TRIG : i == 2 ? SL_GROUP : i == 3 ? SL_POINT : SL_NONE, i == 1 ? s_m.trig[20].id : i == 2 ? s_m.groups[20].id : s_m.pts[20].id);
                        s_more = 1;
                        LOOK("full");
                    }
                    s_tab = TB_PLAN;
                    LOOK("full");
                    XSelect(SL_MISSION, 0);
                    LOOK("full, mission");
                    s_m.mode = WM_SURVIVAL;
                    s_m.waves = 40;
                    s_rev = ++s_revMax;
                    for (i = 0; i < TB_COUNT; i++) {
                        s_tab = i;
                        LOOK("full, survival");
                    }
                    s_tab = TB_PLAN;
                    s_menu = 1;
                    LOOK("full, menu");
                    s_menu = 0;
                    XSelect(SL_TRIG, s_m.trig[20].id);
                    LOOK("full, event");
                    s_time = 0;
                }
            }
        }
    g_de = 1;
    t_W = 1920;
    t_H = 1080;
    printf("look: %d states, %d explanations, up to %d items (%d without the symbols on the map, %d of them without bars), %d letters, %d lines and rings\n", t_states, t_tips, t_maxN, t_maxRest, t_maxBase, t_maxText, t_maxMarks);
}

/* random hands */
static int s_last;
static WmMission s_keep;                 /* before the step */
static void FuzzMap(int n, unsigned seed)
{
    static const int size[3][2] = { { 1920, 1080 }, { 1500, 1125 }, { 2580, 1080 } };
    int i, k, views[3] = { 0 }, wins[5] = { 0 }, sel[SL_COUNT] = { 0 }, tabs[TB_COUNT] = { 0 }, cmds[C_COUNT] = { 0 }, never = 0, changes = 0, drafts = 0;
    const char *w;
    StartWs();
    g_de = 1;
    t_strict = 0;
    t_seed = seed;
    NewBy(0, (int)(seed % NK_COUNT));
    s_keep = s_m;
    for (i = 0; i < n && t_bad < 20; i++) {
        int was = s_undoN, first = s_undo0, sess = s_sess, back = 0, had = s_have;
        t_now += Rnd(400);
        if (!Rnd(300))
            t_now += 60000;
        Frame();
        if (!t_ws || t_open) {
            if (Wm_Playing() && s_test && Rnd(4)) {
                if (!t_map[0])
                    Loaded();
                t_open = 0;
                Wait(3);
                s_keep = s_m;
                continue;
            }
            t_open = 1;
            if (!t_map[0] && t_started && Rnd(4))
                Loaded();
            else if (t_playing || Rnd(3)) {
                if (Wm_Playing()) {
                    Wm_Stop();
                    t_map[0] = 0;
                    t_custom = t_world = 0;
                    Wait(3);
                }
                t_playing = 0;
                t_custom = t_world = 1;
                strcpy(t_map, s_have ? s_m.map : "seattle2");
                strcpy(s_edMap, t_map);
                s_ed = ED_ON;
                Sense();
                s_test = 0;
            }
            if (!Rnd(5))
                Editor_OpenTab();
            else if (Rnd(5))
                XFromMenu(Rnd(XW_SHARE + 1));
            t_open = 0;
            s_keep = s_m;
            continue;
        }
        if (!Rnd(150) && s_draftMine) {
            s_have = s_undoN = s_redoN = s_draftMine = s_test = s_ed = t_playing = t_custom = t_world = s_mine = 0;
            t_map[0] = 0;
            s_draftRev = -1;
            memset(&s_m, 0, sizeof(s_m));
            t_ws = NULL;
            t_open = 0;
            Editor_OpenTab();
            s_keep = s_m;
            continue;
        }
        if (!Rnd(20)) {
            s_more = 1;
            s_cardY = (float)Rnd(700);
        }
        if (!Rnd(200)) {                 /* another screen */
            k = Rnd(3);
            t_W = size[k][0];
            t_H = size[k][1];
        }
        views[s_view]++;
        sel[s_sel]++;
        wins[s_win]++;
        tabs[s_tab]++;
        Draw();
        k = Rnd(100);
        if (t_ws->state() & WSS_TYPING) {
            RandomText();
            if (k < 60)
                t_ws->key(WSK_CHAR, t_text[0] ? t_text[0] : L'x');
            else
                t_ws->key(k < 70 ? WSK_BACK : k < 85 ? WSK_ENTER : k < 92 ? WSK_PASTE : WSK_ESC, 0);
        } else if (k < 62) {
            int at = Rnd(T.n + !T.n), tries, hit = 0;
            for (tries = 0; tries < T.n && T.it[at].hit <= 0; tries++)
                at = (at + 1) % T.n;
            hit = T.it[at].hit;
            if (hit > 0) {
                float x, y;
                int c = hit >> 16, r;
                if ((c == C_DEL || c == C_NGO || c == C_OEDIT || c == C_UNDO || c == C_IEDIT || c == C_DRAFT || hit == H(C_MI, MI_LEAVE) || hit == H(C_MI, MI_COOP) || c == C_TEST || c == C_TESTAT) && Rnd(4))
                    continue;
                if (!Where(hit, &x, &y))
                    continue;
                if (c < C_COUNT)
                    cmds[c]++;
                t_ws->hover(hit, (int)x, (int)y);
                s_last = hit;
                back = c == C_UNDO || c == C_REDO;
                r = t_ws->press(hit, 0, (int)x, (int)y);
                if (r && t_ws) {
                    int steps = Rnd(4);
                    while (steps-- > 0) {
                        t_ws->drag((int)x + Rnd(600) - 300, (int)y + Rnd(200) - 100, 0);
                        if (!Rnd(4))
                            Frame();
                        Draw();
                    }
                    t_ws->drag((int)x + Rnd(600) - 300, (int)y + Rnd(200) - 100, Rnd(8) ? 1 : -1);
                }
            }
        } else if (k < 86) {             /* the map */
            int x = 335 + Rnd(1160), y = 65 + Rnd(710), r;
            if (HitXY((float)x, (float)y) == 0) {
                static Sym sy[MAXSYM];
                int ns = Syms(sy);
                if (ns && Rnd(2)) {
                    x = (int)sy[k % ns].x;
                    y = (int)sy[k % ns].y;
                } else if (!Rnd(4) && s_m.npts) {
                    const WmPoint *p = &s_m.pts[Rnd(s_m.npts)];
                    x = (int)(p->x + p->r);
                    y = (int)p->z;
                }
                r = t_ws->press(0, !Rnd(8), x, y);
                if (r && t_ws) {
                    t_ws->drag(x + Rnd(200) - 100, y + Rnd(200) - 100, 0);
                    Draw();
                    t_ws->drag(x + Rnd(200) - 100, y + Rnd(200) - 100, Rnd(8) ? 1 : -1);
                }
            }
        } else if (k < 90) {
            t_ws->hover(0, Rnd(t_W), Rnd(t_H));
            t_ws->wheel(0, Rnd(7) - 3);
        } else if (k < 94) {
            int key = Rnd(3) ? WSK_ESC : Rnd(3) ? WSK_DEL : Rnd(2) ? WSK_UNDO : WSK_SAVE;
            back = key == WSK_UNDO;
            t_ws->key(key, 0);
        } else if (k < 97) {
            int c = 1 + Rnd(C_COUNT + 2);
            back = c == C_UNDO || c == C_REDO;
            s_last = H(c, Rnd(4) ? Rnd(130) : Rnd(0x10000));
            if (t_ws->press(s_last, 0, Rnd(t_W), Rnd(t_H)) && t_ws)
                t_ws->drag(Rnd(t_W), Rnd(t_H), Rnd(8) ? 1 : -1);
        } else if (k == 97) {
            t_refuse = !Rnd(6);
            t_failSave = !Rnd(5);
            t_lobbyNo = !Rnd(3);
            if (Rnd(2))
                g_de = !g_de;
        } else if (k == 98 && s_have)
            Go(Rnd(P_REF + 1), Rnd(30), Rnd(5), Rnd(8));
        s_drag.mode = DM_NONE;
        if (t_nd > 5)
            t_nd = 3;
        w = s_have ? Wrong(&s_m) : NULL;
        Check(!w, "map step %d (seed %u): %s", i, seed, w);
        if (w) {
            int j, q;
            printf("k %d last hit %d/%d\n", k, s_last >> 16, s_last & 0xFFFF);
            for (q = 0; q < 2; q++) {
                const WmMission *mm = q ? &s_m : &s_keep;
                for (j = 0; j < mm->ntrig; j++)
                    printf("%s trig %d cond %d ref %d n %d nact %d\n", q ? "after " : "before", mm->trig[j].id, mm->trig[j].cond, mm->trig[j].ref, mm->trig[j].n, mm->trig[j].nact);
                for (j = 0; j < mm->npts; j++)
                    printf("  pt %d kind %d\n", mm->pts[j].id, mm->pts[j].kind);
                for (j = 0; j < mm->ngroups; j++)
                    printf("  gr %d side %d spawn %d target %d\n", mm->groups[j].id, mm->groups[j].side, mm->groups[j].spawn, mm->groups[j].target);
            }
            break;
        }
        if (had && s_have && !back && memcmp(&s_m, &s_keep, sizeof(s_m))) {
            int found = 0;
            changes++;
            for (k = 0; k < s_undoN && !found; k++)
                found = !memcmp(&s_undo[(s_undo0 + k) % NUNDO].m, &s_keep, sizeof(s_m));
            if (!found && s_view == XV_PAGE) {
                memcpy(s_keep.name, s_m.name, sizeof(s_m.name));
                found = !memcmp(&s_m, &s_keep, sizeof(s_m));
            }
            Check(found || s_lastKey, "map step %d (seed %u): changed by %d/%d, but undo does not know the mission from before (%d -> %d steps, first %d -> %d, session %d -> %d)",
                  i, seed, s_last >> 16, s_last & 0xFFFF, was, s_undoN, first, s_undo0, sess, s_sess);
        }
        Check(s_undoN >= 0 && s_undoN <= NUNDO && s_redoN >= 0 && s_redoN <= NUNDO, "undo %d, redo %d", s_undoN, s_redoN);
        drafts += s_draftMine;
        s_keep = s_m;
    }
    printf("map fuzz (seed %u): %d steps, %d changes, view map %d test %d page %d, windows %d %d %d %d, selected %d %d %d %d %d, tabs %d %d %d %d, with a draft %d\n", seed, i, changes,
           views[XV_MAP], views[XV_TEST], views[XV_PAGE], wins[1], wins[2], wins[3], wins[4], sel[0], sel[1], sel[2], sel[3], sel[4], tabs[0], tabs[1], tabs[2], tabs[3], drafts);
    for (k = 1; k < C_COUNT; k++)
        if (!cmds[k])
            printf("%s%d", never++ ? " " : "commands never clicked: ", k);
    if (never)
        printf("\n");
    g_de = 1;
    t_strict = 1;
    t_refuse = t_failSave = t_lobbyNo = 0;
    t_wsOk = 0;
    t_ws = NULL;
    t_W = 1920;
    t_H = 1080;
}
