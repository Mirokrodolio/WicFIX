/* part of editor.c: time line and preview */

/* pictures of the game for units, groups, points and events */
static const char *UnitPic(const char *key)
{
    static const char *const k_r[][2] = {
        { "US_Squad_Infantry", "UnitIcon_UnitType_InfantrySquad" }, { "US_Squad_Mechanized", "UnitIcon_UnitType_ATSquad" },
        { "US_Engineer", "UnitIcon_UnitType_DemolitionSquad" }, { "US_Sniper", "UnitIcon_UnitType_SniperSquad" }, { "US_HUMWEE", "+Jeep" },
        { "US_AAVP7A1", "+AATT" }, { "US_Bradley_APC", "+ATT" }, { "US_M163", "+AAMedium" }, { "US_M730A2_AA", "+AAHeavy" },
        { "US_M88A1_Arv", "+Repair" }, { "US_M-939_Truck", "+Truck" }, { "US_Sheridan", "+LightTank" }, { "US_M60A3", "+MediumTank" },
        { "US_Tank_Abrahms", "+HeavyTank" }, { "US_M125_Mortar", "+MediumArtillery" }, { "US_M270", "+HeavyArtillery" },
        { "US_OH_6A_Cayuse", "+ScoutHelicopter" }, { "US_Blackhawk_UH", "+TransportHelicopter" }, { "US_AH1_Super_Cobra", "+MediumAttackHelicopter" },
        { "US_AH_Apache", "+HeavyAttackHelicopter" } };
    static const char *const k_nat[4] = { "Us", "Us", "Nato", "Ussr" };
    static char s_nm[8][64];
    static int s_nmi;
    char *b;
    int i, n = 0, k;
    const WmUnitType *all = Wm_UnitTypes(&n), *t = Wm_UnitType(key);
    i = t && all ? (int)(t - all) / 3 * 3 : 0;
    if (!t || i >= n)
        return "UnitIcon_UnitType_GCV";
    for (k = 0; k < N(k_r) && strcmp(k_r[k][0], all[i].key); k++)
        ;
    if (k == N(k_r))
        return t->kind == WK_INFANTRY ? "UnitIcon_UnitType_InfantrySquad" : "UnitIcon_UnitType_GCV";
    if (k_r[k][1][0] != '+')
        return k_r[k][1];
    b = s_nm[s_nmi = (s_nmi + 1) % 8];
    sprintf(b, "UnitIcon_%sBuy_%s", k_nat[t->team], k_r[k][1] + 1);
    return b;
}

static const char *GroupPic(const WmGroup *g)
{
    int i, best = -1, bw = 0;
    for (i = 0; i < g->nunits; i++) {
        const WmUnitType *t = Wm_UnitType(g->units[i].type);
        int w = t ? t->cost * g->units[i].count : 0;
        if (best < 0 || w > bw) {
            best = i;
            bw = w;
        }
    }
    if (best < 0)
        return "UnitIcon_UnitType_GCV";
    return Wm_UnitType(g->units[best].type) && Wm_UnitType(g->units[best].type)->kind == WK_INFANTRY ? "SelectRole_Infantry" : UnitPic(g->units[best].type);
}

static const char *PtPic(int kind)
{
    static const char *const k[WP_COUNT] = { "OrderPalette_WP", "OrderPalette_Unload", "OrderPalette_AttackGround", "OrderPalette_Move", "OrderPalette_Waypoint" };
    return k[kind >= 0 && kind < WP_COUNT ? kind : WP_WAY];
}

static const char *const k_actPic[WT_COUNT] = { "OrderPalette_EnterTransport", "OrderPalette_AttackGround", "InGame_Tab_Support", "OrderPalette_WP", "OrderPalette_WP", "InGame_KillUnit_Default",
    "OrderPalette_CallInArtillery", "InGame_Tab_Destruction", "InGame_TA_HeavyArtillery", "OrderPalette_Stop", "OrderPalette_IRScan", "InGame_Tab_Precision", "InGame_KillUnit_Default" };

static const char *TrPic(const WmTrigger *t)
{
    static const BYTE k[] = { WT_WIN, WT_LOSE, WT_SPAWN, WT_STRIKE, WT_ORDER, WT_OBJECTIVE_ADD, WT_POINTS, WT_TA_POINTS, WT_MESSAGE, WT_OBJECTIVE_DONE,
                              WT_OBJECTIVE_FAIL, WT_TIMER, WT_CAMERA };
    const WmGroup *g = TrGroup(t);
    int i, a;
    for (i = 0; i < N(k); i++)
        if ((a = ActOf(t, k[i])) >= 0)
            return k[i] == WT_SPAWN && g ? GroupPic(g) : k[i] == WT_STRIKE && t->act[a].n == 2 ? "InGame_TA_AirStrike" : k_actPic[k[i]];
    return "OrderPalette_Stop";
}

