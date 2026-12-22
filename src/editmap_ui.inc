/* part of editor.c: drawing */
#define LP_X  16.0f
#define LP_W  312.0f
#define LP_Y  80.0f
#define LP_H  690.0f
#define RP_W  392.0f
#define BP_X  344.0f                     /* bottom plate */
#define BP_H  282.0f
#define BP_B  14.0f                      /* free below it */
#define K_GROUND 0xB2000000              /* tile */
#define K_TEDGE  0xFF4C4A4D
#define K_SUB    0xFFB9B5B0
#define PLATE_ITEMS 480

static WsFrame *s_w;
static float BpY(void) { return s_vh - BP_B - BP_H; }

enum { SC_CARD, SC_EV, SC_PROB, SC_MAPS, SC_FILES, SC_COUNT };
static struct { float y, h; int rows, n, top; } s_sc[SC_COUNT];

/* parts */
static void Glyph_(int icon, int size, float x, float y, DWORD col)
{
    WsItem *i = Wk_It(WI_ICON, x, y, 0, 0, col, 0);
    i->icon = (BYTE)icon;
    i->style = (BYTE)size;
}

static float Ibtn(float x, float y, float w, float h, int kind, int icon, const wchar_t *t, int hit)
{
    int f = h >= 38 ? WF_TXT : WF_KEY;
    float tw = Ui_TextW(f, t), iw = 24, need = tw + iw + 34;
    DWORD c = kind == WB_NA ? 0xFF77746F : WK_WHITE;
    if (w <= 0)
        w = (float)(int)(need + 0.99f);
    Wk_Button(x, y, w, h, kind, NULL, L"", hit);
    if (tw > w - iw - 20)
        tw = w - iw - 20;
    x += (w - tw - iw) / 2;
    Glyph_(icon, WZ_MARK, x + 7, y + h / 2, c);
    Wk_Text(f, -1, x + iw, y + h / 2, tw + 1, c, t);
    return w;
}

/* tile that can be chosen: ground, edge, hit */
static void Tile(float x, float y, float w, float h, int on, int hit)
{
    float g = Wk_Glow(hit);
    if (on)
        Wk_Grad(x, y, w, h, WG_RUST_HOT, 1);
    else {
        Wk_Fill(x, y, w, h, K_GROUND);
        if (g > 0)
            Wk_Grad(x, y, w, h, WG_STILL_HOT, g);
    }
    Wk_Box(x, y, w, h, on ? 0xFFE6E2DC : g > 0.4f ? 0xFFC8C4BE : K_TEDGE);
    Wk_Hit(x, y, w, h, hit);
}

/* a word that does something: rust, white under the mouse */
static float Link_(int font, int align, float x, float y, float w, const wchar_t *t, int hit)
{
    float tw = Ui_TextW(font, t), at = align > 0 ? x + w - tw : x;
    Wk_Text(font, -1, at, y, 0, Wk_Hot(hit) ? WK_WHITE : WK_RUST, t);
    Wk_Hit(at - 7, y - 15, tw + 14, 30, hit);
    return tw;
}

static int ParaEnd(int font, float x, float y, float w, float lh, int maxLines, DWORD col, const wchar_t *s, float *endX)
{
    wchar_t b[220], one[2] = { 0, 0 };
    int n = 0;
    *endX = x;
    while (*s && n < maxLines) {
        int k = 0, cut = 0;
        float cw = 0;
        while (s[k] && k < 218) {
            one[0] = s[k];
            cw += Ui_TextW(font, one);
            if (cw > w && k)
                break;
            if (s[k] == L' ')
                cut = k + 1;
            k++;
        }
        if (s[k] && cut)
            k = cut;
        lstrcpynW(b, s, k + 1);
        if (col)
            Wk_Text(font, -1, x, y + n * lh, 0, col, b);
        *endX = x + Ui_TextW(font, b);
        s += k;
        n++;
    }
    return n;
}

/* field with room for several lines; a click types into it */
static void Area(float x, float y, float w, float h, int tf, const wchar_t *text, const wchar_t *ghost)
{
    int typing = s_tf == tf, hit = H(C_TXT, tf), lines = (int)((h - 12) / 22), n;
    const wchar_t *t = typing ? s_tb : text;
    float ex = 0;
    Wk_Fill(x, y, w, h, 0xFF000000);
    Wk_Box(x, y, w, h, typing ? WK_RUST : Wk_Hot(hit) ? WK_WHITE : 0xFFA9A6A1);
    Wk_Hit(x, y, w, h, hit);
    while (typing && *t && ParaEnd(WF_KEY, 0, 0, w - 26, 22, 99, 0, t, &ex) > lines)
        t++;
    n = t[0] ? ParaEnd(WF_KEY, x + 12, y + 18, w - 26, 22, lines, WK_WHITE, t, &ex) : 0;
    if (!t[0] && !typing)
        Wk_Para(WF_KEY, x + 12, y + 18, w - 26, 22, lines, WK_SOFT, ghost);
    if (typing && (int)(s_w->now * 2) % 2 == 0)
        Wk_Fill((n ? ex : x + 12) + 1, y + 7 + (n > 1 ? n - 1 : 0) * 22.0f, 2, 22, WK_RUST);
}

static void TextField(float x, float y, float w, float h, int tf, const wchar_t *text, const wchar_t *ghost)
{
    Wk_Field(x, y, w, h, s_tf == tf ? s_tb : text, ghost, s_tf == tf, H(C_TXT, tf));
}

static void ScrollBar(int list, float x, float y, float h, int n, int rows)
{
    s_sc[list].y = y;
    s_sc[list].h = h;
    s_sc[list].n = n;
    s_sc[list].rows = rows;
    if (n > rows)
        Wk_Scroll(x, y, 8, h, (float)s_sc[list].top / (n - rows), (float)rows / n, H(C_SCROLL, list));
}

static void Long(int f, float x, float y, float w, DWORD col, const wchar_t *s)
{
    wchar_t b[104];
    while (*s && w > 20) {
        int n = lstrlenW(s);
        float tw;
        if (n > 100)
            for (n = 100; n > 60 && s[n - 1] != L' '; n--)
                ;
        lstrcpynW(b, s, n + 1);
        tw = Ui_TextW(f, b);
        Wk_Text(f, -1, x, y, w, col, b);
        x += tw;
        w -= tw;
        s += n;
    }
}

/* a picture that stays inside w x h */
static void PicIn(const char *pic, float cx, float cy, float w, float h, DWORD col)
{
    int pw, ph;
    Art_Size(Art_Skin(pic), &pw, &ph);
    if (pw > 0 && ph > 0 && h * pw / ph > w)
        h = w * ph / pw;
    Wk_Icon(pic, cx, cy, h, col);
}

/* the name of a unit in a narrow row */
static void UnitLine(float x, float y, float w, const wchar_t *s)
{
    wchar_t b[80];
    int f = WF_KEY, i;
    lstrcpynW(b, s, 80);
    if (Ui_TextW(f, b) > w)
        for (i = 1; b[i]; i++)
            if (b[i] == L'(' && b[i - 1] == L' ') {
                b[i - 1] = 0;
                break;
            }
    if (Ui_TextW(f, b) > w)
        f = WF_SMALL;
    if (Ui_TextW(f, b) > w)
        f = WF_CHIP;
    Wk_Text(f, -1, x, y, w, WK_WHITE, b);
}

/* - number + ; w = width of the number */
static void Pm(float x, float y, float w, int down, int up, const wchar_t *val)
{
    int i;
    Wk_Fill(x, y, 64 + w, 32, K_GROUND);
    for (i = 0; i < 2; i++) {
        float bx = x + i * (32 + w);
        int hit = i ? up : down;
        float g = Wk_Glow(hit);
        if (g > 0)
            Wk_Grad(bx, y, 32, 32, WG_RUST_HOT, g);
        Wk_Fill(bx + 11, y + 15, 10, 2, g > 0.4f ? WK_WHITE : WK_RUST);
        if (i)
            Wk_Fill(bx + 15, y + 11, 2, 10, g > 0.4f ? WK_WHITE : WK_RUST);
        Wk_Hit(bx, y, 32, 32, hit);
    }
    Wk_Fill(x + 32, y, 1, 32, K_TEDGE);
    Wk_Fill(x + 32 + w, y, 1, 32, K_TEDGE);
    Wk_Box(x, y, 64 + w, 32, 0xFF6D6B69);
    Wk_Text(WF_TXT, 0, x + 34, y + 16, w - 4, WK_WHITE, val);
}

static float Badge(float x, float y, int n, DWORD col)
{
    const wchar_t *t = F(L"%d", n);
    float w = Ui_TextW(WF_CHIP, t) + 14;
    if (w < 22)
        w = 22;
    Wk_Fill(x, y - 10, w, 20, col);
    Wk_Text(WF_CHIP, 0, x, y, w, 0xFF000000, t);
    return w;
}

/* symbols on the map */
typedef struct Lbl { float x, y, w; const wchar_t *t, *sub; } Lbl;
static struct { float x0, x1, y0, y1; } s_box[2 * MAXSYM];
static int s_nbox;

static int LabelFits(float x, float y, float w)
{
    int k;
    for (k = 0; k < s_nbox; k++)
        if (x < s_box[k].x1 && x + w > s_box[k].x0 && y < s_box[k].y1 && y + 26 > s_box[k].y0)
            return 0;
    if (s_nbox < N(s_box)) {
        s_box[s_nbox].x0 = x;
        s_box[s_nbox].x1 = x + w;
        s_box[s_nbox].y0 = y;
        s_box[s_nbox++].y1 = y + 26;
    }
    return 1;
}

/* x, y = middle in units; a = 0..1 how solid */
static void SymBox(float x, float y, DWORD col, const char *pic, int sel, float a)
{
    float l = (float)(int)(x - SYM_W / 2), t = (float)(int)(y - SYM_H / 2);
    Wk_Fade(a);
    Wk_Fill(l, t, SYM_W, SYM_H, 0xCC000000);
    if (sel) {
        Wk_Box(l - 3, t - 3, SYM_W + 6, SYM_H + 6, WK_WHITE);
        Wk_Box(l - 2, t - 2, SYM_W + 4, SYM_H + 4, WK_WHITE);
        Wk_Box(l - 1, t - 1, SYM_W + 2, SYM_H + 2, WK_WHITE);
    }
    Wk_Box(l, t, SYM_W, SYM_H, col);
    Wk_Box(l + 1, t + 1, SYM_W - 2, SYM_H - 2, col);
    Wk_Icon(pic, x, y, 23, WK_WHITE);
    Wk_Fade(1);
}

static float s_rightH;
static void SymLabel(float x, float y, const wchar_t *t, const wchar_t *sub, int force)
{
    float tw = Ui_TextW(WF_KEY, t), sw = sub[0] ? Ui_TextW(WF_CHIP, sub) + 6 : 0, w, l;
    if (tw > 260)
        tw = 260;
    w = tw + sw + 16;
    l = (float)(int)(x - w / 2);
    y = (float)(int)(y + SYM_H / 2 + 5);
    if (l < LP_X + LP_W + 6 && y < LP_Y + LP_H)
        l = LP_X + LP_W + 6;
    if (l + w > s_vw - 16 - RP_W - 6 && y < LP_Y + s_rightH)
        l = (float)(int)(s_vw - 16 - RP_W - 6 - w);
    if (!t[0] || (!LabelFits(l, y, w) && !force))
        return;
    Wk_Fill(l, y, w, 26, 0xDD000000);
    Wk_Text(WF_KEY, -1, l + 8, y + 13, tw + 1, WK_WHITE, t);
    if (sub[0])
        Wk_Text(WF_CHIP, -1, l + 8 + tw + 6, y + 13, 0, K_SUB, sub);
}

static void SymNames(const Sym *s, const wchar_t **t, const wchar_t **sub, const char **pic)
{
    const WmGroup *g;
    const WmPoint *p;
    const WmTrigger *tr;
    *t = *sub = L"";
    *pic = "OrderPalette_Move";
    if (s->kind == SL_GROUP && (g = Gr(s->id)) != NULL) {
        *t = Name(g->name);
        *sub = GroupSub(g);
        *pic = GroupPic(g);
    } else if (s->kind == SL_TRIG && (tr = Tr(s->id)) != NULL) {
        int i = (int)(tr - s_m.trig);
        TrIcon(tr, t);
        *sub = s_et[i] < 0 ? L"" : F(s_es[i] ? TR(L"at %s", L"bei %s") : TR(L"around %s", L"etwa bei %s"), Clock((int)s_et[i]));
        *pic = TrPic(tr);
    } else if (s->kind == SL_POINT && (p = Pt(s->id)) != NULL) {
        *t = Name(p->name);
        *sub = p->kind == WP_ZONE ? ZoneSub(p) : L"";
        *pic = PtPic(p->kind);
    }
}

static int s_nbar;
static int s_symN;

static int Below(float x, float y)
{
    return y < 64 || y > BpY() - 4 || (x < LP_X + LP_W + 6 && y < LP_Y + LP_H + 4) || (x < 330 && y > s_vh - 268) ||
           (x > s_vw - 16 - RP_W - 4 && y < LP_Y + s_rightH + 4);
}

