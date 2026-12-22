/* widgets for the full screen pages */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "wicfix.h"
#include "wskit.h"

static WsFrame *s_w;
static float s_fade = 1.0f;

static DWORD Fade(DWORD c) { return s_fade >= 1.0f ? c : (c & 0x00FFFFFF) | (DWORD)((c >> 24) * s_fade + 0.5f) << 24; }
static DWORD WithA(DWORD c, float a) { return (c & 0x00FFFFFF) | (DWORD)((c >> 24) * (a < 0 ? 0 : a > 1 ? 1 : a) + 0.5f) << 24; }

void Wk_Fade(float a) { s_fade = a < 0 ? 0 : a > 1 ? 1 : a; }

/* a glow for every widget the mouse was on lately */
static struct { int hit; float v; } s_glow[24];
static float s_last;

void Wk_Begin(WsFrame *w)
{
    float dt = w->now - s_last;
    int i;
    s_w = w;
    s_fade = 1.0f;
    s_last = w->now;
    if (dt < 0 || dt > 0.25f)
        dt = 0.25f;
    for (i = 0; i < 24; i++) {
        if (!s_glow[i].hit)
            continue;
        s_glow[i].v += (s_glow[i].hit == w->hot ? 1.0f : -1.0f) * dt * 7.0f;
        if (s_glow[i].v > 1.0f)
            s_glow[i].v = 1.0f;
        if (s_glow[i].v <= 0.0f)
            s_glow[i].hit = 0;
    }
}

float Wk_Glow(int hit)
{
    int i, k = -1;
    if (hit <= 0)
        return 0;
    for (i = 0; i < 24; i++) {
        if (s_glow[i].hit == hit)
            return s_glow[i].v;
        if (!s_glow[i].hit)
            k = i;
    }
    if (hit == s_w->hot && k >= 0) {
        s_glow[k].hit = hit;
        s_glow[k].v = 0.05f;
    }
    return hit == s_w->hot ? 0.05f : 0;
}

int Wk_Hot(int hit) { return hit > 0 && s_w->hot == hit; }

/* simple parts */
WsItem *Wk_It(int kind, float x, float y, float w, float h, DWORD col, int hit)
{
    static WsItem s_none;
    WsItem *i = s_w->n < WS_MAXITEMS ? &s_w->it[s_w->n++] : &s_none;
    memset(i, 0, sizeof(*i));
    i->kind = (BYTE)kind;
    i->x = x;
    i->y = y;
    i->w = w;
    i->h = h;
    i->col = Fade(col);
    i->hit = hit;
    i->fx = i->fy = 0.5f;
    return i;
}

void Wk_Fill(float x, float y, float w, float h, DWORD col) { Wk_It(WI_FILL, x, y, w, h, col, 0); }
void Wk_Box(float x, float y, float w, float h, DWORD col) { Wk_It(WI_BOX, x, y, w, h, col, 0); }
void Wk_Grad(float x, float y, float w, float h, int style, float a) { Wk_It(WI_GRAD, x, y, w, h, WithA(0xFFFFFFFF, a), 0)->style = (BYTE)style; }
void Wk_Ramp(float x, float y, float w, float h, int style, DWORD col) { Wk_It(WI_RAMP, x, y, w, h, col, 0)->style = (BYTE)style; }
void Wk_Hit(float x, float y, float w, float h, int hit) { Wk_It(WI_HIT, x, y, w, h, 0, hit); }
void Wk_Clip(float x, float y, float w, float h) { Wk_It(WI_CLIP, x, y, w, h, 0, 0); }

static float Put(int font, int align, float x, float y, float w, DWORD col, const wchar_t *s, int shadow)
{
    int n = lstrlenW(s) + 1;
    float tw;
    WsItem *i;
    if (n < 2)
        return 0;
    if (n > 400)
        n = 400;
    if (s_w->ntext + n > WS_MAXTEXT)
        return 0;
    i = Wk_It(WI_TEXT, x, y, w, 0, col, 0);
    i->style = (BYTE)font;
    i->align = (signed char)align;
    i->icon = (BYTE)(shadow ? WT_SHADOW : 0);
    i->txt = s_w->ntext;
    lstrcpynW(s_w->text + s_w->ntext, s, n);
    s_w->ntext += n;
    tw = Ui_TextW(font, s);
    return w > 0 && tw > w ? w : tw;
}
float Wk_Text(int font, int align, float x, float y, float w, DWORD col, const wchar_t *s) { return Put(font, align, x, y, w, col, s, 0); }
float Wk_TextS(int font, int align, float x, float y, float w, DWORD col, const wchar_t *s) { return Put(font, align, x, y, w, col, s, 1); }