/* when */
#define FIGHT 60.0f
static float s_et[WM_MAXTRIG];
static BYTE s_es[WM_MAXTRIG];            /* 1 = for sure, by the clock */

static float Flat(const WmPoint *a, const WmPoint *b) { return a && b ? sqrtf((a->x - b->x) * (a->x - b->x) + (a->z - b->z) * (a->z - b->z)) : 0; }

static float GrSpeed(const WmGroup *g)
{
    float v = 18.0f;
    int i;
    for (i = 0; i < g->nunits; i++) {
        const WmUnitType *t = Wm_UnitType(g->units[i].type);
        if (t && t->kind == WK_INFANTRY)
            return 3.5f;
        if (!t || t->kind != WK_AIR)
            v = 8.0f;
    }
    return v;
}

static float GrComes(const WmGroup *g, int *sure)
{
    const WmTrigger *t = SpawnTrig(g->id);
    int i = t ? (int)(t - s_m.trig) : -1;
    *sure = 1;
    if (g->atStart)
        return 0;
    *sure = i >= 0 && s_es[i];
    return i < 0 ? -1.0f : s_et[i];
}

static float GrArrives(const WmGroup *g, int zone)
{
    int sure, i, k;
    float t = GrComes(g, &sure), d;
    const WmPoint *at = Pt(GroupPt(g)), *to = Pt(g->target);
    if (t < 0)
        return -1.0f;
    if (zone && at && at->id == zone)
        return t;
    if (!zone || g->target == zone) {
        d = g->order == WO_HUNT ? Flat(at, PtOfKind(WP_START, 0)) : g->order == WO_FOLLOW ? 0 : Flat(at, to);
        return t + d / GrSpeed(g);
    }
    for (i = 0; i < s_m.ntrig; i++)      /* sent there later */
        for (k = 0; k < s_m.trig[i].nact; k++) {
            const WmAction *a = &s_m.trig[i].act[k];
            if (a->kind == WT_ORDER && a->ref == g->id && a->ref2 == zone && s_et[i] >= t)
                return s_et[i] + Flat(to ? to : at, Pt(zone)) / GrSpeed(g);
        }
    return -1.0f;
}

static float WaveTime(int n)             /* wave n begins */
{
    return 15.0f + (n - 1) * (s_m.pause + 90.0f);
}

static float Guess(const WmTrigger *t, int *sure)
{
    const WmPoint *st = PtOfKind(WP_START, 0);
    float v, best = -1.0f;
    int i, all = 1;
    *sure = 0;
    switch (t->cond) {
    case WC_START:
        *sure = 1;
        return (float)t->n;
    case WC_TRIGGER:
        for (i = 0; i < s_m.ntrig; i++)
            if (s_m.trig[i].id == t->ref && s_et[i] >= 0) {
                *sure = s_es[i];
                return s_et[i] + t->n;
            }
        return -1.0f;
    case WC_GROUP_DEAD: case WC_GROUP_BELOW:
        for (i = 0; i < s_m.ngroups; i++) {
            const WmGroup *g = &s_m.groups[i];
            if (t->ref == REF_ALL ? g->side != WS_ENEMY : g->id != t->ref)
                continue;
            v = GrArrives(g, 0);
            if (v < 0)
                all = 0;
            else if (v + FIGHT > best)
                best = v + FIGHT;
        }
        return all ? best : -1.0f;
    case WC_PLAYER_IN:
        return Pt(t->ref) ? 30.0f + Flat(st, Pt(t->ref)) / 8.0f : -1.0f;
    case WC_PLAYER_HOLDS:
        return Pt(t->ref) ? 30.0f + Flat(st, Pt(t->ref)) / 8.0f + FIGHT + t->n : -1.0f;
    case WC_ENEMY_IN:
        for (i = 0; i < s_m.ngroups; i++)
            if (s_m.groups[i].side == WS_ENEMY && t->ref && (v = GrArrives(&s_m.groups[i], t->ref)) >= 0 && (best < 0 || v < best))
                best = v;
        return best < 0 ? best : best + t->n;
    case WC_WAVE_DONE:
        return s_m.mode == WM_SURVIVAL ? WaveTime(t->n) + 90.0f : -1.0f;
    case WC_GROUP_IN:
        for (i = 0; i < s_m.ngroups; i++)
            if (s_m.groups[i].id == t->ref && t->n)
                return GrArrives(&s_m.groups[i], t->n);
        return -1.0f;
    }
    return -1.0f;
}