static void Symbols(void)
{
    static Sym s[MAXSYM], gh[WM_MAXGROUPS];
    int n = Syms(s), ng = GhostSyms(gh), i, pass, hover = -1, hg = -1, most = WS_MAXITEMS - PLATE_ITEMS - (s_tab == TB_PLAN ? 3 * s_nbar : 0);
    s_nbox = 0;
    if (s_mx >= 0 && !s_hot && !s_win && !s_menu) {
        hg = SymNear(gh, ng, s_mx, s_my);
        hover = hg < 0 ? SymNear(s, n, s_mx, s_my) : -1;
    }
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < n + ng; i++) {
            const Sym *y = i < n ? &s[i] : &gh[i - n];
            const Ghost *h = y->kind == SL_GROUP && i < n ? GhostOf(y->id) : NULL;
            int sel = y->kind == s_sel && y->id == s_selId && !(h && h->state == GH_AWAY);
            const wchar_t *t, *sub;
            const char *pic;
            float x = y->x / s_u, yy = y->y / s_u;
            if (sel != pass || s_w->n > most - 12 || Below(x, yy))
                continue;
            SymNames(y, &t, &sub, &pic);
            SymBox(x, yy, y->col, pic, sel, h && h->state == GH_AWAY ? 0.5f : h && h->state == GH_LATER ? 0.62f : 1.0f);
        }
    for (pass = 0; pass < 5; pass++)
        for (i = 0; i < n + ng; i++) {
            const Sym *y = i < n ? &s[i] : &gh[i - n];
            const Ghost *h = y->kind == SL_GROUP ? GhostOf(y->id) : NULL;
            int away = i < n && h && h->state == GH_AWAY, sel = y->kind == s_sel && y->id == s_selId && !away, over = i < n ? i == hover : i - n == hg;
            const WmPoint *p = y->kind == SL_POINT ? Pt(y->id) : NULL;
            const wchar_t *t, *sub;
            const char *pic;
            if ((sel ? 0 : over ? 1 : i >= n ? 2 : p && p->kind == WP_ZONE ? 3 : 4) != pass || s_w->n > most || Below(y->x / s_u, y->y / s_u))
                continue;
            if (away && !over)
                continue;
            SymNames(y, &t, &sub, &pic);
            if (i >= n)
                sub = F(h && h->sure ? TR(L"at %s", L"bei %s") : TR(L"at about %s", L"etwa bei %s"), Clock((int)s_time));
            SymLabel(y->x / s_u, y->y / s_u, t, sub, sel || over);
        }
    s_symN = s_w->n;
}

static int EdgeNear(int x, int y)
{
    UiMark m;
    int i, k, best = 0;
    float bd = 9.0f * s_u;
    for (i = 0; i < s_m.npts; i++) {
        if (s_m.pts[i].kind != WP_ZONE || !Ring(&m, i, 0))
            continue;
        for (k = 0; k < m.npts; k++) {
            const float *a = m.pts[k], *b = m.pts[(k + 1) % m.npts];
            float dx = b[0] - a[0], dy = b[1] - a[1], l = dx * dx + dy * dy, f, d;
            if (a[0] != a[0] || b[0] != b[0])
                continue;
            f = l > 0 ? ClampF(((x - a[0]) * dx + (y - a[1]) * dy) / l, 0, 1) : 0;
            d = sqrtf((a[0] + dx * f - x) * (a[0] + dx * f - x) + (a[1] + dy * f - y) * (a[1] + dy * f - y));
            if (d < bd) {
                bd = d;
                best = s_m.pts[i].id;
            }
        }
    }
    return best;
}

static void MouseLabel(const wchar_t *t)
{
    float x = s_mx / s_u + 20, y = s_my / s_u + 14, w = Ui_TextW(WF_KEY, t) + 20;
    if (x + w > s_vw - 8)
        x -= w + 30;
    Wk_Fill(x, y, w, 28, 0xEE000000);
    Wk_Box(x, y, w, 28, WK_LINE);
    Wk_Text(WF_KEY, -1, x + 10, y + 14, 0, WK_WHITE, t);
}

static const char *BlockPic(int b)
{
    static const char *const k[BL_COUNT] = { "InGame_TA_TankKiller", "InGame_TA_AirborneInfantry", "OrderPalette_Waypoint", "InGame_TA_AirStrike",
                                             "OrderPalette_Move", "OrderPalette_Unload", "InGame_Tab_Support", "OrderPalette_AttackGround" };
    return k[b];
}

static void Hand(void)
{
    static WmGroup t;
    float x = s_mx / s_u, y = s_my / s_u;
    int id;
    if (s_mx < 0 || s_hot || s_win || s_menu)
        return;
    if (s_drag.mode == DM_EDGE) {
        const WmPoint *p = Pt(s_drag.id);
        if (p)
            MouseLabel(F(TR(L"%d meters across", L"%d Meter breit"), (int)(p->r * 2 + 0.5f)));
        return;
    }
    if (s_drag.mode)
        return;
    if (s_tool == TL_ENEMY || s_tool == TL_ALLY || s_tool == TL_OWN) {
        t.side = s_tool == TL_ENEMY ? WS_ENEMY : s_tool == TL_ALLY ? WS_ALLY : WS_PLAYER;
        FillPreset(&t, s_lastPre[t.side], 100);
        SymBox(x, y, SideCol(t.side), GroupPic(&t), 0, 0.75f);
    } else if (s_tool == TL_BLOCK)
        SymBox(x, y, SideCol(s_side), BlockPic(s_block), 0, 0.75f);
    else if (s_tool == TL_ZONE)
        SymBox(x, y, COL_ZONE, PtPic(WP_ZONE), 0, 0.75f);
    else if (s_tool == TL_DROP)
        SymBox(x, y, COL_YOU, PtPic(s_dropKind), 0, 0.75f);
    else if (s_tool == TL_WAVE)
        SymBox(x, y, COL_ENEMY, PtPic(WP_SPAWN), 0, 0.75f);
    else if (s_tool == TL_PICK)
        MouseLabel(TR(L"Click the place", L"Stelle anklicken"));
    else if (s_tool == TL_SEL) {
        static Sym s[MAXSYM];
        if (SymNear(s, Syms(s), s_mx, s_my) < 0 && (id = EdgeNear(s_mx, s_my)) != 0)
            MouseLabel(TR(L"Drag: bigger or smaller", L"Ziehen: größer oder kleiner"));
    }
}

/* bar at the top */
static int StepDone(int i)
{
    int k, side = i ? WS_ENEMY : WS_PLAYER;
    if (i == 3)
        return s_tested == s_rev;
    if (i == 2)
        return EndTrig(WT_WIN, -1, -1) != NULL || s_m.mode == WM_SURVIVAL;
    for (k = 0; k < s_m.ngroups; k++)
        if (s_m.groups[k].side == side)
            return 1;
    return i ? s_m.mode == WM_SURVIVAL : 0;
}

static int NextStep(void)
{
    int i;
    for (i = 0; i < 3 && StepDone(i); i++)
        ;
    return i;
}

static const wchar_t *const *StepText(int i)
{
    static Txt2 k[4] = { { L"Your troops", L"Deine Truppe" }, { L"Enemies", L"Gegner" }, { L"Set the goal", L"Ziel festlegen" }, { L"Test", L"Testen" } };
    return k[i];
}

static float s_bRedo, s_menuX;

static float Steps(float x, int draw, int small)
{
    int i, next = NextStep(), f = small ? WF_SMALL : WF_TXT;
    float x0 = x, pad = small ? 9.0f : 16.0f, tick = small ? 18.0f : 24.0f;
    for (i = 0; i < 4; i++) {
        int done = StepDone(i), cur = i == next, hit = H(C_STEP, i);
        const wchar_t *t = done ? StepText(i)[g_de] : F(L"%d %s", i + 1, StepText(i)[g_de]);
        float w = (float)(int)(Ui_TextW(f, t) + 2 * pad + (done ? tick : 0) + 0.99f), g;
        if (draw) {
            g = Wk_Glow(hit);
            if (cur)
                Wk_Grad(x, 12, w, 40, WG_RUST, 1);
            else
                Wk_Fill(x, 12, w, 40, 0xAA000000);
            if (g > 0)
                Wk_Grad(x, 12, w, 40, cur ? WG_RUST_HOT : WG_STILL_HOT, g);
            Wk_Box(x, 12, w, 40, cur || g > 0.4f ? WK_EDGE : K_TEDGE);
            if (done)
                Glyph_(IC_CHECK, WZ_MARK, x + pad + (small ? 5.0f : 7.0f), 32, WK_LIME);
            Wk_Text(f, -1, x + pad + (done ? tick : 0), 32, 0, cur ? WK_WHITE : 0xFFD8D5D0, t);
            Wk_Hit(x, 12, w, 40, hit);
        }
        x += w + (small ? 5.0f : 8.0f);
    }
    return x - x0 - (small ? 5.0f : 8.0f);
}

static void TopBar(void)
{
    int e, small = s_vw < 1800, hit = H(C_NAME, 0);
    float r = s_vw - 20, x, w, sx, sw, end, stw;
    const wchar_t *t, *n = Name(s_m.name);
    Wk_Hit(0, 0, s_vw, 64, WSH_PANEL);
    Wk_Grad(0, 0, s_vw, 64, WG_HEAD, 0.95f);
    Wk_Rule(0, 62, s_vw);
    /* from the right */
    t = TR(L"Test", L"Testen");
    w = (float)(int)(Ui_TextW(WF_TXT, t) + 58);
    r -= w;
    Ibtn(r, 11, w, 42, WB_MAIN, IC_PLAY, t, H(C_TEST, 0));
    t = TR(L"Share", L"Teilen");
    w = (float)(int)(Ui_TextW(WF_TXT, t) + 36);
    r -= w + 8;
    Wk_Button(r, 11, w, 42, WB_STILL, NULL, t, H(C_SHARE, 0));
    t = TR(L"Mission \x2026", L"Mission \x2026");
    w = (float)(int)(Ui_TextW(WF_TXT, t) + 36);
    r -= w + 8;
    s_menuX = r;
    Wk_Button(r, 11, w, 42, s_menu ? WB_ON : WB_STILL, NULL, t, H(C_MENU, 0));
    if (s_redoN || !small) {
        t = small ? TR(L"Redo", L"Vor") : TR(L"Redo", L"Wiederholen");
        w = (float)(int)(Ui_TextW(WF_TXT, t) + 30);
        r -= w + 8;
        Wk_Button(r, 11, w, 42, s_redoN ? WB_STILL : WB_NA, NULL, t, H(C_REDO, 0));
    }
    t = small ? TR(L"Undo", L"Zurück") : TR(L"Undo", L"Rückgängig");
    w = (float)(int)(Ui_TextW(WF_TXT, t) + 58);
    if (w > 230)
        w = 230;
    r -= w + 8;
    Ibtn(r, 11, w, 42, s_undoN ? WB_STILL : WB_NA, IC_UNDO, t, H(C_UNDO, 0));
    sw = Steps(0, 0, small);
    sx = small ? r - 14 - sw : 640;
    if (sx + sw > r - 14)
        sx = r - 14 - sw;
    Steps(sx, 1, small);
    end = sx - 14;
    RunCheck();
    e = s_nErr + WmExtra();
    t = e ? F(e == 1 ? TR(L"%d thing missing", L"%d Sache fehlt noch") : TR(L"%d things missing", L"%d Sachen fehlen noch"), e)
          : Dirty() || !s_file[0] ? small ? TR(L"not saved", L"ungespeichert") : TR(L"playable, not saved", L"spielbar, ungespeichert")
                                  : small ? TR(L"saved", L"gespeichert") : TR(L"playable, saved", L"spielbar, gespeichert");
    stw = Ui_TextW(WF_KEY, t);
    x = small ? 20.0f : 40.0f;
    w = Ui_TextW(WF_SUB, n);
    if (w > end - x - stw - 46)
        w = end - x - stw - 46;
    if (w < 60)
        w = 60;
    if (Wk_Hot(hit) || s_sel == SL_MISSION)
        Wk_Fill(x - 8, 12, w + 16, 40, 0x50823A20);
    Wk_Text(WF_SUB, -1, x, 32, w + 1, WK_WHITE, n);
    Wk_Hit(x - 8, 8, w + 16, 48, hit);
    x += w + 22;
    if (Wk_Hot(H(C_STATUS, 0)))
        Wk_Fill(x - 8, 12, stw + 38, 40, 0x50823A20);
    Glyph_(e ? IC_INFO : IC_CHECK, WZ_MARK, x + 6, 32, e ? WK_RED : Dirty() || !s_file[0] ? WK_GOLD : WK_LIME);
    Wk_Text(WF_KEY, -1, x + 22, 33, end - x - 22 > 0 ? end - x - 22 : 1, e ? WK_RED : Dirty() || !s_file[0] ? WK_GOLD : WK_LIME, t);
    Wk_Hit(x - 8, 8, stw + 38, 48, H(C_STATUS, 0));
}

static const struct { const char *pic; Txt2 t, d; } k_mi[MI_COUNT] = {
    { "OrderPalette_Repair", { L"New mission", L"Neue Mission" }, { L"choose map and type", L"Karte und Thema wählen" } },
    { "OrderPalette_Unload", { L"Open", L"Öffnen" }, { L"your missions and examples", L"deine Missionen und Beispiele" } },
    { NULL, { L"Save", L"Speichern" }, { L"faster with Ctrl+S", L"schneller mit Strg+S" } },
    { "InGame_Tab_Precision", { L"Mission settings", L"Einstellungen der Mission" }, { L"name, side, points, difficulty", L"Name, Seite, Punkte, Schwierigkeit" } },
    { "OrderPalette_Follow", { L"Play with a friend", L"Zu zweit spielen" }, { L"opens the lobby with this mission", L"öffnet die Lobby mit dieser Mission" } },
    { "OrderPalette_MoveBackwards", { L"Leave the editor", L"Editor verlassen" }, { L"back to the main menu", L"zurück ins Hauptmenü" } } };

