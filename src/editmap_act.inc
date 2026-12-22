/* part of editor.c: mouse and keys on the map */

/* the goal text follows the victory */
static const char *GoalText(int *zone)
{
    static char s[200];
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1), *l = EndTrig(WT_LOSE, WC_ENEMY_IN, -1);
    const wchar_t *w = L"";
    int z = 0, sec;
    if (!t) {
        z = s_m.mode == WM_SURVIVAL ? s_m.holdZone : 0;
        w = z ? F(TR(L"Do not lose %s", L"%s nicht verlieren"), PtTxt(z)) : L"";
    } else if ((sec = TrTime(t)) >= 0) {
        z = l ? l->ref : 0;
        w = z ? F(TR(L"Hold %s for %s", L"%s halten: %s"), PtTxt(z), Secs(sec)) : F(TR(L"Hold out for %s", L"Halte %s durch"), Secs(sec));
    } else
        switch (t->cond) {
        case WC_GROUP_DEAD:
            w = t->ref == REF_ALL ? TR(L"Destroy all enemies", L"Zerstöre alle Gegner") : F(TR(L"Destroy: %s", L"%s zerstören"), Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING);
            break;
        case WC_PLAYER_HOLDS:
            z = t->ref;
            w = F(TR(L"Take %s and hold it for %s", L"%s einnehmen und %s halten"), PtTxt(z), Secs(t->n));
            break;
        case WC_PLAYER_IN:
            z = t->ref;
            w = F(TR(L"Reach %s", L"%s erreichen"), PtTxt(z));
            break;
        case WC_GROUP_IN:
            z = t->n;
            w = F(TR(L"Bring %s safely to %s", L"%s heil ans Ziel bringen: %s"), Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING, PtTxt(z));
            break;
        }
    ToU(w, s, sizeof(s));
    *zone = z;
    return s;
}

static struct { char text[200]; int zone, sec, rev; } s_goal;

static void Before(void)
{
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    lstrcpynA(s_goal.text, GoalText(&s_goal.zone), sizeof(s_goal.text));
    s_goal.sec = t ? TrTime(t) : -1;
    s_goal.rev = s_rev;
}

static void After(void)
{
    const WmTrigger *w = EndTrig(WT_WIN, -1, -1), *c = s_sel == SL_TRIG ? Tr(s_selId) : NULL;
    int i, k, zone, sec = w ? TrTime(w) : -1;
    const char *now;
    if (s_rev == s_goal.rev)
        return;
    now = GoalText(&zone);
    for (i = 0; i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++) {
            WmAction *a = &s_m.trig[i].act[k];
            int t0 = TrTime(&s_m.trig[i]);
            if (a->kind == WT_OBJECTIVE_ADD && s_goal.text[0] && now[0] && !strcmp(a->text, s_goal.text) && strcmp(now, s_goal.text)) {
                lstrcpynA(a->text, now, sizeof(a->text));
                if (a->ref == s_goal.zone)
                    a->ref = zone;
            }
            if (a->kind == WT_TIMER && t0 >= 0 && s_goal.sec > 0 && t0 + a->n == s_goal.sec && sec > t0)
                a->n = sec - t0;
            if (a->kind == WT_SPAWN && c == &s_m.trig[i] && Gr(a->ref))
                Gr(a->ref)->atStart = 0;
        }
}

/* typing */
static void RenameEnd(int keep);
static char s_renName[sizeof(((WmMission *)0)->name)];
static char *TfVar(int tf, int *cap)
{
    WmGroup *g = Gr(s_selId);
    WmPoint *p = Pt(s_selId);
    WmTrigger *t;
    switch (tf) {
    case TF_NAME:   *cap = sizeof(s_m.name); return s_m.name;
    case TF_AUTHOR: *cap = sizeof(s_m.author); return s_m.author;
    case TF_FILE:   *cap = sizeof(s_m.name); return s_renName;
    case TF_DESC:   *cap = sizeof(s_m.text); return s_m.text;
    case TF_GROUP:  *cap = g ? sizeof(g->name) : 0; return g && s_sel == SL_GROUP ? g->name : NULL;
    case TF_POINT:  *cap = p ? sizeof(p->name) : 0; return p && s_sel == SL_POINT ? p->name : NULL;
    }
    t = CardTrig();
    *cap = sizeof(t->act[0].text);
    return tf >= TF_ACT && t && tf - TF_ACT < t->nact ? t->act[tf - TF_ACT].text : NULL;
}

static void XShareMake(void);

static void TypeStart(int tf)
{
    int cap = 0;
    const char *s = s_have ? TfVar(tf, &cap) : NULL;
    if (!s)
        return;
    lstrcpynW(s_tb, W8(s), N(s_tb));
    s_tf = tf;
}

static void TypeEnd(int keep)
{
    int cap = 0, tf = s_tf;
    char *s = tf >= 0 ? TfVar(tf, &cap) : NULL, b[400];
    if (tf == TF_FILE) {
        RenameEnd(keep);
        return;
    }
    s_tf = -1;
    if (!s || !keep || cap > (int)sizeof(b))
        return;
    ToU(s_tb, b, cap);
    if (!strcmp(b, s))
        return;
    Before();
    Step(TR(L"Text", L"Text"), 0);
    strcpy(s, b);
    After();
    if (tf == TF_AUTHOR && s_win == XW_SHARE)
        XShareMake();
}

static void TypeAdd(wchar_t ch)
{
    int cap, n = lstrlenW(s_tb);
    if (ch < 0x20)
        ch = L' ';
    if (!TfVar(s_tf, &cap) || n >= N(s_tb) - 1)
        return;
    s_tb[n] = ch;
    s_tb[n + 1] = 0;
    if (WideCharToMultiByte(CP_UTF8, 0, s_tb, -1, NULL, 0, NULL, NULL) > cap)   /* full */
        s_tb[n] = 0;
}

/* placing */
static void Spotless(const wchar_t *why) { Menu_Toast(2500, 1, L"%s", why); }

static const wchar_t *PtsFull(void) { return s_m.npts >= WM_MAXPTS ? TR(L"64 places are the limit.", L"Mehr als 64 Stellen gehen nicht.") : NULL; }

static int DefaultTarget(const WmGroup *g)
{
    const WmPoint *p = Pt(GroupPt(g));
    float w[3] = { 0, 0, 0 };
    int z;
    if (p) {
        w[0] = p->x;
        w[2] = p->z;
    }
    z = NearestZone(w);
    if (!z && g->side == WS_ENEMY && (p = PtOfKind(WP_START, 0)) != NULL)
        z = p->id;
    return z;
}

static void PlaceGroup(int side, const float w[3])
{
    WmGroup *g;
    if (GroupsFull() || PtsFull()) {
        Toast(1, GroupsFull() ? GroupsFull() : PtsFull());
        return;
    }
    Step(TR(L"New group", L"Neue Gruppe"), 0);
    g = NewGroup(side);
    g->spawn = 0;
    FillPreset(g, s_lastPre[side], 100);
    NameGroup(g, BaseName(g, s_lastPre[side]));
    OwnSpawn(g, w);
    if (side == WS_ENEMY && FirstRef(RT_ZONE, 0, 0)) {
        g->order = WO_ATTACK;
        g->target = NearestZone(w);
    }
    XSelect(SL_GROUP, g->id);
}

static int BlockTime(int def) { return s_time >= 1.0f ? (int)(s_time + 2.5f) / 5 * 5 : def; }

static const wchar_t *NoRoom(int g, int p, int t)
{
    return g && s_m.ngroups + g > WM_MAXGROUPS ? GroupsFull() : p && s_m.npts + p > WM_MAXPTS ? TR(L"64 places are the limit.", L"Mehr als 64 Stellen gehen nicht.") :
           t && s_m.ntrig + t > WM_MAXTRIG ? TrigsFull() : NULL;
}

static WmGroup *BlockGroup(int side, int pre, const float w[3])
{
    WmGroup *g = NewGroup(side);
    g->spawn = g->target = 0;
    FillPreset(g, pre, 100);
    NameGroup(g, k_pre[pre].t[g_de]);
    OwnSpawn(g, w);
    return g;
}

/* A ready-made block: groups, places and events that work at once */
static void PlaceBlock(int b, const float w[3])
{
    static const BYTE k_need[BL_COUNT][3] = { { 1, 2, 1 }, { 1, 1, 1 }, { 1, 2, 0 }, { 0, 1, 1 } };   /* groups, points, events */
    const wchar_t *why = b < 4 ? NoRoom(k_need[b][0], k_need[b][1], k_need[b][2]) : L"";
    int side = s_side, p, foe = side == WS_ENEMY;
    WmGroup *g;
    WmTrigger *t;
    if (why) {
        if (why[0])
            Toast(1, why);
        s_tool = TL_SEL;
        return;
    }
    Step(k_bl[b].t[g_de], 0);
    switch (b) {
    case BL_AMBUSH:
        g = BlockGroup(side, PR_AMBUSH, w);
        g->order = WO_HOLD;
        g->atStart = 1;
        p = AddPoint(WP_ZONE, w);
        Pt(p)->r = 90;
        ToU(TR(L"Trap", L"Falle"), Pt(p)->name, sizeof(Pt(p)->name));
        t = NewTrig(foe ? WC_PLAYER_IN : WC_ENEMY_IN, p, foe ? 0 : 1);
        NewAct(t, WT_ORDER, g->id, WO_HUNT, NULL);
        NewAct(t, WT_MESSAGE, 0, 0, foe ? TR(L"An ambush! They come out of their hiding place!", L"Ein Hinterhalt! Sie kommen aus ihrem Versteck!")
                                        : TR(L"The enemy has walked into our trap!", L"Der Gegner ist in unsere Falle gelaufen!"));
        NameTrig(t, Name(g->name));
        XSelect(SL_GROUP, g->id);
        break;
    case BL_PARA:
        g = BlockGroup(side, PR_PARA, w);
        g->arrive = WA_AIRDROP;
        g->atStart = 0;
        p = foe ? NearestZone(w) : 0;
        g->order = side == WS_PLAYER ? WO_HOLD : p ? WO_ATTACK : WO_HUNT;
        g->target = p;
        t = NewTrig(WC_START, 0, BlockTime(120));
        NewAct(t, WT_SPAWN, g->id, 0, NULL);
        NameTrig(t, Name(g->name));
        XSelect(SL_GROUP, g->id);
        break;
    case BL_PATROL:
        g = BlockGroup(side, PR_PATROL, s_blkAt);
        g->order = WO_PATROL;
        g->atStart = 1;
        g->target = AddPoint(WP_WAY, w);
        ToU(TR(L"Turning point", L"Wendepunkt"), Pt(g->target)->name, sizeof(Pt(g->target)->name));
        XSelect(SL_GROUP, g->id);
        break;
    case BL_AIR:
        p = AddPoint(WP_WAY, w);
        ToU(TR(L"Air strike", L"Luftangriff"), Pt(p)->name, sizeof(Pt(p)->name));
        t = NewTrig(WC_START, 0, BlockTime(120));
        NewAct(t, WT_STRIKE, p, 2, NULL);
        NewAct(t, WT_MESSAGE, 0, 0, foe ? TR(L"Enemy planes are coming! Get out of there!", L"Feindliche Flugzeuge im Anflug! Weg da!")
                                        : TR(L"Our planes are attacking. Keep your distance!", L"Unsere Flugzeuge greifen an. Haltet Abstand!"));
        NameTrig(t, TR(L"Air strike", L"Luftangriff"));
        XSelect(SL_TRIG, t->id);
        break;
    }
    s_tool = TL_SEL;
    s_blkStep = 0;
}

static void NewMessage(void)
{
    WmTrigger *t;
    if (TrigsFull()) {
        Toast(1, TrigsFull());
        return;
    }
    Step(TR(L"Message", L"Nachricht"), 0);
    t = NewTrig(WC_START, 0, BlockTime(10));
    NewAct(t, WT_MESSAGE, 0, 0, NULL);
    NameTrig(t, TR(L"Message", L"Nachricht"));
    XSelect(SL_TRIG, t->id);
    s_tool = TL_SEL;
    TypeStart(TF_ACT);
}

