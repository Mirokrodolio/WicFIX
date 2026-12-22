/* part of editor.c: the editor on the map */

/* state */
enum { XV_MAP, XV_TEST , XV_PAGE };
enum { XW_NONE, XW_NEW, XW_OPEN, XW_CODE , XW_SHARE };
enum { TL_SEL, TL_ENEMY, TL_ALLY, TL_OWN, TL_ZONE, TL_COUNT,
       TL_PICK = TL_COUNT , TL_DROP /* places s_dropKind */, TL_WAVE, TL_BLOCK /* s_block */ };
enum { BL_AMBUSH, BL_PARA, BL_PATROL, BL_AIR, BL_ZONE, BL_DROP, BL_MSG, BL_WAVE, BL_COUNT };
enum { SL_NONE, SL_GROUP, SL_POINT, SL_TRIG, SL_MISSION, SL_COUNT };
enum { TB_PLAN, TB_WHEN, TB_END /* victory and defeat */, TB_CHECK, TB_COUNT };
enum { PN_MAIN, PN_COND, PN_ACT };
static int s_view, s_win, s_tool, s_sel, s_selId;
static int s_side = WS_ENEMY;
static int s_tab, s_pane, s_menu;
static int s_block, s_blkStep;
static float s_blkAt[3];
static float s_time;
static int s_play;
static DWORD s_playTick;
static int s_tested = -1;
static int s_more;
static int s_unit;
static int s_pickSlot, s_dropKind = WP_DROPZONE;
static float s_cardY, s_cardH;
static int s_evTop, s_prTop;
static int s_tf = -1;                    /* text field being typed in: TF_*, -1 = none */
static wchar_t s_tb[420];                /* its text */
static float s_u = 1.0f, s_vw = 1920.0f, s_vh = 1080.0f;
static float s_tx0, s_tx1 = 1.0f;
static int s_tT = 480;
static int s_mx = -1, s_my = -1, s_hot;
static int s_xArm;
static DWORD s_xArmTick;
enum { DM_NONE, DM_SYM, DM_TIME, DM_EDGE , DM_NEEDLE, DM_SCROLL };
static struct { int mode, kind, id, moved, x, y, dx, dy, t; } s_drag;
static struct { int map, kind, sov, len, diff, top; } s_new = { -1, 0, 0, 1, 1, 0 };
static int s_openTop;
static const char *UnitPic(const char *key);
static BYTE s_fileOrder[MAXFILES];
static struct { char map[32]; int state , surv; wchar_t file[64]; } s_meta[MAXFILES];
static wchar_t s_renFile[64];
static struct { char *code; int len, rev; } s_share = { NULL, 0, -1 };
static struct { int state; int lost /* parts left out */; WmMission m; wchar_t why[200], line[240]; } s_imp;
static struct { int have; wchar_t when[64], name[72]; } s_draft;

#define H(c, a) ((c) << 16 | ((a) & 0xFFFF))
enum { C_NONE, C_TOOL, C_NAME, C_STATUS, C_UNDO, C_REDO, C_STEP, C_MENU, C_MI , C_SHARE, C_TEST, C_DEL, C_CARDX, C_MORE, C_TXT,
       C_SIDETAB, C_TILE /* preset */, C_BLOCK, C_TAB, C_NEXT,
       C_UMIN, C_UPLUS, C_USEL, C_UBACK, C_NAT, C_TAKE, C_WHEN, C_ORDER, C_BEH, C_ARR, C_DUP, C_SIDE, C_TRIG,
       C_PANE, C_COND, C_REF , C_PICK /* slot */, C_N , C_REP, C_ZR, C_ACTADD, C_ACTDEL,
       C_NEEDLE, C_PLAY, C_TESTAT, C_TIME, C_BAR , C_WAVE, C_EV, C_EVNEW, C_WINK, C_LOSEK,
       C_TEAM, C_DIFF, C_MVAL , C_MTOG, C_KIND,
       C_ZUSE, C_ZTIME, C_NSET , C_PROB, C_SCROLL /* SC_* */,
       C_WX , C_PAGE, C_NMAP, C_NKIND, C_NSIDE, C_NLEN, C_NDIFF, C_NGO, C_OPLAY, C_OEDIT, C_OREN, C_ODUP, C_ODEL,
       C_FOLDER, C_COPY, C_FILE, C_PASTE, C_IPLAY, C_IKEEP, C_IEDIT, C_IDROP, C_GOON, C_DRAFT, C_DRAFTX, C_BACK, C_AGAIN, C_COUNT };
enum { MI_NEW, MI_OPEN, MI_SAVE, MI_SET, MI_COOP, MI_LEAVE, MI_COUNT };
enum { TF_NAME, TF_AUTHOR, TF_DESC, TF_GROUP, TF_POINT, TF_FILE, TF_ACT };
enum { MV_AP, MV_APMIN, MV_TA, MV_WAVES, MV_STRENGTH, MV_GROWTH, MV_PAUSE, MV_COUNT };
enum { MT_UNITS, MT_TA, MT_PREVIEW, MT_BOSS, MT_COUNT };                                   /* its switches */