static void MenuList(void)
{
    float w = 356, x = s_menuX, y = 62;
    int i;
    if (x + w > s_vw - 12)
        x = s_vw - 12 - w;
    Wk_Hit(0, 0, s_vw, s_vh, H(C_MENU, 1));
    Wk_Hit(x, y, w, MI_COUNT * 58.0f + 14, WSH_PANEL);
    Wk_Fill(x, y, w, MI_COUNT * 58.0f + 14, 0xFF08080A);
    Wk_Plate(x, y, w, MI_COUNT * 58.0f + 14, WK_SOLID);
    for (i = 0; i < MI_COUNT; i++) {
        int hit = H(C_MI, i), armed = i == MI_LEAVE && Armed(hit);
        float ry = y + 7 + i * 58.0f, g = Wk_Glow(hit);
        if (armed)
            Wk_Grad(x + 7, ry, w - 14, 56, WG_ARMED, 1);
        else if (g > 0)
            Wk_Grad(x + 7, ry, w - 14, 56, WG_RUST, g);
        if (i)
            Wk_Fill(x + 16, ry - 1, w - 32, 1, 0x1CFFFFFF);
        if (k_mi[i].pic)
            Wk_Icon(k_mi[i].pic, x + 40, ry + 28, 30, WK_WHITE);
        else
            Glyph_(IC_CHECK, WZ_BIG, x + 40, ry + 28, WK_WHITE);
        Wk_Text(WF_TXT, -1, x + 74, ry + 19, w - 90, WK_WHITE, armed ? TR(L"Really leave?", L"Wirklich verlassen?") : k_mi[i].t[g_de]);
        Wk_Text(WF_SMALL, -1, x + 74, ry + 39, w - 90, K_SUB, armed ? TR(L"Click again. Unsaved work is kept.", L"Nochmal klicken. Ungespeichertes wird gesichert.") : k_mi[i].d[g_de]);
        Wk_Hit(x + 7, ry, w - 14, 57, hit);
    }
}

/* left plate */
static const BYTE k_tile[6] = { PR_TANKS, PR_INF, PR_HELI, PR_AA, PR_ART, PR_SUPPLY };
static const struct { Txt2 t, d; } k_bl[BL_COUNT] = {
    { { L"Ambush", L"Hinterhalt" }, { L"waits hidden", L"wartet versteckt" } },
    { { L"Paratroopers", L"Fallschirmjäger" }, { L"land in one place", L"landen an einem Punkt" } },
    { { L"Patrol", L"Patrouille" }, { L"drives back and forth", L"fährt hin und her" } },
    { { L"Air strike", L"Luftangriff" }, { L"hits one place", L"trifft eine Stelle" } },
    { { L"Zone", L"Zone" }, { L"for goals and events", L"für Ziele und Ereignisse" } },
    { { L"Landing zone", L"Landezone" }, { L"your ordered units land here", L"hier landet dein Nachschub" } },
    { { L"Message", L"Nachricht" }, { L"a text for the player", L"ein Text für den Spieler" } },
    { { L"Start of the waves", L"Start der Wellen" }, { L"the enemies come from here", L"hier kommen die Gegner her" } } };

static int Blocks(int side, BYTE *b)
{
    int n = 0;
    if (side == WS_PLAYER) {
        b[n++] = BL_ZONE;
        b[n++] = BL_DROP;
        b[n++] = BL_PARA;
        b[n++] = BL_MSG;
        return n;
    }
    b[n++] = BL_AMBUSH;
    b[n++] = BL_PARA;
    b[n++] = BL_PATROL;
    b[n++] = BL_AIR;
    if (side == WS_ENEMY && s_m.mode == WM_SURVIVAL)
        b[n++] = BL_WAVE;
    return n;
}

static int BlockOn(int b)
{
    return b == BL_ZONE ? s_tool == TL_ZONE : b == BL_DROP ? s_tool == TL_DROP && s_dropKind == WP_DROPZONE : b == BL_WAVE ? s_tool == TL_WAVE :
           s_tool == TL_BLOCK && s_block == b;
}

static int SideTool(int side) { return side == WS_ENEMY ? TL_ENEMY : side == WS_ALLY ? TL_ALLY : TL_OWN; }

static void LeftPlate(void)
{
    static const BYTE k_s[3] = { WS_ENEMY, WS_ALLY, WS_PLAYER };
    BYTE bl[8];
    int i, n;
    float x = LP_X + 15, y = LP_Y + 15, w = LP_W - 30;
    Wk_Hit(LP_X, LP_Y, LP_W, LP_H, WSH_PANEL);
    Wk_Plate(LP_X, LP_Y, LP_W, LP_H, WK_PLATE);
    /* whose */
    Wk_Fill(x, y, w, 43, 0xCC000000);
    for (i = 0; i < 3; i++) {
        const wchar_t *t = k_side[k_s[i]][g_de];
        int on = s_side == k_s[i], hit = H(C_SIDETAB, k_s[i]);
        float cw = w / 3, cx = (float)(int)(x + i * cw), g = Wk_Glow(hit), tw = Ui_TextW(WF_KEY, t);
        if (on)
            Wk_Grad(cx, y, cw, 43, WG_ON, 1);
        else if (g > 0)
            Wk_Grad(cx, y, cw, 43, WG_STILL_HOT, g);
        if (i)
            Wk_Fill(cx, y, 1, 43, 0xFF3A393B);
        Wk_Fill(cx + (cw - tw - 17) / 2, y + 17, 10, 10, SideCol(k_s[i]));
        Wk_Text(WF_KEY, -1, cx + (cw - tw - 17) / 2 + 17, y + 21, 0, on || g > 0.4f ? WK_WHITE : 0xFFBDBAB5, t);
        Wk_Hit(cx, y, cw, 43, hit);
    }
    Wk_Box(x, y, w, 43, WK_LINE);
    {
        const wchar_t *t = TR(L"Troops: click, then on the map", L"Truppen: anklicken, dann auf die Karte");
        Wk_Text(WF_KEY, -1, x + 1, LP_Y + 84, w, WK_RUST, Ui_TextW(WF_KEY, t) > w ? TR(L"Click, then on the map", L"Anklicken, dann auf die Karte") : t);
    }
    for (i = 0; i < 6; i++) {
        static WmGroup t;
        float tx = x + (i & 1) * 145.0f, ty = LP_Y + 105 + (i / 2) * 82.0f;
        int hit = H(C_TILE, k_tile[i]);
        t.side = s_side;
        FillPreset(&t, k_tile[i], 100);
        Tile(tx, ty, 137, 74, s_tool == SideTool(s_side) && s_lastPre[s_side] == k_tile[i], hit);
        Wk_Icon(GroupPic(&t), tx + 68, ty + 26, 31, WK_WHITE);
        Wk_Text(WF_SMALL, 0, tx + 4, ty + 55, 129, WK_WHITE, k_pre[k_tile[i]].t[g_de]);
    }
    Wk_Text(WF_KEY, -1, x + 1, LP_Y + 369, w, WK_RUST, s_side == WS_PLAYER ? TR(L"Places and events", L"Orte und Ereignisse") : TR(L"Ready-made blocks", L"Fertige Bausteine"));
    n = Blocks(s_side, bl);
    for (i = 0; i < n; i++) {
        float ty = LP_Y + 389 + i * 57.0f;
        int hit = H(C_BLOCK, bl[i]);
        Tile(x, ty, w, 50, BlockOn(bl[i]), hit);
        Wk_Icon(BlockPic(bl[i]), x + 40, ty + 25, 28, WK_WHITE);
        Wk_Text(WF_KEY, -1, x + 81, ty + 17, w - 88, WK_WHITE, k_bl[bl[i]].t[g_de]);
        Wk_Text(WF_CHIP, -1, x + 81, ty + 36, w - 88, K_SUB, k_bl[bl[i]].d[g_de]);
    }
}

/* right plate: what is selected */
static float s_px, s_pw, s_py;

static void Lab(const wchar_t *t)
{
    s_py += 8;
    Wk_Text(WF_KEY, -1, s_px, s_py + 14, s_pw, WK_RUST, t);
    s_py += 34;
}

static void Under(void) { Wk_Fill(s_px, s_py - 1, s_pw, 1, 0x1CFFFFFF); }

static void Txt(const wchar_t *t, DWORD col)
{
    s_py += 22.0f * Wk_Para(WF_KEY, s_px, s_py + 12, s_pw, 22, 8, col, t) + 8;
}

/* word on the left, - number + on the right */
static void Num(const wchar_t *label, int down, int up, const wchar_t *val)
{
    float w = Ui_TextW(WF_TXT, val) + 18, x;
    if (w < 56)
        w = 56;
    x = s_px + s_pw - 64 - w;
    Wk_Text(WF_KEY, -1, s_px, s_py + 22, x - s_px - 8, WK_GREY, label);
    Pm(x, s_py + 6, w, down, up, val);
    s_py += 45;
    Under();
}

static void NumSlot(const wchar_t *label, int slot, const wchar_t *val) { Num(label, H(C_N, slot * 2), H(C_N, slot * 2 + 1), val); }

static void SlotRow(const wchar_t *label, int slot, int map)
{
    int picking = s_tool == TL_PICK && s_pickSlot == slot, k;
    const wchar_t *t = SlotText(slot), *z = picking ? TR(L"click \x2026", L"klick \x2026") : TR(L"show", L"zeigen");
    float x = s_px + s_pw, lw = Ui_TextW(WF_KEY, label) + 12, w;
    if (map) {
        w = Ui_TextW(WF_KEY, z);
        if (picking)
            Wk_Grad(x - w - 8, s_py + 7, w + 14, 30, WG_RUST_HOT, 1);
        Wk_Text(WF_KEY, -1, x - w, s_py + 22, 0, picking || Wk_Hot(H(C_PICK, slot)) ? WK_WHITE : WK_RUST, z);
        Wk_Hit(x - w - 8, s_py + 5, w + 14, 34, H(C_PICK, slot));
        x -= w + 16;
    }
    w = Ui_TextW(WF_TXT, t);
    if (w > x - s_px - lw - 48)
        w = x - s_px - lw - 48;
    for (k = 1; k >= 0; k--) {
        int hit = H(C_REF, slot * 2 + k);
        x -= 24;
        Wk_Text(WF_ROW, 0, x, s_py + 21, 24, Wk_Hot(hit) ? WK_WHITE : WK_RUST, k ? L"\x203A" : L"\x2039");
        Wk_Hit(x, s_py + 5, 24, 34, hit);
        if (k) {
            x -= w;
            Wk_Text(WF_TXT, -1, x, s_py + 22, w + 1, t == MISSING ? WK_RED : WK_WHITE, t);
        }
    }
    Wk_Text(WF_KEY, -1, s_px, s_py + 22, lw, WK_GREY, label);
    s_py += 45;
    Under();
}

static void PlusLink(const wchar_t *t, int hit)
{
    Link_(WF_KEY, -1, s_px, s_py + 17, s_pw, F(L"+ %s", t), hit);
    s_py += 34;
}

static void Switch(const wchar_t *t, int on, int hit)
{
    float g = Wk_Glow(hit);
    if (g > 0)
        Wk_Grad(s_px - 6, s_py + 1, s_pw + 12, 34, WG_STILL_HOT, g);
    Wk_Fill(s_px + 1, s_py + 9, 18, 18, 0xFF000000);
    Wk_Box(s_px + 1, s_py + 9, 18, 18, on ? WK_RUST : 0xFF8F8B86);
    if (on)
        Glyph_(IC_CHECK, WZ_MARK, s_px + 10, s_py + 18, WK_LIME);
    Wk_Text(WF_KEY, -1, s_px + 30, s_py + 18, s_pw - 30, on || g > 0.4f ? WK_WHITE : WK_GREY, t);
    Wk_Hit(s_px - 6, s_py, s_pw + 12, 36, hit);
    s_py += 37;
}

static void Row_(const wchar_t *const *t, int n, int sel, int hit)
{
    Wk_Seg(s_px, s_py, s_pw, 38, n, t, sel, hit, 0);
    s_py += 47;
}

/* tiles with a picture side by side */
typedef struct Pic_ { const char *pic; const wchar_t *t; int on, hit; } Pic_;
static void PicRow(const Pic_ *p, int n)
{
    float w = (s_pw - (n - 1) * 8) / n;
    int i;
    for (i = 0; i < n; i++) {
        float x = (float)(int)(s_px + i * (w + 8));
        Tile(x, s_py, (float)(int)w, 73, p[i].on, p[i].hit);
        Wk_Icon(p[i].pic, x + w / 2, s_py + 27, 30, WK_WHITE);
        Wk_Text(WF_CHIP, 0, x + 2, s_py + 56, w - 4, WK_WHITE, p[i].t);
    }
    s_py += 82;
}

/* conditions */
static Txt2 k_cs[WC_COUNT] = { { L"after some time", L"nach einer Zeit" }, { L"a group is destroyed", L"Gruppe zerstört" },
    { L"a group is weakened", L"Gruppe geschwächt" }, { L"you reach a zone", L"du erreichst eine Zone" }, { L"the enemy takes a zone", L"Gegner besetzt eine Zone" },
    { L"you hold a zone", L"du hältst eine Zone" }, { L"you have no units left", L"du hast keine Einheiten mehr" }, { L"a wave is done", L"Welle geschafft" },
    { L"after another event", L"nach einem anderen Ereignis" }, { L"a group reaches a zone", L"Gruppe erreicht eine Zone" } };
static const BYTE k_condOrder[] = { WC_GROUP_DEAD, 99, WC_GROUP_BELOW, WC_PLAYER_IN, WC_PLAYER_HOLDS, WC_ENEMY_IN, WC_GROUP_IN, WC_PLAYER_DEAD, WC_WAVE_DONE, WC_TRIGGER };
static const char *const k_condPic[WC_COUNT] = { "OrderPalette_Stop", "InGame_KillUnit_Default", "OrderPalette_Repair", "OrderPalette_Move", "InGame_Tab_Destruction",
    "SelectRole_Armor", "OrderPalette_HoldFire", "OrderPalette_GroundSupport", "OrderPalette_Follow", "OrderPalette_EnterTransport" };