/* the click after "show" */
static void PickAt(const Sym *s, int x, int y)
{
    int type, opt, *v = SlotVar(s_pickSlot, &type, &opt), id = 0;
    const wchar_t *why;
    float w[3];
    if (!v || (type != RT_GROUP && type != RT_ZONE && type != RT_POINT)) {
        s_tool = TL_SEL;
        return;
    }
    if (type == RT_GROUP) {
        if (!s || s->kind != SL_GROUP) {
            Spotless(TR(L"Click the round symbol of a group.", L"Klick auf das runde Symbol einer Gruppe."));
            return;
        }
        id = s->id;
    } else if (s) {
        id = s->pt;
        if (type == RT_ZONE && Pt(id)->kind != WP_ZONE) {
            Spotless(TR(L"That is no zone. Click a zone or an empty place.", L"Das ist keine Zone. Klick auf eine Zone oder eine freie Stelle."));
            return;
        }
        if (s_pickSlot == SLOT_TARGET && s->kind == SL_GROUP && s->id == s_selId) {
            Spotless(TR(L"That is the group itself. Click where it should go.", L"Das ist die Gruppe selbst. Klick dahin, wo sie hin soll."));
            return;
        }
    }
    if (!id) {                           /* a new place */
        WmPoint *p = Pt(*v);
        if ((why = SpotWhy(x, y, type == RT_ZONE ? WP_ZONE : WP_WAY, w)) != NULL || (why = PtsFull()) != NULL) {
            Spotless(why);
            return;
        }
        Step(TR(L"Place", L"Stelle"), 0);
        if (type != RT_ZONE && p && p->kind == WP_WAY && PtUses(p->id) == 1) {
            p->x = w[0];
            p->y = w[1];
            p->z = w[2];
        } else {
            id = AddPoint(type == RT_ZONE ? WP_ZONE : WP_WAY, w);
            v = SlotVar(s_pickSlot, &type, &opt);
            SlotSet(s_pickSlot, id);
        }
    } else {
        Step(TR(L"Choice", L"Auswahl"), 0);
        SlotSet(s_pickSlot, id);
    }
    s_tool = TL_SEL;
}

static void DragStart(int mode, int kind, int id, int x, int y)
{
    memset(&s_drag, 0, sizeof(s_drag));
    s_drag.mode = mode;
    s_drag.kind = kind;
    s_drag.id = id;
    s_drag.x = x;
    s_drag.y = y;
}

static int WorldPress(int x, int y)      /* 1 = a symbol was taken: it may be dragged */
{
    static Sym s[MAXSYM], gh[WM_MAXGROUPS];
    const wchar_t *why;
    float w[3];
    int n = Syms(s), k = SymNear(s, n, x, y), kind = s_tool == TL_WAVE || s_tool == TL_ENEMY || s_tool == TL_ALLY || s_tool == TL_OWN ? WP_SPAWN : WP_ZONE;
    if (s_tool == TL_PICK) {
        PickAt(k >= 0 ? &s[k] : NULL, x, y);
        return 0;
    }
    if (s_tool == TL_SEL) {
        int g = SymNear(gh, GhostSyms(gh), x, y), z;
        if (g >= 0) {
            XSelect(SL_GROUP, gh[g].id);
            return 0;
        }
        if (k < 0 && (z = EdgeNear(x, y)) != 0) {
            XSelect(SL_POINT, z);
            DragStart(DM_EDGE, SL_POINT, z, x, y);
            return 1;
        }
    }
    if (k >= 0 && s_tool != TL_DROP && s_tool != TL_BLOCK) {
        if (s_tool == TL_WAVE)
            s_tool = TL_SEL;
        XSelect(s[k].kind, s[k].id);
        DragStart(DM_SYM, s[k].kind, s[k].id, x, y);
        s_drag.dx = (int)s[k].x - x;
        s_drag.dy = (int)s[k].y - y;
        return 1;
    }
    if (s_tool == TL_SEL) {
        XSelect(SL_NONE, 0);
        return 0;
    }
    if (s_tool == TL_BLOCK)
        kind = s_block == BL_AIR ? WP_ZONE : WP_SPAWN;
    if ((why = SpotWhy(x, y, kind, w)) != NULL) {
        Spotless(why);
        return 0;
    }
    switch (s_tool) {
    case TL_ENEMY:  PlaceGroup(WS_ENEMY, w); break;
    case TL_ALLY:   PlaceGroup(WS_ALLY, w); break;
    case TL_OWN:    PlaceGroup(WS_PLAYER, w); break;
    case TL_BLOCK:
        if (s_block == BL_PATROL && !s_blkStep) {
            memcpy(s_blkAt, w, sizeof(s_blkAt));
            s_blkStep = 1;
        } else if (s_block == BL_PATROL && fabsf(w[0] - s_blkAt[0]) + fabsf(w[2] - s_blkAt[2]) < 15.0f)
            Spotless(TR(L"The end has to be further away from the start.", L"Das Ende muss weiter weg vom Start sein."));
        else
            PlaceBlock(s_block, w);
        break;
    case TL_ZONE: case TL_WAVE: case TL_DROP: {
        int pk = s_tool == TL_ZONE ? WP_ZONE : s_tool == TL_WAVE ? WP_SPAWN : s_dropKind;
        if (PtsFull() && !(pk <= WP_DROPZONE && PtOfKind(pk, 0))) {
            Toast(1, PtsFull());
            break;
        }
        Step(F(TR(L"%s placed", L"%s gesetzt"), k_pt[pk][g_de]), 0);
        XSelect(SL_POINT, AddPoint(pk, w));
        if (s_tool != TL_WAVE)
            s_tool = TL_SEL;
        break;
    }
    }
    return 0;
}

/* dragging */
static WmPoint *DragPoint(void)
{
    WmGroup *g;
    WmTrigger *t;
    WmPoint *p = NULL;
    float w[3];
    int a, id;
    if (s_drag.kind == SL_POINT)
        return Pt(s_drag.id);
    if (s_drag.kind == SL_GROUP) {
        g = Gr(s_drag.id);
        p = g ? Pt(GroupPt(g)) : NULL;
        if (!p)
            return NULL;
        w[0] = p->x;
        w[1] = p->y;
        w[2] = p->z;
        return OwnSpawn(g, w) ? Pt(g->spawn) : NULL;
    }
    t = Tr(s_drag.id);
    a = t ? ActOf(t, WT_STRIKE) : -1;
    p = a >= 0 ? Pt(t->act[a].ref) : NULL;
    if (p && (PtUses(p->id) > 1 || p->kind != WP_WAY)) {
        w[0] = p->x;
        w[1] = p->y;
        w[2] = p->z;
        id = AddPoint(WP_WAY, w);
        if (!id)
            return NULL;
        p = Pt(id);
        ToU(TR(L"Strike", L"Einschlag"), p->name, sizeof(p->name));
        t->act[a].ref = id;
    }
    return p;
}

static void BarTime(int id, int sec)
{
    WmGroup *g = Gr(id);
    WmTrigger *t = SpawnTrig(id);
    if (!g)
        return;
    if (sec <= 0) {
        CutGroupActs(WT_SPAWN, id);
        g->atStart = 1;
        return;
    }
    if (!t) {
        if (TrigsFull())
            return;
        t = NewTrig(WC_START, 0, sec);
        NewAct(t, WT_SPAWN, id, 0, NULL);
        NameTrig(t, Name(g->name));
    }
    t->n = sec;
    g->atStart = 0;
}

static float PlanSec(int x) { return s_tx1 > s_tx0 ? (x / s_u - s_tx0) / (s_tx1 - s_tx0) * s_tT : 0; }

static void Needle(int x)
{
    s_play = 0;
    s_time = (float)((int)(ClampF(PlanSec(x), 0, (float)s_tT) + 2.5f) / 5 * 5);
}

static void ScrollTo(int list, int y)
{
    float h, th, f;
    int top;
    if (list < 0 || list >= SC_COUNT || s_sc[list].n <= s_sc[list].rows)
        return;
    h = s_sc[list].h;
    th = h * s_sc[list].rows / s_sc[list].n;
    th = th < 40 ? 40 : th;
    f = h > th ? ClampF((y / s_u - s_sc[list].y - th / 2) / (h - th), 0, 1) : 0;
    top = (int)(f * (s_sc[list].n - s_sc[list].rows) + 0.5f);
    switch (list) {
    case SC_CARD:  s_cardY = (float)top; break;
    case SC_EV:    s_evTop = top; break;
    case SC_PROB:  s_prTop = top; break;
    case SC_MAPS:  s_new.top = top; break;
    case SC_FILES: s_openTop = top; break;
    }
}

static void XDrag(int x, int y, int end)
{
    WmTrigger *t;
    WmPoint *p;
    float w[3];
    int dx = x - s_drag.x, dy = y - s_drag.y, n;
    if (s_drag.mode == DM_NONE)
        return;
    if (s_drag.mode == DM_NEEDLE || s_drag.mode == DM_SCROLL) {
        if (end >= 0 && s_drag.mode == DM_NEEDLE)
            Needle(x);
        else if (end >= 0)
            ScrollTo(s_drag.id, y);
        if (end)
            s_drag.mode = DM_NONE;
        return;
    }
    if (end < 0) {
        if (s_drag.moved)
            DropStep();
        s_drag.mode = DM_NONE;
        return;
    }
    if (!s_drag.moved && (dx * dx + dy * dy >= 49 * s_u * s_u)) {
        const wchar_t *what = TR(L"Moved", L"Verschoben");
        if (s_drag.mode == DM_TIME)
            what = TR(L"Other time", L"Andere Zeit");
        else if (s_drag.mode == DM_EDGE)
            what = TR(L"Size of the zone", L"Größe der Zone");
        else if (s_drag.kind == SL_GROUP && Gr(s_drag.id))
            what = F(TR(L"%s moved", L"%s verschoben"), Sh(Name(Gr(s_drag.id)->name)));
        else if (s_drag.kind == SL_POINT && Pt(s_drag.id))
            what = F(TR(L"%s moved", L"%s verschoben"), Sh(Name(Pt(s_drag.id)->name)));
        Before();
        Step(what, 0);
        s_drag.moved = 1;
        if (s_drag.mode == DM_SYM && !DragPoint()) {
            Toast(1, PtsFull() ? PtsFull() : TR(L"That cannot be moved.", L"Das lässt sich nicht verschieben."));
            DropStep();
            s_drag.mode = DM_NONE;
            return;
        }
    }
    if (s_drag.moved && s_drag.mode == DM_SYM && (p = DragPoint()) != NULL) {
        const wchar_t *why = SpotWhy(x + s_drag.dx, y + s_drag.dy, p->kind == WP_WAY ? WP_ZONE : p->kind, w);
        if (!why) {
            p->x = w[0];
            p->y = w[1];
            p->z = w[2];
        } else if (end)
            Spotless(why);
    }
    if (s_drag.moved && s_drag.mode == DM_EDGE && (p = Pt(s_drag.id)) != NULL && World_FromScreen(x, y, w))
        p->r = ClampF((float)(int)(sqrtf((w[0] - p->x) * (w[0] - p->x) + (w[2] - p->z) * (w[2] - p->z)) + 0.5f), 5, 400);
    if (s_drag.moved && s_drag.mode == DM_TIME && s_tx1 > s_tx0) {
        n = s_drag.t + (int)((float)dx / s_u / (s_tx1 - s_tx0) * s_tT);
        n = Clamp((n + 2) / 5 * 5, 0, s_tT);
        Before();
        s_goal.rev = -1;
        if (s_drag.kind == SL_GROUP)
            BarTime(s_drag.id, n);
        else if ((t = Tr(s_drag.id)) != NULL) {
            if (t->cond == WC_TRIGGER)
                n -= TrTime(t) - t->n;
            t->n = n < 0 ? 0 : n;
        }
        After();
    }
    if (!end)
        return;
    if (!s_drag.moved && s_drag.mode == DM_TIME) {
        if (s_drag.kind == SL_GROUP)
            XSelect(SL_GROUP, s_drag.id);
        else if ((t = Tr(s_drag.id)) != NULL) {
            const WmGroup *g = TrGroup(t);
            if (g && SpawnTrig(g->id) == t)
                XSelect(SL_GROUP, g->id);
            else
                XSelect(SL_TRIG, t->id);
        }
    }
    s_drag.mode = DM_NONE;
}

/* victory and defeat */
static int ZoneNow(int want)
{
    const WmTrigger *t = EndTrig(WT_LOSE, WC_ENEMY_IN, -1);
    return Pt(want) && Pt(want)->kind == WP_ZONE ? want : t && Pt(t->ref) ? t->ref : FirstRef(RT_ZONE, 0, 0);
}

static void PickNext(int slot)
{
    s_tool = TL_PICK;
    s_pickSlot = slot;
}