int Wk_Para(int font, float x, float y, float w, float lh, int maxLines, DWORD col, const wchar_t *s)
{
    wchar_t b[220], one[2] = { 0, 0 };
    int n = 0;
    while (*s && n < maxLines) {
        int k = 0, cut = 0, nl = 0;
        float cw = 0;
        while (s[k] && s[k] != L'\n' && k < 218) {
            one[0] = s[k];
            cw += Ui_TextW(font, one);
            if (cw > w && k)
                break;
            if (s[k] == L' ')
                cut = k + 1;
            k++;
        }
        if (s[k] == L'\n')
            nl = 1;
        else if (s[k] && cut)
            k = cut;
        lstrcpynW(b, s, k + 1);
        if (s[k] && !(nl && !s[k + 1]) && n == maxLines - 1 && k > 1)
            lstrcpyW(b + k - 1, L"\x2026");
        if (col)
            Put(font, -1, x, y + n * lh, 0, col, b, 0);
        s += k + nl;
        n++;
    }
    return n;
}

void Wk_Upper(wchar_t *out, int cap, const wchar_t *s)
{
    lstrcpynW(out, s, cap);
    CharUpperW(out);
}

/* pictures */
static WsItem *Pic(int kind, int no, float x, float y, float w, float h, int style, DWORD tint)
{
    WsItem *i = Wk_It(kind, x, y, w, h, tint, 0);
    i->style = (BYTE)style;
    i->txt = no;
    return i;
}

void Wk_Img(int no, float x, float y, float w, float h, float fx, float fy, DWORD tint)
{
    WsItem *i = Pic(WI_IMAGE, no, x, y, w, h, WP_COVER, tint);
    i->fx = fx;
    i->fy = fy;
}
void Wk_Fit(int no, float x, float y, float w, float h, DWORD tint) { Pic(WI_IMAGE, no, x, y, w, h, WP_FIT, tint); }
void Wk_Skin(const char *prefab, float x, float y, float w, float h, DWORD tint) { Pic(WI_IMAGE, Art_Skin(prefab), x, y, w, h, WP_STRETCH, tint); }

void Wk_Icon(const char *prefab, float cx, float cy, float h, DWORD tint)
{
    int no = Art_Skin(prefab), w, hh;
    float k;
    Art_Size(no, &w, &hh);
    if (!hh)
        return;
    k = h / hh;
    Pic(WI_IMAGE, no, cx - w * k / 2, cy - h / 2, w * k, h, WP_STRETCH, tint);
}

void Wk_Frame(float x, float y, float w, float h, DWORD tint)
{
    static int s_box;
    if (!s_box)
        s_box = Art_Skin("Box");
    if (Art_Ready(s_box) < 0)
        Wk_Box(x, y, w, h, WithA(tint, 0.6f));
    else
        Pic(WI_SKIN, s_box, x, y, w, h, WS_FRAMEONLY, tint);
}

void Wk_Plate(float x, float y, float w, float h, DWORD ground)
{
    Wk_Fill(x, y, w, h, ground);
    Wk_Frame(x, y, w, h, 0xD8FFFFFF);
}

void Wk_Rule(float x, float y, float w)
{
    float at = 0;
    for (; at < w; at += 718)
        Wk_Skin("Line_Horizontal_2", x + at, y, w - at < 718 ? w - at : 718, 2, 0xCCFFFFFF);
}

/* widgets */
static int FontFor(float h) { return h >= 74 ? WF_TITLE : h >= 60 ? WF_SUB : h >= 50 ? WF_ROW : h >= 44 ? WF_VAL : h >= 38 ? WF_TXT : h >= 32 ? WF_KEY : WF_SMALL; }