/* names and numbers of a condition; base = slot of the event */
static void CondRows(const WmTrigger *t, int base)
{
    switch (k_cond[t->cond].ref) {
    case RT_GROUP: SlotRow(TR(L"Group", L"Gruppe"), base, 1); break;
    case RT_ZONE:  SlotRow(TR(L"Zone", L"Zone"), base, 1); break;
    case RT_TRIG:  SlotRow(TR(L"After", L"Nach"), base, 0); break;
    }
    switch (t->cond) {
    case WC_GROUP_IN:     SlotRow(TR(L"Zone", L"Zone"), base + 1, 1); break;
    case WC_GROUP_BELOW:  NumSlot(TR(L"At most this much is left", L"Höchstens noch übrig"), base + 2, F(L"%d %%", t->n)); break;
    case WC_WAVE_DONE:    NumSlot(TR(L"Which wave", L"Welche Welle"), base + 2, F(L"%d", t->n)); break;
    case WC_START:        NumSlot(t->repeat ? TR(L"Every", L"Alle") : TR(L"Time", L"Zeit"), base + 2, t->n ? SecsShort(t->n) : TR(L"at once", L"am Anfang")); break;
    case WC_TRIGGER:      NumSlot(TR(L"How much later", L"Wie viel später"), base + 2, SecsShort(t->n)); break;
    case WC_ENEMY_IN: case WC_PLAYER_HOLDS: case WC_PLAYER_DEAD: NumSlot(TR(L"For how long", L"Wie lange"), base + 2, SecsShort(t->n)); break;
    }
}

static const wchar_t *CondName(const WmTrigger *t)
{
    return t->cond == WC_GROUP_DEAD && t->ref == REF_ALL ? TR(L"all enemies are destroyed", L"alle Gegner zerstört") : k_cs[t->cond][g_de];
}

static void CondField(const WmTrigger *t)
{
    int hit = H(C_PANE, PN_COND);
    float g = Wk_Glow(hit);
    Wk_Fill(s_px, s_py, s_pw, 38, 0xFF000000);
    if (g > 0)
        Wk_Grad(s_px, s_py, s_pw, 38, WG_STILL_HOT, g);
    Wk_Box(s_px, s_py, s_pw, 38, g > 0.4f ? WK_WHITE : 0xFFA9A6A1);
    Wk_Icon(k_condPic[t->cond], s_px + 22, s_py + 19, 22, WK_WHITE);
    Wk_Text(WF_KEY, -1, s_px + 44, s_py + 19, s_pw - 44 - 76, WK_WHITE, CondName(t));
    Wk_Text(WF_KEY, 1, s_px, s_py + 19, s_pw - 12, WK_RUST, TR(L"change", L"ändern"));
    Wk_Hit(s_px, s_py, s_pw, 38, hit);
    s_py += 44;
}

/* lists to choose from, in place of the card */
static void ChoiceRow(const char *pic, const wchar_t *t, int on, int hit)
{
    Tile(s_px, s_py, s_pw, 44, on, hit);
    Wk_Icon(pic, s_px + 28, s_py + 22, 26, WK_WHITE);
    Wk_Text(WF_KEY, -1, s_px + 58, s_py + 22, s_pw - 66, WK_WHITE, t);
    s_py += 50;
}

static void BackLink(int hit)
{
    Link_(WF_KEY, -1, s_px, s_py + 14, s_pw, TR(L"\x2039  Back", L"\x2039  Zurück"), hit);
    s_py += 36;
}

static void CondList(const WmTrigger *t)
{
    int i, all = t->cond == WC_GROUP_DEAD && t->ref == REF_ALL;
    BackLink(H(C_PANE, PN_MAIN));
    for (i = 0; i < N(k_condOrder); i++) {
        int c = k_condOrder[i];
        if ((c == WC_WAVE_DONE && s_m.mode != WM_SURVIVAL && t->cond != c) || (c == 99 && s_allOk != 1))
            continue;
        ChoiceRow(k_condPic[c == 99 ? WC_GROUP_DEAD : c], c == 99 ? TR(L"all enemies are destroyed", L"alle Gegner zerstört") : k_cs[c][g_de],
                  c == 99 ? all : t->cond == c && !all, H(C_COND, c));
    }
}

static void ActList(void)
{
    static const BYTE k_add[] = { WT_MESSAGE, WT_SPAWN, WT_ORDER, WT_STRIKE, WT_POINTS, WT_TA_POINTS, WT_OBJECTIVE_ADD, WT_OBJECTIVE_DONE,
                                  WT_OBJECTIVE_FAIL, WT_TIMER, WT_CAMERA, WT_WIN, WT_LOSE };
    int i;
    BackLink(H(C_PANE, PN_MAIN));
    for (i = 0; i < N(k_add); i++)
        ChoiceRow(k_actPic[k_add[i]], k_act[k_add[i]].name[g_de], 0, H(C_ACTADD, k_add[i]));
}

static void UnitChoice(const WmGroup *g)
{
    int n = 0, i, k, nat, nn = 0, sel = -1, nats[3];
    const wchar_t *tx[3];
    const WmUnitType *all = Wm_UnitTypes(&n);
    BackLink(H(C_UBACK, 0));
    for (i = 0; i < 3; i++) {
        nat = i == 0 ? EnemyTeam() : i;
        if (i && nat == EnemyTeam())
            nat = 3;
        if (g->side != WS_ENEMY && Block(nat) != Block(s_m.team))
            continue;
        for (k = 0; k < nn && nats[k] != nat; k++)
            ;
        if (k < nn)
            continue;
        if (s_fNation == nat)
            sel = nn;
        nats[nn] = nat;
        tx[nn++] = k_team[nat][g_de];
    }
    for (i = 0; nn > 1 && i < nn; i++) {
        float w = (s_pw - (nn - 1) * 6) / nn;
        Wk_Button(s_px + i * (w + 6), s_py, w, 38, i == sel ? WB_ON : WB_STILL, NULL, tx[i], H(C_NAT, nats[i]));
    }
    s_py += nn > 1 ? 44 : 0;
    for (k = 0; k < 5; k++) {
        int head = 0;
        for (i = 0; all && i < n; i++) {
            if (all[i].team != s_fNation || all[i].kind != k_kind[k].bit)
                continue;
            if (!head++)
                Lab(k_kind[k].t[g_de]);
            ChoiceRow(UnitPic(all[i].key), all[i].name[g_de], 0, H(C_TAKE, i));
        }
    }
}

/* group */
static const char *const k_ordPic[WO_COUNT] = { "OrderPalette_Stop", "OrderPalette_AttackGround", "OrderPalette_Waypoint", "OrderPalette_GroundSupport", "OrderPalette_Follow" };
static Txt2 k_ordShort[WO_COUNT] = { { L"Hold", L"Halten" }, { L"Attack", L"Angreifen" }, { L"Patrol", L"Patrouille" }, { L"Hunt", L"Jagen" }, { L"Follow", L"Folgen" } };
static const BYTE k_ordRow[WO_COUNT] = { WO_ATTACK, WO_HOLD, WO_PATROL, WO_HUNT, WO_FOLLOW };

static void OrderTiles(int now, int side, int slot)
{
    Pic_ p[WO_COUNT];
    int i, n = 0;
    for (i = 0; i < WO_COUNT; i++) {
        int o = k_ordRow[i];
        if (o == WO_FOLLOW && side != WS_ALLY)
            continue;
        p[n].pic = k_ordPic[o];
        p[n].t = k_ordShort[o][g_de];
        p[n].on = now == o;
        p[n++].hit = slot < 0 ? H(C_ORDER, o) : H(C_NSET, slot << 4 | o);
    }
    PicRow(p, n);
}

static void MessageRow(const WmTrigger *t)
{
    int m = ActOf(t, WT_MESSAGE);
    if (m >= 0) {
        Wk_Text(WF_KEY, -1, s_px, s_py + 16, s_pw - 30, WK_GREY, TR(L"Message then", L"Nachricht dazu"));
        Glyph_(IC_CLOSE, WZ_MARK, s_px + s_pw - 10, s_py + 16, Wk_Hot(H(C_ACTDEL, m)) ? WK_RED : WK_SOFT);
        Wk_Hit(s_px + s_pw - 26, s_py, 32, 32, H(C_ACTDEL, m));
        s_py += 30;
        Area(s_px, s_py, s_pw, 58, TF_ACT + m, W8(t->act[m].text), TR(L"click and type", L"anklicken und tippen"));
        s_py += 66;
    } else if (t->nact < WM_MAXACT)
        PlusLink(TR(L"Message when they come", L"Nachricht dazu"), H(C_ACTADD, WT_MESSAGE));
}

static void CardGroup(const WmGroup *g)
{
    const WmTrigger *t = SpawnTrig(g->id);
    int i, when = g->atStart ? 0 : !t ? -1 : t->cond == WC_START ? 1 : 2;
    const wchar_t *w3[3];
    for (i = 0; i < g->nunits; i++) {
        int hit = H(C_USEL, i);
        float gl = Wk_Glow(hit);
        if (gl > 0)
            Wk_Grad(s_px - 6, s_py + 2, s_pw - 104, 41, WG_STILL_HOT, gl);
        Wk_Icon(UnitPic(g->units[i].type), s_px + 32, s_py + 22, 25, WK_WHITE);
        UnitLine(s_px + 75, s_py + 22, s_pw - 75 - 114, UnitName(g->units[i].type));
        Wk_Hit(s_px - 6, s_py + 1, s_pw - 104, 43, hit);
        Pm(s_px + s_pw - 108, s_py + 6, 44, H(C_UMIN, i), H(C_UPLUS, i), F(L"%d", g->units[i].count));
        s_py += 46;
        Under();
    }
    if (!g->nunits)
        Txt(TR(L"No units yet.", L"Noch keine Einheiten."), WK_RED);
    if (g->nunits < WM_MAXUNITS)
        PlusLink(TR(L"Add a unit", L"Einheit dazu"), H(C_USEL, 99));
    if (g->side != WS_PLAYER) {
        Lab(TR(L"What do they do?", L"Was macht sie?"));
        OrderTiles(g->order, g->side, -1);
        if (g->order == WO_ATTACK || g->order == WO_PATROL || g->order == WO_HOLD)
            SlotRow(g->order == WO_PATROL ? TR(L"Up to", L"Bis") : g->order == WO_HOLD ? TR(L"Where", L"Wo") : TR(L"Where to", L"Wohin"), SLOT_TARGET, 1);
    }
    Lab(g->side == WS_PLAYER ? TR(L"When do you get them?", L"Wann bekommst du sie?") : TR(L"When do they come?", L"Wann kommt sie?"));
    w3[0] = TR(L"right away", L"gleich da");
    w3[1] = TR(L"after a time", L"nach Zeit");
    w3[2] = TR(L"when \x2026", L"wenn \x2026");
    Row_(w3, 3, when, H(C_WHEN, 0));
    if (when < 0)
        Txt(TR(L"Nothing calls this group yet. Choose when it comes.", L"Diese Gruppe kommt noch nie. Wähle aus, wann sie kommt."), WK_RED);
    if (when == 2)
        CondField(t);
    if (when > 0) {
        CondRows(t, 0);
        MessageRow(t);
    }
    Link_(WF_KEY, -1, s_px, s_py + 17, s_pw, s_more ? TR(L"Fewer settings", L"Weniger Einstellungen") : TR(L"More settings", L"Mehr Einstellungen"), H(C_MORE, 0));
    s_py += 36;
    if (!s_more)
        return;
    Lab(TR(L"Whose troops?", L"Zu wem gehört sie?"));
    for (i = 0; i < 3; i++)
        w3[i] = k_side[i][g_de];
    Row_(w3, 3, g->side, H(C_SIDE, 0));
    if (g->side != WS_PLAYER) {
        Pic_ p[WB_COUNT];
        static const char *const k_b[WB_COUNT] = { "SelectRole_Armor", "OrderPalette_AttackGround", "OrderPalette_HoldFire", "OrderPalette_Waypoint" };
        static Txt2 k_bs[WB_COUNT] = { { L"Normal", L"Normal" }, { L"Fierce", L"Wild" }, { L"Careful", L"Vorsichtig" }, { L"Sideways", L"Seitlich" } };
        Lab(TR(L"How do they fight?", L"Wie kämpft sie?"));
        for (i = 0; i < WB_COUNT; i++) {
            p[i].pic = k_b[i];
            p[i].t = k_bs[i][g_de];
            p[i].on = g->behave == i;
            p[i].hit = H(C_BEH, i);
        }
        PicRow(p, WB_COUNT);
        Txt(k_behaveDesc[g->behave][g_de], K_SUB);
    }
    Lab(TR(L"How do they arrive?", L"Wie kommt sie an?"));
    w3[0] = k_arrive[0][g_de];
    w3[1] = k_arrive[1][g_de];
    Row_(w3, WA_COUNT, g->arrive, H(C_ARR, 0));
    if (when > 0)
        PlusLink(TR(L"Something else also happens", L"Dann passiert noch etwas"), H(C_TRIG, t->id));
}

/* point */
static int ZoneUse(int id, int use)
{
    const WmTrigger *w = EndTrig(WT_WIN, -1, -1), *l = EndTrig(WT_LOSE, WC_ENEMY_IN, -1);
    if (use == 2)
        return s_m.mode == WM_SURVIVAL ? s_m.holdZone == id : l && l->ref == id;
    return w && w->cond == (use ? WC_PLAYER_IN : WC_PLAYER_HOLDS) && w->ref == id;
}