static void SetWin(int kind, int zone)
{
    WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    int i, id = 0;
    if (kind == WinKind() && !(zone && t && t->ref != zone))
        return;
    if (!t && kind != WK_NONE && TrigsFull()) {
        Toast(1, TrigsFull());
        return;
    }
    Step(TR(L"Victory", L"Sieg"), 0);
    if (kind == WK_NONE) {
        if (t)
            CutAct(t, ActOf(t, WT_WIN));
        return;
    }
    if (!t) {
        t = NewTrig(WC_START, 0, 0);
        NewAct(t, WT_WIN, 0, 0, NULL);
        NameTrig(t, TR(L"Victory", L"Sieg"));
    }
    t->repeat = 0;
    switch (kind) {
    case WK_ALL:   SetCondOf(t, WC_GROUP_DEAD, 1); break;
    case WK_GROUP: SetCondOf(t, WC_GROUP_DEAD, 0); break;
    case WK_TIME:
        SetCondOf(t, WC_START, 0);
        t->n = 300;
        break;
    case WK_HOLD: case WK_REACH:
        SetCondOf(t, kind == WK_HOLD ? WC_PLAYER_HOLDS : WC_PLAYER_IN, 0);
        t->ref = ZoneNow(zone);
        break;
    case WK_ARRIVE:
        SetCondOf(t, WC_GROUP_IN, 0);
        for (i = 0, t->ref = 0; i < s_m.ngroups; i++)
            if (s_m.groups[i].side == WS_ALLY)
                id = id ? id : s_m.groups[i].id;
        t->ref = id;
        break;
    }
    if (zone)
        return;
    if (k_cond[t->cond].ref && !t->ref)
        PickNext(SLOT_WIN);
    else if (t->cond == WC_GROUP_IN && !t->n)
        PickNext(SLOT_WIN + 1);
}

static void SetLose(int k)
{
    WmTrigger *t = LoseTrig(k);
    int i, id = 0;
    if (s_m.mode == WM_SURVIVAL && k == 0 && !t) {
        Toast(0, TR(L"In Survival that is always so.", L"Beim Überleben ist das immer so."));
        return;
    }
    if (s_m.mode == WM_SURVIVAL && k == 1) {
        Step(TR(L"Defeat", L"Niederlage"), 0);
        s_m.holdZone = s_m.holdZone ? 0 : FirstRef(RT_ZONE, 0, 0);
        if (!s_m.holdZone && !FirstRef(RT_ZONE, 0, 0))
            PickNext(SLOT_HOLD);
        return;
    }
    if (!t && TrigsFull()) {
        Toast(1, TrigsFull());
        return;
    }
    Step(TR(L"Defeat", L"Niederlage"), 0);
    if (t) {
        CutTr(t->id);
        return;
    }
    if (k == 0)
        t = NewTrig(WC_PLAYER_DEAD, 0, 15);
    else if (k == 1)
        t = NewTrig(WC_ENEMY_IN, ZoneNow(0), 30);
    else {
        for (i = 0; i < s_m.ngroups; i++)
            if (s_m.groups[i].side == WS_ALLY || (s_m.groups[i].side == WS_PLAYER && !id))
                id = id && Gr(id)->side == WS_ALLY ? id : s_m.groups[i].id;
        t = NewTrig(WC_GROUP_DEAD, id, 0);
    }
    NewAct(t, WT_LOSE, 0, 0, NULL);
    NameTrig(t, TR(L"Defeat", L"Niederlage"));
    if (k && !t->ref)
        PickNext(20 + 20 * k);
}

static void ZoneFor(int id, int use)
{
    WmTrigger *t;
    if (use < 2) {
        SetWin(ZoneUse(id, use) ? WK_NONE : use ? WK_REACH : WK_HOLD, id);
        return;
    }
    if (use == 2 && s_m.mode == WM_SURVIVAL) {
        Step(TR(L"Defeat", L"Niederlage"), 0);
        s_m.holdZone = s_m.holdZone == id ? 0 : id;
        return;
    }
    t = use == 2 ? LoseTrig(1) : NULL;
    if (t && t->ref != id) {
        Step(TR(L"Defeat", L"Niederlage"), 0);
        t->ref = id;
        return;
    }
    if (!t && TrigsFull()) {
        Toast(1, TrigsFull());
        return;
    }
    Step(use == 2 ? TR(L"Defeat", L"Niederlage") : TR(L"New event", L"Neues Ereignis"), 0);
    if (t) {
        CutTr(t->id);
        return;
    }
    t = NewTrig(use == 2 ? WC_ENEMY_IN : WC_PLAYER_IN, id, use == 2 ? 30 : 0);
    NameTrig(t, use == 2 ? TR(L"Defeat", L"Niederlage") : F(TR(L"You reach %s", L"Du erreichst %s"), PtTxt(id)));
    if (use == 2)
        NewAct(t, WT_LOSE, 0, 0, NULL);
    else
        XSelect(SL_TRIG, t->id);
}

/* finished missions */
static int GenPoint(int kind, const int at[2], float r, const wchar_t *name)
{
    float w[3] = { (float)at[0], 0, (float)at[1] };
    int id = AddPoint(kind, w);
    if (id) {
        Pt(id)->r = r;
        ToU(name, Pt(id)->name, sizeof(Pt(id)->name));
    }
    return id;
}

static WmGroup *GenGroup(int side, const wchar_t *name, int pre, int percent, int spawn, int target, int order, int atStart)
{
    WmGroup *g = NewGroup(side);
    FillPreset(g, pre, percent);
    if (name)
        NameGroup(g, name);
    g->spawn = spawn;
    g->target = target;
    g->order = order;
    g->atStart = atStart;
    return g;
}

static void GenCome(int at, const WmGroup *g, const wchar_t *msg)
{
    WmTrigger *t = NewTrig(WC_START, 0, at);
    NewAct(t, WT_SPAWN, g->id, 0, NULL);
    if (msg)
        NewAct(t, WT_MESSAGE, 0, 0, msg);
    NameTrig(t, Name(g->name));
}

static void GenEnd(int cond, int ref, int n, const wchar_t *hello, int timer)
{
    WmTrigger *a = NewTrig(WC_START, 0, 0), *w = NewTrig(cond, ref, n);
    int zone;
    NameTrig(a, TR(L"Beginning", L"Anfang"));
    NameTrig(w, TR(L"Victory", L"Sieg"));
    NewAct(w, WT_OBJECTIVE_DONE, a->id, 0, NULL);
    NewAct(w, WT_WIN, 0, 0, NULL);
    NewAct(a, WT_MESSAGE, 0, 0, hello);
    NewAct(a, WT_OBJECTIVE_ADD, 0, 0, L"x");
    lstrcpynA(a->act[1].text, GoalText(&zone), sizeof(a->act[1].text));
    a->act[1].ref = zone;
    if (timer)
        NewAct(a, WT_TIMER, 0, timer, NULL);
}

static void GenLose(int cond, int ref, int n)
{
    WmTrigger *t = NewTrig(cond, ref, n);
    NewAct(t, WT_LOSE, 0, 0, NULL);
    NameTrig(t, TR(L"Defeat", L"Niederlage"));
}

static float Dist2(const int a[2], const int b[2]) { return (float)(a[0] - b[0]) * (a[0] - b[0]) + (float)(a[1] - b[1]) * (a[1] - b[1]); }