static void XSelect(int sel, int id)
{
    if (s_sel != sel || s_selId != id) {
        s_more = s_unit = 0;
        s_pane = PN_MAIN;
        s_cardY = 0;
    }
    s_sel = sel;
    s_selId = id;
}

static int Armed(int hit) { return s_xArm == hit && GetTickCount() - s_xArmTick < 4000; }

/* ready-made troops */
enum { PR_SMALL, PR_TANKS, PR_MIXED, PR_HELI, PR_ART, PR_INF, PR_AA, PR_SUPPLY, PR_PARA, PR_AMBUSH, PR_PATROL, NPRE };
/* us = the American unit of that role */
static const struct { Txt2 t; int n; struct { int kind, cost, count; const char *us; } u[4]; } k_pre[NPRE] = {
    { { L"Small troop", L"Kleiner Trupp" }, 2, { { WK_INFANTRY, 650, 2 }, { WK_VEHICLES, 550, 1 } } },
    { { L"Tanks", L"Panzer" }, 2, { { WK_TANKS, 800, 2 }, { WK_VEHICLES, 750, 2 } } },
    { { L"Mixed", L"Gemischt" }, 4, { { WK_INFANTRY, 650, 1 }, { WK_INFANTRY, 800, 1 }, { WK_TANKS, 800, 2 }, { WK_VEHICLES, 900, 1 } } },
    { { L"Helicopters", L"Hubschrauber" }, 2, { { WK_AIR, 900, 2 }, { WK_AIR, 600, 1 } } },
    { { L"Artillery", L"Artillerie" }, 2, { { WK_ARTILLERY, 900, 2 }, { WK_INFANTRY, 650, 1 } } },
    { { L"Infantry", L"Infanterie" }, 2, { { WK_INFANTRY, 650, 3, "US_Squad_Infantry" }, { WK_INFANTRY, 800, 1, "US_Squad_Mechanized" } } },
    { { L"Anti-air", L"Flugabwehr" }, 2, { { WK_VEHICLES, 900, 2, "US_M730A2_AA" }, { WK_VEHICLES, 650, 1, "US_M163" } } },
    { { L"Supplies", L"Nachschub" }, 2, { { WK_VEHICLES, 300, 3, "US_M-939_Truck" }, { WK_VEHICLES, 900, 1, "US_M88A1_Arv" } } },
    { { L"Paratroopers", L"Fallschirmjäger" }, 2, { { WK_INFANTRY, 650, 2, "US_Squad_Infantry" }, { WK_INFANTRY, 800, 1, "US_Squad_Mechanized" } } },
    { { L"Ambush", L"Hinterhalt" }, 2, { { WK_INFANTRY, 800, 2, "US_Squad_Mechanized" }, { WK_TANKS, 800, 1, "US_M60A3" } } },
    { { L"Patrol", L"Patrouille" }, 1, { { WK_TANKS, 800, 4, "US_M60A3" } } } };

static int s_lastPre[WS_COUNT] = { PR_TANKS, PR_TANKS, PR_TANKS };

static const WmUnitType *Role(int team, const char *us)
{
    int i, n = 0;
    const WmUnitType *all = Wm_UnitTypes(&n);
    for (i = 0; us && all && i + 2 < n; i += 3)
        if (!strcmp(all[i].key, us) && all[i + team - 1].team == team)
            return &all[i + team - 1];
    return NULL;
}

static int GrTeam(const WmGroup *g) { return g->side == WS_ENEMY ? EnemyTeam() : s_m.team; }

/* percent = size, 100 = as in the table; every kind stays at least once */
static void FillPreset(WmGroup *g, int k, int percent)
{
    int i;
    g->nunits = 0;
    memset(g->units, 0, sizeof(g->units));
    for (i = 0; i < k_pre[k].n; i++) {
        const WmUnitType *t = Role(GrTeam(g), k_pre[k].u[i].us);
        if (!t)
            t = TypeFor(GrTeam(g), k_pre[k].u[i].kind, k_pre[k].u[i].cost);
        if (!t)
            continue;
        lstrcpynA(g->units[g->nunits].type, t->key, sizeof(g->units[0].type));
        g->units[g->nunits++].count = Clamp((k_pre[k].u[i].count * percent + 50) / 100, 1, 24);
    }
}

static int PresetOf(const WmGroup *g)    /* -1 = something of his own */
{
    int k, i;
    for (k = 0; k < NPRE; k++) {
        WmGroup t;
        t.side = g->side;
        FillPreset(&t, k, 100);
        if (t.nunits != g->nunits)
            continue;
        for (i = 0; i < t.nunits && t.units[i].count == g->units[i].count && !strcmp(t.units[i].type, g->units[i].type); i++)
            ;
        if (i == t.nunits)
            return k;
    }
    return -1;
}