static void CardPoint(const WmPoint *p)
{
    switch (p->kind) {
    case WP_ZONE:
        Num(TR(L"How wide", L"Wie breit"), H(C_ZR, 0), H(C_ZR, 1), F(TR(L"%d m", L"%d m"), (int)(p->r * 2 + 0.5f)));
        Lab(TR(L"What is it for?", L"Wofür ist sie da?"));
        Switch(TR(L"You win when you hold it", L"Du gewinnst, wenn du sie hältst"), ZoneUse(p->id, 0), H(C_ZUSE, 0));
        if (ZoneUse(p->id, 0))
            Num(TR(L"For how long", L"Wie lange"), H(C_ZTIME, 0), H(C_ZTIME, 1), SecsShort(EndTrig(WT_WIN, -1, -1)->n));
        Switch(TR(L"You win when you get there", L"Du gewinnst, wenn du ankommst"), ZoneUse(p->id, 1), H(C_ZUSE, 1));
        Switch(TR(L"You lose when the enemy takes it", L"Du verlierst, wenn der Gegner sie nimmt"), ZoneUse(p->id, 2), H(C_ZUSE, 2));
        PlusLink(TR(L"Something happens when you get there", L"Etwas passiert, wenn du ankommst"), H(C_ZUSE, 3));
        break;
    case WP_START:
        Txt(TR(L"Here the mission begins: the camera looks at this place. Drag the symbol to move it.",
               L"Hier beginnt die Mission: Die Kamera schaut auf diese Stelle. Zieh das Symbol, um sie zu verschieben."), WK_GREY);
        if (!PtOfKind(WP_DROPZONE, 0))
            Txt(TR(L"Units you order in the mission land here too. If you want them to land somewhere else, choose \"Landing zone\" on the left under \"You\".",
                   L"Einheiten, die du in der Mission bestellst, landen auch hier. Sollen sie woanders landen, wähl links unter „Du“ die „Landezone“."), WK_GREY);
        break;
    case WP_DROPZONE:
        Txt(TR(L"Units you order in the mission land here. Without this place they land at the start.",
               L"Einheiten, die du in der Mission bestellst, landen hier. Ohne diese Stelle landen sie am Start."), WK_GREY);
        break;
    case WP_SPAWN:
        Txt(s_m.mode == WM_SURVIVAL ? TR(L"The waves come from here. Drag the symbol to move it.", L"Von hier kommen die Wellen. Zieh das Symbol, um die Stelle zu verschieben.")
                                    : TR(L"A place where groups can appear.", L"Eine Stelle, an der Gruppen auftauchen können."), WK_GREY);
        break;
    default:
        Txt(TR(L"A place groups drive to. Drag the symbol to move it.", L"Eine Stelle, zu der Gruppen fahren. Zieh das Symbol, um sie zu verschieben."), WK_GREY);
        break;
    }
}

/* event */
static void ActRows(const WmTrigger *t, int k)
{
    const WmAction *a = &t->act[k];
    int slot = 4 + 4 * k, i, side;
    const wchar_t *w3[3];
    Wk_Fill(s_px - 6, s_py, s_pw + 12, 36, 0x50823A20);
    Wk_Fill(s_px - 6, s_py, 3, 36, WK_RUST);
    Wk_Icon(k_actPic[a->kind], s_px + 16, s_py + 18, 22, WK_WHITE);
    Wk_Text(WF_KEY, -1, s_px + 38, s_py + 18, s_pw - 76, WK_WHITE, k_act[a->kind].name[g_de]);
    Glyph_(IC_CLOSE, WZ_MARK, s_px + s_pw - 10, s_py + 18, Wk_Hot(H(C_ACTDEL, k)) ? WK_RED : WK_SOFT);
    Wk_Hit(s_px + s_pw - 28, s_py, 34, 36, H(C_ACTDEL, k));
    s_py += 42;
    switch (a->kind) {
    case WT_SPAWN: SlotRow(TR(L"Group", L"Gruppe"), slot, 1); break;
    case WT_ORDER:
        SlotRow(TR(L"Group", L"Gruppe"), slot, 1);
        side = Gr(a->ref) ? Gr(a->ref)->side : WS_ENEMY;
        s_py += 4;
        OrderTiles(a->n, side, slot + 2);
        if (a->n == WO_HOLD || a->n == WO_ATTACK || a->n == WO_PATROL)
            SlotRow(a->n == WO_PATROL ? TR(L"Up to", L"Bis") : a->n == WO_HOLD ? TR(L"Where", L"Wo") : TR(L"Where to", L"Wohin"), slot + 1, 1);
        break;
    case WT_MESSAGE:
        Area(s_px, s_py, s_pw, 80, TF_ACT + k, W8(a->text), TR(L"Click and type what the player reads.", L"Anklicken und tippen, was der Spieler liest."));
        s_py += 88;
        break;
    case WT_OBJECTIVE_ADD:
        Area(s_px, s_py, s_pw, 58, TF_ACT + k, W8(a->text), TR(L"for example: Hold the bridge", L"zum Beispiel: Halte die Brücke"));
        s_py += 62;
        SlotRow(TR(L"Mark", L"Markieren"), slot, 1);
        break;
    case WT_OBJECTIVE_DONE: case WT_OBJECTIVE_FAIL: SlotRow(TR(L"Goal", L"Ziel"), slot, 0); break;
    case WT_POINTS:    NumSlot(TR(L"To order units", L"Zum Bestellen"), slot + 2, F(L"%d", a->n)); break;
    case WT_TA_POINTS: NumSlot(TR(L"For air strikes and artillery", L"Für Hilfswaffen"), slot + 2, F(L"%d", a->n)); break;
    case WT_STRIKE:
        w3[0] = TR(L"Light", L"Leicht");
        w3[1] = TR(L"Heavy", L"Schwer");
        w3[2] = TR(L"Planes", L"Flugzeuge");
        Row_(w3, 3, a->n, H(C_NSET, (slot + 2) << 4));
        SlotRow(TR(L"Where", L"Wo"), slot, 1);
        break;
    case WT_TIMER:  NumSlot(TR(L"How long", L"Wie lange"), slot + 2, SecsShort(a->n)); break;
    case WT_CAMERA: SlotRow(TR(L"Where", L"Wo"), slot, 1); break;
    }
    i = 0;
    s_py += 8 + i;
}

static void CardTrigger(const WmTrigger *t)
{
    int i;
    const wchar_t *w2[2];
    Lab(TR(L"When does it happen?", L"Wann passiert es?"));
    w2[0] = TR(L"after a time", L"nach einer Zeit");
    w2[1] = TR(L"when \x2026", L"wenn \x2026");
    Wk_Seg(s_px, s_py, s_pw, 38, 2, w2, t->cond != WC_START, H(C_WHEN, 1), 0);
    s_py += 46;
    if (t->cond != WC_START)
        CondField(t);
    CondRows(t, 0);
    Switch(TR(L"Again and again", L"Immer wieder"), t->repeat, H(C_REP, 0));
    Lab(TR(L"What happens then?", L"Was passiert dann?"));
    for (i = 0; i < t->nact; i++)
        ActRows(t, i);
    if (!t->nact)
        Txt(TR(L"Nothing yet.", L"Noch nichts."), WK_RED);
    if (t->nact < WM_MAXACT)
        PlusLink(t->nact ? TR(L"And also \x2026", L"Und außerdem \x2026") : TR(L"Choose something", L"Etwas auswählen"), H(C_PANE, PN_ACT));
    else
        Txt(TR(L"4 things are the limit for one event.", L"Mehr als 4 Dinge gehen nicht auf einmal."), K_SUB);
}

/* the mission itself */
static void CardMission(void)
{
    static Txt2 k_mv[MV_COUNT] = { { L"Points at the start", L"Punkte am Anfang" }, { L"New points per minute", L"Neue Punkte pro Minute" },
        { L"Aid points at the start", L"Hilfspunkte am Anfang" }, { L"How many waves", L"Wie viele Wellen" }, { L"Strength of the first wave", L"Stärke der ersten Welle" },
        { L"Stronger with every wave", L"Stärker mit jeder Welle" }, { L"Pause between the waves", L"Pause zwischen den Wellen" } };
    int i, mi = Map_Find(s_m.map), surv = s_m.mode == WM_SURVIVAL;
    const MapInfo *m = mi >= 0 ? Map_Get(mi) : NULL;
    const wchar_t *w3[3];
    Lab(TR(L"Name", L"Name"));
    TextField(s_px, s_py, s_pw, 38, TF_NAME, W8(s_m.name), TR(L"click and type", L"anklicken und tippen"));
    s_py += 42;
    Lab(TR(L"What is it about?", L"Worum geht es?"));
    Area(s_px, s_py, s_pw, 102, TF_DESC, W8(s_m.text), TR(L"The player reads this before starting.", L"Das liest der Spieler vor dem Start."));
    s_py += 106;
    Lab(TR(L"Made by", L"Gemacht von"));
    TextField(s_px, s_py, s_pw, 38, TF_AUTHOR, W8(s_m.author), TR(L"your name, if you like", L"dein Name, wenn du magst"));
    s_py += 42;
    Lab(TR(L"You play", L"Du spielst"));
    w3[0] = k_team[1][g_de];
    w3[1] = k_team[2][g_de];
    w3[2] = TR(L"Soviets", L"Sowjets");
    Row_(w3, 3, s_m.team - 1, H(C_TEAM, 1));
    Lab(TR(L"Difficulty", L"Schwierigkeit"));
    w3[0] = TR(L"Easy", L"Leicht");
    w3[1] = TR(L"Normal", L"Mittel");
    w3[2] = TR(L"Hard", L"Schwer");
    Row_(w3, 3, s_m.difficulty, H(C_DIFF, 0));
    Lab(TR(L"Ordering units", L"Einheiten bestellen"));
    for (i = 0; i < (surv ? MV_COUNT : MV_WAVES); i++) {
        if (i == MV_WAVES)
            Lab(TR(L"Waves", L"Wellen"));
        Num(k_mv[i][g_de], H(C_MVAL, i * 2), H(C_MVAL, i * 2 + 1),
            i == MV_AP ? F(L"%d", s_m.ap) : i == MV_APMIN ? F(L"%d", s_m.apPerMin) : i == MV_TA ? F(L"%d", s_m.ta) :
            i == MV_WAVES ? s_m.waves ? F(L"%d", s_m.waves) : TR(L"endless", L"endlos") : i == MV_STRENGTH ? F(TR(L"%d of 5", L"%d von 5"), s_m.strength) :
            i == MV_GROWTH ? F(L"%d %%", s_m.growth) : SecsShort(s_m.pause));
        if (i == MV_TA) {
            s_py += 4;
            Switch(TR(L"All units can be ordered", L"Alle Einheiten bestellbar"), s_m.allUnits, H(C_MTOG, MT_UNITS));
            Switch(TR(L"All tactical aids can be called", L"Alle Hilfswaffen rufbar"), s_m.allTa, H(C_MTOG, MT_TA));
        }
    }
    if (surv) {
        s_py += 4;
        Switch(TR(L"Show in the pause what comes next", L"In der Pause zeigen, was kommt"), (s_m.extras & WX_PREVIEW) != 0, H(C_MTOG, MT_PREVIEW));
        Switch(TR(L"Elite units in every fifth wave", L"Elite-Einheiten in jeder fünften Welle"), (s_m.extras & WX_BOSS) != 0, H(C_MTOG, MT_BOSS));
        Lab(TR(L"Enemies in the waves", L"Gegner in den Wellen"));
        for (i = 0; i < 5; i++)
            Switch(k_kind[i].t[g_de], (s_m.kinds & k_kind[i].bit) != 0, H(C_KIND, i));
    }
    s_py += 4;
    Txt(F(TR(L"Map: %s. It belongs to the mission.", L"Karte: %s. Sie gehört fest zur Mission."), m ? m->name[g_de] : W8(s_m.map)), K_SUB);
}

/* the plate around it */
static void Card(void)
{
    const WmGroup *g = Gr(s_selId);
    const WmPoint *p = Pt(s_selId);
    const WmTrigger *t = Tr(s_selId);
    float x = s_vw - 16 - RP_W, y = LP_Y, top = 74, foot = 0, avail = BpY() - 14 - y, view, sy, h;
    int bg, bx, clip, del = 0, dup = 0, name = 0, n0, n;
    DWORD col = WK_GOLD;
    const wchar_t *title = L"", *sub = L"";
    switch (s_sel) {
    case SL_GROUP:
        if (!g)
            return;
        col = SideCol(g->side);
        title = Name(g->name);
        n = GroupSize(g);
        sub = F(n == 1 ? TR(L"%s, %d unit", L"%s, %d Einheit") : TR(L"%s, %d units", L"%s, %d Einheiten"), k_side[g->side][g_de], n);
        name = H(C_TXT, TF_GROUP);
        del = dup = 1;
        break;
    case SL_POINT:
        if (!p)
            return;
        col = PtCol(p);
        title = Name(p->name);
        sub = k_pt[p->kind][g_de];
        name = p->kind == WP_ZONE ? H(C_TXT, TF_POINT) : 0;
        del = p->kind != WP_START;
        break;
    case SL_TRIG:
        if (!t)
            return;
        TrIcon(t, &title);
        sub = TR(L"Event", L"Ereignis");
        del = 1;
        break;
    case SL_MISSION:
        col = WK_RUST;
        title = TR(L"The mission", L"Die Mission");
        sub = TR(L"General settings", L"Einstellungen für alles");
        break;
    default:
        return;
    }
    if (s_sel == SL_GROUP && s_unit) {
        sub = title;
        title = TR(L"Choose a unit", L"Einheit wählen");
    } else if (s_pane == PN_COND) {
        sub = title;
        title = TR(L"What does it wait for?", L"Worauf wartet es?");
    } else if (s_pane == PN_ACT) {
        sub = title;
        title = TR(L"What happens?", L"Was soll passieren?");
    }
    if (s_unit || s_pane)
        del = dup = name = 0;
    foot = del ? 62.0f : 10.0f;
    view = avail - top - foot;
    bg = s_w->n;
    Wk_It(WI_HIT, x, y, RP_W, 0, 0, WSH_PANEL);
    bx = s_w->n;
    Wk_Plate(x, y, RP_W, 100, WK_PLATE);
    n0 = s_w->n;
    /* head */
    Wk_Fill(x + 20, y + 28, 13, 13, col);
    if (name && s_tf == (name & 0xFFFF))
        TextField(x + 40, y + 14, RP_W - 92, 40, s_tf, W8(s_sel == SL_GROUP ? g->name : p->name), L"");
    else {
        float tw = Ui_TextW(WF_SUB, title);
        if (tw > RP_W - 100)
            tw = RP_W - 100;
        if (name && Wk_Hot(name))
            Wk_Box(x + 38, y + 16, tw + 14, 36, WK_RUST);
        Wk_Text(WF_SUB, -1, x + 45, y + 34, tw + 1, WK_WHITE, title);
        if (name)
            Wk_Hit(x + 38, y + 14, tw + 14, 40, name);
    }
    Wk_Text(WF_SMALL, -1, x + 45, y + 63, RP_W - 60, K_SUB, sub);
    Glyph_(IC_CLOSE, WZ_MARK, x + RP_W - 28, y + 28, Wk_Hot(H(C_CARDX, 0)) ? WK_WHITE : WK_SOFT);
    Wk_Hit(x + RP_W - 46, y + 10, 38, 38, H(C_CARDX, 0));
    clip = s_w->n;
    Wk_Clip(x + 1, y + top, RP_W - 2, view);
    s_px = x + 20;
    s_pw = RP_W - 40;
    s_py = sy = y + top + 6 - s_cardY;
    if (s_sel == SL_GROUP && s_unit)
        UnitChoice(g);
    else if (s_pane == PN_COND && CardTrig())
        CondList(CardTrig());
    else if (s_pane == PN_ACT && CardTrig())
        ActList();
    else if (s_sel == SL_GROUP)
        CardGroup(g);
    else if (s_sel == SL_POINT)
        CardPoint(p);
    else if (s_sel == SL_TRIG)
        CardTrigger(t);
    else
        CardMission();
    Wk_Clip(0, 0, 0, 0);
    s_cardH = s_py - sy + 12;
    h = s_cardH < view ? s_cardH : view;
    if (s_sel == SL_GROUP && !s_unit && !s_pane && h < 606 - top - foot)
        h = 606 - top - foot < view ? 606 - top - foot : view;
    s_cardY = ClampF(s_cardY, 0, s_cardH > view ? s_cardH - view : 0);
    if (bg < WS_MAXITEMS)
        s_w->it[bg].h = top + h + foot;
    for (n = bx; n < n0 && n < WS_MAXITEMS; n++)
        s_w->it[n].h = top + h + foot;
    if (clip < WS_MAXITEMS)
        s_w->it[clip].h = h;
    s_sc[SC_CARD].top = (int)s_cardY;
    ScrollBar(SC_CARD, x + RP_W - 13, y + top + 4, h - 8, (int)s_cardH, (int)view);
    s_rightH = top + h + foot;
    y += top + h + 8;
    if (dup) {
        Wk_Button(x + 19, y, (RP_W - 46) / 2, 42, WB_STILL, NULL, TR(L"Copy", L"Verdoppeln"), H(C_DUP, 0));
        Wk_Button(x + 27 + (RP_W - 46) / 2, y, (RP_W - 46) / 2, 42, WB_STILL, NULL, TR(L"Delete", L"Löschen"), H(C_DEL, 0));
    } else if (del)
        Wk_Button(x + 19, y, RP_W - 38, 42, WB_STILL, NULL, TR(L"Delete", L"Löschen"), H(C_DEL, 0));
}