/* fills s_m; len and diff 0..2. The places come from mission.c (k_places) */
static void Generate(const MapInfo *mi, int kind, int sov, int len, int diff)
{
    static const int k_size[3] = { 70, 100, 140 }, k_apDiff[3] = { 6000, 4000, 3000 };
    static const BYTE k_mix[8] = { 0, 2, 1, 2, 3, 1, 4, 2 };
    static Txt2 k_text[NK_COUNT] = {
        { L"The enemy wants your position and attacks again and again. Hold out until the time is up.",
          L"Der Gegner will deine Stellung und greift immer wieder an. Halte durch, bis die Zeit um ist." },
        { L"The enemy has dug in. Take the position and hold it until it is secured. Help for the enemy is on the way.",
          L"Der Gegner hat sich festgesetzt. Nimm die Stellung ein und halte sie, bis sie gesichert ist. Für den Gegner ist Hilfe unterwegs." },
        { L"A convoy has to cross the whole map. The enemy is waiting for it. Do not lose more than half of the trucks.",
          L"Ein Konvoi muss quer über die Karte. Der Gegner wartet schon. Verliere nicht die Hälfte der Lastwagen." },
        { L"Enemy guns fire at our people. Destroy them before help arrives.",
          L"Feindliche Geschütze beschießen unsere Leute. Zerstöre sie, bevor Hilfe kommt." },
        { L"Wave after wave, each one stronger than the last. How long can you hold out?",
          L"Welle um Welle, jede stärker als die davor. Wie lange hältst du durch?" },
        { L"", L"" } };
    static Txt2 k_n[NK_COUNT] = { { L"Hold a position", L"Stellung halten" }, { L"Attack", L"Angreifen" }, { L"Protect a convoy", L"Konvoi beschützen" },
        { L"Raid", L"Überfall" }, { L"Survival", L"Überleben" }, { L"New mission", L"Neue Mission" } };
    const WmPlace *pl = Wm_Place(mi->folder);
    int size = k_size[diff], sp[4] = { 0 }, ns = pl ? pl->nspawn : 0, i, k, zone, from = 0, to = 0, n, total, at, goal = 0;
    WmGroup *g;
    WmTrigger *t;
    WmPoint *st;
    if (!pl)
        kind = NK_EMPTY;
    Wm_Default(&s_m, mi->folder, kind == NK_SURVIVAL ? WM_SURVIVAL : WM_STORY);
    s_have = 1;
    if (sov)
        s_m.team = 3;
    s_m.difficulty = diff;
    s_m.ap = k_apDiff[diff];
    ToU(kind == NK_EMPTY ? k_n[kind][g_de] : F(L"%s: %s", k_n[kind][g_de], mi->name[g_de]), s_m.name, sizeof(s_m.name));
    ToU(k_text[kind][g_de], s_m.text, sizeof(s_m.text));
    st = PtOfKind(WP_START, 0);
    switch (kind) {
    case NK_HOLD:
        n = len == 0 ? 3 : len == 1 ? 5 : 8;
        total = len == 0 ? 240 : len == 1 ? 420 : 720;
        zone = GenPoint(WP_ZONE, pl->hold, (float)pl->hold[2], TR(L"Position", L"Stellung"));
        GenGroup(WS_PLAYER, TR(L"Your troops", L"Deine Truppe"), 2, 100, 0, 0, WO_HOLD, 1);
        for (i = 0; i < ns; i++)
            sp[i] = GenPoint(WP_SPAWN, pl->spawn[i], 25, F(TR(L"Attack %d", L"Angriff %d"), i + 1));
        GenLose(WC_ENEMY_IN, zone, 30);
        GenEnd(WC_START, 0, total, TR(L"Get into position. The first attack comes in 40 seconds.", L"Geht in Stellung. Der erste Angriff kommt in 40 Sekunden."), total);
        GenLose(WC_PLAYER_DEAD, 0, 15);
        for (i = 0; i < n; i++) {
            at = (40 + (total - 130) * i / (n - 1)) / 5 * 5;
            g = GenGroup(WS_ENEMY, NULL, k_mix[i], size * (100 + 12 * i) / 100, sp[i % ns], zone, WO_ATTACK, 0);
            NameGroup(g, F(TR(L"Attack %d", L"Angriff %d"), i + 1));
            GenCome(at, g, !i ? TR(L"Here they come! Hold the position!", L"Da kommen sie! Haltet die Stellung!")
                           : i == n - 1 ? TR(L"This is the last attack. Hold out!", L"Das ist der letzte Angriff. Haltet durch!") : NULL);
        }
        t = NewTrig(WC_START, 0, total / 2 / 5 * 5);
        NewAct(t, WT_POINTS, 0, 1500, NULL);
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"Supplies: you can order more units.", L"Nachschub: Du kannst weitere Einheiten bestellen."));
        NameTrig(t, TR(L"Supplies", L"Nachschub"));
        break;
    case NK_ATTACK:
        zone = GenPoint(WP_ZONE, pl->hold, (float)pl->hold[2], TR(L"Position", L"Stellung"));
        for (i = 1, from = 0; i < ns; i++)
            if (Dist2(pl->spawn[i], pl->hold) < Dist2(pl->spawn[from], pl->hold))
                from = i;
        sp[0] = GenPoint(WP_SPAWN, pl->start, 25, TR(L"Defenders", L"Verteidiger"));
        st->x = (float)pl->spawn[from][0];
        st->z = (float)pl->spawn[from][1];
        s_m.ap += 2000;
        GenGroup(WS_PLAYER, TR(L"Your troops", L"Deine Truppe"), 2, 150, 0, 0, WO_HOLD, 1);
        GenEnd(WC_PLAYER_HOLDS, zone, 45, TR(L"The enemy has dug in there. Take the position!", L"Da vorn hat sich der Gegner festgesetzt. Nehmt die Stellung ein!"), 0);
        GenLose(WC_PLAYER_DEAD, 0, 20);
        for (i = 0; i < 2 + len; i++) {
            static const BYTE k_def[4] = { 2, 0, 4, 1 };
            g = GenGroup(WS_ENEMY, NULL, k_def[i], size, i & 1 ? zone : sp[0], zone, WO_HOLD, 1);
            NameGroup(g, F(TR(L"Defenders %d", L"Verteidiger %d"), i + 1));
        }
        t = NewTrig(WC_PLAYER_IN, zone, 0);
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"You are in! Hold the position until it is secured.", L"Ihr seid drin! Haltet die Stellung, bis sie gesichert ist."));
        NameTrig(t, TR(L"Arrived", L"Angekommen"));
        for (i = k = 0; k < 1 + len && ns > 1; i++) {
            if (i % ns == from)
                continue;
            if (!sp[1 + i % (ns < 4 ? ns : 3)] || ns > 3)
                at = GenPoint(WP_SPAWN, pl->spawn[i % ns], 25, F(TR(L"Help %d", L"Hilfe %d"), k + 1));
            else
                at = sp[1 + i % ns];
            g = GenGroup(WS_ENEMY, NULL, k ? 1 : 2, size, at, zone, WO_ATTACK, 0);
            NameGroup(g, F(TR(L"Help %d", L"Hilfe %d"), k + 1));
            GenCome(150 + 150 * k, g, TR(L"The enemy sends help!", L"Der Gegner schickt Hilfe!"));
            k++;
        }
        break;
    case NK_CONVOY:
        for (i = from = 0, to = 1; i < ns; i++)
            for (k = i + 1; k < ns; k++)
                if (Dist2(pl->spawn[i], pl->spawn[k]) > Dist2(pl->spawn[from], pl->spawn[to])) {
                    from = i;
                    to = k;
                }
        zone = GenPoint(WP_ZONE, pl->spawn[to], 45, TR(L"Destination", L"Ankunft"));
        at = GenPoint(WP_ZONE, pl->hold, (float)pl->hold[2], TR(L"Halfway", L"Halber Weg"));
        st->x = (float)pl->spawn[from][0];
        st->z = (float)pl->spawn[from][1];
        s_m.ap += 1000;
        GenGroup(WS_PLAYER, TR(L"Your troops", L"Deine Truppe"), 2, 150, 0, 0, WO_HOLD, 1);
        g = GenGroup(WS_ALLY, TR(L"Convoy", L"Konvoi"), 0, 100, 0, at, WO_ATTACK, 0);
        g->nunits = 1;
        memset(g->units, 0, sizeof(g->units));
        lstrcpynA(g->units[0].type, TypeFor(s_m.team, WK_VEHICLES, 300)->key, sizeof(g->units[0].type));
        g->units[0].count = 4 + 2 * len;
        k = g->id;
        GenEnd(WC_GROUP_IN, k, zone, TR(L"The convoy leaves in 45 seconds. Drive ahead and clear the way!", L"Der Konvoi fährt in 45 Sekunden los. Fahrt voraus und macht den Weg frei!"), 0);
        GenCome(45, g, TR(L"The convoy is on its way.", L"Der Konvoi fährt los."));
        GenLose(WC_GROUP_BELOW, k, 50);
        GenLose(WC_PLAYER_DEAD, 0, 20);
        t = NewTrig(WC_GROUP_IN, k, at);
        NewAct(t, WT_ORDER, k, WO_ATTACK, NULL)->ref2 = zone;
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"You are halfway there. Stay close to the trucks!", L"Die Hälfte ist geschafft. Bleibt dicht bei den Lastwagen!"));
        NameTrig(t, TR(L"Halfway", L"Halber Weg"));
        g = GenGroup(WS_ENEMY, NULL, 0, size, at, at, WO_HOLD, 1);
        NameGroup(g, TR(L"Ambush 1", L"Hinterhalt 1"));
        for (i = n = 0; n < 1 + len && n < 6; i++) {
            if (i % ns == from || (i % ns == to && ns > 2)) {
                continue;
            }
            sp[i % ns] = sp[i % ns] ? sp[i % ns] : GenPoint(WP_SPAWN, pl->spawn[i % ns], 25, F(TR(L"Ambush %d", L"Hinterhalt %d"), n + 2));
            g = GenGroup(WS_ENEMY, NULL, n & 1 ? 1 : 2, size, sp[i % ns], n & 1 ? zone : at, WO_ATTACK, 0);
            NameGroup(g, F(TR(L"Ambush %d", L"Hinterhalt %d"), n + 2));
            GenCome(90 + 90 * n, g, n ? NULL : TR(L"Enemies from the side!", L"Gegner von der Seite!"));
            n++;
        }
        break;
    case NK_RAID:
        n = 1 + len < ns - 1 ? 1 + len : ns - 1;
        GenGroup(WS_PLAYER, TR(L"Your troops", L"Deine Truppe"), 2, 120, 0, 0, WO_HOLD, 1);
        for (i = 0; i < n; i++) {
            const wchar_t *nm = n == 1 ? TR(L"Guns", L"Geschütze") : F(TR(L"Guns %d", L"Geschütze %d"), i + 1);
            const WmUnitType *u;
            sp[i] = GenPoint(WP_ZONE, pl->spawn[i], 40, nm);
            g = GenGroup(WS_ENEMY, nm, 4, size, sp[i], sp[i], WO_HOLD, !i);
            if ((u = TypeFor(EnemyTeam(), WK_TANKS, 800)) != NULL && g->nunits < WM_MAXUNITS) {
                lstrcpynA(g->units[g->nunits].type, u->key, sizeof(g->units[0].type));
                g->units[g->nunits++].count = 1 + diff;
            }
            to = g->id;
            if (!i) {
                from = to;
                continue;
            }
            t = NewTrig(WC_GROUP_DEAD, from, 0);
            NewAct(t, WT_SPAWN, to, 0, NULL);
            NewAct(t, WT_MESSAGE, 0, 0, TR(L"Well done! There are more guns, look at the map.", L"Gut gemacht! Es gibt noch mehr Geschütze, schaut auf die Karte."));
            NewAct(t, WT_OBJECTIVE_ADD, sp[i], 0, F(TR(L"Destroy: %s", L"%s zerstören"), nm));
            NewAct(t, WT_OBJECTIVE_DONE, goal, 0, NULL);
            goal = t->id;
            NameTrig(t, nm);
            from = to;
        }
        GenEnd(WC_GROUP_DEAD, from, 0, TR(L"Their guns have to go. Hurry, help for them is on the way!", L"Die Geschütze müssen weg. Beeilt euch, der Gegner schickt Hilfe!"), 0);
        s_m.trig[s_m.ntrig - 2].act[1].ref = sp[0];
        if (goal) {
            for (i = 0; i < s_m.ntrig; i++)
                if (s_m.trig[i].nact == 4 && s_m.trig[i].act[3].kind == WT_OBJECTIVE_DONE && !s_m.trig[i].act[3].ref)
                    s_m.trig[i].act[3].ref = s_m.trig[s_m.ntrig - 2].id;
            s_m.trig[s_m.ntrig - 1].act[0].ref = goal;
        }
        if (n > 1)
            ToU(F(TR(L"Destroy: %s", L"%s zerstören"), F(TR(L"Guns %d", L"Geschütze %d"), 1)), s_m.trig[s_m.ntrig - 2].act[1].text, sizeof(s_m.trig[0].act[0].text));
        GenLose(WC_PLAYER_DEAD, 0, 20);
        at = GenPoint(WP_SPAWN, pl->spawn[ns - 1], 25, TR(L"Help", L"Hilfe"));
        for (i = 0; i < 1 + len; i++) {
            g = GenGroup(WS_ENEMY, TR(L"Help", L"Hilfe"), i & 1 ? 1 : 2, size, at, 0, WO_HUNT, 0);
            GenCome(240 + 120 * i, g, i ? NULL : TR(L"Help for the enemy has arrived. They are looking for you!", L"Die Hilfe des Gegners ist da. Sie suchen euch!"));
        }
        break;
    case NK_SURVIVAL:
        s_m.waves = len == 0 ? 5 : len == 1 ? 10 : 20;
        s_m.strength = 1 + diff;
        GenGroup(WS_PLAYER, TR(L"Your troops", L"Deine Truppe"), 2, 100, 0, 0, WO_HOLD, 1);
        break;
    default:
        GenLose(WC_PLAYER_DEAD, 0, 15);
        t = NewTrig(WC_GROUP_DEAD, REF_ALL, 0);
        NewAct(t, WT_WIN, 0, 0, NULL);
        NameTrig(t, TR(L"Victory", L"Sieg"));
        break;
    }
}

/* files */
static char s_fileName[sizeof(((WmMission *)0)->name)];
static int s_fileSess;
static void NoteName(void)
{
    lstrcpynA(s_fileName, s_m.name, sizeof(s_fileName));
    s_fileSess = s_sess;
}

static int UniqueFile(const wchar_t *want, wchar_t out[64])   /* "Name", "Name 2"  */
{
    wchar_t base[64];
    int i;
    FileName(want, out);
    if (!out[0] || IsAutoName(out))
        lstrcpyW(out, TR(L"My mission", L"Meine Mission"));
    ReadFiles();
    lstrcpynW(base, out, 56);
    for (i = 2; FileThere(out) && i < 2000; i++)
        lstrcpynW(out, F(L"%s %d", base, i), 64);
    if (!FileThere(out))
        return 1;
    Toast(1, TR(L"Too many missions have this name. Please take another one.", L"Zu viele Missionen heißen so. Bitte nimm einen anderen Namen."));
    return 0;
}

/* Opened, given another name, saved: that is how a variant is made */
static int XSave(void)
{
    wchar_t n[64], old[64];
    if (s_file[0] && !IsAutoName(s_file)) {
        if (s_fileSess != s_sess || strcmp(s_fileName, s_m.name) == 0 || !s_m.name[0])
            return WriteFileAs(s_file) && (NoteName(), 1);
        lstrcpynW(old, s_file, 64);
        if (!UniqueFile(W8(s_m.name), n) || !WriteFileAs(n))
            return 0;
        NoteName();
        Toast(0, F(TR(L"Saved as \"%s\". \"%s\" stays as it was.", L"Gespeichert als „%s“. „%s“ bleibt, wie sie war."), Sh(n), Sh(old)));
        return 1;
    }
    return UniqueFile(W8(s_m.name), n) && WriteFileAs(n) && (NoteName(), 1);
}

/* The mission in the editor makes room for another one */
static int KeepOld(void)
{
    static int s_warned = -1, s_kept = -1;
    const wchar_t *err = NULL;
    static wchar_t s_keptAs[64];
    wchar_t nm[48], n[64];
    if (!Dirty()) {
        DraftDone(1);
        return 1;
    }
    if (s_kept == s_rev) {
        ReadFiles();
        if (FileThere(s_keptAs)) {
            DraftDone(1);
            return 1;
        }
    }
    FileName(W8(s_m.name), n);
    lstrcpynW(nm, n[0] ? n : TR(L"My mission", L"Meine Mission"), 40);
    if (UniqueFile(F(L"%s %s", nm, TR(L"(kept)", L"(gesichert)")), n) && Wm_Save(&s_m, n, &err)) {
        s_kept = s_rev;
        lstrcpynW(s_keptAs, n, 64);
        DraftDone(1);
        Toast(0, F(TR(L"The old mission is kept as \"%s\".", L"Die alte Mission liegt unter „%s“."), n));
        return 1;
    }
    Log("Editor: the old mission could not be kept: %ls", err ? err : L"?");
    if (s_warned == s_rev)
        return 1;
    s_warned = s_rev;
    Toast(1, TR(L"The old mission could not be saved. Click again to go on without it.", L"Die alte Mission ließ sich nicht sichern. Nochmal klicken: ohne sie weitermachen."));
    return 0;
}

static void ListFiles(void)
{
    int i, pass, n = 0;
    ReadFiles();
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < s_nfiles; i++)
            if (s_example[i] == pass)
                s_fileOrder[n++] = (BYTE)i;
}

static const UiWs *Ws(void);

static int s_mine;
static DWORD s_mineTick;
static int XShow(int view, int win)      /* 0 = not possible without the mouse of the menu */
{
    s_view = view;
    s_win = win;
    s_tf = -1;
    s_xArm = 0;
    s_drag.mode = DM_NONE;
    s_hot = 0;
    if (!Menu_WsOpen(Ws())) {
        s_win = 0;
        return 0;
    }
    s_mine = 1;
    s_menu = 0;
    if (view != XV_TEST && Menu_IsOpen())
        Menu_Close();
    return 1;
}