static void PlanTimes(void)
{
    int i, round, more = 1, sure;
    for (i = 0; i < WM_MAXTRIG; i++) {
        s_et[i] = -1.0f;
        s_es[i] = 0;
    }
    for (round = 0; more && round <= s_m.ntrig; round++)
        for (i = more = 0; i < s_m.ntrig; i++) {
            float v;
            if (s_et[i] >= 0 || (v = Guess(&s_m.trig[i], &sure)) < 0)
                continue;
            s_et[i] = v < 7200.0f ? v : 7200.0f;
            s_es[i] = (BYTE)sure;
            more = 1;
        }
}

/* where */
enum { GH_NONE, GH_LATER , GH_HOME , GH_AWAY };
typedef struct Ghost { int id, state, sure; float x, z, y, fx, fz, fy ; } Ghost;
static Ghost s_gh[WM_MAXGROUPS];
static int s_ngh;                        /* 0 = the white line stands at the beginning */

static void Along(float *x, float *z, float tx, float tz, float way)
{
    float d = sqrtf((tx - *x) * (tx - *x) + (tz - *z) * (tz - *z));
    float f = d < 0.5f || way >= d ? 1.0f : way <= 0 ? 0.0f : way / d;
    *x += (tx - *x) * f;
    *z += (tz - *z) * f;
}

static void GhostAt(const WmGroup *g, float now, Ghost *h)
{
    const WmPoint *home = Pt(GroupPt(g)), *st = PtOfKind(WP_START, 0);
    float since = GrComes(g, &h->sure), v = GrSpeed(g), hx, hz;
    int order = g->order, target = g->target, round;
    memset(h, 0, sizeof(*h));
    h->id = g->id;
    since = GrComes(g, &h->sure);
    if (!home)
        return;
    h->x = h->fx = hx = home->x;
    h->z = h->fz = hz = home->z;
    h->state = since < 0 || since > now ? GH_LATER : GH_HOME;
    if (h->state == GH_LATER || g->side == WS_PLAYER)
        return;
    for (round = 0; round <= s_m.ntrig; round++) {
        const WmAction *next = NULL;
        const WmPoint *to = order == WO_HUNT || order == WO_FOLLOW ? st : Pt(target);
        float end = now, d;
        int i, k, sure = 1;
        for (i = 0; i < s_m.ntrig; i++)
            for (k = 0; k < s_m.trig[i].nact; k++)
                if (s_m.trig[i].act[k].kind == WT_ORDER && s_m.trig[i].act[k].ref == g->id && s_et[i] > since && s_et[i] < end) {
                    end = s_et[i];
                    next = &s_m.trig[i].act[k];
                    sure = s_es[i];
                }
        if (to) {
            float way = (end - since) * v, tx = to->x, tz = to->z;
            h->fx = h->x;
            h->fz = h->z;
            d = sqrtf((tx - h->x) * (tx - h->x) + (tz - h->z) * (tz - h->z));
            if (order == WO_PATROL && (d = sqrtf((tx - hx) * (tx - hx) + (tz - hz) * (tz - hz))) > 1.0f) {
                float x = fmodf(way, 2 * d);
                h->x = hx;
                h->z = hz;
                Along(&h->x, &h->z, tx, tz, x > d ? 2 * d - x : x);
                h->fx = x > d ? tx : hx;
                h->fz = x > d ? tz : hz;
            } else if (order == WO_HUNT)
                Along(&h->x, &h->z, tx, tz, way < d - 150.0f ? way : d > 150.0f ? d - 150.0f : 0);
            else
                Along(&h->x, &h->z, tx, tz, way);
        }
        if (!next)
            break;
        h->sure &= sure;
        since = end;
        order = next->n;
        target = next->ref2;
    }
    if (fabsf(h->x - hx) + fabsf(h->z - hz) > 3.0f)
        h->state = GH_AWAY;
}

static void Ghosts(void)
{
    int i;
    s_ngh = 0;
    if (s_time < 1.0f)
        return;
    PlanTimes();
    for (i = 0; i < s_m.ngroups; i++) {
        Ghost *h = &s_gh[s_ngh++];
        GhostAt(&s_m.groups[i], s_time, h);
        if (!World_Ground(h->x, h->z, &h->y))
            h->y = Pt(GroupPt(&s_m.groups[i])) ? Pt(GroupPt(&s_m.groups[i]))->y : 0;
        if (!World_Ground(h->fx, h->fz, &h->fy))
            h->fy = h->y;
    }
}