/* nothing selected: one thing at a time */
static void Guide(void)
{
    static const struct { Txt2 t, d, b; } k[4] = {
        { { L"First: your troops", L"Zuerst: deine Truppe" }, { L"Choose troops on the left under \"You\" and click the place on the map where they stand at the start.",
            L"Wähl links unter „Du“ eine Truppe und klick auf die Karte, wo sie am Anfang stehen soll." }, { L"Show me the troops", L"Truppen zeigen" } },
        { { L"Next: the enemies", L"Jetzt: die Gegner" }, { L"Choose tanks or infantry on the left and click the map. Or take a ready-made block, for example an ambush.",
            L"Wähl links Panzer oder Infanterie und klick auf die Karte. Oder nimm einen fertigen Baustein, zum Beispiel einen Hinterhalt." }, { L"Show me the enemies", L"Gegner zeigen" } },
        { { L"Next: the goal", L"Jetzt: das Ziel" }, { L"When have you won? Choose it below under \"Victory and defeat\".",
            L"Wann hast du gewonnen? Das wählst du unten bei „Sieg und Niederlage“." }, { L"Set the goal", L"Ziel festlegen" } },
        { { L"Everything is ready", L"Alles ist bereit" }, { L"Click a symbol on the map to change it, drag it to move it. \"Test\" starts the mission, then you can continue building here.",
            L"Klick auf ein Symbol, um es zu ändern, zieh es, um es zu verschieben. „Testen“ startet die Mission, danach baust du hier weiter." }, { L"Test the mission", L"Mission testen" } } };
    int i = NextStep(), n, q, bad = i == 3 && s_nErr + WmExtra() > 0;
    float x = s_vw - 16 - RP_W, y = LP_Y, h;
    const wchar_t *t = k[i].t[g_de], *d = k[i].d[g_de], *b = k[i].b[g_de];
    if (bad) {
        for (q = 0; q < s_nProb && s_prob[q].tip; q++)
            ;
        t = TR(L"Almost ready", L"Fast fertig");
        d = F(TR(L"One thing is still missing: %s", L"Das fehlt noch: %s"), FirstProblem());
        b = TR(L"Take me there", L"Bring mich hin");
        bad = q < s_nProb ? H(C_PROB, q) : H(C_TAB, TB_CHECK);
    }
    n = Wk_Para(WF_KEY, 0, 0, RP_W - 40, 23, 9, 0, d);
    h = 62 + n * 23.0f + 68;
    Wk_Hit(x, y, RP_W, h, WSH_PANEL);
    Wk_Plate(x, y, RP_W, h, WK_PLATE);
    s_rightH = h;
    Wk_Text(WF_SUB, -1, x + 20, y + 32, RP_W - 40, WK_WHITE, t);
    Wk_Para(WF_KEY, x + 20, y + 68, RP_W - 40, 23, 9, WK_GREY, d);
    Wk_Button(x + 19, y + h - 58, RP_W - 38, 42, WB_RUST, NULL, b, bad ? bad : H(C_NEXT, i));
}

/* bottom plate: time plan */
enum { LN_ENEMY, LN_FRIEND, LN_EVENT, LN_WHEN, LN_COUNT };
typedef struct Bar { int hit, id , gid, lane, row, sel; float t, end, x, w; const wchar_t *name; } Bar;
#define WAVE_BARS 20
static Bar s_bar[WM_MAXTRIG + WM_MAXGROUPS + WAVE_BARS];
static int s_nbar, s_etRev = -1;

static int TlStep(int T) { return T <= 180 ? 30 : T <= 600 ? 60 : T <= 1200 ? 120 : T <= 3600 ? 300 : 900; }
static float TlX(float t) { return s_tx0 + (s_tx1 - s_tx0) * t / s_tT; }

static void Bars(void)
{
    int i, k, n = 0, sure;
    for (i = 0; i < s_m.ngroups; i++) {
        const WmGroup *g = &s_m.groups[i];
        Bar b;
        if (!g->atStart)
            continue;
        memset(&b, 0, sizeof(b));
        b.hit = H(C_BAR, g->id);
        b.gid = g->id;
        b.lane = g->side == WS_ENEMY ? LN_ENEMY : LN_FRIEND;
        b.end = GrArrives(g, 0);
        b.name = Name(g->name);
        b.sel = s_sel == SL_GROUP && s_selId == g->id;
        s_bar[n++] = b;
    }
    if (s_m.mode == WM_SURVIVAL)
        for (i = 1; i <= WAVE_BARS && i <= (s_m.waves ? s_m.waves : 12); i++) {
            Bar *b = &s_bar[n++];
            memset(b, 0, sizeof(*b));
            b->hit = H(C_WAVE, i);
            b->lane = LN_ENEMY;
            b->t = WaveTime(i);
            b->end = b->t + 90;
            b->name = F(TR(L"Wave %d", L"Welle %d"), i);
        }
    for (i = 0; i < s_m.ntrig; i++) {
        const WmTrigger *t = &s_m.trig[i];
        const WmGroup *g = TrGroup(t);
        Bar b;
        memset(&b, 0, sizeof(b));
        b.id = t->id;
        b.gid = g ? g->id : 0;
        b.t = s_et[i];
        b.end = g ? GrArrives(g, 0) : b.t;
        if (g)
            GrComes(g, &sure);
        TrIcon(t, &b.name);
        b.lane = TrTime(t) < 0 ? LN_WHEN : !g ? LN_EVENT : g->side == WS_ENEMY ? LN_ENEMY : LN_FRIEND;
        b.hit = H(b.lane == LN_WHEN ? C_EV : C_TIME, t->id);
        b.sel = (s_sel == SL_TRIG && s_selId == t->id) || (s_sel == SL_GROUP && g && g->id == s_selId);
        for (k = n++; k > 0 && b.t >= 0 && (s_bar[k - 1].t < 0 || s_bar[k - 1].t > b.t); k--)
            s_bar[k] = s_bar[k - 1];
        s_bar[k] = b;
    }
    s_nbar = n;
}

static void PlanScale(float x, float w)
{
    float T = 0;
    int i, st;
    if (s_etRev != s_rev || s_drag.mode) {
        PlanTimes();
        s_etRev = s_drag.mode ? -1 : s_rev;
    }
    Bars();
    if (s_drag.mode != DM_TIME && s_drag.mode != DM_NEEDLE) {
        for (i = 0; i < s_nbar; i++)
            T = s_bar[i].t > T ? s_bar[i].t : T;
        T += T / 6;
        for (i = 0; i < s_nbar; i++)
            if (s_bar[i].end > T && s_bar[i].end < 900)
                T = s_bar[i].end;
        if (T < s_time)
            T = s_time;
        T = ClampF(T, 240, 7200);
        st = TlStep((int)T);
        s_tT = ((int)T + st - 1) / st * st;
    }
    s_tx0 = x + 150;
    s_tx1 = x + w - 44;
}

static void Lanes(float x, float y, float w)
{
    static Txt2 k_l[LN_COUNT] = { { L"Enemies", L"Gegner" }, { L"Allies, you", L"Freunde, du" }, { L"Events", L"Ereignisse" }, { L"when \x2026", L"wenn \x2026" } };
    static const DWORD k_g[LN_COUNT] = { 0xFF7D2415, 0xFF3F6512, 0xFF7A5A10, 0xFF3A393D }, k_t[LN_COUNT] = { 0xFFFF8468, COL_ALLY, WK_GOLD, 0xFFC8C4BE };
    float laneH = 42, rowH, ly = y + 74, endX[LN_COUNT][3], bh;
    int i, k, rows[LN_COUNT] = { 1, 1, 1, 1 }, all = 0, st, pass;
    for (i = 0; i < LN_COUNT; i++)
        endX[i][0] = endX[i][1] = endX[i][2] = -1000;
    for (i = 0; i < s_nbar; i++) {
        Bar *b = &s_bar[i];
        float tw = Ui_TextW(WF_SMALL, b->name) + 20, best = 1e9f;
        b->x = b->t < 0 ? s_tx1 - tw + 34 : TlX(b->t < s_tT ? b->t : (float)s_tT);
        b->w = b->t < 0 || b->end < b->t ? tw : TlX(b->end < s_tT ? b->end : (float)s_tT) - b->x;
        if (b->w < tw)
            b->w = tw < 220 ? tw : 220;
        if (b->x + b->w > s_tx1 + 34)
            b->x = s_tx1 + 34 - b->w;
        for (k = 0, b->row = 0; k < 3; k++) {
            if (endX[b->lane][k] + 4 <= b->x) {
                b->row = k;
                best = -1;
                break;
            }
            if (endX[b->lane][k] < best) {
                best = endX[b->lane][k];
                b->row = k;
            }
        }
        if (best >= 0 && best + 4 + 30 < s_tx1 + 34) {
            b->x = best + 4;
            if (b->x + b->w > s_tx1 + 34)
                b->w = s_tx1 + 34 - b->x;
        }
        if (endX[b->lane][b->row] < b->x + b->w)
            endX[b->lane][b->row] = b->x + b->w;
        if (rows[b->lane] < b->row + 1)
            rows[b->lane] = b->row + 1;
    }
    for (i = 0; i < LN_COUNT; i++)
        all += rows[i];
    rowH = all <= 4 ? laneH : (float)(int)(170.0f / all);
    bh = rowH - (rowH > 30 ? 10 : 3);
    if (bh > 32)
        bh = 32;
    st = TlStep(s_tT);
    while ((s_tx1 - s_tx0) * st / s_tT < 58)
        st *= 2;
    for (i = 0; i <= s_tT; i += st) {
        Wk_Fill((float)(int)TlX((float)i), ly - 6, 1, 178, 0x14FFFFFF);
        Wk_Text(WF_CHIP, 0, TlX((float)i) - 40, y + 60, 80, 0xFFA9A6A1, Clock(i));
    }
    Wk_Hit(s_tx0 - 14, y + 48, s_tx1 - s_tx0 + 34, 26, H(C_NEEDLE, 0));
    {
        float top[LN_COUNT];
        for (i = 0; i < LN_COUNT; i++) {
            top[i] = ly;
            Wk_Fill(x + 1, ly, w - 2, 1, 0x1AFFFFFF);
            Wk_Text(WF_SMALL, -1, x + 18, ly + rows[i] * rowH / 2, 126, WK_GREY, k_l[i][g_de]);
            ly += rows[i] * rowH;
        }
        for (pass = 0; pass < 2; pass++)
            for (i = 0; i < s_nbar; i++) {
                const Bar *b = &s_bar[i];
                float by = top[b->lane] + b->row * rowH + (rowH - bh) / 2;
                int hot = Wk_Hot(b->hit), on = b->sel || hot;
                if (on != pass)
                    continue;
                Wk_Fill(b->x, by, b->w, bh, k_g[b->lane]);
                if (s_w->n < WS_MAXITEMS)
                    s_w->it[s_w->n - 1].hit = b->hit;
                Wk_Fill(b->x, by, b->w, 2, k_t[b->lane]);
                if (hot)
                    Wk_Fill(b->x, by, b->w, bh, 0x26FFFFFF);
                if (b->sel) {
                    Wk_Box(b->x - 1, by - 1, b->w + 2, bh + 2, WK_WHITE);
                    Wk_Box(b->x, by, b->w, bh, WK_WHITE);
                }
                Wk_Text(bh < 24 ? WF_CHIP : WF_SMALL, -1, b->x + 9, by + bh / 2 + 1, b->w - 14, WK_WHITE, b->name);
            }
    }
}

