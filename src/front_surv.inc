/* part of front.c: survival page */

static UiRow s_sr[UI_MAXROWS];
static int s_nsr;

static const UiRow *Sr(int id)
{
    int i;
    for (i = 0; i < s_nsr; i++)
        if (s_sr[i].id == id)
            return &s_sr[i];
    return NULL;
}
static int SrPos(int id) { const UiRow *r = Sr(id); return r ? r->pos : 0; }

static int SurvRow(const UiRow *r)
{
    if (r->kind == UR_HEAD)
        return 1;
    return r->kind != UR_NOTE && r->id != SR_MAP && r->id != SR_BEST && r->id != SR_BESTDUO && r->id != SR_START && r->id != SR_DUO && r->id != SR_QUIT
        && r->id != SR_STATE && r->id != SR_LAST && r->id != SR_COPY && r->id != SR_PASTE && r->id != SR_CHAL && r->id != SR_CHALSTART && r->id != SR_CHALDROP;
}

static void SurvMaps(float x, float y, float w, float h)
{
    int i, n = Map_Count(), sel = SrPos(SR_MAP), cols = 3, rows = (n + cols - 1) / cols;
    float gap = 8, tw = (w - 48 - gap * (cols - 1)) / cols, th = (h - 64 - 20) / (rows ? rows : 1) - gap;
    Wk_Plate(x, y, w, h, WK_PLATE);
    Wk_Text(WF_SUB, -1, x + 24, y + 35, 300, WK_WHITE, TR(L"Choose a map", L"Karte wählen"));
    Wk_Text(WF_KEY, 1, x + 300, y + 36, w - 324, WK_SOFT, TR(L"in green: your best result", L"in Grün: deine beste Leistung"));
    for (i = 0; i < n; i++) {
        const MapInfo *mi = Map_Get(i);
        float tx = x + 24 + (i % cols) * (tw + gap), ty = y + 64 + (i / cols) * (th + gap), g = Wk_Glow(H_SMAP + i), v = i == sel ? 1.0f : 0.62f + 0.38f * g;
        int c = (int)(255 * v), pic = Art_MissionSmall(mi->folder), best;
        if (!pic || Art_Ready(pic) < 0)
            pic = Art_Overview(mi->folder);
        Wk_Img(pic, tx, ty, tw, th, 0.5f, 0.4f, 0xFF000000 | c << 16 | c << 8 | c);
        Wk_Ramp(tx, ty + th - 48, tw, 48, WR_DOWN, 0xF0000000);
        Wk_Box(tx, ty, tw, th, i == sel ? WK_WHITE : g > 0.4f ? 0xFFE0C0B0 : 0xFF6E6B68);
        if (i == sel)
            Wk_Box(tx - 1, ty - 1, tw + 2, th + 2, WK_WHITE);
        Wk_TextS(WF_KEY, -1, tx + 9, ty + th - 14, tw - 16, i == sel || g > 0.4f ? WK_WHITE : WK_TEXT, mi->name[g_de != 0]);
        best = Survival_Best(i, NULL);
        if (best) {
            wchar_t t[24];
            float cw;
            _snwprintf(t, NEL(t) - 1, best == 1 ? TR(L"%d wave", L"%d Welle") : TR(L"%d waves", L"%d Wellen"), best);
            t[NEL(t) - 1] = 0;
            cw = Ui_TextW(WF_SMALL, t) + 14;
            Wk_Fill(tx + tw - cw - 1, ty + 1, cw, 22, 0xCC000000);
            Wk_Text(WF_SMALL, 0, tx + tw - cw - 1, ty + 12, cw, WK_LIME, t);
        }
        Wk_Hit(tx, ty, tw + gap, th + gap, H_SMAP + i);
    }
}