static void NewSession(const wchar_t *file)
{
    s_have = 1;
    s_sess = ++s_sessMax;
    Repair();
    lstrcpynW(s_file, file, 64);
    NoteName();
    s_replace[0] = 0;
    s_tool = TL_SEL;
    XSelect(SL_NONE, 0);
    s_evTop = s_prTop = s_play = 0;
    s_time = 0;
    s_tab = TB_PLAN;
    s_side = StepDone(0) ? WS_ENEMY : WS_PLAYER;
    s_tested = -1;
    DraftDone(0);
    Home();
}

static void ToMap(void)
{
    s_win = XW_NONE;
    Sense();
    if (OnEditMap()) {
        XShow(XV_MAP, XW_NONE);
        return;
    }
    LoadMap(0, 0);
    if (Menu_WsIsOpen()) {
        Menu_WsClose();
        Menu_Open(PG_EDITOR);
    }
}

/* a running campaign mission would be lost: the second press counts */
static int Sure(int hit, const wchar_t *why)
{
    if (!why)
        return 1;
    if (Armed(hit)) {
        s_xArm = 0;
        return 1;
    }
    s_xArm = hit;
    s_xArmTick = GetTickCount();
    Toast(1, why);
    return 0;
}

static int s_testSec;
static int s_playLost;
static int LoadInto(int i, WmMission *m)
{
    const wchar_t *err = NULL;
    memset(m, 0, sizeof(*m));
    if (Wm_Load(m, s_files[i], &err)) {
        s_playLost = s_example[i] ? 0 : Wm_Lost();
        if (s_playLost)
            Log("Editor: %ls: %d parts left out", s_files[i], s_playLost);
        return 1;
    }
    Toast(1, err ? err : TR(L"The file cannot be read.", L"Die Datei lässt sich nicht lesen."));
    return 0;
}

static void PlayIt(const WmMission *m)
{
    const wchar_t *err = NULL;
    DraftSave();
    Cheat_OverrideClear();
    if (!Wm_Play(m, &err)) {
        if (OnEditMap())
            Overrides();
        Toast(1, err ? err : TR(L"The mission cannot start now.", L"Die Mission kann gerade nicht starten."));
        return;
    }
    s_ed = ED_NONE;
    s_test = 0;
    s_win = XW_NONE;
    Menu_WsClose();
    Menu_Close();
}

/* sharing */
static void XShareMake(void)
{
    int n = 0;
    char *txt;
    if (s_share.code)
        free(s_share.code);
    s_share.code = NULL;
    s_share.len = 0;
    s_share.rev = s_rev;
    if (!s_have || (txt = Wm_ToText(&s_m, &n)) == NULL)
        return;
    s_share.len = Share_Encode(txt, n, &s_share.code);
    free(txt);
    if (!s_share.len)
        s_share.code = NULL;
}

static int MinutesOf(void)
{
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    int sec = t ? TrTime(t) : -1;
    return sec > 0 ? (sec + 59) / 60 : 0;
}

static void ImpLine(void)
{
    int mi = Map_Find(s_imp.m.map), min;
    const MapInfo *m = mi >= 0 ? Map_Get(mi) : NULL;
    wchar_t goal[120];
    s_tmp = s_m;
    s_m = s_imp.m;
    min = MinutesOf();
    lstrcpynW(goal, WinText(), N(goal));
    s_m = s_tmp;
    _snwprintf(s_imp.line, N(s_imp.line) - 1, L"%s \xB7 %s%s%s%s", m ? m->name[g_de] : W8(s_imp.m.map), goal,
               min ? F(TR(L" \xB7 about %d minutes", L" \xB7 etwa %d Minuten"), min) : L"", s_imp.m.author[0] ? TR(L" \xB7 by ", L" \xB7 von ") : L"",
               s_imp.m.author[0] ? W8(s_imp.m.author) : L"");
    s_imp.line[N(s_imp.line) - 1] = 0;
}

static void Paste(void)
{
    wchar_t *clip = Clip_Get();
    const wchar_t *err = NULL;
    char *txt = NULL;
    int n = 0, r;
    s_imp.state = 3;
    if (!clip) {
        lstrcpynW(s_imp.why, TR(L"There is no text to paste. Copy the code first, then click here again.", L"Da ist kein Text zum Einfügen. Kopier zuerst den Code und klick dann nochmal."), N(s_imp.why));
        return;
    }
    r = Share_Decode(clip, &txt, &n);
    free(clip);
    if (r != SH_OK) {
        lstrcpynW(s_imp.why, r == SH_NOCODE ? TR(L"That is no mission code. It begins with \"WIC1-\".", L"Das ist kein Missions-Code. Er fängt mit „WIC1-“ an.")
                  : r == SH_NEWER ? TR(L"This code comes from a newer WicFix. You need the update to play it.", L"Dieser Code kommt aus einem neueren WicFix. Zum Spielen brauchst du das Update.")
                  : r == SH_NOMEM ? TR(L"Not enough memory.", L"Nicht genug Speicher.")
                  : TR(L"The code is not complete or was changed. Copy all of it, from \"WIC1-\" to the last letter.", L"Der Code ist nicht vollständig oder wurde verändert. Kopier ihn ganz, von „WIC1-“ bis zum letzten Zeichen."), N(s_imp.why));
        return;
    }
    memset(&s_imp.m, 0, sizeof(s_imp.m));
    r = Wm_FromText(&s_imp.m, txt, n, &err);
    free(txt);
    if (!r) {
        lstrcpynW(s_imp.why, err ? err : TR(L"There is no mission in this code.", L"In diesem Code steckt keine Mission."), N(s_imp.why));
        return;
    }
    s_imp.why[0] = 0;
    s_imp.lost = Wm_Lost();
    s_imp.state = Wm_Check(&s_imp.m, s_imp.why, N(s_imp.why)) ? 1 : 2;
    ImpLine();
    Log("Editor: mission code pasted: \"%s\" on %s, %s, %d parts left out", s_imp.m.name, s_imp.m.map, s_imp.state == 1 ? "playable" : "not playable here", s_imp.lost);
}

static void ShowFile(void)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH + 80];
    if ((Dirty() || !s_file[0]) && !XSave())
        return;
    if (!Wm_Dir(dir, MAX_PATH))
        return;
    _snwprintf(path, N(path) - 1, L"%s\\%s.wfm", dir, s_file);
    path[N(path) - 1] = 0;
    if (!Folder_Open(dir, path))
        Toast(1, TR(L"The folder could not be opened.", L"Der Ordner ließ sich nicht öffnen."));
}

/* clicks on widgets */
/* the camera goes to what is selected */
static void GoThere(void)
{
    const WmPoint *p = NULL;
    const WmGroup *g;
    const WmTrigger *t;
    float w[3];
    int k;
    if (s_sel == SL_POINT)
        p = Pt(s_selId);
    else if (s_sel == SL_GROUP && (g = Gr(s_selId)) != NULL)
        p = Pt(g->spawn);
    else if (s_sel == SL_TRIG && (t = Tr(s_selId)) != NULL) {
        if (t->cond == WC_PLAYER_IN || t->cond == WC_ENEMY_IN || t->cond == WC_PLAYER_HOLDS)
            p = Pt(t->ref);
        for (k = 0; !p && k < t->nact; k++) {
            const WmAction *a = &t->act[k];
            if (a->kind == WT_SPAWN && (g = Gr(a->ref)) != NULL)
                p = Pt(g->spawn);
            else if (a->kind == WT_STRIKE || a->kind == WT_CAMERA)
                p = Pt(a->ref);
        }
    }
    if (!p)
        return;
    w[0] = p->x;
    w[2] = p->z;
    if (!World_Ground(p->x, p->z, &w[1]))
        w[1] = p->y;
    World_LookAt(w);
}

static void ToProblem(int i)
{
    const Nav *n;
    const WmTrigger *t;
    const WmGroup *g;
    RunCheck();
    if (i < 0 || i >= s_nProb)
        return;
    n = &s_prob[i].nav;
    switch (n->pg) {
    case P_GRP: XSelect(SL_GROUP, n->id); break;
    case P_PT:  XSelect(SL_POINT, n->id); break;
    case P_TRIG: case P_ACT:
        t = Tr(n->id);
        g = t ? TrGroup(t) : NULL;
        if (g && SpawnTrig(g->id) == t && n->pg == P_TRIG)
            XSelect(SL_GROUP, g->id);
        else
            XSelect(SL_TRIG, n->id);
        break;
    case P_GEN:   XSelect(SL_MISSION, 0); break;
    case P_TEMPL: s_tab = TB_END; break;
    case P_GRPS:
        s_side = WS_ENEMY;
        s_tool = TL_ENEMY;
        break;
    case P_PTS:
        if (PtOfKind(WP_START, 0))
            s_tool = TL_WAVE;
        else {
            s_tool = TL_DROP;
            s_dropKind = WP_START;
        }
        break;
    }
    GoThere();
}

static void XDelete(void)
{
    const WmPoint *p = Pt(s_selId);
    if (s_sel == SL_GROUP && Gr(s_selId)) {
        Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(Gr(s_selId)->name)), 0);
        CutGr(s_selId);
    } else if (s_sel == SL_POINT && p) {
        if (p->kind == WP_START) {
            Toast(1, TR(L"Every mission needs its start. You can drag it somewhere else.", L"Ohne Start geht keine Mission. Du kannst ihn aber verschieben."));
            return;
        }
        Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(p->name)), 0);
        CutPt(s_selId);
    } else if (s_sel == SL_TRIG && Tr(s_selId)) {
        Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(Tr(s_selId)->name)), 0);
        CutTr(s_selId);
    } else
        return;
    XSelect(SL_NONE, 0);
    RunCheck();
    Toast(0, TR(L"Deleted. Ctrl+Z brings it back.", L"Gelöscht. Strg+Z holt es wieder."));
}

static void XAddAct(WmTrigger *t, int kind)
{
    WmAction *a;
    int k = t ? t->nact : 0, type, opt, *v;
    if (!t || kind < 0 || kind >= WT_COUNT || k >= WM_MAXACT)
        return;
    Step(TR(L"Action", L"Aktion"), 0);
    a = NewAct(t, kind, 0, k_act[kind].n, NULL);
    if (k_act[kind].ref && kind != WT_OBJECTIVE_ADD)
        a->ref = FirstRef(k_act[kind].ref, kind, t->id);
    if (kind == WT_ORDER)
        a->n = Gr(a->ref) && Gr(a->ref)->side == WS_ALLY ? WO_FOLLOW : WO_HUNT;
    if (kind == WT_MESSAGE || kind == WT_OBJECTIVE_ADD)
        TypeStart(TF_ACT + k);
    v = SlotVar(4 + 4 * k, &type, &opt);
    if (v && !*v && !opt && (type == RT_POINT || (type == RT_GROUP && s_m.ngroups)))
        PickNext(4 + 4 * k);
}

static void XCond(int c)
{
    WmTrigger *t = CardTrig();
    int own = s_sel == SL_GROUP ? s_selId : 0, all = c == 99;
    if (!t || (c == 98 && t->cond != WC_START) || (c >= WC_COUNT && c < 98) || c > 99)
        return;
    c = all ? WC_GROUP_DEAD : c;
    if (c < 98 && t->cond == c && (t->ref == REF_ALL) == all)
        return;
    Step(TR(L"Condition", L"Bedingung"), 0);
    if (c == 98) {
        SetSomething(t, own);
        return;
    }
    SetCondOf(t, c, all);
    if (own && k_cond[c].ref == RT_GROUP && t->ref == own) {
        int i;
        for (i = 0, t->ref = 0; i < s_m.ngroups && !t->ref; i++)
            if (s_m.groups[i].id != own)
                t->ref = s_m.groups[i].id;
    }
    if (k_cond[c].ref == RT_ZONE && !t->ref)
        PickNext(0);
}

static void ShowSide(int side, int place)
{
    s_side = side;
    s_blkStep = 0;
    s_tool = place ? SideTool(side) : TL_SEL;
}

static void Leave(void)
{
    DraftDone(0);
    s_ed = ED_NONE;
    s_menu = 0;
    Menu_WsClose();
    Cheat_OverrideClear();
    Map_Leave();
}

static DWORD s_goCoop;
static void Coop(void)
{
    const wchar_t *why = NULL;
    AskWm();
    if (!s_wmOk) {
        Toast(1, FirstProblem());
        s_tab = TB_CHECK;
        return;
    }
    if (!KeepOld())
        return;
    if (!Lobby_SetMission(&s_m, &why)) {
        Toast(1, why ? why : TR(L"The lobby cannot take this mission right now.", L"Die Lobby kann diese Mission gerade nicht übernehmen."));
        return;
    }
    Log("Editor: \"%s\" goes to the lobby", s_m.name);
    if (s_ed == ED_ON) {
        s_goCoop = GetTickCount() | 1;
        Leave();
    } else
        Front_Duo();
}