static void PlanTab(float x, float y, float w)
{
    float nx, r = x + w - 16, bw;
    const wchar_t *t, *c = Clock((int)s_time);
    int i, est = 0;
    Lanes(x, y, w);
    /* the white line */
    nx = (float)(int)TlX(s_time < s_tT ? s_time : (float)s_tT);
    Wk_Fill(nx - 1, y + 50, 2, 200, WK_WHITE);
    Wk_Fill(nx - 33, y + 47, 66, 24, Wk_Hot(H(C_NEEDLE, 0)) ? WK_RUST : WK_WHITE);
    Wk_Text(WF_KEY, 0, nx - 33, y + 59, 66, 0xFF000000, c);
    Wk_Hit(nx - 36, y + 44, 72, 30, H(C_NEEDLE, 0));
    Wk_Hit(nx - 4, y + 74, 8, 176, H(C_NEEDLE, 0));
    /* buttons */
    t = s_play ? TR(L"Stop", L"Anhalten") : TR(L"Play", L"Abspielen");
    bw = (float)(int)(Ui_TextW(WF_KEY, t) + 52);
    r -= bw;
    Ibtn(r, y + 7, bw, 36, s_play ? WB_ON : WB_STILL, s_play ? IC_CLOSE : IC_PLAY, t, H(C_PLAY, 0));
    if (s_time >= 1.0f && !s_nErr) {
        t = s_m.mode == WM_SURVIVAL ? F(TR(L"Test from wave %d", L"Ab Welle %d testen"), WaveAt(s_time)) : F(TR(L"Test from %s", L"Ab %s testen"), c);
        bw = (float)(int)(Ui_TextW(WF_KEY, t) + 34);
        r -= bw + 8;
        Wk_Button(r, y + 7, bw, 36, WB_RUST, NULL, t, H(C_TESTAT, 0));
    }
    t = TR(L"Preview on the map", L"Vorschau auf der Karte");
    bw = Ui_TextW(WF_KEY, t);
    if (r - bw - 14 > x + 620)
        Wk_Text(WF_KEY, -1, r - bw - 14, y + 25, 0, K_SUB, t);
    for (i = 0; i < s_ngh; i++)
        est |= s_gh[i].state == GH_AWAY;
    for (i = 0; i < s_nbar; i++)
        est |= s_bar[i].lane == LN_WHEN;
    Long(WF_SMALL, x + 18, y + 264, w - 36, 0xFFA9A6A1, s_m.mode == WM_SURVIVAL
            ? TR(L"The waves are estimated: a wave ends when its last enemy is gone. Number and pause: \"Mission \x2026\", settings.",
                 L"Die Wellen sind geschätzt: Eine Welle endet, wenn ihr letzter Gegner weg ist. Anzahl und Pause: „Mission \x2026“, Einstellungen.")
            : s_time >= 1.0f && est
            ? TR(L"Estimated: this is where everybody is if no fight stops them. What stands at \"when \x2026\" can come earlier or later.",
                 L"Geschätzt: Hier ist jeder, wenn ihn kein Kampf aufhält. Was bei „wenn \x2026“ steht, kann früher oder später kommen.")
            : TR(L"Drag the white line: the map shows who is where at that time. Dragging a bar changes its time.",
                 L"Zieh die weiße Linie: Die Karte zeigt, wer zu dieser Zeit wo ist. Balken ziehen ändert die Zeit."));
}

static const wchar_t *Q(const wchar_t *s)
{
    return lstrlenW(s) > 84 ? F(TR(L"\"%.80s\x2026\"", L"„%.80s\x2026“"), s) : F(TR(L"\"%s\"", L"„%s“"), s);
}

static const wchar_t *CondShort(const WmTrigger *t)
{
    const wchar_t *g = t->ref == REF_ALL ? TR(L"all enemies", L"alle Gegner") : Q(Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING);
    switch (t->cond) {
    case WC_START:        return t->repeat ? F(TR(L"every %s", L"alle %s"), SecsShort(t->n)) : t->n ? F(TR(L"after %s", L"nach %s"), SecsShort(t->n)) : TR(L"the mission begins", L"die Mission beginnt");
    case WC_GROUP_DEAD:   return F(t->ref == REF_ALL ? TR(L"%s are destroyed", L"%s zerstört sind") : TR(L"%s is destroyed", L"%s zerstört ist"), g);
    case WC_GROUP_BELOW:  return F(TR(L"%s is below %d %%", L"%s unter %d %% fällt"), g, t->n);
    case WC_PLAYER_IN:    return F(TR(L"you reach %s", L"du %s erreichst"), Q(PtTxt(t->ref)));
    case WC_ENEMY_IN:     return F(TR(L"the enemy holds %s for %s", L"der Gegner %s hält, %s lang"), Q(PtTxt(t->ref)), SecsShort(t->n));
    case WC_PLAYER_HOLDS: return F(TR(L"you hold %s for %s", L"du %s hältst, %s lang"), Q(PtTxt(t->ref)), SecsShort(t->n));
    case WC_PLAYER_DEAD:  return TR(L"you have no units left", L"du keine Einheiten mehr hast");
    case WC_WAVE_DONE:    return F(TR(L"wave %d is done", L"Welle %d geschafft ist"), t->n);
    case WC_GROUP_IN:     return F(TR(L"%s reaches %s", L"%s in %s ankommt"), g, Q(PtTxt(t->n)));
    default:              return F(TR(L"%s passed, %s later", L"%s passiert ist, %s später"), Q(Tr(t->ref) ? Name(Tr(t->ref)->name) : MISSING), SecsShort(t->n));
    }
}

static const wchar_t *ActShort(const WmAction *a)
{
    const wchar_t *g = Gr(a->ref) ? Name(Gr(a->ref)->name) : MISSING;
    switch (a->kind) {
    case WT_SPAWN:          return F(TR(L"%s comes", L"kommt %s"), Q(g));
    case WT_ORDER:          return F(TR(L"order to %s", L"Befehl an %s"), Q(g));
    case WT_MESSAGE:        return a->text[0] ? F(TR(L"message %s", L"Nachricht %s"), Q(W8(a->text))) : TR(L"message", L"Nachricht");
    case WT_OBJECTIVE_ADD:  return F(TR(L"new goal %s", L"neues Ziel %s"), Q(W8(a->text)));
    case WT_OBJECTIVE_DONE: return TR(L"goal done", L"Ziel geschafft");
    case WT_OBJECTIVE_FAIL: return TR(L"goal lost", L"Ziel verloren");
    case WT_POINTS:         return F(TR(L"%+d points", L"%+d Punkte"), a->n);
    case WT_TA_POINTS:      return F(TR(L"%+d aid points", L"%+d Hilfspunkte"), a->n);
    case WT_STRIKE:         return k_strike[a->n == 2 ? 2 : a->n == 1][g_de];
    case WT_TIMER:          return F(TR(L"countdown %s", L"Countdown %s"), Clock(a->n));
    case WT_CAMERA:         return TR(L"camera moves", L"Kamera schwenkt");
    case WT_WIN:            return TR(L"you win", L"hast du gewonnen");
    default:                return TR(L"you lose", L"hast du verloren");
    }
}

#define EV_ROWS 5
static void WhenTab(float x, float y, float w)
{
    int ids[WM_MAXTRIG], n = EvList(ids), i, lines = (n + 1) / 2;
    const wchar_t *t = TR(L"New event", L"Neues Ereignis");
    float bw = (float)(int)(Ui_TextW(WF_KEY, t) + 56), cw = (float)(int)((w - 36 - 20 - 10) / 2);
    Ibtn(x + w - 16 - bw, y + 7, bw, 36, WB_RUST, IC_PLUS, t, H(C_EVNEW, 0));
    s_evTop = Clamp(s_evTop, 0, lines > EV_ROWS ? lines - EV_ROWS : 0);
    if (!n)
        Wk_Para(WF_TXT, x + 24, y + 84, w * 0.6f < 740 ? w * 0.6f : 740, 25, 4, WK_GREY, TR(L"Nothing yet. An event says: when this happens, then do that. For example: when a group is destroyed, then help arrives.",
                L"Noch nichts. Ein Ereignis sagt: Wenn das passiert, dann geschieht jenes. Zum Beispiel: Wenn eine Gruppe zerstört ist, dann kommt Verstärkung."));
    for (i = 0; i < EV_ROWS * 2; i++) {
        const WmTrigger *e = s_evTop * 2 + i < n ? Tr(ids[s_evTop * 2 + i]) : NULL;
        float rx = x + 18 + (i & 1) * (cw + 10), ry = y + 58 + (i / 2) * 44.0f, tx, end = rx + cw - 10;
        const char *pic;
        const wchar_t *a;
        int hit, sel;
        if (!e)
            continue;
        hit = H(C_EV, e->id);
        sel = (s_sel == SL_TRIG && s_selId == e->id) || (s_sel == SL_GROUP && SpawnTrig(s_selId) == e);
        pic = TrPic(e);
        Tile(rx, ry, cw, 38, sel, hit);
        PicIn(pic, rx + 26, ry + 19, 36, 22, WK_WHITE);
        tx = rx + 54;
        if (e->cond == WC_START && (e->n || e->repeat)) {
            int verb = g_de && e->nact && (e->act[0].kind == WT_SPAWN || e->act[0].kind == WT_WIN || e->act[0].kind == WT_LOSE);
            tx += Wk_Text(WF_KEY, -1, tx, ry + 19, 0, sel ? 0xFFFFD9C2 : WK_RUST, F(e->repeat ? TR(L"Every %s%s", L"Alle %s%s") : TR(L"After %s%s", L"Nach %s%s"), SecsShort(e->n), verb ? L"" : L":")) + 6;
        }
        else {
            tx += Wk_Text(WF_KEY, -1, tx, ry + 19, 0, sel ? 0xFFFFD9C2 : WK_RUST, e->repeat ? TR(L"Whenever", L"Immer wenn") : TR(L"When", L"Wenn")) + 6;
            tx += Wk_Text(WF_KEY, -1, tx, ry + 19, (end - tx) * 0.58f, WK_WHITE, F(L"%s,", CondShort(e))) + 6;
            tx += Wk_Text(WF_KEY, -1, tx, ry + 19, 0, sel ? 0xFFFFD9C2 : WK_RUST, TR(L"then", L"dann")) + 6;
        }
        a = !e->nact ? TR(L"nothing yet", L"noch nichts") : e->nact > 1 ? F(TR(L"%s, %d more", L"%s, %d weitere"), ActShort(&e->act[0]), e->nact - 1) : ActShort(&e->act[0]);
        Wk_Text(WF_KEY, -1, tx, ry + 19, end - tx > 1 ? end - tx : 1, e->nact ? WK_WHITE : WK_RED, a);
    }
    s_sc[SC_EV].top = s_evTop;
    ScrollBar(SC_EV, x + w - 16, y + 58, EV_ROWS * 44.0f - 6, lines, EV_ROWS);
}

/* bottom plate: victory and defeat */
enum { WK_ALL, WK_HOLD, WK_REACH, WK_TIME, WK_ARRIVE, WK_GROUP, WK_NONE, WINK_COUNT };

static int WinKind(void)
{
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1);
    if (!t)
        return WK_NONE;
    if (TrTime(t) >= 0)
        return WK_TIME;
    return t->cond == WC_GROUP_DEAD ? (t->ref == REF_ALL ? WK_ALL : WK_GROUP) : t->cond == WC_PLAYER_HOLDS ? WK_HOLD :
           t->cond == WC_PLAYER_IN ? WK_REACH : t->cond == WC_GROUP_IN ? WK_ARRIVE : -1;
}

static void EndTab(float x, float y, float w)
{
    static Txt2 k_w[WINK_COUNT] = { { L"All enemies destroyed", L"Alle Gegner zerstört" }, { L"Zone held", L"Zone gehalten" },
        { L"Zone reached", L"Zone erreicht" }, { L"Survived the time", L"Zeit überstanden" }, { L"Group arrived", L"Gruppe angekommen" },
        { L"Group destroyed", L"Gruppe zerstört" }, { L"All waves beaten", L"Alle Wellen geschafft" } };
    static const char *const k_p[WINK_COUNT] = { "InGame_KillUnit_Default", "SelectRole_Armor", "OrderPalette_Move", "OrderPalette_HoldFire", "OrderPalette_EnterTransport",
                                                 "OrderPalette_AttackGround", "OrderPalette_GroundSupport" };
    const WmTrigger *t = EndTrig(WT_WIN, -1, -1), *l;
    int i, n = 0, now = WinKind(), surv = s_m.mode == WM_SURVIVAL, list[WINK_COUNT];
    float lw = (float)(int)(w * 0.47f), tw, rx, rw, half;
    for (i = 0; i < WINK_COUNT; i++)
        if ((i != WK_ALL || s_allOk == 1) && (i != WK_NONE || surv))
            list[n++] = i;
    /* left: victory */
    Wk_Text(WF_KEY, -1, x + 20, y + 65, lw, WK_RUST, TR(L"When have you won?", L"Wann hast du gewonnen?"));
    if (t)
        Link_(WF_SMALL, 1, x + 20, y + 65, lw - 36, TR(L"+ Something else also happens", L"+ Dann passiert noch etwas"), H(C_TRIG, t->id));
    i = n > 6 ? 4 : 3;
    tw = (float)(int)((lw - 36 - (i - 1) * 8) / i);
    {
        int cols = i;
        for (i = 0; i < n; i++) {
            float tx = x + 20 + (i % cols) * (tw + 8), ty = y + 82 + (i / cols) * 48.0f;
            int hit = H(C_WINK, list[i]), narrow = tw < 200;
            Tile(tx, ty, tw, 42, list[i] == now, hit);
            if (!narrow)
                Wk_Icon(k_p[list[i]], tx + 22, ty + 21, 22, WK_WHITE);
            Wk_Text(narrow ? WF_CHIP : WF_SMALL, narrow ? 0 : -1, tx + (narrow ? 4 : 42), ty + 21, tw - (narrow ? 8 : 48), WK_WHITE, k_w[list[i]][g_de]);
        }
    }
    s_px = x + 20;
    s_pw = lw - 36;
    s_py = y + 184;
    if (t)
        CondRows(t, SLOT_WIN);
    else if (surv)
        Num(TR(L"How many waves", L"Wie viele Wellen"), H(C_MVAL, MV_WAVES * 2), H(C_MVAL, MV_WAVES * 2 + 1), s_m.waves ? F(L"%d", s_m.waves) : TR(L"endless", L"endlos"));
    else
        Txt(TR(L"Not chosen yet. Click one of the six.", L"Noch nicht gewählt. Klick eins davon an."), WK_RED);
    if (now < 0)
        Txt(TR(L"This mission has a special victory.", L"Diese Mission hat einen besonderen Sieg."), K_SUB);
    rx = x + lw + 14;
    rw = w - lw - 34;
    half = (float)(int)(rw * 0.47f);
    Wk_Fill(rx - 12, y + 58, 1, BP_H - 72, 0x24FFFFFF);
    Wk_Text(WF_KEY, -1, rx + 8, y + 65, rw, WK_RUST, TR(L"When have you lost?", L"Wann hast du verloren?"));
    for (i = 0; i < 3; i++) {
        static Txt2 k_l[3] = { { L"No units left", L"Keine Einheiten mehr" }, { L"Enemy takes a zone", L"Gegner nimmt eine Zone" }, { L"You lose a group", L"Du verlierst eine Gruppe" } };
        float ry = y + (i == 0 ? 80 : i == 1 ? 126 : 218);
        l = LoseTrig(i);
        s_px = rx + 8;
        s_pw = half - 16;
        s_py = ry + 4;
        Switch(k_l[i][g_de], surv && i == 0 ? 1 : surv && i == 1 ? s_m.holdZone != 0 : l != NULL, H(C_LOSEK, i));
        s_px = rx + half + 8;
        s_pw = rw - half - 8;
        s_py = ry;
        if (surv && i == 1 && s_m.holdZone)
            SlotRow(TR(L"Zone", L"Zone"), SLOT_HOLD, 1);
        else if (l)
            CondRows(l, 20 + 20 * i);
    }
}