static void SurvWaves(float x, float y, float w, float h)
{
    static const int k_n[5] = { 5, 10, 15, 20, 0 };
    const UiRow *rw = Sr(SR_WAVES), *rg = Sr(SR_GROWTH), *rb = Sr(SR_BOSS);
    int i, n = rw ? k_n[rw->pos < 0 || rw->pos > 4 ? 0 : rw->pos] : 0, all = n ? n : 20, boss = rb && (rb->flags & URF_ON);
    double grow = rg ? 1 + _wtoi(rg->value) / 100.0 : 1.15, top = 0, b[20];
    static float s_h[20];
    float bw = (w - 48 + 4) / (all + (n ? 0 : 1)), bh = h - 92;
    static float s_last;
    float k = (s_now - s_last) * 10;
    s_last = s_now;
    if (k < 0 || k > 1)
        k = 1;
    for (i = 0; i < all; i++) {
        b[i] = pow(grow, i) * ((i + 1) % 5 ? 1.0 : 1.5);
        if (b[i] > top)
            top = b[i];
    }
    Wk_Plate(x, y, w, h, WK_PLATE);
    Wk_Text(WF_VAL, -1, x + 24, y + 28, w - 48, WK_WHITE, TR(L"This is how the waves grow", L"So wachsen die Wellen"));
    if (w > 700)
        Wk_Text(WF_KEY, 1, x + 300, y + 28, w - 324, WK_RUST, boss ? TR(L"every fifth: elite units, then supplies", L"jede fünfte: Elite-Einheiten, danach Nachschub") : TR(L"every fifth is a big one", L"jede fünfte ist besonders groß"));
    for (i = 0; i < all; i++) {
        float bx = x + 24 + i * bw, by = y + h - 34;
        wchar_t t[8];
        int big = (i + 1) % 5 == 0;
        s_h[i] += ((float)(b[i] / top) - s_h[i]) * k;
        Wk_Grad(bx, by - 6 - bh * s_h[i], bw - 4, 6 + bh * s_h[i], big ? WG_RUST_HOT : WG_STILL_HOT, 1);
        Wk_Box(bx, by - 6 - bh * s_h[i], bw - 4, 6 + bh * s_h[i], big ? 0xFFE0A080 : 0xFF6E6B68);
        _snwprintf(t, 7, L"%d", i + 1);
        t[7] = 0;
        Wk_Text(WF_SMALL, 0, bx - 6, by + 15, bw + 8, big ? WK_RUST : WK_SOFT, t);
    }
    if (!n)
        Wk_Text(WF_TITLE, 0, x + 24 + all * bw, y + h - 44, bw - 4, WK_WHITE, L"\x2026");
}

static void SurvSeg(float x, float y, float w, const wchar_t *label, int n, const wchar_t *const *text, int sel, int hit)
{
    float lw = w > 700 ? 206.0f : 150.0f;
    Wk_Text(WF_VAL, -1, x, y + 20, lw - 10, WK_TEXT, label);
    Wk_Seg(x + lw, y, w - lw, 40, n, text, sel, hit, 0);
}