static int GrIcon(const WmGroup *g)
{
    static const BYTE k_ic[5] = { IC_MAN, IC_TRUCK, IC_TANK, IC_HELI, IC_GUN };
    static const int k_bit[5] = { WK_INFANTRY, WK_VEHICLES, WK_TANKS, WK_AIR, WK_ARTILLERY };
    int sum[5] = { 0 }, i, k, best = 0;
    for (i = 0; i < g->nunits; i++) {
        const WmUnitType *t = Wm_UnitType(g->units[i].type);
        for (k = 0; t && k < 5; k++)
            if (t->kind == k_bit[k])
                sum[k] += t->cost * g->units[i].count;
    }
    for (k = 1; k < 5; k++)
        if (sum[k] > sum[best])
            best = k;
    return k_ic[best];
}

static void NameGroup(WmGroup *g, const wchar_t *base)
{
    int i, n;
    for (n = 1; n < 100; n++) {
        ToU(n == 1 ? base : F(L"%s %d", base, n), g->name, sizeof(g->name));
        for (i = 0; i < s_m.ngroups && (&s_m.groups[i] == g || strcmp(s_m.groups[i].name, g->name)); i++)
            ;
        if (i == s_m.ngroups)
            return;
    }
}

static const wchar_t *BaseName(const WmGroup *g, int pre)
{
    (void)g;
    return k_pre[pre].t[g_de];
}

static int AutoNamed(const WmGroup *g)
{
    const wchar_t *n = Name(g->name);
    int k, l, e;
    for (k = 0; k < NPRE; k++)
        for (l = 0; l < 2; l++) {
            e = lstrlenW(k_pre[k].t[l]);
            if (!wcsncmp(n, k_pre[k].t[l], e) && (!n[e] || (n[e] == L' ' && n[e + 1] >= L'0' && n[e + 1] <= L'9')))
                return 1;
        }
    return 0;
}

/* changes that keep points, groups and events together */
/* (no Step() in here: the caller makes one for the whole thing) */
static int PtUses(int id)
{
    int i, k, n = s_m.holdZone == id;
    for (i = 0; i < s_m.ngroups; i++)
        n += (s_m.groups[i].spawn == id) + (s_m.groups[i].target == id);
    for (i = 0; i < s_m.ntrig; i++) {
        const WmTrigger *t = &s_m.trig[i];
        n += k_cond[t->cond].ref == RT_ZONE && t->ref == id;
        n += t->cond == WC_GROUP_IN && t->n == id;
        for (k = 0; k < t->nact; k++) {
            int r = k_act[t->act[k].kind].ref;
            n += ((r == RT_POINT || r == RT_ZONE) && t->act[k].ref == id) + (t->act[k].kind == WT_ORDER && t->act[k].ref2 == id);
        }
    }
    return n;
}

static void CutPt(int id)
{
    WmPoint *p = Pt(id);
    if (!p)
        return;
    ClearRefs(RT_POINT, id, 0);
    memmove(p, p + 1, (s_m.npts - (p - s_m.pts) - 1) * sizeof(*p));
    memset(&s_m.pts[--s_m.npts], 0, sizeof(*p));
}

static void DropPt(int id)
{
    const WmPoint *p = Pt(id);
    if (p && !PtUses(id) && (p->kind == WP_WAY || (p->kind == WP_SPAWN && s_m.mode != WM_SURVIVAL)))
        CutPt(id);
}

static void CutTr(int id)
{
    WmTrigger *t = Tr(id), old;
    int k;
    if (!t)
        return;
    old = *t;
    ClearRefs(RT_TRIG, id, 0);
    memmove(t, t + 1, (s_m.ntrig - (t - s_m.trig) - 1) * sizeof(*t));
    memset(&s_m.trig[--s_m.ntrig], 0, sizeof(*t));
    for (k = 0; k < old.nact; k++)
        if (old.act[k].kind == WT_STRIKE || old.act[k].kind == WT_CAMERA || old.act[k].kind == WT_ORDER)
            DropPt(old.act[k].kind == WT_ORDER ? old.act[k].ref2 : old.act[k].ref);
}

static void TakeAct(WmTrigger *t, int k)
{
    int id = t->id, pt = t->act[k].kind == WT_ORDER ? t->act[k].ref2 : k_act[t->act[k].kind].ref == RT_POINT ? t->act[k].ref : 0;
    memmove(&t->act[k], &t->act[k + 1], (t->nact - k - 1) * sizeof(t->act[0]));
    memset(&t->act[--t->nact], 0, sizeof(t->act[0]));
    ClearGoals(id);
    DropPt(pt);
}

static void CutAct(WmTrigger *t, int k)
{
    int id = t->id;
    TakeAct(t, k);
    if (!t->nact)
        CutTr(id);
}