/* bottom plate: check */
#define PR_ROWS 5
static void CheckTab(float x, float y, float w)
{
    int i, k, n = 0, ex = WmExtra(), idx[N(s_prob) + 1], pass;
    if (ex)
        idx[n++] = -1;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < s_nProb; i++)
            if (s_prob[i].tip == pass)
                idx[n++] = i;
    if (!s_nErr && !ex) {
        const wchar_t *t = TR(L"Test the mission", L"Mission testen");
        float bw = (float)(int)(Ui_TextW(WF_KEY, t) + 56);
        Ibtn(x + w - 16 - bw, y + 7, bw, 36, WB_RUST, IC_PLAY, t, H(C_TEST, 0));
    }
    if (!n) {
        Glyph_(IC_CHECK, WZ_BIG, x + 46, y + 100, WK_LIME);
        Wk_Text(WF_ROW, -1, x + 80, y + 92, w - 100, WK_LIME, TR(L"Everything is fine", L"Alles in Ordnung"));
        Wk_Text(WF_KEY, -1, x + 80, y + 118, w - 100, WK_GREY, TR(L"Nothing is missing. You can test and share the mission.", L"Es fehlt nichts. Du kannst die Mission testen und teilen."));
        return;
    }
    s_prTop = Clamp(s_prTop, 0, n > PR_ROWS ? n - PR_ROWS : 0);
    for (k = 0; k < PR_ROWS && s_prTop + k < n; k++) {
        float ry = y + 56 + k * 38.0f;
        int tip, hit;
        i = idx[s_prTop + k];
        tip = i >= 0 && s_prob[i].tip;
        hit = i < 0 ? 0 : H(C_PROB, i);
        Tile(x + 18, ry, w - 52, 33, 0, hit ? hit : WSH_PANEL);
        Wk_Fill(x + 18, ry, 4, 33, tip ? WK_GOLD : WK_RED);
        Wk_Text(WF_SMALL, -1, x + 34, ry + 16, 80, tip ? WK_GOLD : WK_RED, tip ? TR(L"Hint", L"Tipp") : TR(L"Missing", L"Fehlt"));
        Long(WF_KEY, x + 104, ry + 16, w - 52 - 210, WK_WHITE, i < 0 ? s_wmWhy[0] ? s_wmWhy : TR(L"The mission cannot be played yet.", L"Die Mission lässt sich noch nicht spielen.") : s_prob[i].text);
        if (hit)
            Wk_Text(WF_KEY, 1, x + 18, ry + 16, w - 66, Wk_Hot(hit) ? WK_WHITE : WK_RUST, TR(L"go there \x203A", L"hingehen \x203A"));
    }
    s_sc[SC_PROB].top = s_prTop;
    ScrollBar(SC_PROB, x + w - 20, y + 56, PR_ROWS * 38.0f - 5, n, PR_ROWS);
    Long(WF_SMALL, x + 18, y + 264, w - 36, 0xFFA9A6A1, TR(L"Click a line and the editor takes you to the place. Hints are only advice, the mission can be played anyway.",
            L"Klick auf eine Zeile, dann bringt dich der Editor zu der Stelle. Tipps sind nur ein Rat, spielbar ist die Mission trotzdem."));
}

/* the plate with its four tabs */
static void Bottom(void)
{
    static Txt2 k_t[TB_COUNT] = { { L"Timeline", L"Zeitplan" }, { L"When \x2026 then \x2026", L"Wenn \x2026 dann \x2026" }, { L"Victory and defeat", L"Sieg und Niederlage" }, { L"Check", L"Prüfen" } };
    float x = BP_X, y = BpY(), w = s_vw - 16 - BP_X, tx;
    int i, e = s_nErr + WmExtra(), f = s_vw < 1700 ? WF_KEY : WF_TXT;
    Wk_Hit(0, s_vh - 265, 330, 265, WSH_GAME);
    Wk_Hit(x, y, w, BP_H, WSH_PANEL);
    Wk_Plate(x, y, w, BP_H, WK_PLATE);
    Wk_Fill(x + 1, y + 48, w - 2, 1, 0xFF4C4A4D);
    PlanScale(x, w);
    for (i = 0, tx = x + 4; i < TB_COUNT; i++) {
        int hit = H(C_TAB, i), badge = i == TB_CHECK && e;
        float pad = s_vw < 1700 ? 15.0f : 24.0f, tw = Ui_TextW(f, k_t[i][g_de]), cw = (float)(int)(tw + 2 * pad + (badge ? 32 : 0)), g = Wk_Glow(hit);
        if (s_tab == i)
            Wk_Grad(tx, y + 4, cw, 44, WG_ON, 1);
        else if (g > 0)
            Wk_Grad(tx, y + 4, cw, 44, WG_STILL_HOT, g);
        Wk_Text(f, -1, tx + pad, y + 26, 0, s_tab == i || g > 0.4f ? WK_WHITE : 0xFFBDBAB5, k_t[i][g_de]);
        if (badge)
            Badge(tx + pad + tw + 10, y + 26, e, WK_RED);
        Wk_Hit(tx, y + 4, cw, 44, hit);
        tx += cw + 2;
    }
    if (s_tab == TB_PLAN)
        PlanTab(x, y, w);
    else if (s_tab == TB_WHEN)
        WhenTab(x, y, w);
    else if (s_tab == TB_END)
        EndTab(x, y, w);
    else
        CheckTab(x, y, w);
}

/* share, test run, all of it */
static void WinShare(void)
{
    float w = 760, h = 440, x = (float)(int)((s_vw - w) / 2), y = (float)(int)((s_vh - h) * 0.42f), lw = w - 52, cy;
    const wchar_t *t;
    int n;
    Wk_Fill(0, 0, s_vw, s_vh, 0xA0000000);
    Wk_Hit(0, 0, s_vw, s_vh, WSH_PANEL);
    Wk_Plate(x, y, w, h, WK_SOLID);
    Wk_Grad(x + 2, y + 2, w - 4, 54, WG_HEAD, 1);
    Wk_Text(WF_SUB, -1, x + 26, y + 30, lw - 60, WK_WHITE, TR(L"Share your mission", L"Deine Mission teilen"));
    Glyph_(IC_CLOSE, WZ_MARK, x + w - 32, y + 29, Wk_Hot(H(C_WX, 0)) ? WK_WHITE : WK_SOFT);
    Wk_Hit(x + w - 54, y + 8, 44, 42, H(C_WX, 0));
    x += 26;
    cy = y + 78;
    if (!s_have || !s_share.code) {
        Wk_Para(WF_TXT, x, cy, lw, 25, 4, WK_GREY, TR(L"This mission cannot be turned into a code. Use the file instead.", L"Aus dieser Mission lässt sich kein Code machen. Nimm die Datei."));
        Wk_Button(x, cy + 40, 0, 42, WB_RUST, NULL, TR(L"Show as a file", L"Als Datei zeigen"), H(C_FILE, 0));
    } else {
        static wchar_t s_prev[420];
        Wk_Para(WF_TXT, x, cy, lw, 25, 2, WK_GREY, TR(L"Send this code to a friend, for example on Discord. Your friend pastes it and can play at once. WicFix is needed there too.",
                L"Schick diesen Code einem Freund, zum Beispiel über Discord. Er fügt ihn bei sich ein und kann sofort spielen. WicFix braucht er auch."));
        Wk_Fill(x, y + 134, lw, 142, 0xFF000000);
        Wk_Box(x, y + 134, lw, 142, 0xFF6D6B69);
        for (n = 0; n < 418 && s_share.code[n]; n++)
            s_prev[n] = (wchar_t)(unsigned char)s_share.code[n];
        s_prev[n] = 0;
        Wk_Para(WF_KEY, x + 14, y + 154, lw - 28, 22, 5, WK_LIME, s_prev);
        cy = y + 292;
        n = (int)Wk_Button(x, cy, 0, 42, WB_MAIN, NULL, TR(L"Copy the code", L"Code kopieren"), H(C_COPY, 0));
        Wk_Button(x + n + 10, cy, 0, 42, WB_STILL, NULL, TR(L"Show as a file", L"Als Datei zeigen"), H(C_FILE, 0));
        t = s_nErr + WmExtra() ? TR(L"Something is still missing in this mission, it cannot be played yet.", L"In dieser Mission fehlt noch etwas, sie ist noch nicht spielbar.")
            : s_share.len <= SH_DISCORD ? F(TR(L"%d letters, fits into one Discord message.", L"%d Zeichen, passt in eine Discord-Nachricht."), s_share.len)
                                        : F(TR(L"%d letters, too long for one Discord message. Better send the file.", L"%d Zeichen, zu lang für eine Discord-Nachricht. Schick lieber die Datei."), s_share.len);
        Wk_Text(WF_SMALL, -1, x, cy + 60, lw, s_nErr + WmExtra() ? WK_RED : s_share.len <= SH_DISCORD ? K_SUB : WK_GOLD, t);
        Wk_Text(WF_KEY, -1, x, cy + 98, 110, WK_GREY, TR(L"Made by", L"Gemacht von"));
        TextField(x + 116, cy + 79, 260, 38, TF_AUTHOR, W8(s_m.author), TR(L"your name, if you like", L"dein Name, wenn du magst"));
    }
    Link_(WF_KEY, 1, x, y + h - 50, lw, TR(L"Paste a code from a friend", L"Code von einem Freund einfügen"), H(C_PAGE, XW_CODE));
}

static void TestBar(void)
{
    const WmStatus *st = Wm_Status();
    const wchar_t *t = st->phase == 2 ? TR(L"Test: won", L"Test: gewonnen") : st->phase == 3 ? TR(L"Test: lost", L"Test: verloren") : TR(L"Test is running", L"Test läuft");
    const wchar_t *b = TR(L"Back to the editor", L"Zurück zum Editor"), *a = TR(L"Again", L"Nochmal");
    float wa = (float)(int)(Ui_TextW(WF_KEY, a) + 35), wb = (float)(int)(Ui_TextW(WF_KEY, b) + 35), w = (float)(int)(Ui_TextW(WF_KEY, t) + wa + wb + 58), x = s_vw - w - 14, y = 34;
    Wk_Hit(x, y, w, 50, WSH_PANEL);
    Wk_Plate(x, y, w, 50, 0xEC0B0B0C);
    Wk_Text(WF_KEY, -1, x + 18, y + 25, 0, st->phase == 2 ? WK_LIME : st->phase == 3 ? WK_RED : WK_WHITE, t);
    Wk_Button(x + w - 8 - wb, y + 8, wb, 34, WB_RUST, NULL, b, H(C_BACK, 0));
    Wk_Button(x + w - 16 - wb - wa, y + 8, wa, 34, WB_STILL, NULL, a, H(C_AGAIN, 0));
}

static void PageBuild(void);             /* editnew.inc */
static void ToolTip(void);               /* edittip.inc */
static void HoverTip(void);

static void XBuild(WsFrame *w)
{
    s_w = w;
    s_vw = w->vw;
    s_vh = w->vh;
    memset(s_sc, 0, sizeof(s_sc));
    Wk_Begin(w);
    w->world = s_view == XV_MAP;
    w->toastY = s_view == XV_MAP && !s_win ? 84 : s_view == XV_TEST ? 0 : 76;
    if (s_view == XV_TEST) {
        TestBar();
        return;
    }
    if (s_view == XV_PAGE) {
        PageBuild();
        HoverTip();
        return;
    }
    PlanScale(BP_X, s_vw - 16 - BP_X);
    Symbols();
    Hand();
    Bottom();
    LeftPlate();
    if (s_sel == SL_NONE)
        Guide();
    else
        Card();
    TopBar();
    if (!s_win && !s_menu)
        ToolTip();
    if (s_menu)
        MenuList();
    if (s_win == XW_SHARE)
        WinShare();
    HoverTip();
}