float Wk_Button(float x, float y, float w, float h, int kind, const char *prefab, const wchar_t *text, int hit)
{
    int f = FontFor(h);
    float g = kind == WB_NA ? 0 : Wk_Glow(hit), ih = prefab ? (float)(int)(h * 0.44f + 1) : 0, iw = 0, tw = Ui_TextW(f, text), pad = h >= 50 ? 26.0f : 17.0f, tx;
    DWORD tc = kind == WB_NA ? 0xFF77746F : kind == WB_STILL ? 0xFFE4E2DE : WK_WHITE;
    if (prefab) {
        int pw, ph;
        Art_Size(Art_Skin(prefab), &pw, &ph);
        iw = ph ? pw * ih / ph + (text[0] ? 12.0f : 0) : 0;
    }
    if (w <= 0)
        w = (float)(int)(tw + iw + 2 * pad + 0.99f);
    if (kind == WB_NA) {
        Wk_Fill(x, y, w, h, 0xC0121213);
        Wk_Box(x, y, w, h, 0xFF38373A);
    } else {
        Wk_Grad(x, y, w, h, kind == WB_MAIN ? WG_RUST_HOT : kind == WB_STILL ? WG_STILL : kind == WB_ON ? WG_ON : kind == WB_ARMED ? WG_ARMED : WG_RUST, 1);
        if (g > 0 && kind != WB_ARMED)
            Wk_Grad(x, y, w, h, kind == WB_STILL ? WG_STILL_HOT : WG_RUST_HOT, g);
        if (g > 0 && kind == WB_MAIN)
            Wk_Fill(x, y, w, h, WithA(0x24FFC8A0, g));
        Wk_Fill(x + 1, y + 1, w - 2, 1, kind == WB_STILL ? 0xFF48484B : kind == WB_MAIN ? 0xFFE79A74 : 0xFFA4583B);
        Wk_Box(x, y, w, h, g > 0.4f ? WK_WHITE : kind == WB_STILL ? 0xFF56555A : kind == WB_MAIN || kind == WB_ON ? 0xFFDEDAD4 : 0xFF8F8B86);
        Wk_Hit(x, y, w, h, hit);
    }
    if (tw > w - iw - 12)
        tw = w - iw - 12;
    tx = x + (w - tw - iw) / 2;
    if (prefab)
        Wk_Icon(prefab, tx + (iw - (text[0] ? 12.0f : 0)) / 2, y + h / 2, ih, kind == WB_NA ? 0x66FFFFFF : 0xFFFFFFFF);
    Wk_Text(f, -1, tx + iw, y + h / 2, tw + 1, tc, text);
    return w;
}

void Wk_Seg(float x, float y, float w, float h, int n, const wchar_t *const *text, int sel, int hit, DWORD na)
{
    float need[12], sum = 0, at = x;
    int i, f = h >= 40 ? WF_TXT : WF_KEY;
    if (n < 1 || n > 12)
        return;
    for (i = 0; i < n; i++)
        sum += need[i] = Ui_TextW(f, text[i]) + 22;
    if (sum > w)
        for (i = 0, f = WF_SMALL, sum = 0; i < n; i++)
            sum += need[i] = Ui_TextW(f, text[i]) + 14;
    Wk_Fill(x, y, w, h, 0xCC000000);
    for (i = 0; i < n; i++) {
        float cw = i == n - 1 ? x + w - at : (float)(int)(sum <= w ? need[i] + (w - sum) / n : need[i] * w / sum), g = na >> i & 1 ? 0 : Wk_Glow(hit + i);
        if (i == sel) {
            Wk_Grad(at, y, cw, h, WG_ON, 1);
            Wk_Fill(at, y, cw, 1, 0xFFC97450);
        } else if (g > 0) {
            Wk_Fill(at, y, cw, h, WithA(0x60823A20, g));
        }
        if (i)
            Wk_Fill(at, y, 1, h, 0xFF3A393B);
        Wk_Text(f, 0, at + 4, y + h / 2, cw - 8, na >> i & 1 ? 0xFF6A6864 : i == sel || g > 0.4f ? WK_WHITE : 0xFFBDBAB5, text[i]);
        if (!(na >> i & 1))
            Wk_Hit(at, y, cw, h, hit + i);
        at += cw;
    }
    Wk_Box(x, y, w, h, WK_LINE);
}

float Wk_Key(float x, float y, const wchar_t *name)
{
    float w = Ui_TextW(WF_CHIP, name) + 18;
    Wk_Fill(x, y - 12, w, 24, 0x99000000);
    Wk_Box(x, y - 12, w, 24, 0xFF6D6B69);
    Wk_Text(WF_CHIP, 0, x, y, w, 0xFFD8D6D2, name);
    return w;
}

void Wk_Field(float x, float y, float w, float h, const wchar_t *text, const wchar_t *ghost, int typing, int hit)
{
    int f = h >= 48 ? WF_ROW : WF_TXT;
    float ex = 0;
    Wk_Fill(x, y, w, h, 0xFF000000);
    Wk_Box(x, y, w, h, typing ? 0xFFF0A27C : Wk_Hot(hit) ? WK_WHITE : 0xFFA9A6A1);
    Wk_Hit(x, y, w, h, hit);
    if (typing)
        while (*text && Ui_TextW(f, text) > w - 34)
            text++;
    if (text[0])
        ex = Wk_Text(f, -1, x + 14, y + h / 2, w - 26, WK_WHITE, text);
    else if (!typing)
        Wk_Text(h >= 48 ? WF_VAL : WF_KEY, -1, x + 14, y + h / 2, w - 26, WK_SOFT, ghost);
    if (typing && (int)(s_w->now * 2) % 2 == 0)
        Wk_Fill(x + 15 + ex, y + h / 2 - 11, 2, 22, 0xFFF0A27C);
}