static const Ghost *GhostOf(int id)
{
    int i;
    for (i = 0; i < s_ngh && s_gh[i].id != id; i++)
        ;
    return i < s_ngh ? &s_gh[i] : NULL;
}

static int GhostScreen(const Ghost *h, float *x, float *y, int from)
{
    float w[3];
    w[0] = from ? h->fx : h->x;
    w[1] = from ? h->fy : h->y;
    w[2] = from ? h->fz : h->z;
    return World_ToScreen(w, x, y) && fabsf(*x) < 20000.0f && fabsf(*y) < 20000.0f;
}

static int GhostSyms(Sym *s)
{
    int i, n = 0;
    for (i = 0; i < s_ngh; i++) {
        const WmGroup *g = Gr(s_gh[i].id);
        if (!g || s_gh[i].state != GH_AWAY || !GhostScreen(&s_gh[i], &s[n].x, &s[n].y, 0))
            continue;
        s[n].kind = SL_GROUP;
        s[n].id = g->id;
        s[n].pt = 0;
        s[n].icon = IC_TANK;
        s[n++].col = SideCol(g->side);
    }
    return n;
}

static int WaveAt(float t)
{
    int n = 1;
    while (n < 60 && (!s_m.waves || n < s_m.waves) && WaveTime(n) < t - 1.0f)
        n++;
    return n;
}

/* lines and circles in the world; the symbols themselves are widgets */
static int Line_(UiMark *m, float x, float y, float x2, float y2, DWORD col, int style, int sel)
{
    memset(m, 0, sizeof(*m));
    m->kind = UM_LINE;
    m->style = (BYTE)style;
    m->x = x;
    m->y = y;
    m->x2 = x2;
    m->y2 = y2;
    m->col = col;
    m->sel = sel;
    return 1;
}

static int XMarks(UiMark *out, int max)  /* render hook */
{
    static Sym s[MAXSYM];
    int ns, i, k, n = 0, pass;
    const WmGroup *sg = s_sel == SL_GROUP ? Gr(s_selId) : NULL;
    if (s_view != XV_MAP || !s_have)
        return 0;
    ns = Syms(s);
    for (i = 0; i < s_m.npts && n < max; i++) {   /* areas */
        const WmPoint *p = &s_m.pts[i];
        int sel = (s_sel == SL_POINT && s_selId == p->id) || (sg && sg->spawn == p->id);
        if ((p->kind != WP_ZONE && !(sel && p->kind != WP_START)) || !Ring(&out[n], i, sel && p->kind == WP_ZONE))
            continue;
        out[n].style = p->kind == WP_ZONE ? UMS_FILL : 0;
        n++;
    }
    for (pass = 0; pass < 2; pass++)     /* where groups go */
        for (i = 0; i < s_m.ngroups && n < max; i++) {
            const WmGroup *g = &s_m.groups[i];
            const Ghost *h = GhostOf(g->id);
            float gx = 0, gy = 0, fx, fy;
            int a = -1, b = -1, on;
            if ((g == sg) != pass || g->side == WS_PLAYER)
                continue;
            for (k = 0; k < ns; k++) {
                if (s[k].kind == SL_GROUP && s[k].id == g->id)
                    a = k;
                if (g->target && s[k].pt == g->target && b < 0)
                    b = k;
            }
            on = h && h->state == GH_AWAY && GhostScreen(h, &gx, &gy, 0);
            if (on && GhostScreen(h, &fx, &fy, 1))
                n += Line_(&out[n], fx, fy, gx, gy, SideCol(g->side), 0, 1);
            if (n >= max || a < 0 || b < 0 || s[a].pt == s[b].pt || g->order == WO_HUNT || g->order == WO_FOLLOW)
                continue;
            if (on && g->order != WO_PATROL)
                n += Line_(&out[n], gx, gy, s[b].x, s[b].y, SideCol(g->side), UMS_ARROW | UMS_DASH, pass);
            else
                n += Line_(&out[n], s[a].x, s[a].y, s[b].x, s[b].y, SideCol(g->side), UMS_ARROW | UMS_DASH, pass);
        }
    if (s_tool == TL_BLOCK && s_blkStep && s_mx >= 0 && n < max) {
        float x, y;
        if (World_ToScreen(s_blkAt, &x, &y) && fabsf(x) < 20000.0f && fabsf(y) < 20000.0f)
            n += Line_(&out[n], x, y, (float)s_mx, (float)s_my, SideCol(s_side), UMS_ARROW | UMS_DASH, 1);
    }
    return n;
}