/* all actions of that kind (-1 = any about groups) for group id */
static void CutGroupActs(int kind, int id)
{
    int i, k;
    for (i = s_m.ntrig - 1; i >= 0; i--) {
        int tid = s_m.trig[i].id;
        for (k = s_m.trig[i].nact - 1; k >= 0; k--) {
            const WmAction *a = &s_m.trig[i].act[k];
            if (k_act[a->kind].ref == RT_GROUP && a->ref == id && (kind < 0 || a->kind == kind))
                CutAct(&s_m.trig[i], k);
            if (i >= s_m.ntrig || s_m.trig[i].id != tid)
                break;
        }
    }
}

static void CutGr(int id)
{
    WmGroup *g = Gr(id), old;
    int i, k;
    if (!g)
        return;
    old = *g;
    for (i = s_m.ntrig - 1; i >= 0; i--) {
        const WmTrigger *t = &s_m.trig[i];
        int mine = 0, other = 0, zone = t->cond == WC_PLAYER_IN || t->cond == WC_ENEMY_IN ? t->ref : 0;
        for (k = 0; k < t->nact; k++)
            if (k_act[t->act[k].kind].ref == RT_GROUP && t->act[k].ref == id)
                mine++;
            else if (t->act[k].kind != WT_MESSAGE)
                other++;
        if (!mine || other || mine == t->nact)
            continue;
        CutTr(t->id);
        if (Pt(zone) && !PtUses(zone) && !strcmp(Pt(zone)->name, "Falle") + !strcmp(Pt(zone)->name, "Trap"))
            CutPt(zone);
        i = s_m.ntrig;
    }
    CutGroupActs(-1, id);
    ClearRefs(RT_GROUP, id, 0);
    memmove(g, g + 1, (s_m.ngroups - (g - s_m.groups) - 1) * sizeof(*g));
    memset(&s_m.groups[--s_m.ngroups], 0, sizeof(*g));
    DropPt(old.spawn);
    DropPt(old.target);
}

static int OwnSpawn(WmGroup *g, const float w[3])
{
    WmPoint *p = Pt(g->spawn);
    int id;
    if (!p || PtUses(p->id) > 1 || (p->kind != WP_SPAWN && p->kind != WP_WAY)) {
        id = AddPoint(s_m.mode == WM_SURVIVAL ? WP_WAY : WP_SPAWN, w);
        if (!id)
            return 0;
        p = Pt(id);
        p->r = 25.0f;
        lstrcpynA(p->name, g->name, sizeof(p->name));
        g->spawn = id;
    }
    p->x = w[0];
    p->y = w[1];
    p->z = w[2];
    return 1;
}

static int NearestZone(const float w[3])
{
    int i, best = 0;
    float bd = 0;
    for (i = 0; i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        float d = (p->x - w[0]) * (p->x - w[0]) + (p->z - w[2]) * (p->z - w[2]);
        if (p->kind == WP_ZONE && (!best || d < bd)) {
            best = p->id;
            bd = d;
        }
    }
    return best;
}

static WmTrigger *EndTrig(int kind, int cond1, int cond2)
{
    int i;
    for (i = 0; i < s_m.ntrig; i++)
        if (ActOf(&s_m.trig[i], kind) >= 0 && (cond1 < 0 || s_m.trig[i].cond == cond1 || s_m.trig[i].cond == cond2))
            return &s_m.trig[i];
    return NULL;
}

/* name of an event after what it does */
static void NameTrig(WmTrigger *t, const wchar_t *base)
{
    int i, n;
    for (n = 1; n < 100; n++) {
        ToU(n == 1 ? base : F(L"%s %d", base, n), t->name, sizeof(t->name));
        for (i = 0; i < s_m.ntrig && (&s_m.trig[i] == t || strcmp(s_m.trig[i].name, t->name)); i++)
            ;
        if (i == s_m.ntrig)
            return;
    }
}

static int WhenOf(const WmGroup *g)
{
    const WmTrigger *t = SpawnTrig(g->id);
    return g->atStart ? 0 : t && t->cond != WC_START ? 2 : 1;
}

static void SetCondOf(WmTrigger *t, int cond, int all)
{
    t->cond = cond;
    t->n = k_cond[cond].n;
    t->ref = all ? REF_ALL : FirstRef(k_cond[cond].ref, -1, t->id);
    if (cond == WC_GROUP_IN)
        t->n = FirstRef(RT_ZONE, -1, 0);
}

static void SetSomething(WmTrigger *t, int id)
{
    int i;
    SetCondOf(t, WC_GROUP_DEAD, 0);
    if (t->ref == id && id)
        t->ref = 0;
    for (i = 0; i < s_m.ngroups && !t->ref; i++)
        if (s_m.groups[i].id != id && s_m.groups[i].side == WS_ENEMY)
            t->ref = s_m.groups[i].id;
    if (!t->ref && FirstRef(RT_ZONE, 0, 0))
        SetCondOf(t, WC_PLAYER_IN, 0);
}