void Wk_Scroll(float x, float y, float w, float h, float pos, float part, int hit)
{
    float th = h * part;
    if (part >= 1.0f)
        return;
    if (th < 40)
        th = 40;
    Wk_Fill(x, y, w, h, 0xAA000000);
    Wk_Fill(x, y + (h - th) * (pos < 0 ? 0 : pos > 1 ? 1 : pos), w, th, Wk_Hot(hit) ? WK_WHITE : 0xFFC8C5C0);
    Wk_Hit(x - 6, y, w + 12, h, hit);
}

void Wk_Tip(float x, float y, float w, const wchar_t *title, const wchar_t *text, const wchar_t *hint)
{
    int n = text && text[0] ? Wk_Para(WF_TXT, 0, 0, w - 36, 23, 8, 0, text) : 0, m = hint && hint[0] ? Wk_Para(WF_TXT, 0, 0, w - 36, 23, 4, 0, hint) : 0;
    float h = 24 + (title && title[0] ? 30 : 0) + n * 23.0f + (m ? 8 + m * 23.0f : 0), ty;
    if (x + w > s_w->vw - 12)
        x = s_w->vw - 12 - w;
    if (y + h > s_w->vh - 12)
        y = s_w->vh - 12 - h;
    if (x < 12)
        x = 12;
    if (y < 12)
        y = 12;
    Wk_Fill(x + 5, y + 7, w, h, 0x70000000);
    Wk_Fill(x, y, w, h, WK_SOLID);
    Wk_Box(x, y, w, h, WK_EDGE);
    ty = y + 14;
    if (title && title[0]) {
        Wk_Text(WF_ROW, -1, x + 18, ty + 11, w - 36, WK_WHITE, title);
        ty += 30;
    }
    if (n)
        Wk_Para(WF_TXT, x + 18, ty + 10, w - 36, 23, 8, WK_GREY, text);
    if (m)
        Wk_Para(WF_TXT, x + 18, ty + 18 + n * 23, w - 36, 23, 4, WK_RUST, hint);
}

/* frame of a full screen page */
void Wk_Head(int tab, const wchar_t *out, const wchar_t *key)
{
    static const wchar_t *const k_t[2][WTAB_COUNT] = { { L"Start", L"Co-op", L"Survival", L"Mission editor", L"Settings" },
                                                     { L"Start", L"Koop", L"\u00dcberleben", L"Missionseditor", L"Einstellungen" } };
    float x = 236, kw = Ui_TextW(WF_CHIP, key) + 18, tw = Ui_TextW(WF_TXT, out), r = s_w->vw - 46;
    int i;
    Wk_Grad(0, 0, s_w->vw, WK_HEADH, WG_HEAD, 0.93f);
    Wk_Hit(0, 0, s_w->vw, WK_HEADH, WKH_HEAD);
    Wk_Rule(0, WK_HEADH - 2, s_w->vw);
    Wk_Text(WF_TITLE, -1, 40, 32, 0, WK_WHITE, L"WicFix");
    for (i = 0; i < WTAB_COUNT; i++, x += 184) {
        float g = Wk_Glow(WKH_TAB + i);
        if (i == tab)
            Wk_Skin("ButtonTab_MouseOver", x, 16, 206, 46, 0xFFFFFFFF);
        else if (g > 0)
            Wk_Skin("ButtonTab_MouseOver", x, 16, 206, 46, WithA(0x66FFFFFF, g));
        Wk_Text(WF_VAL, 0, x, 40, 206, i == tab || g > 0.4f ? WK_WHITE : WK_GREY, TR(k_t[0][i], k_t[1][i]));
        Wk_Hit(x + 11, 8, 184, 54, WKH_TAB + i);
    }
    Wk_Key(r - kw, 32, key);
    Wk_Text(WF_TXT, -1, r - kw - 12 - tw, 32, 0, Wk_Hot(WKH_CLOSE) ? WK_WHITE : WK_GREY, out);
    Wk_Hit(r - kw - 28 - tw, 8, tw + kw + 60, 48, WKH_CLOSE);
}

void Wk_Back(int picture, float fx, float fy, DWORD tint)
{
    static int s_dark;
    if (!picture) {
        if (!s_dark)
            s_dark = Art_Picture(ART_LOBBYBG);
        picture = s_dark;
        tint = 0xFFFFFFFF;
        Wk_Fill(0, 0, s_w->vw, s_w->vh, 0xFF050505);
        Wk_Img(picture, 0, 0, s_w->vw, s_w->vh, fx, fy, tint);
        Wk_Fill(0, 0, s_w->vw, s_w->vh, 0x77000000);
        return;
    }
    Wk_Fill(0, 0, s_w->vw, s_w->vh, 0xFF050505);
    Wk_Img(picture, 0, 0, s_w->vw, s_w->vh, fx, fy, tint);
}