static void PageSurvival(void)
{
    static const wchar_t *const k_pre[2][3] = { { L"Easy", L"Normal", L"Hard" }, { L"Leicht", L"Mittel", L"Hart" } };
    static const wchar_t *const k_wav[2][5] = { { L"5", L"10", L"15", L"20", L"endless" }, { L"5", L"10", L"15", L"20", L"endlos" } };
    static const wchar_t *const k_goal[2][2] = { { L"Just survive", L"Hold the position" }, { L"Nur überleben", L"Stellung halten" } };
    const wchar_t *side[2];
    float a = Ease((s_now - s_t0) * 4), lw = 712, x = M + lw + 32, w = s_vw - M - x, y, bw;
    const UiRow *r, *q;
    const MapInfo *mi;
    int west, playing;
    wchar_t t[200], up[96];
    s_nsr = Menu_PageRows(PG_SURVIVAL, s_sr);
    mi = Map_Get(SrPos(SR_MAP));
    r = Sr(SR_SIDE);
    west = r && !r->pos ? wcscmp(r->value, L"NATO") != 0 : 1;
    side[0] = west ? L"USA" : L"NATO";
    side[1] = TR(L"Soviet Union", L"Sowjetunion");
    playing = Sr(SR_STATE) != NULL;
    MapBack(mi ? mi->folder : "");
    Wk_Fade(a);
    SurvMaps(M, 96, lw, s_vh - 96 - 60);

    Wk_TextS(WF_INFO, -1, x, 116, w, WK_RUST, TR(L"Survival: every wave is stronger than the last", L"Überleben: Jede Welle ist stärker als die letzte"));
    Wk_Upper(up, NEL(up), mi ? mi->name[g_de != 0] : L"");
    Wk_TextS(Ui_TextW(WF_BIG, up) <= w ? WF_BIG : Ui_TextW(WF_HEAD, up) <= w ? WF_HEAD : WF_TITLE, -1, x, 172, w, WK_WHITE, up);
    r = Sr(SR_BEST);
    if (r) {
        _snwprintf(t, NEL(t) - 1, TR(L"Best result here: %s", L"Beste Leistung hier: %s"), r->value);
        t[NEL(t) - 1] = 0;
        Wk_TextS(WF_INFO, -1, x, 226, w, Survival_Best(SrPos(SR_MAP), NULL) ? WK_LIME : WK_GREY, t);
    }
    y = 256;
    if (s_rules) {
        Wk_Plate(x, y, w, s_vh - 60 - y, WK_SOLID);
        Wk_Hit(x, y, w, s_vh - 60 - y, H_PLATE);
        Wk_Text(WF_SUB, -1, x + 24, y + 38, w - 240, WK_WHITE, TR(L"All settings", L"Alle Einstellungen"));
        Wk_Button(x + w - 24 - 160, y + 16, 160, 42, WB_MAIN, NULL, TR(L"Done", L"Fertig"), H_RULES);
        FormBegin(PG_SURVIVAL, SurvRow);
        Form(x + 24, y + 74, w - 48, s_vh - 60 - y - 74 - 20);
    } else {
        Wk_Plate(x, y, w, 314, WK_PLATE);
        SurvSeg(x + 24, y + 24, w - 48, TR(L"Difficulty", L"Wie schwer"), 3, k_pre[g_de != 0], SrPos(SR_PRESET) - 1, H_SPRE);
        SurvSeg(x + 24, y + 78, w - 48, TR(L"Waves", L"Wellen"), 5, k_wav[g_de != 0], SrPos(SR_WAVES), H_SWAVES);
        SurvSeg(x + 24, y + 132, w - 48, TR(L"Goal", L"Ziel"), 2, k_goal[g_de != 0], SrPos(SR_GOAL), H_SGOAL);
        SurvSeg(x + 24, y + 186, w - 48, TR(L"Your side", L"Deine Seite"), 2, side, SrPos(SR_SIDE), H_SSIDE);
        bw = Wk_Button(x + 24, y + 250, 0, 40, WB_STILL, NULL, TR(L"All settings \x2026", L"Alle Einstellungen \x2026"), H_RULES);
        r = Sr(SR_PAUSE);
        q = Sr(SR_AP);
        _snwprintf(t, NEL(t) - 1, TR(L"%s pause \xB7 %s points \xB7 %s", L"%s Pause \xB7 %s Punkte \xB7 %s"), r ? r->value : L"", q ? q->value : L"",
                   SrPos(SR_PRESET) ? TR(L"ready-made", L"fertige Auswahl") : TR(L"your own choice", L"eigene Auswahl"));
        t[NEL(t) - 1] = 0;
        Wk_Text(WF_KEY, -1, x + 24 + bw + 18, y + 270, w - 66 - bw, WK_GREY, t);
        y += 314 + 16;
        SurvWaves(x, y, w, 184);
        y += 184 + 16;
        r = Sr(SR_START);
        q = Sr(SR_DUO);
        bw = (float)(int)((w - 16) * 0.56f);
        Wk_Button(x, y, bw, 76, !r || (r->flags & URF_NA) ? WB_NA : r->flags & URF_ARMED ? WB_ARMED : WB_MAIN, NULL,
                  r && (r->flags & URF_ARMED) ? TR(L"Really?", L"Wirklich?") : playing ? TR(L"Start again", L"Neu starten") : TR(L"Play alone", L"Allein starten"), H_SSTART);
        Wk_Button(x + bw + 16, y, w - bw - 16, 76, !q || (q->flags & URF_NA) ? WB_NA : WB_RUST, NULL, TR(L"Play for two", L"Zu zweit spielen"), H_SDUO);
        y += 76 + 16;
        if (y + 100 < s_vh - 60) {           /* the challenge */
            float h = s_vh - 60 - y, by = y + h - 24 - 40, dx;
            const UiRow *c = Sr(SR_CHAL), *cp = Sr(SR_COPY);
            Wk_Plate(x, y, w, h, WK_PLATE);
            if (c) {
                const UiRow *mine = Sr(SR_LAST);
                _snwprintf(t, NEL(t) - 1, mine ? TR(L"Challenge: beat %s. Your best try: %s", L"Herausforderung: Schlag %s. Dein bester Versuch: %s")
                                               : TR(L"Challenge: beat %s", L"Herausforderung: Schlag %s"), c->value, mine ? mine->value : L"");
                t[NEL(t) - 1] = 0;
                Wk_Text(WF_VAL, -1, x + 24, y + 28, w - 48, WK_GOLD, t);
                r = Sr(SR_CHALSTART);
                dx = Wk_Button(x + 24, by, 0, 40, r && (r->flags & URF_ARMED) ? WB_ARMED : WB_RUST, NULL, TR(L"Accept", L"Annehmen"), H_SCHAL) + 12;
                dx += Wk_Button(x + 24 + dx, by, 0, 40, WB_STILL, NULL, TR(L"Delete", L"Löschen"), H_SCHALDROP) + 16;
                Wk_Text(WF_KEY, -1, x + 24 + dx, by + 20, w - 48 - dx, WK_GREY, c->desc);
            } else {
                Wk_Text(WF_VAL, -1, x + 24, y + 28, w - 48, WK_WHITE, TR(L"Challenge friends: the same waves, who gets further?", L"Freunde herausfordern: dieselben Wellen, wer kommt weiter?"));
                dx = Wk_Button(x + 24, by, 0, 40, WB_STILL, NULL, TR(L"Insert a code", L"Code einfügen"), H_SPASTE) + 12;
                Wk_Button(x + 24 + dx, by, 0, 40, !cp || (cp->flags & URF_NA) ? WB_NA : WB_STILL, NULL,
                          TR(L"Copy my last game", L"Letzte Runde kopieren"), H_SCOPY);
            }
        }
    }
    Wk_Fade(1);
    Wk_Head(WTAB_SURVIVAL, TR(L"Back", L"Zurück"), EscName());
}