static void TestNow(int hit, int sec)
{
    (void)hit;
    AskWm();
    if (!s_wmOk) {
        Toast(1, FirstProblem());
        s_tab = TB_CHECK;
        return;
    }
    s_play = 0;
    TestRun(sec, 0);
    if (s_test) {
        s_tested = s_rev;
        s_testSec = sec;
    }
}

static void StepCmd(int i)
{
    int k, side = i ? WS_ENEMY : WS_PLAYER;
    if (i == 3)
        TestNow(0, 0);
    else if (i == 2)
        s_tab = TB_END;
    else if (i < 2) {
        for (k = 0; k < s_m.ngroups && s_m.groups[k].side != side; k++)
            ;
        ShowSide(side, k == s_m.ngroups);
        if (k < s_m.ngroups) {
            XSelect(SL_GROUP, s_m.groups[k].id);
            GoThere();
        }
    }
}

static void OpenWin(int win);
static void MenuCmd(int hit, int a)
{
    if (a != MI_LEAVE)
        s_menu = 0;
    switch (a) {
    case MI_NEW:  OpenWin(XW_NEW); break;
    case MI_OPEN: OpenWin(XW_OPEN); break;
    case MI_SAVE: XSave(); break;
    case MI_SET:  XSelect(SL_MISSION, 0); break;
    case MI_COOP: Coop(); break;
    case MI_LEAVE:
        if (Armed(hit)) {
            s_xArm = 0;
            if (KeepOld())
                Leave();
        } else {
            s_xArm = hit;
            s_xArmTick = GetTickCount();
        }
        break;
    }
}

static void MissionValue(int what, int dir)
{
    int *v = what == MV_AP ? &s_m.ap : what == MV_APMIN ? &s_m.apPerMin : what == MV_TA ? &s_m.ta : what == MV_WAVES ? &s_m.waves :
             what == MV_STRENGTH ? &s_m.strength : what == MV_GROWTH ? &s_m.growth : &s_m.pause, now, i;
    switch (what) {
    case MV_AP:       now = TabStep(k_ap, N(k_ap), *v, dir); break;
    case MV_APMIN:    now = TabStep(k_apMin, N(k_apMin), *v, dir); break;
    case MV_TA:       now = TabStep(k_ta, N(k_ta), *v, dir); break;
    case MV_WAVES:
        i = *v ? Near(k_waves, N(k_waves) - 1, *v) : N(k_waves) - 1;
        now = k_waves[Clamp(i + dir, 0, N(k_waves) - 1)];
        break;
    case MV_STRENGTH: now = Clamp(*v + dir, 1, 5); break;
    case MV_GROWTH:   now = TabStep(k_grow, N(k_grow), *v, dir); break;
    default:          now = TabStep(k_pause, N(k_pause), *v, dir); break;
    }
    if (now == *v)
        return;
    Step(TR(L"Mission", L"Mission"), H(C_MVAL, what * 2));
    *v = now;
}

static void GroupCmd(WmGroup *g, int c, int a)
{
    int i, old, n = 0;
    const WmUnitType *all = Wm_UnitTypes(&n), *t;
    switch (c) {
    case C_UMIN: case C_UPLUS:
        if (a >= g->nunits)
            break;
        if (c == C_UMIN && g->units[a].count <= 1 && g->nunits == 1) {
            Toast(0, TR(L"A group needs at least one unit. \"Delete\" removes the whole group.", L"Eine Gruppe braucht mindestens eine Einheit. „Löschen“ entfernt die ganze Gruppe."));
            break;
        }
        if (c == C_UPLUS && g->units[a].count >= 24)
            break;
        if (c == C_UMIN && g->units[a].count <= 1) {
            Step(F(TR(L"%s removed", L"%s entfernt"), UnitName(g->units[a].type)), 0);
            memmove(&g->units[a], &g->units[a + 1], (g->nunits - a - 1) * sizeof(g->units[0]));
            memset(&g->units[--g->nunits], 0, sizeof(g->units[0]));
            break;
        }
        Step(TR(L"Units", L"Einheiten"), H(C_UMIN, a));
        g->units[a].count += c == C_UPLUS ? 1 : -1;
        break;
    case C_USEL:
        t = a < g->nunits ? Wm_UnitType(g->units[a].type) : g->nunits ? Wm_UnitType(g->units[0].type) : NULL;
        s_unit = a < g->nunits ? a + 1 : -1;
        s_fNation = t ? t->team : GrTeam(g);
        s_cardY = 0;
        break;
    case C_UBACK:
        s_unit = 0;
        s_cardY = 0;
        break;
    case C_NAT:
        if (a >= 1 && a <= 3)
            s_fNation = a;
        break;
    case C_TAKE:
        if (!all || a >= n)
            break;
        old = s_unit;
        s_unit = 0;
        s_cardY = 0;
        for (i = 0; i < g->nunits; i++)
            if (!strcmp(g->units[i].type, all[a].key)) {
                if (old > 0 && old - 1 == i)
                    return;
                if (g->units[i].count < 24) {
                    Step(TR(L"Units", L"Einheiten"), 0);
                    g->units[i].count++;
                }
                return;
            }
        if (old < 0 && g->nunits >= WM_MAXUNITS)
            break;
        Step(F(TR(L"Unit %s", L"Einheit %s"), all[a].name[g_de]), 0);
        i = old > 0 && old <= g->nunits ? old - 1 : g->nunits++;
        if (old < 0 || !g->units[i].count)
            g->units[i].count = 2;
        lstrcpynA(g->units[i].type, all[a].key, sizeof(g->units[i].type));
        break;
    case C_WHEN:
        SetWhen(g, a);
        break;
    case C_ORDER:
        if (a >= WO_COUNT || g->order == a || g->side == WS_PLAYER)
            break;
        Step(TR(L"Order of the group", L"Auftrag der Gruppe"), 0);
        old = g->target;
        g->order = a;
        if (a == WO_HUNT || a == WO_FOLLOW || (a == WO_HOLD && old)) {
            g->target = 0;
            DropPt(old);
        } else if (!g->target && a != WO_HOLD)
            g->target = a == WO_ATTACK ? DefaultTarget(g) : 0;
        if (!g->target && (a == WO_ATTACK || a == WO_PATROL))
            PickNext(SLOT_TARGET);
        break;
    case C_BEH:
        if (a < WB_COUNT && g->behave != a) {
            Step(TR(L"Behavior", L"Verhalten"), 0);
            g->behave = a;
        }
        break;
    case C_ARR:
        if (a < WA_COUNT && g->arrive != a) {
            Step(TR(L"Arrival", L"Ankunft"), 0);
            g->arrive = a;
        }
        break;
    case C_SIDE:
        old = g->target;
        if (a < WS_COUNT)
            SetSide(a, g->id);
        if (!g->target)
            DropPt(old);
        break;
    case C_DUP: {
        WmGroup *d;
        const WmTrigger *t0 = SpawnTrig(g->id);
        WmTrigger *t1;
        float w[3] = { 0, 0, 0 };
        const WmPoint *p = Pt(GroupPt(g));
        if (GroupsFull() || PtsFull() || (t0 && TrigsFull())) {
            Toast(1, GroupsFull() ? GroupsFull() : PtsFull() ? PtsFull() : TrigsFull());
            break;
        }
        Step(TR(L"Group copied", L"Gruppe verdoppelt"), 0);
        d = &s_m.groups[s_m.ngroups];
        *d = *g;
        d->id = 0;
        d->id = NewGrId();
        s_m.ngroups++;
        NameGroup(d, AutoNamed(g) && PresetOf(g) >= 0 ? BaseName(g, PresetOf(g)) : Name(g->name));
        if (p) {
            w[0] = p->x + 25;
            w[1] = p->y;
            w[2] = p->z;
            if (World_OnWater(w[0], w[2]))
                w[0] = p->x;
            d->spawn = 0;
            OwnSpawn(d, w);
        }
        if (t0 && (t1 = NewTrig(t0->cond, t0->ref, t0->n)) != NULL) {
            t1->repeat = t0->repeat;
            NewAct(t1, WT_SPAWN, d->id, 0, NULL);
            NameTrig(t1, Name(d->name));
        }
        XSelect(SL_GROUP, d->id);
        Toast(0, TR(L"This is the copy. Drag it where you want it.", L"Das hier ist die Kopie. Zieh sie dahin, wo du sie haben willst."));
        break;
    }
    }
}

/* own missions: another name, a copy */
static void FilePath(const wchar_t *name, wchar_t out[MAX_PATH + 80])
{
    wchar_t dir[MAX_PATH];
    out[0] = 0;
    if (!Wm_Dir(dir, MAX_PATH))
        return;
    _snwprintf(out, MAX_PATH + 79, L"%s\\%s.wfm", dir, name);
    out[MAX_PATH + 79] = 0;
}

static void Rename(const wchar_t *old, const wchar_t *want)
{
    static WmMission m;
    wchar_t n[64], a[MAX_PATH + 80], b[MAX_PATH + 80];
    char was[sizeof(s_m.name)];
    const wchar_t *err = NULL;
    int i, clean = !Dirty(), open = s_have && !lstrcmpiW(old, s_file), ok, same;
    FileName(want, n);
    if (!n[0] || !lstrcmpW(n, old))
        return;
    same = !lstrcmpiW(n, old);
    if (!same && !UniqueFile(want, n))
        return;
    memset(&m, 0, sizeof(m));
    ok = Wm_Load(&m, old, &err);
    if (!ok || Wm_Lost() || same) {
        FilePath(old, a);
        FilePath(n, b);
        ok = a[0] && MoveFileW(a, b);
    } else {
        ToU(want, m.name, sizeof(m.name));
        ok = Wm_Save(&m, n, &err) && Wm_Delete(old);
    }
    if (!ok) {
        Toast(1, err ? err : TR(L"The mission could not be renamed.", L"Die Mission ließ sich nicht umbenennen."));
        ListFiles();
        return;
    }
    lstrcpynA(was, s_m.name, sizeof(was));
    if (open) {
        lstrcpynW(s_file, n, 64);
        ToU(want, s_m.name, sizeof(s_m.name));
        if (clean)
            s_savedRev = s_rev;
        NoteName();
    }
    for (i = 0; i < s_undoN + s_redoN; i++) {
        Undo *u = i < s_undoN ? &s_undo[(s_undo0 + i) % NUNDO] : &s_redo[i - s_undoN];
        if (!lstrcmpiW(u->file, old)) {
            lstrcpynW(u->file, n, 64);
            if (open && !strcmp(u->m.name, was))
                lstrcpynA(u->m.name, s_m.name, sizeof(u->m.name));
        }
    }
    ListFiles();
    Toast(0, F(TR(L"Now called \"%s\".", L"Heißt jetzt „%s“."), n));
}

static void CopyMission(int i)
{
    static WmMission m;
    wchar_t old[64], n[64], a[MAX_PATH + 80], b[MAX_PATH + 80];
    const wchar_t *err = NULL;
    int ok;
    lstrcpynW(old, s_files[i], 64);
    if (!LoadInto(i, &m) || !UniqueFile(F(TR(L"%s copy", L"%s Kopie"), Sh(old)), n))
        return;
    if (s_playLost) {
        FilePath(old, a);
        FilePath(n, b);
        ok = a[0] && CopyFileW(a, b, TRUE);
    } else {
        ToU(n, m.name, sizeof(m.name));
        ok = Wm_Save(&m, n, &err);
    }
    ListFiles();
    if (ok)
        Toast(0, F(TR(L"The copy is called \"%s\".", L"Die Kopie heißt „%s“."), n));
    else
        Toast(1, err ? err : TR(L"The mission could not be saved.", L"Die Mission konnte nicht gespeichert werden."));
}

static void RenameEnd(int keep)
{
    wchar_t old[64];
    lstrcpynW(old, s_renFile, 64);
    s_renFile[0] = 0;
    s_tf = -1;
    if (keep && old[0])
        Rename(old, s_tb);
}