static void SetWhen(WmGroup *g, int when)
{
    WmTrigger *t = SpawnTrig(g->id);
    int id = g->id;
    if (when == WhenOf(g) && (g->atStart || t))
        return;
    if (when && !t && s_m.ntrig >= WM_MAXTRIG) {
        Toast(1, TrigsFull());
        return;
    }
    Step(TR(L"When they come", L"Wann sie kommen"), 0);
    if (!when) {
        CutGroupActs(WT_SPAWN, id);
        g->atStart = 1;
        return;
    }
    if (!t) {
        t = NewTrig(WC_START, 0, 60);
        NewAct(t, WT_SPAWN, id, 0, NULL);
        NameTrig(t, Name(g->name));
    }
    g->atStart = 0;
    if (when == 1 && t->cond != WC_START)
        SetCondOf(t, WC_START, 0);
    else if (when == 2 && t->cond == WC_START)
        SetSomething(t, id);
}

/* references: one number for every variable that points to something */
/* Trigger slots */
#define SLOT_WIN    80
#define SLOT_TARGET 100
#define SLOT_HOLD   101

static WmTrigger *CardTrig(void)
{
    return s_sel == SL_TRIG ? Tr(s_selId) : s_sel == SL_GROUP ? SpawnTrig(s_selId) : NULL;
}

static WmTrigger *LoseTrig(int k)
{
    return EndTrig(WT_LOSE, k == 0 ? WC_PLAYER_DEAD : k == 1 ? WC_ENEMY_IN : WC_GROUP_DEAD, k == 2 ? WC_GROUP_BELOW : -1);
}

static WmTrigger *SlotTrig(int slot) { return slot < 20 ? CardTrig() : slot < SLOT_WIN ? LoseTrig(slot / 20 - 1) : slot < SLOT_TARGET ? EndTrig(WT_WIN, -1, -1) : NULL; }

static int *SlotVar(int slot, int *type, int *opt)
{
    WmTrigger *t;
    WmGroup *g;
    int k;
    *type = RT_NONE;
    *opt = 0;
    if (slot == SLOT_HOLD) {
        *type = RT_ZONE;
        *opt = 1;
        return &s_m.holdZone;
    }
    if (slot == SLOT_TARGET) {
        g = s_sel == SL_GROUP ? Gr(s_selId) : NULL;
        *type = RT_POINT;
        *opt = g && g->order == WO_HOLD;
        return g ? &g->target : NULL;
    }
    t = SlotTrig(slot);
    if (!t)
        return NULL;
    slot %= 20;
    if (slot == 0) {
        *type = k_cond[t->cond].ref;
        return *type ? &t->ref : NULL;
    }
    if (slot == 1) {
        *type = RT_ZONE;
        return t->cond == WC_GROUP_IN ? &t->n : NULL;
    }
    k = (slot - 4) / 4;
    if (slot < 4 || k >= t->nact)
        return NULL;
    if (slot % 4 == 0) {
        *type = k_act[t->act[k].kind].ref;
        *opt = t->act[k].kind == WT_OBJECTIVE_ADD;
        return *type ? &t->act[k].ref : NULL;
    }
    if (slot % 4 == 1 && t->act[k].kind == WT_ORDER) {
        *type = RT_POINT;
        *opt = t->act[k].n == WO_HOLD;
        return &t->act[k].ref2;
    }
    return NULL;
}

static int *SlotNum(int slot)
{
    WmTrigger *t = SlotTrig(slot);
    int s = slot % 20, k = (s - 6) / 4;
    if (!t)
        return NULL;
    if (s == 2)
        return t->cond == WC_GROUP_IN ? NULL : &t->n;
    return s >= 6 && s % 4 == 2 && k < t->nact ? &t->act[k].n : NULL;
}

static int SlotList(int slot, int *ids, int max)
{
    int type, opt, *v = SlotVar(slot, &type, &opt), i, n = 0, pass;
    const WmTrigger *t = SlotTrig(slot);
    const WmGroup *g = slot == SLOT_TARGET ? Gr(s_selId) : NULL;
    if (!v)
        return 0;
    if (opt)
        ids[n++] = 0;
    if (type == RT_GROUP && slot % 20 == 0 && t && t->cond == WC_GROUP_DEAD && s_allOk == 1)
        ids[n++] = REF_ALL;
    if (type == RT_GROUP)
        for (i = 0; i < s_m.ngroups && n < max; i++)
            ids[n++] = s_m.groups[i].id;
    if (type == RT_TRIG || type == RT_OBJ)
        for (i = 0; i < s_m.ntrig && n < max; i++)
            if (type == RT_OBJ ? ActOf(&s_m.trig[i], WT_OBJECTIVE_ADD) >= 0 : !t || s_m.trig[i].id != t->id)
                ids[n++] = s_m.trig[i].id;
    if (type == RT_POINT || type == RT_ZONE)
        for (pass = 0; pass < 2; pass++)   /* zones first */
            for (i = 0; i < s_m.npts && n < max; i++)
                if ((s_m.pts[i].kind == WP_ZONE) == !pass && (!pass || type == RT_POINT) && (!g || s_m.pts[i].id != g->spawn))
                    ids[n++] = s_m.pts[i].id;
    return n;
}