static int SurvPress(int hit)                /* 1 = it was ours */
{
    static const struct { int hit, n, row, add; } k_seg[] = { { H_SPRE, 3, SR_PRESET, 1 }, { H_SWAVES, 5, SR_WAVES, 0 }, { H_SGOAL, 2, SR_GOAL, 0 }, { H_SSIDE, 2, SR_SIDE, 0 } };
    static const struct { int hit, row; } k_run[] = { { H_SSTART, SR_START }, { H_SCHAL, SR_CHALSTART }, { H_SCHALDROP, SR_CHALDROP },
                                                     { H_SPASTE, SR_PASTE }, { H_SCOPY, SR_COPY }, { H_SDUO, SR_DUO } };
    int i;
    if (hit >= H_SMAP && hit < H_SMAP + 0x40) {
        Menu_PageAct(PG_SURVIVAL, SR_MAP, UO_SET, hit - H_SMAP);
        return 1;
    }
    for (i = 0; i < NEL(k_seg); i++)
        if (hit >= k_seg[i].hit && hit < k_seg[i].hit + k_seg[i].n) {
            Menu_PageAct(PG_SURVIVAL, k_seg[i].row, UO_SET, hit - k_seg[i].hit + k_seg[i].add);
            return 1;
        }
    for (i = 0; i < NEL(k_run); i++)
        if (hit == k_run[i].hit) {
            Menu_PageAct(PG_SURVIVAL, k_run[i].row, UO_RUN, 0);
            return 1;
        }
    return 0;
}