static void Restore(void)
{
    static WmMission m;
    char f[400];
    wchar_t name[64];
    int i;
    GetPrivateProfileStringA("Editor", "Draft", "", f, sizeof(f), g_ini);
    lstrcpynW(name, W8(f), 64);
    ReadFiles();
    for (i = 0; i < s_nfiles && (s_example[i] || lstrcmpiW(s_files[i], name)); i++)
        ;
    if (i == s_nfiles || !LoadInto(i, &m)) {
        s_draft.have = 0;
        DraftMark(0);
        return;
    }
    if (!KeepOld())
        return;
    Step(TR(L"Draft restored", L"Entwurf wiederhergestellt"), 0);
    s_m = m;
    NewSession(L"");
    s_savedRev = 0;
    s_draft.have = 0;
    s_draftMine = 1;
    s_draftRev = s_rev;
    ToMap();
}

static void WindowCmd(int hit, int c, int a)
{
    static WmMission s_load;
    const MapInfo *mi;
    switch (c) {
    case C_WX:
        if (s_view == XV_MAP) {
            s_win = XW_NONE;
            break;
        }
        s_win = XW_NONE;
        s_imp.state = 0;
        if (OnEditMap())
            s_view = XV_MAP;
        else {
            Menu_WsClose();
            Front_Open(WTAB_START);
        }
        break;
    case C_PAGE:
        if (a >= XW_NEW && a <= XW_CODE)
            OpenWin(a);
        break;
    case C_GOON:
        if (s_have && Sure(hit, LoseRun()))
            ToMap();
        break;
    case C_DRAFT:
        if (s_draft.have && Sure(hit, LoseRun()))
            Restore();
        break;
    case C_DRAFTX:
        if (s_draft.have && Sure(hit, TR(L"The draft is deleted for good.", L"Der Entwurf wird endgültig gelöscht."))) {
            char f[400];
            GetPrivateProfileStringA("Editor", "Draft", "", f, sizeof(f), g_ini);
            if (f[0])
                Wm_Delete(W8(f));
            DraftMark(0);
            s_draft.have = 0;
            if (s_win == XW_OPEN)
                ListFiles();
        }
        break;
    case C_OREN:
        if (a >= s_nfiles || s_example[a])
            break;
        lstrcpynW(s_renFile, s_files[a], 64);
        lstrcpynW(s_tb, s_files[a], N(s_tb));
        s_tf = TF_FILE;
        break;
    case C_ODUP:
        if (a < s_nfiles && !s_example[a])
            CopyMission(a);
        break;
    case C_NMAP:
        if ((mi = Map_Get(a)) != NULL && mi->startable)
            s_new.map = a;
        break;
    case C_NKIND: s_new.kind = Clamp(a, 0, NK_COUNT - 1); break;
    case C_NSIDE: s_new.sov = a != 0; break;
    case C_NLEN:  s_new.len = Clamp(a, 0, 2); break;
    case C_NDIFF: s_new.diff = Clamp(a, 0, 2); break;
    case C_NGO:
        mi = Map_Get(s_new.map);
        if (!mi || !Sure(hit, LoseRun()) || !KeepOld())
            break;
        Step(TR(L"New mission", L"Neue Mission"), 0);
        Generate(mi, s_new.kind, s_new.sov, s_new.len, s_new.diff);
        NewSession(L"");
        s_savedRev = s_rev;
        Log("Editor: new mission, kind %d on %s", s_new.kind, mi->folder);
        ToMap();
        break;
    case C_OPLAY:
        if (a < s_nfiles && Sure(hit, LoseRun()) && LoadInto(a, &s_load))
            PlayIt(&s_load);
        break;
    case C_OEDIT:
        if (a >= s_nfiles || !Sure(hit, LoseRun()))
            break;
        {
            wchar_t file[64];
            int example = s_example[a];
            lstrcpynW(file, s_files[a], 64);
            if (!LoadInto(a, &s_load) || !KeepOld())
                break;
            Step(TR(L"Mission opened", L"Mission geöffnet"), 0);
            s_m = s_load;
            NewSession(IsAutoName(file) || example ? L"" : file);
            s_savedRev = s_file[0] || example ? s_rev : 0;
            Log("Editor: mission %ls opened (%d points, %d groups, %d events)", file, s_m.npts, s_m.ngroups, s_m.ntrig);
        }
        ToMap();
        if (s_playLost)
            Toast(1, LostText(s_playLost));
        break;
    case C_ODEL:
        if (a < s_nfiles && !s_example[a] && Sure(hit, F(TR(L"\"%s\" is deleted for good.", L"„%s“ wird endgültig gelöscht."), s_files[a]))) {
            DelFile(a, 0);
            ListFiles();
        }
        break;
    case C_FOLDER: {
        wchar_t dir[MAX_PATH];
        if (!Wm_Dir(dir, MAX_PATH) || !Folder_Open(dir, NULL))
            Toast(1, TR(L"The folder does not exist yet. It comes with the first saved mission.", L"Den Ordner gibt es noch nicht. Er entsteht mit der ersten gespeicherten Mission."));
        break;
    }
    case C_COPY:
        if (s_share.rev != s_rev)
            XShareMake();
        if (s_share.code && Clip_Set(s_share.code))
            Toast(0, TR(L"Copied. Paste it into a message with Ctrl+V.", L"Kopiert. Mit Strg+V fügst du ihn in eine Nachricht ein."));
        else
            Toast(1, TR(L"The clipboard is busy. Try it again.", L"Die Zwischenablage ist gerade belegt. Versuch es nochmal."));
        break;
    case C_FILE:  ShowFile(); break;
    case C_PASTE: Paste(); break;
    case C_IDROP: s_imp.state = 0; break;
    case C_IPLAY:
        if (s_imp.state == 1 && Sure(hit, LoseRun()))
            PlayIt(&s_imp.m);
        break;
    case C_IKEEP:
        if (s_imp.state == 1 || s_imp.state == 2) {
            wchar_t n[64];
            const wchar_t *err = NULL;
            if (!UniqueFile(W8(s_imp.m.name), n))
                break;
            if (Wm_Save(&s_imp.m, n, &err)) {
                Toast(0, F(TR(L"Kept as \"%s\". Here it is.", L"Gespeichert als „%s“. Hier ist sie."), n));
                s_imp.state = 0;
                OpenWin(XW_OPEN);
            } else
                Toast(1, err ? err : TR(L"The mission could not be saved.", L"Die Mission konnte nicht gespeichert werden."));
        }
        break;
    case C_IEDIT:
        if ((s_imp.state != 1 && s_imp.state != 2) || !Sure(hit, LoseRun()))
            break;
        if (Map_Find(s_imp.m.map) < 0) {
            Toast(1, s_imp.why);
            break;
        }
        if (!KeepOld())
            break;
        Step(TR(L"Mission opened", L"Mission geöffnet"), 0);
        s_m = s_imp.m;
        NewSession(L"");
        s_savedRev = 0;
        s_imp.state = 0;
        ToMap();
        break;
    }
}

static void OpenWin(int win)
{
    int i;
    s_win = win;
    s_menu = 0;
    s_renFile[0] = 0;
    if (s_tf >= 0)
        s_tf = -1;
    if (win >= XW_NEW && win <= XW_CODE) {
        s_view = XV_PAGE;
        s_play = 0;
        DraftLook();
    }
    if (win == XW_NEW) {
        int ids[64], n = MapList(ids);
        if (s_have && Map_Find(s_m.map) >= 0)
            s_new.map = Map_Find(s_m.map);
        if (!Map_Get(s_new.map) && n)
            s_new.map = ids[0];
        for (i = 0; i < n && ids[i] != s_new.map; i++)
            ;
        i /= s_vw >= 1700 ? 3 : 2;
        s_new.top = i < NP_ROWS ? 0 : i - NP_ROWS / 2;
    } else if (win == XW_OPEN) {
        ListFiles();
        s_openTop = 0;
    } else if (win == XW_SHARE) {
        if (s_have)
            AskWm();
        XShareMake();
    }
}

static void Cmd(int hit, int x, int y)
{
    int c = hit >> 16, a = hit & 0xFFFF, i;
    WmGroup *g = s_sel == SL_GROUP ? Gr(s_selId) : NULL;
    WmPoint *p = s_sel == SL_POINT ? Pt(s_selId) : NULL;
    WmTrigger *t;
    if (c >= C_WX && c < C_BACK) {
        WindowCmd(hit, c, a);
        return;
    }
    if (s_view == XV_TEST) {
        if (c == C_BACK)
            LoadMap(0, 0);
        else if (c == C_AGAIN)
            TestNow(0, s_testSec);
        return;
    }
    if (c == C_TXT) {
        TypeStart(a);
        return;
    }
    if (c == C_SCROLL) {
        DragStart(DM_SCROLL, 0, a, x, y);
        ScrollTo(a, y);
        return;
    }
    if (s_view == XV_PAGE && Front_HeadPress(hit))
        return;
    if (s_view != XV_MAP || s_win || !s_have)
        return;
    if (c != C_MENU && c != C_MI)
        s_menu = 0;
    if (g && ((c >= C_UMIN && c <= C_DUP) || c == C_SIDE)) {
        GroupCmd(g, c, a);
        return;
    }
    switch (c) {
    case C_NAME:   XSelect(SL_MISSION, 0); break;
    case C_STATUS:
        RunCheck();
        if (s_nErr + WmExtra())
            s_tab = TB_CHECK;
        else if (Dirty() || !s_file[0])
            XSave();
        else
            s_tab = TB_CHECK;
        break;
    case C_MENU:   s_menu = !a && !s_menu; break;
    case C_MI:     MenuCmd(hit, a); break;
    case C_SHARE:  OpenWin(XW_SHARE); break;
    case C_UNDO:   DoUndo(0, 0); break;
    case C_REDO:   DoRedo(); break;
    case C_STEP: case C_NEXT: StepCmd(a); break;
    case C_TEST:   TestNow(hit, 0); break;
    case C_TESTAT: TestNow(hit, s_time < 1.0f ? 0 : s_m.mode == WM_SURVIVAL ? 1000 * WaveAt(s_time) : (int)s_time); break;
    case C_SIDETAB:
        if (a < WS_COUNT)
            ShowSide(a, 0);
        break;
    case C_TILE:
        if (a >= NPRE)
            break;
        if (s_tool == SideTool(s_side) && s_lastPre[s_side] == a)
            s_tool = TL_SEL;             /* once more: done */
        else {
            s_lastPre[s_side] = a;
            s_tool = SideTool(s_side);
        }
        break;
    case C_BLOCK:
        if (a >= BL_COUNT)
            break;
        i = BlockOn(a);
        s_tool = TL_SEL;
        s_blkStep = 0;
        if (i)
            break;
        if (a == BL_MSG)
            NewMessage();
        else if (a == BL_ZONE)
            s_tool = TL_ZONE;
        else if (a == BL_WAVE)
            s_tool = TL_WAVE;
        else if (a == BL_DROP) {
            s_tool = TL_DROP;
            s_dropKind = WP_DROPZONE;
        } else {
            s_tool = TL_BLOCK;
            s_block = a;
        }
        break;
    case C_TAB:
        if (a < TB_COUNT)
            s_tab = a;
        s_play = 0;
        break;
    case C_NEEDLE:
        DragStart(DM_NEEDLE, 0, 0, x, y);
        Needle(x);
        break;
    case C_PLAY:
        s_play = !s_play;
        s_playTick = GetTickCount();
        if (s_play && s_time >= s_tT - 1)
            s_time = 0;
        break;
    case C_PANE:
        s_pane = a <= PN_ACT && CardTrig() ? a : PN_MAIN;
        s_cardY = 0;
        break;
    case C_WHEN:
        if (CardTrig())
            XCond(a == 1 ? WC_START : 98);
        break;
    case C_DEL:   XDelete(); break;
    case C_CARDX: XSelect(SL_NONE, 0); break;
    case C_MORE:  s_more = !s_more; break;
    case C_TRIG:  XSelect(SL_TRIG, a); break;
    case C_COND:
        XCond(a);
        s_pane = PN_MAIN;
        s_cardY = 0;
        break;
    case C_REF:   SlotStep(a >> 1, a & 1 ? 1 : -1); break;
    case C_N:     NumStep(a >> 1, a & 1 ? 1 : -1); break;
    case C_PICK:
        if (s_tool == TL_PICK && s_pickSlot == a)
            s_tool = TL_SEL;
        else
            PickNext(a);
        break;
    case C_NSET: {
        int *v = SlotNum(a >> 4), k = (a >> 4) % 20;
        t = SlotTrig(a >> 4);
        if (!v || k < 6 || *v == (a & 15) || (a & 15) >= (t->act[(k - 6) / 4].kind == WT_STRIKE ? 3 : WO_COUNT))
            break;
        Step(TR(L"Choice", L"Auswahl"), 0);
        *v = a & 15;
        if (t->act[(k - 6) / 4].kind == WT_ORDER && (*v == WO_HUNT || *v == WO_FOLLOW))
            t->act[(k - 6) / 4].ref2 = 0;
        else if (t->act[(k - 6) / 4].kind == WT_ORDER && *v != WO_HOLD && !t->act[(k - 6) / 4].ref2)
            PickNext((a >> 4) - 1);
        break;
    }
    case C_REP:
        if ((t = CardTrig()) != NULL) {
            Step(TR(L"Repeat", L"Wiederholen"), 0);
            t->repeat = !t->repeat;
            if (t->repeat && t->cond == WC_START && t->n < 5)
                t->n = 60;
        }
        break;
    case C_ACTADD:
        XAddAct(CardTrig(), a);
        s_pane = PN_MAIN;
        break;
    case C_ACTDEL:
        if ((t = CardTrig()) != NULL && a < t->nact) {
            Step(TR(L"Action removed", L"Aktion entfernt"), 0);
            TakeAct(t, a);
        }
        break;
    case C_ZR:
        if (p) {
            i = TabStep(k_rad, N(k_rad), (int)(p->r + 0.5f), a ? 1 : -1);
            Step(TR(L"Size", L"Größe"), H(C_ZR, 0));
            p->r = (float)i;
        }
        break;
    case C_ZUSE:
        if (p)
            ZoneFor(p->id, a);
        break;
    case C_ZTIME:
        if (p && ZoneUse(p->id, 0)) {
            Step(TR(L"Time", L"Zeit"), H(C_ZTIME, 0));
            t = EndTrig(WT_WIN, -1, -1);
            t->n = TimeStep(t->n, a ? 1 : -1);
        }
        break;
    case C_TIME:
        if ((t = Tr(a)) != NULL && TrTime(t) >= 0) {
            DragStart(DM_TIME, SL_TRIG, a, x, y);
            s_drag.t = TrTime(t);
        }
        break;
    case C_WAVE:   XSelect(SL_MISSION, 0); break;
    case C_BAR:
        if (Gr(a) && Gr(a)->atStart)
            DragStart(DM_TIME, SL_GROUP, a, x, y);
        break;
    case C_EV: {
        const WmGroup *sg = (t = Tr(a)) != NULL ? TrGroup(t) : NULL;
        if (sg && SpawnTrig(sg->id) == t && t->nact <= 1 + (ActOf(t, WT_MESSAGE) >= 0))
            XSelect(SL_GROUP, sg->id);
        else if (t)
            XSelect(SL_TRIG, a);
        break;
    }
    case C_EVNEW:
        if (TrigsFull()) {
            Toast(1, TrigsFull());
            break;
        }
        Step(TR(L"New event", L"Neues Ereignis"), 0);
        t = NewTrig(WC_GROUP_DEAD, 0, 0);
        SetSomething(t, 0);
        XSelect(SL_TRIG, t->id);
        s_tab = TB_WHEN;
        break;
    case C_WINK:  SetWin(a, 0); break;
    case C_LOSEK: SetLose(a); break;
    case C_TEAM:  SetTeam(a, 0); break;
    case C_DIFF:
        if (a < 3 && s_m.difficulty != a) {
            Step(TR(L"Difficulty", L"Schwierigkeit"), 0);
            s_m.difficulty = a;
        }
        break;
    case C_MVAL: MissionValue(a >> 1, a & 1 ? 1 : -1); break;
    case C_MTOG:
        if (a >= MT_COUNT)
            break;
        Step(TR(L"Mission", L"Mission"), 0);
        if (a == MT_TA)
            s_m.allTa = !s_m.allTa;
        else if (a == MT_UNITS)
            s_m.allUnits = !s_m.allUnits;
        else
            s_m.extras ^= a == MT_PREVIEW ? WX_PREVIEW : WX_BOSS;
        break;
    case C_KIND:
        if (a < 5)
            SetKinds(!(s_m.kinds & k_kind[a].bit), k_kind[a].bit);
        break;
    case C_PROB: ToProblem(a); break;
    }
}