static const wchar_t *SlotText(int slot)
{
    int type, opt, *v = SlotVar(slot, &type, &opt);
    if (!v)
        return L"";
    if (!*v)
        return !opt ? MISSING : slot == SLOT_HOLD ? TR(L"none", L"keine") : slot == SLOT_TARGET || slot % 4 == 1 ? TR(L"where it is", L"wo sie ist")
                                                                                                                 : TR(L"no mark", L"keine Markierung");
    if (type == RT_GROUP)
        return *v == REF_ALL ? TR(L"all enemies", L"alle Gegner") : Gr(*v) ? Name(Gr(*v)->name) : MISSING;
    if (type == RT_TRIG)
        return Tr(*v) ? Name(Tr(*v)->name) : MISSING;
    return type == RT_OBJ ? GoalTxt(*v) : PtTxt(*v);
}

static void SlotSet(int slot, int id)
{
    int type, opt, *v = SlotVar(slot, &type, &opt), old;
    if (!v || *v == id)
        return;
    old = *v;
    *v = id;
    if (type == RT_POINT)
        DropPt(old);
}

static void SlotStep(int slot, int dir)
{
    int ids[WM_MAXPTS + 2], type, opt, *v = SlotVar(slot, &type, &opt), n, i;
    if (!v)
        return;
    n = SlotList(slot, ids, WM_MAXPTS + 2);
    if (!n) {
        Toast(1, type == RT_ZONE ? TR(L"There is no zone yet. Click \"show\" and then a place on the map.", L"Es gibt noch keine Zone. Klick auf „zeigen“ und dann auf die Karte.")
                                 : TR(L"There is nothing to choose from yet.", L"Es gibt noch nichts zum Auswählen."));
        return;
    }
    for (i = 0; i < n && ids[i] != *v; i++)
        ;
    i = i == n ? 0 : (i + (dir > 0 ? 1 : n - 1)) % n;
    if (*v != ids[i]) {                  /* helper points stay */
        Step(TR(L"Choice", L"Auswahl"), H(C_REF, slot * 2));
        *v = ids[i];
    }
}

static int TimeStep(int v, int dir)
{
    int b = dir > 0 ? v : v - 1, s = b < 60 ? 5 : b < 180 ? 15 : b < 600 ? 30 : 60;
    return Clamp(dir > 0 ? (v / s + 1) * s : (v - 1) / s * s, 0, 7200);
}

static int TabStep(const int *tab, int n, int v, int dir)
{
    int i = Near(tab, n, v);
    if (dir > 0 ? tab[i] <= v : tab[i] >= v)
        i += dir > 0 ? 1 : -1;
    return tab[Clamp(i, 0, n - 1)];
}

static void NumStep(int slot, int dir)
{
    WmTrigger *t = SlotTrig(slot);
    int *v = SlotNum(slot), s = slot % 20, k = (s - 6) / 4, now;
    if (!v)
        return;
    if (s == 2)
        now = t->cond == WC_GROUP_BELOW ? TabStep(k_pct, N(k_pct), *v, dir) : t->cond == WC_WAVE_DONE ? TabStep(k_wave, N(k_wave), *v, dir) : TimeStep(*v, dir);
    else
        switch (t->act[k].kind) {
        case WT_POINTS:    now = TabStep(k_giveAp, N(k_giveAp), *v, dir); break;
        case WT_TA_POINTS: now = TabStep(k_giveTa, N(k_giveTa), *v, dir); break;
        case WT_STRIKE:    now = (*v + (dir > 0 ? 1 : 2)) % 3; break;
        case WT_ORDER:     now = (*v + (dir > 0 ? 1 : WO_COUNT - 1)) % WO_COUNT; break;
        default:           now = TimeStep(*v, dir); break;
        }
    if (now == *v)
        return;
    Step(TR(L"Number", L"Zahl"), H(C_N, slot * 2));
    *v = now;
    if (s >= 6 && t->act[k].kind == WT_ORDER && (now == WO_HUNT || now == WO_FOLLOW))
        t->act[k].ref2 = 0;
}

/* time line and sentences */
static int TrTime(const WmTrigger *t)    /* seconds after the start, -1 = nobody can know */
{
    int sum = 0, i;
    for (i = 0; t && i <= s_m.ntrig; i++) {
        if (t->repeat)
            return -1;
        if (t->cond == WC_START)
            return sum + t->n;
        if (t->cond != WC_TRIGGER)
            return -1;
        sum += t->n;
        t = Tr(t->ref);
    }
    return -1;
}