/* what the menu calls */
static void Valid(void)                  /* after every change */
{
    if ((s_sel == SL_GROUP && !Gr(s_selId)) || (s_sel == SL_POINT && !Pt(s_selId)) || (s_sel == SL_TRIG && !Tr(s_selId)))
        XSelect(SL_NONE, 0);
    if (s_pane && !CardTrig())
        s_pane = PN_MAIN;
    if (s_tool == TL_PICK) {
        int type, opt;
        if (!SlotVar(s_pickSlot, &type, &opt))
            s_tool = TL_SEL;
    }
    if (s_tool == TL_WAVE && s_m.mode != WM_SURVIVAL)
        s_tool = TL_SEL;
}

static int XPress(int hit, int right, int x, int y)
{
    int d = 0;
    if (s_tf >= 0 && hit != H(C_TXT, s_tf))
        TypeEnd(1);
    if (s_xArm && hit != s_xArm)
        s_xArm = 0;
    if (s_renFile[0] && s_tf != TF_FILE)
        s_renFile[0] = 0;
    if (right) {
        s_menu = 0;
        if (hit || s_win || s_view != XV_MAP)
            return 0;
        s_blkStep = 0;
        if (s_tool != TL_SEL)
            s_tool = TL_SEL;
        else
            XSelect(SL_NONE, 0);
        return 0;
    }
    if (hit < 0 || (hit && hit == H(C_TXT, s_tf) && s_tf >= 0))
        return 0;
    Before();
    s_drag.mode = DM_NONE;
    if (hit)
        Cmd(hit, x, y);
    else if (s_view == XV_MAP && !s_win && s_have) {
        s_menu = 0;
        Sense();
        if (s_g.mapOk)
            d = WorldPress(x, y);
    }
    if (hit != H(C_UNDO, 0) && hit != H(C_REDO, 0))
        After();
    Valid();
    return d || s_drag.mode != DM_NONE;
}

static void XHover(int hit, int x, int y)
{
    s_mineTick = GetTickCount();
    s_hot = hit;
    s_mx = x;
    s_my = y;
}

static void XWheel(int hit, int notches)
{
    float x = s_mx / s_u, y = s_my / s_u;
    (void)hit;
    if (s_view == XV_PAGE) {
        if (s_win == XW_NEW)
            s_new.top -= notches;
        else if (s_win == XW_OPEN)
            s_openTop -= notches * 2;
    } else if (s_win || s_menu || s_view != XV_MAP)
        return;
    else if (y > BpY() && s_tab == TB_WHEN)
        s_evTop -= notches;
    else if (y > BpY() && s_tab == TB_CHECK)
        s_prTop -= notches;
    else if (y < BpY() && x > s_vw - 16 - RP_W)
        s_cardY -= notches * 70.0f;
    if (s_new.top < 0)
        s_new.top = 0;
    if (s_openTop < 0)
        s_openTop = 0;
    if (s_evTop < 0)
        s_evTop = 0;
    if (s_prTop < 0)
        s_prTop = 0;
}

static int XState(void)
{
    if (s_tf >= 0)
        return WSS_TYPING | WSS_ESC;
    return s_view != XV_TEST && (s_win || s_menu || s_tool != TL_SEL || s_sel != SL_NONE) ? WSS_ESC : 0;
}

static void XKey(int k, wchar_t ch)
{
    wchar_t *c, *p;
    int n;
    if (s_tf >= 0) {
        switch (k) {
        case WSK_ESC:   TypeEnd(0); break;
        case WSK_ENTER: TypeEnd(1); break;
        case WSK_BACK:
            if ((n = lstrlenW(s_tb)) > 0)
                s_tb[n - 1] = 0;
            break;
        case WSK_CHAR:  TypeAdd(ch); break;
        case WSK_PASTE:
            if ((c = Clip_Get()) != NULL) {
                for (p = c; *p; p++)
                    if (*p != L'\r')
                        TypeAdd(*p);
                free(c);
            }
            break;
        }
        return;
    }
    if (k == WSK_ESC) {
        if (s_menu)
            s_menu = 0;
        else if (s_win)
            WindowCmd(H(C_WX, 0), C_WX, 0);
        else if (s_tool != TL_SEL) {
            s_tool = TL_SEL;
            s_blkStep = 0;
        } else if (s_pane || s_unit) {
            s_pane = PN_MAIN;
            s_unit = 0;
        }
        else
            XSelect(SL_NONE, 0);
        return;
    }
    if (k == WSK_PASTE && s_view == XV_PAGE && s_win == XW_CODE) {
        Paste();
        return;
    }
    if (s_view != XV_MAP || s_win || !s_have || s_drag.mode)
        return;
    if (k == WSK_DEL) {
        Before();
        XDelete();
        After();
    } else if (k == WSK_UNDO)
        DoUndo(0, 0);
    else if (k == WSK_SAVE)
        XSave();
    Valid();
}

static const UiWs k_ws = { XBuild, XPress, XDrag, XHover, XWheel, XState, XKey };
static const UiWs *Ws(void) { return &k_ws; }

static void MetaFrame(void)
{
    static WmMission m;
    const wchar_t *err = NULL;
    int i, rows = PageRows();
    for (i = s_openTop; i < s_nfiles && i < s_openTop + rows; i++) {
        int f = s_fileOrder[i];
        if (f >= s_nfiles || (s_meta[f].state && !lstrcmpW(s_meta[f].file, s_files[f])))
            continue;
        memset(&s_meta[f], 0, sizeof(s_meta[f]));
        lstrcpynW(s_meta[f].file, s_files[f], 64);
        memset(&m, 0, sizeof(m));
        s_meta[f].state = Wm_Load(&m, s_files[f], &err) ? 1 : 2;
        lstrcpynA(s_meta[f].map, m.map, sizeof(s_meta[f].map));
        s_meta[f].surv = m.mode == WM_SURVIVAL;
        return;
    }
}

static void PreviewFrame(void)
{
    static int s_rev0 = -1;
    static float s_time0;
    DWORD now = GetTickCount();
    if (s_play) {
        s_time += (now - s_playTick) * 0.001f * s_tT / 30.0f;
        if (s_time >= s_tT) {
            s_time = (float)s_tT;
            s_play = 0;
        }
    }
    s_playTick = now;
    if (s_rev0 == s_rev && s_time0 == s_time && !s_drag.mode)
        return;
    s_rev0 = s_drag.mode ? -1 : s_rev;
    s_time0 = s_time;
    Ghosts();
}

/* every frame, from Editor_Frame */
static void XFrame(void)
{
    static int s_tried;
    static DWORD s_triedFor;
    int on = s_mine = s_mine && Menu_WsIsOpen();
    if (on && ((s_view == XV_MAP && !OnEditMap()) || (s_view == XV_TEST && !(s_g.playing && s_test)) || (s_view == XV_PAGE && s_g.playing && GetTickCount() - s_mineTick < 1000))) {
        if (s_tf >= 0)
            TypeEnd(1);
        Menu_WsClose();
        on = 0;
        if (s_view == XV_MAP && s_have && s_g.custom && !s_g.playing && s_g.map[0] && World_Ready() && strcmp(s_g.map, s_m.map)) {
            Menu_Open(PG_EDITOR);
            Toast(1, TR(L"This mission takes place on another map. \"Edit the map\" loads it.", L"Diese Mission spielt auf einer anderen Karte. „Auf der Karte bauen“ lädt sie."));
        }
    }
    if (!(s_g.playing && s_test == 2) || s_triedFor != s_testTick) {
        s_tried = 0;
        s_triedFor = s_testTick;
    }
    else if (!on && !s_tried) {
        s_tried = 1;
        XShow(XV_TEST, XW_NONE);
    }
    if (s_goCoop) {
        if (Menu_Where() == MW_MAIN && !s_g.map[0]) {
            s_goCoop = 0;
            Front_Duo();
        } else if (GetTickCount() - s_goCoop > 60000)
            s_goCoop = 0;
    }
    if (on) {
        AskAll();
        if (s_view == XV_MAP) {
            if (!s_win) {
                AskWm();
                Valid();
            }
            PreviewFrame();
        } else if (s_view == XV_PAGE && s_win == XW_OPEN)
            MetaFrame();
    }
    if (OnEditMap())
        DraftFrame();
}

static int XFromMenu(int win)
{
    if (s_have && OnEditMap()) {
        if (!XShow(XV_MAP, XW_NONE))
            return 0;
        if (win)
            OpenWin(win);
        return 1;
    }
    if (!win || !XShow(XV_PAGE, win))
        return 0;
    OpenWin(win);
    return 1;
}

/* the tab "Missionseditor" of the full screen pages */
void Editor_OpenTab(void)
{
    if (!XFromMenu(s_have && OnEditMap() ? XW_NONE : XW_NEW))
        Menu_Open(PG_EDITOR);
}