static const wchar_t *Clock(int n) { return F(L"%d:%02d", n / 60, n % 60); }

static const WmGroup *TrGroup(const WmTrigger *t)
{
    int k = ActOf(t, WT_SPAWN);
    return k >= 0 ? Gr(t->act[k].ref) : NULL;
}

/* symbol and short name of an event */
static int TrIcon(const WmTrigger *t, const wchar_t **name)
{
    static const struct { int act, icon; Txt2 t; } k[] = {
        { WT_WIN, IC_CUP, { L"Victory", L"Sieg" } }, { WT_LOSE, IC_SKULL, { L"Defeat", L"Niederlage" } },
        { WT_SPAWN, IC_MAN, { L"Group", L"Gruppe" } }, { WT_STRIKE, IC_BURST, { L"Artillery", L"Artillerie" } },
        { WT_ORDER, IC_ATTACK, { L"Order", L"Befehl" } }, { WT_OBJECTIVE_ADD, IC_FLAG, { L"Goal", L"Ziel" } },
        { WT_POINTS, IC_PLUS, { L"Points", L"Punkte" } }, { WT_TA_POINTS, IC_PLUS, { L"Aid points", L"Hilfspunkte" } },
        { WT_MESSAGE, IC_MSG, { L"Message", L"Nachricht" } }, { WT_OBJECTIVE_DONE, IC_CHECK, { L"Goal done", L"Ziel geschafft" } },
        { WT_OBJECTIVE_FAIL, IC_CLOSE, { L"Goal lost", L"Ziel verloren" } }, { WT_TIMER, IC_CLOCK, { L"Countdown", L"Countdown" } },
        { WT_CAMERA, IC_EYE, { L"Camera", L"Kamera" } } };
    const WmGroup *g = TrGroup(t);
    int i, a;
    for (i = 0; i < N(k); i++) {
        if ((a = ActOf(t, k[i].act)) < 0)
            continue;
        *name = k[i].t[g_de];
        if (k[i].act == WT_SPAWN && g) {
            *name = Name(g->name);
            return GrIcon(g);
        }
        if (k[i].act == WT_STRIKE && t->act[a].n == 2)
            *name = TR(L"Air strike", L"Luftangriff");
        return k[i].icon;
    }
    *name = TR(L"Event", L"Ereignis");
    return IC_CLOCK;
}

static int EvList(int *ids)
{
    int i, k, n = 0, first;
    for (i = 0; i < s_m.ntrig; i++)
        if (TrTime(&s_m.trig[i]) < 0)
            ids[n++] = s_m.trig[i].id;
    for (i = 0, first = n; i < s_m.ntrig; i++) {
        int t = TrTime(&s_m.trig[i]);
        if (t < 0)
            continue;
        for (k = n++; k > first && TrTime(Tr(ids[k - 1])) > t; k--)
            ids[k] = ids[k - 1];
        ids[k] = s_m.trig[i].id;
    }
    return n;
}

static const wchar_t *WinText(void)
{
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    int plain, sec;
    if (s_m.mode == WM_SURVIVAL && !t)
        return s_m.waves ? F(TR(L"survive %d waves", L"%d Wellen überstehen"), s_m.waves) : TR(L"none, the waves never end", L"keiner, die Wellen hören nie auf");
    if (!t)
        return TR(L"not set yet", L"noch nicht festgelegt");
    sec = TrTime(t);
    if (sec >= 0)
        return F(TR(L"hold out for %s", L"%s durchhalten"), Secs(sec));
    switch (t->cond) {
    case WC_GROUP_DEAD:   return t->ref == REF_ALL ? TR(L"destroy all enemies", L"alle Gegner zerstören") : F(TR(L"destroy %s", L"%s zerstören"), Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING);
    case WC_PLAYER_HOLDS: return F(TR(L"hold %s for %s", L"%s %s halten"), PtTxt(t->ref), Secs(t->n));
    case WC_PLAYER_IN:    return F(TR(L"reach %s", L"%s erreichen"), PtTxt(t->ref));
    case WC_GROUP_IN:     return F(TR(L"bring %s to %s", L"%s nach %s bringen"), Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING, PtTxt(t->n));
    default:              return CondText(t, &plain);
    }
}

static const wchar_t *GroupSub(const WmGroup *g)
{
    const WmTrigger *t;
    int n, sec;
    if (g->atStart) {
        n = GroupSize(g);
        return F(n == 1 ? TR(L"%d unit", L"%d Einheit") : TR(L"%d units", L"%d Einheiten"), n);
    }
    t = SpawnTrig(g->id);
    if (!t)
        return TR(L"never comes", L"kommt nie");
    sec = TrTime(t);
    return sec < 0 ? TR(L"later", L"kommt bei Ereignis") : F(TR(L"at %s", L"kommt nach %s"), Clock(sec));
}

static const wchar_t *ZoneSub(const WmPoint *p)
{
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    int i;
    if (s_m.mode == WM_SURVIVAL && s_m.holdZone == p->id)
        return TR(L"do not lose it", L"nicht verlieren");
    if (t && t->cond == WC_PLAYER_HOLDS && t->ref == p->id)
        return F(TR(L"goal: hold %s", L"Ziel: %s halten"), Clock(t->n));
    if (t && (t->cond == WC_PLAYER_IN ? t->ref : t->cond == WC_GROUP_IN ? t->n : 0) == p->id)
        return TR(L"goal", L"Ziel");
    for (i = 0; i < s_m.ntrig; i++) {
        int a = ActOf(&s_m.trig[i], WT_OBJECTIVE_ADD);
        if (a >= 0 && s_m.trig[i].act[a].ref == p->id)
            return TR(L"goal", L"Ziel");
    }
    return L"";
}

/* symbols on the map */
typedef struct Sym { int kind , id, pt, icon; float x, y; DWORD col; } Sym;
#define MAXSYM (WM_MAXPTS + WM_MAXGROUPS + WM_MAXTRIG)
#define SYM_W   60.0f
#define SYM_H   42.0f
#define SYM_GAP 66.0f
#define COL_STRIKE 0xFFFFB070

static int GroupPt(const WmGroup *g)
{
    const WmPoint *p = g->spawn ? NULL : PtOfKind(WP_START, 0);
    return g->spawn ? g->spawn : p ? p->id : 0;
}

static int Dragged(int kind, int id) { return s_drag.mode == DM_SYM && s_drag.moved && s_drag.kind == kind && s_drag.id == id; }

static void SymAdd(Sym *s, int *n, int kind, int id, int pt, int icon, DWORD col)
{
    const WmPoint *p = Pt(pt);
    int i, k = 0, tries;
    float x, y;
    if (*n >= MAXSYM || !p || !PtScreen((int)(p - s_m.pts), &x, &y) || fabsf(x) > 20000.0f || fabsf(y) > 20000.0f)
        return;
    for (i = 0; i < *n; i++)
        k += s[i].pt == pt;
    s[*n].kind = kind;
    s[*n].id = id;
    s[*n].pt = pt;
    s[*n].icon = icon;
    s[*n].col = col;
    x += k * SYM_GAP * s_u;
    for (tries = 0; tries < 8 && !Dragged(kind, id); tries++) {
        for (i = 0; i < *n; i++)
            if (fabsf(s[i].x - x) < (SYM_W - 6) * s_u && fabsf(s[i].y - y) < (SYM_H - 6) * s_u && !Dragged(s[i].kind, s[i].id))
                break;
        if (i == *n)
            break;
        x = s[i].x + SYM_GAP * s_u;
    }
    s[*n].x = x;
    s[*n].y = y;
    (*n)++;
}

static int PtHidden(const WmPoint *p)
{
    int k, a;
    if (p->kind != WP_SPAWN && p->kind != WP_WAY)
        return 0;
    for (k = 0; k < s_m.ngroups; k++)
        if (s_m.groups[k].spawn == p->id)
            return 1;
    for (k = 0; k < s_m.ntrig; k++)
        if ((a = ActOf(&s_m.trig[k], WT_STRIKE)) >= 0 && s_m.trig[k].act[a].ref == p->id)
            return 1;
    return 0;
}

static int Syms(Sym *s)
{
    int i, n = 0;
    for (i = 0; i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        if (!PtHidden(p))
            SymAdd(s, &n, SL_POINT, p->id, p->id, p->kind == WP_ZONE ? IC_ZONE : k_ptIcon[p->kind], PtCol(p));
    }
    for (i = 0; i < s_m.ntrig; i++) {
        int a = ActOf(&s_m.trig[i], WT_STRIKE);
        if (a >= 0)
            SymAdd(s, &n, SL_TRIG, s_m.trig[i].id, s_m.trig[i].act[a].ref, IC_BURST, COL_STRIKE);
    }
    for (i = 0; i < s_m.ngroups; i++)
        SymAdd(s, &n, SL_GROUP, s_m.groups[i].id, GroupPt(&s_m.groups[i]), GrIcon(&s_m.groups[i]), SideCol(s_m.groups[i].side));
    return n;
}

static int SymNear(const Sym *s, int n, int x, int y)   /* the closest one under the mouse, -1 = none */
{
    int i, best = -1;
    float bd = 0;
    for (i = 0; i < n; i++) {
        float dx = fabsf(s[i].x - x), dy = fabsf(s[i].y - y), d = dx * dx + dy * dy;
        if (dx > (SYM_W / 2 + 3) * s_u || dy > (SYM_H / 2 + 3) * s_u)
            continue;
        if (best < 0 || d <= bd) {
            best = i;
            bd = d;
        }
    }
    return best;
}
