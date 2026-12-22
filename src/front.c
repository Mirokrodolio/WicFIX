/* full screen pages in the main menu */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wicfix.h"
#include "ui.h"
#include "survrows.h"
#include <math.h>
#include "wskit.h"
#include "mapstart.h"
#include "coview.h"
#include "net.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define M 72.0f
const char *Wf_Version(void);
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...);

enum { P_NONE = -1 };
static int s_page = P_NONE;
static int s_from;
static float s_t0, s_now;
static float s_vw = 1920, s_vh = 1080;
static CoView s_v;
static NetInfo s_net;
static int s_rules;
static DWORD s_armTick;
static int s_seen;
static int s_errs;
static int OpenBar(void), OpenPage(void);

/* widgets */
enum { H_CARD = 0x100, H_QUICK = 0x110, H_NAME = 0x120, H_OPEN, H_ADDR, H_PASTE, H_CONNECT, H_CLOSE, H_START, H_READY, H_INVITE, H_COPY, H_COPYIP,
       H_RULES, H_AGAIN, H_CAMPAIGN, H_ANSWER, H_ANSPASTE, H_ANSOK, H_RETRY, H_SEARCH,
       H_FOUND = 0x140, H_DIFF = 0x150, H_BRIEF = 0x158, H_OWN = 0x15C, H_CHEAT = 0x160, H_ROLE = 0x164, H_FILMS = 0x168,
       H_MAP = 0x200 /* + mission */, H_BAR = 0x300, H_STRIP, H_PLATE,
       H_SPRE = 0x310, H_SWAVES = 0x318, H_SGOAL = 0x320, H_SSIDE = 0x324, H_SSTART = 0x330, H_SDUO, H_SCHAL, H_SCHALDROP, H_SPASTE, H_SCOPY,   /* survival */
       H_SMAP = 0x340 /* + map */,
       H_FORM = 0x4000 };

/* typing */
enum { TY_NONE, TY_NAME, TY_ADDR, TY_ANSWER, TY_FORM };
static int s_type, s_typeRow;
static wchar_t s_buf[64], s_addr[64], s_answer[64];

static void TypeStart(int what, const wchar_t *text)
{
    s_type = what;
    lstrcpynW(s_buf, text, NEL(s_buf));
}

static int TypeMax(void) { return s_type == TY_NAME ? 23 : 62; }

static void FormText(int id, const wchar_t *t);
static void TypeEnd(int take)
{
    int was = s_type;
    s_type = TY_NONE;
    if (!take)
        return;
    if (was == TY_NAME)
        Lobby_Text(LT_NAME, s_buf);
    else if (was == TY_ADDR)
        lstrcpynW(s_addr, s_buf, NEL(s_addr));
    else if (was == TY_ANSWER)
        lstrcpynW(s_answer, s_buf, NEL(s_answer));
    else if (was == TY_FORM)
        FormText(s_typeRow, s_buf);
}

static const wchar_t *Typed(int what, const wchar_t *else_) { return s_type == what ? s_buf : else_; }

static int ClipGet(wchar_t *out, int cap)
{
    HANDLE h;
    const wchar_t *p;
    int n = 0;
    out[0] = 0;
    if (!OpenClipboard(NULL))
        return 0;
    h = GetClipboardData(CF_UNICODETEXT);
    p = h ? (const wchar_t *)GlobalLock(h) : NULL;
    if (p) {
        size_t max = GlobalSize(h) / sizeof(wchar_t), i;
        for (i = 0; i < max && p[i] && n < cap - 1; i++)
            if (p[i] >= 0x20)
                out[n++] = p[i];
            else if (n)
                break;
        out[n] = 0;
        GlobalUnlock(h);
    }
    CloseClipboard();
    while (n && out[n - 1] == L' ')
        out[--n] = 0;
    return n;
}

static int ClipPut(const wchar_t *t)
{
    size_t n = (lstrlenW(t) + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    void *p = h ? GlobalLock(h) : NULL;
    int ok = 0;
    if (!p)
        return 0;
    memcpy(p, t, n);
    GlobalUnlock(h);
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        ok = SetClipboardData(CF_UNICODETEXT, h) != NULL;
        CloseClipboard();
    }
    if (!ok)
        GlobalFree(h);
    return ok;
}

static void Copy(const wchar_t *t)
{
    if (ClipPut(t))
        Cheat_Msg(3500, TR(L"Copied. Send it to your friend, for example in a chat", L"Kopiert. Schick es deinem Mitspieler, zum Beispiel im Chat"));
    else
        Cheat_Msg(4000, TR(L"Copying did not work", L"Kopieren hat nicht geklappt"));
}

enum { FP_BODY, FP_LEFT, FP_RIGHT, FP_MAIN, FP_OFF, FP_ON };
static struct {
    int page, n, drag;
    int (*show)(const UiRow *r);
    UiRow row[UI_MAXROWS];
    float scroll, all, view, sx, sw;
    float bx, by, bw, bh;
    int help;
} s_form;

static float RowTall(const UiRow *r, float w)
{
    if (r->kind == UR_HEAD)
        return 46;
    if (r->kind == UR_NOTE) {
        wchar_t t[300];
        _snwprintf(t, NEL(t) - 1, L"%s%s", r->label, r->desc);
        t[NEL(t) - 1] = 0;
        return 12 + 24.0f * Wk_Para(WF_TXT, 0, 0, w, 24, 6, 0, t);
    }
    return 50;
}

static void FormBegin(int page, int (*show)(const UiRow *r))
{
    if (s_form.page != page || s_form.show != show) {
        memset(&s_form, 0, sizeof(s_form));
        s_form.page = page;
        s_form.show = show;
        s_form.help = -1;
    }
}

static void Form(float x, float y, float w, float h)
{
    static const wchar_t *const k_sw[2][2] = { { L"Off", L"On" }, { L"Aus", L"An" } };
    int i, k = 0, n = Menu_PageRows(s_form.page, s_form.row), hotRow = -1;
    float at, helpH = 64, cw = w > 760 ? 340.0f : 290.0f, iw = w - 18, cx = x + iw - cw;
    for (i = 0; i < n; i++)
        if (!s_form.show || s_form.show(&s_form.row[i])) {
            if (k != i)
                s_form.row[k] = s_form.row[i];
            k++;
        }
    for (i = n = 0; i < k; i++)              /* headings without rows */
        if (s_form.row[i].kind != UR_HEAD || (i + 1 < k && s_form.row[i + 1].kind != UR_HEAD)) {
            if (n != i)
                s_form.row[n] = s_form.row[i];
            n++;
        }
    s_form.n = n;
    h -= helpH;
    for (i = 0, s_form.all = 0; i < n; i++)
        s_form.all += RowTall(&s_form.row[i], iw);
    s_form.view = h;
    if (s_form.scroll > s_form.all - h)
        s_form.scroll = s_form.all - h;
    if (s_form.scroll < 0)
        s_form.scroll = 0;
    s_form.sx = cx + 14;
    s_form.sw = cw - 120;
    s_form.bx = x;
    s_form.by = y;
    s_form.bw = w;
    s_form.bh = h;
    Wk_Clip(x, y, w, h);
    Wk_Hit(x, y, w, h, H_PLATE);
    for (i = 0, at = y - s_form.scroll; i < n; i++) {
        const UiRow *r = &s_form.row[i];
        float rh = RowTall(r, iw), cy = at + rh / 2;
        int hit = H_FORM + i * 8, na = (r->flags & URF_NA) != 0, on = (r->flags & URF_ON) != 0, p, hot = 0;
        if (at + rh <= y || at >= y + h) {
            at += rh;
            continue;
        }
        if (r->kind == UR_HEAD) {
            Wk_Text(WF_ROW, -1, x, at + 28, iw, WK_RUST, r->label);
            Wk_Rule(x, at + 42, iw);
        } else if (r->kind == UR_NOTE) {
            wchar_t t[300];
            _snwprintf(t, NEL(t) - 1, L"%s%s", r->label, r->desc);
            t[NEL(t) - 1] = 0;
            Wk_Para(WF_TXT, x, at + 17, iw, 24, 6, WK_GREY, t);
        } else {
            for (p = 0; p < 8; p++)
                hot |= Wk_Hot(hit + p);
            if (hot) {
                hotRow = i;
                Wk_Fill(x - 8, at + 1, iw + 14, rh - 2, 0x18FFFFFF);
            }
            Wk_Hit(x - 8, at, iw + 14, rh, hit + FP_BODY);
            Wk_Text(WF_VAL, -1, x, cy, cx - x - 14, na ? 0xFF7C7974 : hot ? WK_WHITE : WK_TEXT, r->label);
            switch (r->kind) {
            case UR_TOGGLE:
                Wk_Seg(cx + cw - 180, cy - 19, 180, 38, 2, k_sw[g_de != 0], on, hit + FP_OFF, na ? 3 : 0);
                break;
            case UR_CHOICE:
                Wk_Fill(cx, cy - 19, cw, 38, 0xCC000000);
                Wk_Box(cx, cy - 19, cw, 38, WK_LINE);
                for (p = 0; p < 2; p++) {
                    int h2 = hit + (p ? FP_RIGHT : FP_LEFT);
                    float bx = p ? cx + cw - 42 : cx;
                    if (!na && Wk_Glow(h2) > 0)
                        Wk_Grad(bx, cy - 19, 42, 38, WG_RUST_HOT, Wk_Glow(h2));
                    Wk_Text(WF_TITLE, 0, bx, cy - 2, 42, na ? 0xFF5A5854 : WK_WHITE, p ? L"\x203A" : L"\x2039");
                    if (!na)
                        Wk_Hit(bx, cy - 19, 42, 38, h2);
                }
                Wk_Text(WF_TXT, 0, cx + 44, cy, cw - 88, na ? 0xFF7C7974 : WK_WHITE, r->value);
                if (!na)
                    Wk_Hit(cx + 42, cy - 19, cw - 84, 38, hit + FP_MAIN);
                break;
            case UR_SLIDER: {
                float f = r->n > 1 ? (float)r->pos / (r->n - 1) : 0, kx = s_form.sx + s_form.sw * f;
                Wk_Fill(s_form.sx, cy - 3, s_form.sw, 6, 0xFF2C2B2D);
                Wk_Fill(s_form.sx, cy - 3, s_form.sw * f, 6, na ? 0xFF5A5854 : 0xFFB6582F);
                Wk_Grad(kx - 8, cy - 14, 16, 28, WG_STILL_HOT, 1);
                Wk_Box(kx - 8, cy - 14, 16, 28, na ? 0xFF5A5854 : hot ? WK_WHITE : WK_EDGE);
                Wk_Text(WF_TXT, 1, cx + cw - 92, cy, 92, na ? 0xFF7C7974 : WK_WHITE, r->value);
                if (!na)
                    Wk_Hit(s_form.sx - 12, cy - 20, s_form.sw + 24, 40, hit + FP_MAIN);
                break; }
            case UR_ACTION:
                Wk_Button(cx + cw - 220, cy - 20, 220, 40, na ? WB_NA : r->flags & URF_ARMED ? WB_ARMED : WB_RUST, NULL, r->value[0] ? r->value : TR(L"Run", L"Ausführen"), hit + FP_MAIN);
                break;
            case UR_LINK:
                Wk_Button(cx + cw - 220, cy - 20, 220, 40, na ? WB_NA : WB_STILL, NULL, r->value[0] ? r->value : TR(L"Open", L"Öffnen"), hit + FP_MAIN);
                break;
            case UR_TEXT:
                Wk_Field(cx, cy - 20, cw, 40, s_type == TY_FORM && s_typeRow == r->id ? s_buf : r->value, TR(L"click and type", L"anklicken und tippen"),
                         s_type == TY_FORM && s_typeRow == r->id, hit + FP_MAIN);
                break;
            default:
                Wk_Text(WF_TXT, 1, cx, cy, cw, on ? WK_LIME : WK_WHITE, r->value);
                break;
            }
        }
        at += rh;
    }
    Wk_Clip(0, 0, 0, 0);
    if (s_form.all > h)
        Wk_Scroll(x + w - 8, y, 6, h, s_form.scroll / (s_form.all - h), h / s_form.all, 0);
    if (hotRow >= 0)
        s_form.help = hotRow;
    if (s_form.help >= n)
        s_form.help = -1;
    Wk_Fill(x, y + h + 6, w, 1, 0xFF3A393B);
    if (s_form.help >= 0) {
        const UiRow *r = &s_form.row[s_form.help];
        wchar_t t[330];
        _snwprintf(t, NEL(t) - 1, L"%s %s", r->desc[0] ? r->desc : r->label, r->risk);
        t[NEL(t) - 1] = 0;
        Wk_Para(WF_TXT, x, y + h + 24, w, 24, 2, WK_GREY, t);
    } else
        Wk_Text(WF_TXT, -1, x, y + h + 24, w, WK_SOFT, TR(L"Point at a line to see what it does.", L"Zeig auf eine Zeile, dann steht hier, was sie macht."));
}

static float ToUnits(int px)
{
    int W, H;
    return Ov_ScreenSize(&W, &H) && W > 0 ? (float)px / Ws_Unit(W, H) : (float)px;
}

static void FormSlide(int i, int x)
{
    const UiRow *r = &s_form.row[i];
    float f = (ToUnits(x) - s_form.sx) / s_form.sw;
    int p = (int)((f < 0 ? 0 : f > 1 ? 1 : f) * (r->n - 1) + 0.5f);
    if (p != r->pos)
        Menu_PageAct(s_form.page, r->id, UO_SET, p);
}

static int FormPress(int hit, int right, int x)      /* 1 = a drag follows */
{
    int i = (hit - H_FORM) / 8, part = (hit - H_FORM) % 8;
    const UiRow *r;
    if (i < 0 || i >= s_form.n)
        return 0;
    r = &s_form.row[i];
    if (r->id < 0)
        return 0;
    if (r->flags & URF_NA) {
        if (part)
            Cheat_Msg(4000, L"%s", r->desc[0] ? r->desc : TR(L"Not available now", L"Geht gerade nicht"));
        return 0;
    }
    switch (r->kind) {
    case UR_TOGGLE:
        Menu_PageAct(s_form.page, r->id, UO_SET, part == FP_ON ? 1 : part == FP_OFF ? 0 : !(r->flags & URF_ON));
        break;
    case UR_CHOICE:
        if (part == FP_BODY)
            break;
        if (part == FP_LEFT || right)
            Menu_PageAct(s_form.page, r->id, UO_SET, (r->pos + r->n - 1) % r->n);
        else
            Menu_PageAct(s_form.page, r->id, UO_SET, (r->pos + 1) % r->n);
        break;
    case UR_SLIDER:
        if (part == FP_MAIN) {
            s_form.drag = i + 1;
            FormSlide(i, x);
            return 1;
        }
        break;
    case UR_ACTION:
    case UR_LINK:
        if (part == FP_MAIN)
            Menu_PageAct(s_form.page, r->id, UO_RUN, 0);
        break;
    case UR_TEXT:
        s_typeRow = r->id;
        TypeStart(TY_FORM, r->value);
        break;
    }
    return 0;
}

static void FormText(int id, const wchar_t *t)
{
    Menu_SetInput(t);
    Menu_PageAct(s_form.page, id, UO_TEXT, 0);
}

static void FormWheel(int hit, int notches)
{
    if (hit >= H_FORM && (hit - H_FORM) % 8 == FP_MAIN && (hit - H_FORM) / 8 < s_form.n) {
        const UiRow *r = &s_form.row[(hit - H_FORM) / 8];
        int p = r->pos + (notches > 0 ? 1 : -1);
        if (r->kind == UR_SLIDER && !(r->flags & URF_NA)) {
            if (p >= 0 && p < r->n)
                Menu_PageAct(s_form.page, r->id, UO_SET, p);
            return;
        }
    }
    s_form.scroll -= notches * 100.0f;
}

/* common parts */
static const wchar_t *EscName(void) { return L"Esc"; }

static float Ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

static void MapBack(const char *folder)
{
    static char s_is[32], s_was[32];
    static float s_t;
    float a;
    int no;
    if (strcmp(s_is, folder)) {
        lstrcpynA(s_was, s_is, 32);
        lstrcpynA(s_is, folder, 32);
        s_t = s_now;
    }
    a = Ease((s_now - s_t) * 2.2f);
    no = folder[0] ? Art_Mission(folder) : 0;
    Wk_Fill(0, 0, s_vw, s_vh, 0xFF070707);
    if (a < 1 && s_was[0])
        Wk_Img(Art_Mission(s_was), 0, 0, s_vw, s_vh, 0.5f, 0.42f, 0xFFFFFFFF);
    if (no && Art_Ready(no) < 0)
        no = 0;
    Wk_Fade(a);
    if (no)
        Wk_Img(no, 0, 0, s_vw, s_vh, 0.5f, 0.42f, 0xFFFFFFFF);
    else if (folder[0]) {
        Wk_Img(Art_Overview(folder), 0, 0, s_vw, s_vh, 0.5f, 0.5f, 0xFF787878);
    }
    Wk_Fade(1);
    Wk_Ramp(0, 0, s_vw * 0.62f, s_vh, WR_LEFT, 0xE0000000);
    Wk_Ramp(s_vw * 0.6f, 0, s_vw * 0.4f, s_vh, WR_RIGHT, 0x77000000);
    Wk_Ramp(0, s_vh * 0.55f, s_vw, s_vh * 0.45f, WR_DOWN, 0xF0000000);
    Wk_Ramp(0, 0, s_vw, 260, WR_UP, 0x99000000);
}

static const wchar_t *OtherName(void) { return s_v.other[0] ? s_v.other : TR(L"your partner", L"den Mitspieler"); }

/* what the campaign missions are about, in the order of colobby.c (k_order) */
static const wchar_t *About(const char *folder)
{
    static const struct { const char *f; const wchar_t *t[2]; } k[] = {
        { "berlin1", { L"You play the Soviets: silence the air defense and push across the Moltke Bridge deep into West Berlin.",
                       L"Ihr spielt die Sowjets: Schaltet die Flugabwehr aus und stoßt über die Moltkebrücke tief nach West-Berlin vor." } },
        { "seattle2", { L"Soviet troops land in the harbor. Clear the way to the Kingdome and get the trapped soldiers out.",
                        L"Sowjetische Truppen landen im Hafen. Macht den Weg zum Kingdome frei und holt die eingeschlossenen Soldaten heraus." } },
        { "seattle3", { L"Rescue the Levinson family and the civilians, and hold the bridge until everyone is out of the city.",
                        L"Rettet die Familie Levinson und die Zivilisten und haltet die Brücke, bis alle aus der Stadt sind." } },
        { "usfarmland1", { L"As the Soviets you scout the farmland, take the bridge and hold it against the Americans.",
                           L"Als Sowjets erkundet ihr das Ackerland, erobert die Brücke und haltet sie gegen die Amerikaner." } },
        { "ustown4", { L"Fight your way into Pine Valley and take back the TV station, the supermarket and the town square.",
                       L"Kämpft euch nach Pine Valley durch und erobert Fernsehsender, Supermarkt und Rathausplatz zurück." } },
        { "usfarmland3", { L"Secure the two fords and the bridge, and hold out until Bannon arrives.",
                           L"Sichert die beiden Furten und die Brücke und haltet durch, bis Bannon eintrifft." } },
        { "usfarmland5", { L"As the Soviets you destroy the air defense, then take Hill 48 and the main camp.",
                           L"Als Sowjets zerstört ihr die Flugabwehr und nehmt danach Hügel 48 und das Hauptlager ein." } },
        { "ustown3", { L"Hold the bridges of Cascade Falls against a superior enemy, until only one way out is left.",
                       L"Haltet die Brücken von Cascade Falls gegen die Übermacht, bis nur noch ein Ausweg bleibt." } },
        { "europe4", { L"France, some weeks earlier: take the Soviet command post and hold the village by the sea.",
                       L"Frankreich, einige Wochen früher: Nehmt den sowjetischen Gefechtsstand ein und haltet das Dorf am Meer." } },
        { "europe2", { L"Secure the bridges and destroy the Soviet headquarters in the town on the hill.",
                       L"Sichert die Brücken und zerstört das sowjetische Hauptquartier in der Stadt am Hang." } },
        { "norway1", { L"As the Soviets you land in Norway, destroy the coastal radar and take the missile sites.",
                       L"Als Sowjets landet ihr in Norwegen, zerstört das Küstenradar und erobert die Raketenstellungen." } },
        { "russia2", { L"Find the crashed stealth bomber and bring its secret out of Russia.",
                       L"Findet den abgestürzten Tarnkappenbomber und bringt sein Geheimnis aus Russland heraus." } },
        { "russia4", { L"Capture the submarines in the port before they put to sea.",
                       L"Erobert im Hafen die U-Boote, bevor sie auslaufen." } },
        { "russia3", { L"As the Soviets you defend the camp at the quarry against NATO, with plenty of artillery.",
                       L"Als Sowjets verteidigt ihr das Lager am Steinbruch gegen die NATO, mit viel Artillerie." } },
        { "newyork1", { L"Free the islands off New York, from Ellis Island to the Statue of Liberty.",
                        L"Befreit die Inseln vor New York, von Ellis Island bis zur Freiheitsstatue." } },
        { "usfarmland2", { L"After the bomb: gather the scattered units, repair them and beat back the counterattack.",
                           L"Nach der Bombe: Sammelt die verstreuten Einheiten, repariert sie und wehrt den Gegenangriff ab." } },
        { "ustown1", { L"On the way to Seattle: take the sawmill and the town square and break through the lines.",
                       L"Auf dem Weg nach Seattle: Nehmt Sägewerk und Rathausplatz ein und brecht durch die Linien." } },
        { "usfarmland4", { L"As the Soviets you protect a convoy that has to reach Seattle on the highway.",
                           L"Als Sowjets beschützt ihr einen Konvoi, der über die Autobahn nach Seattle muss." } },
        { "seattle4", { L"Capture both rocket launchers on the island, undamaged.",
                        L"Erobert auf der Insel beide Raketenwerfer, und zwar unbeschädigt." } },
        { "seattle1", { L"The last battle: free Seattle before the Chinese fleet lands.",
                        L"Die letzte Schlacht: Befreit Seattle, bevor die chinesische Flotte landet." } },
    };
    int i;
    for (i = 0; i < NEL(k); i++)
        if (!strcmp(k[i].f, folder))
            return k[i].t[g_de != 0];
    return L"";
}

/* start page */
static const struct { const char *icon; int page; const wchar_t *name[2]; } k_quick[4] = {
    { "InGame_Tab_Destruction", PG_REINF, { L"Cheats", L"Cheats" } }, { "OrderPalette_Repair", PG_GFX, { L"Graphics and engine", L"Grafik und Engine" } },
    { "OrderPalette_Waypoint", PG_MENU, { L"Menu and keys", L"Menü und Tasten" } }, { "InGame_Tab_Precision", PG_INFO, { L"Log and info", L"Protokoll und Info" } } };

static void Card(int i, float x, float w, int pic, float fx, const wchar_t *title, const wchar_t *text, const wchar_t *state, const wchar_t *button)
{
    float y = 104, h = s_vh - 320, g = Wk_Glow(H_CARD + i), v, bot = y + h, tall, in = 36;
    wchar_t up[64];
    int c, font = i == 0 ? WF_BIG : WF_HEAD, lines;
    Wk_Upper(up, NEL(up), title);
    v = 0.62f + 0.38f * g;
    c = (int)(255 * v);
    Wk_Img(pic, x, y, w, h, fx, 0.5f, 0xFF000000 | c << 16 | c << 8 | c);
    Wk_Ramp(x, y + h * 0.30f, w, h * 0.45f, WR_DOWN, 0xC8000000);
    Wk_Fill(x, y + h * 0.75f, w, h * 0.25f, 0xC8000000);
    Wk_Ramp(x, y + h * 0.75f, w, h * 0.25f, WR_DOWN, 0xB0000000);
    Wk_Hit(x, y, w, h, H_CARD + i);
    if (g > 0)
        Wk_Box(x + 1, y + 1, w - 2, h - 2, (DWORD)(255 * g) << 24 | 0xFFFFFF);
    Wk_Frame(x, y, w, h, 0xE6FFFFFF);
    lines = Wk_Para(WF_ROW, 0, 0, w - 2 * in, 27, 4, 0, text);
    tall = bot - 34 - 56;
    Wk_Button(x + in, tall, w - 2 * in < 280 ? w - 2 * in : 280, 56, g > 0 ? WB_MAIN : i == 0 ? WB_MAIN : WB_RUST, NULL, button, H_CARD + i);
    Wk_Text(WF_VAL, -1, x + in, tall - 34, w - 2 * in, WK_LIME, state);
    Wk_Para(WF_ROW, x + in, tall - 34 - 38 - (lines - 1) * 27, w - 2 * in, 27, 4, 0xFFE6E3DE, text);
    Wk_TextS(font, -1, x + in, tall - 34 - 38 - (lines - 1) * 27 - (i == 0 ? 62 : 48), w - 2 * in, WK_WHITE, up);
}

static void PageStart(void)
{
    static int s_logoTried;
    float a = Ease((s_now - s_t0) * 4), w = s_vw - 2 * M - 32, w0 = (float)(int)(w * 0.47f), w1 = (float)(int)(w * 0.265f), x;
    wchar_t t[160], key[40];
    int i;
    (void)s_logoTried;
    Wk_Back(0, 0.5f, 0.5f, 0);
    Wk_Fade(a);
    if (s_v.mode == LV_HOST || s_v.mode == LV_MATE)
        _snwprintf(t, NEL(t) - 1, s_v.linked && s_v.other[0] ? TR(L"Your lobby is open, %s is there", L"Eure Lobby ist offen, %s ist da")
                                                             : TR(L"Your lobby is open", L"Deine Lobby ist offen"), s_v.other);
    else if (s_v.map >= 0 && s_v.map < s_v.nmaps)
        _snwprintf(t, NEL(t) - 1, TR(L"Next: mission %d, %s", L"Weiter mit Mission %d, %s"), s_v.map + 1, s_v.name[s_v.map]);
    else
        t[0] = 0;
    t[NEL(t) - 1] = 0;
    Card(0, M, w0, Art_Mission("usfarmland3"), 0.28f, TR(L"Co-op campaign", L"Koop-Kampagne"),
         TR(L"Play all 20 missions together, with briefing, films and medals. One of you opens a lobby, the other joins, in the home network or with an invitation code over the internet.",
            L"Spielt alle 20 Missionen zu zweit, mit Briefing, Filmen und Orden. Einer eröffnet, der andere tritt bei: im Heimnetz oder mit Einladungscode übers Internet."),
         t, s_v.mode == LV_HOST || s_v.mode == LV_MATE ? TR(L"To the lobby", L"Zur Lobby") : TR(L"Play together", L"Zusammen spielen"));
    x = M + w0 + 16;
    _snwprintf(t, NEL(t) - 1, TR(L"%d maps, alone or together", L"%d Karten, allein oder zu zweit"), Map_Count());
    Card(1, x, w1, Art_Mission("seattle1"), 0.78f, TR(L"Survival", L"Überleben"),
         TR(L"The waves get stronger and stronger. How long can you hold out?", L"Die Wellen werden immer stärker. Wie lange hältst du durch?"), t,
         TR(L"Choose a map", L"Karte wählen"));
    x += w1 + 16;
    Card(2, x, s_vw - M - x, Art_Picture(ART_WARMAP), 0.60f, TR(L"Mission editor", L"Missionseditor"),
         TR(L"Build your own mission right on the map and share it with a code.", L"Bau deine eigene Mission direkt auf der Karte und teil sie mit einem Code."),
         TR(L"With ready-made blocks and a preview", L"Mit fertigen Bausteinen und Vorschau"), TR(L"Open the editor", L"Editor öffnen"));
    w = (s_vw - 2 * M - 3 * 14) / 4;
    for (i = 0; i < 4; i++)
        Wk_Button(M + i * (w + 14), s_vh - 182, w, 64, WB_STILL, k_quick[i].icon, TR(k_quick[i].name[0], k_quick[i].name[1]), H_QUICK + i);
    lstrcpynW(key, Menu_KeyName(), NEL(key));
    x = M + Wk_Text(WF_TXT, -1, M, s_vh - 46, 0, WK_GREY, TR(L"In a mission", L"In einer Mission öffnet")) + 10;
    x += Wk_Key(x, s_vh - 46, key) + 10;
    Wk_Text(WF_TXT, -1, x, s_vh - 46, 0, WK_GREY, TR(L"opens the small menu with the cheats.", L"das kleine Menü mit den Cheats."));
    _snwprintf(t, NEL(t) - 1, L"WicFix %S", Wf_Version());
    Wk_Text(WF_TXT, 1, s_vw - M - 400, s_vh - 46, 400, WK_GREY, t);
    Wk_Fade(1);
    Wk_Head(WTAB_START, TR(L"Close", L"Schließen"), EscName());
}

/* playing together: open a lobby or join one */
static void PageJoin(void)
{
    float a = Ease((s_now - s_t0) * 4), lw = (float)(int)((s_vw - 2 * M - 24) * 0.394f), rx = M + lw + 24, rw = s_vw - M - rx, y0 = 200, h = s_vh - 500, x, y, w;
    const wchar_t *addr = Typed(TY_ADDR, s_addr[0] ? s_addr : s_v.typed);
    wchar_t t[200];
    int i, kind = Net_IsCode(addr);
    static const wchar_t *const k_step[3][2][2] = {
        { { L"1. Both start the game", L"Both of you need World in Conflict with the same version of WicFix." },
          { L"1. Beide starten das Spiel", L"Beide brauchen World in Conflict mit derselben WicFix-Version." } },
        { { L"2. One opens, one joins", L"On a home network you find each other automatically. Over the internet the host clicks \x201CInvite\x201D and sends the code." },
          { L"2. Einer eröffnet, einer tritt bei", L"Im Heimnetz findet ihr euch von selbst. Übers Internet klickt der Host auf \x201E" L"Einladen\x201C und verschickt den Code." } },
        { { L"3. Both are ready, off you go", L"The host starts. Briefing, films and mission run on both PCs at the same time." },
          { L"3. Beide sind bereit, los geht's", L"Der Host startet. Briefing, Filme und Mission laufen bei beiden gleichzeitig." } } };
    if (h < 520)
        h = 520;
    Wk_Back(Art_Mission("usfarmland3"), 0.4f, 0.45f, 0xFFFFFFFF);
    Wk_Fill(0, 0, s_vw, s_vh, 0x50000000);
    Wk_Ramp(0, s_vh * 0.5f, s_vw, s_vh * 0.5f, WR_DOWN, 0xC0000000);
    Wk_Fade(a);
    Wk_Upper(t, NEL(t), TR(L"Play together", L"Zusammen spielen"));
    Wk_TextS(WF_BIG, -1, M, 140, 0, WK_WHITE, t);

    /* left: be the host */
    Wk_Plate(M, y0, lw, h, WK_PLATE);
    x = M + 44;
    w = lw - 88;
    Wk_Text(WF_HEAD, -1, x, y0 + 58, w, WK_WHITE, TR(L"Open a lobby", L"Lobby eröffnen"));
    Wk_Para(WF_INFO, x, y0 + 108, w, 27, 3, 0xFFD9D6D1, TR(L"You are the host: you choose mission and rules, your partner joins you.",
                                                          L"Du bist der Host: Du wählst Mission und Regeln, dein Mitspieler tritt bei."));
    Wk_Text(WF_TXT, -1, x, y0 + 190, w, WK_GREY, TR(L"Your name", L"Dein Name"));
    Wk_Field(x, y0 + 206, w, 50, Typed(TY_NAME, s_v.me), TR(L"click and type", L"anklicken und tippen"), s_type == TY_NAME, H_NAME);
    if (s_v.map >= 0 && s_v.map < s_v.nmaps) {
        _snwprintf(t, NEL(t) - 1, TR(L"Next: mission %d, %s", L"Weiter geht es mit Mission %d, %s"), s_v.map + 1, s_v.name[s_v.map]);
        t[NEL(t) - 1] = 0;
        Wk_Text(WF_VAL, -1, x, y0 + 296, w, WK_GREY, t);
    }
    Wk_Button(x, y0 + h - 124, w, 84, s_v.have ? WB_MAIN : WB_NA, NULL, TR(L"Open the lobby", L"Lobby eröffnen"), H_OPEN);

    /* right: join */
    Wk_Plate(rx, y0, rw, h, WK_PLATE);
    x = rx + 44;
    w = rw - 88;
    Wk_Text(WF_HEAD, -1, x, y0 + 58, w, WK_WHITE, TR(L"Join a lobby", L"Beitreten"));
    Wk_Text(WF_INFO, -1, x, y0 + 108, w, 0xFFD9D6D1, TR(L"Open lobbies in your home network. The list refreshes automatically.",
                                                       L"Offene Lobbys in deinem Heimnetz. Die Liste sucht von selbst."));
    y = y0 + 132;
    Wk_Clip(rx, y0, rw, h - 150);
    for (i = 0; i < s_v.nfound && i < 2 + (h > 640); i++, y += 134) {
        const CoFound *f = &s_v.found[i];
        int free = !f->full && f->same;
        Wk_Fill(x, y, w, 118, 0xAA000000);
        if (f->folder[0])
            Wk_Img(Art_MissionSmall(f->folder), x, y, 210, 118, 0.5f, 0.5f, free ? 0xFFFFFFFF : 0xFF888888);
        else
            Wk_Icon("InGame_Flag_Usa", x + 105, y + 59, 40, 0x88FFFFFF);
        Wk_Box(x, y, w, 118, 0xFF57555A);
        _snwprintf(t, NEL(t) - 1, TR(L"Lobby of %s", L"Lobby von %s"), f->name[0] ? f->name : L"?");
        t[NEL(t) - 1] = 0;
        Wk_Text(WF_SUB, -1, x + 232, y + 32, w - 450, WK_WHITE, t);
        Wk_Text(WF_TXT, -1, x + 232, y + 61, w - 450, WK_GREY, f->mission[0] ? f->mission : TR(L"Mission not chosen yet", L"Mission noch offen"));
        Wk_Text(WF_TXT, -1, x + 232, y + 87, w - 450, free ? WK_LIME : WK_SOFT, f->full ? TR(L"2 of 2 players", L"2 von 2 Spielern")
                : !f->same ? TR(L"other version of WicFix", L"andere WicFix-Version") : TR(L"1 slot free", L"1 Platz frei"));
        Wk_Button(x + w - 210, y + 32, 190, 54, free ? WB_MAIN : WB_NA, NULL, f->full ? TR(L"Full", L"Voll") : TR(L"Join", L"Beitreten"), H_FOUND + i);
    }
    Wk_Clip(0, 0, 0, 0);
    if (!s_v.nfound) {
        int dots = (int)(s_now * 2) % 4;
        Wk_Fill(x, y, w, 118, 0x66000000);
        Wk_Box(x, y, w, 118, 0xFF3F3D41);
        _snwprintf(t, NEL(t) - 1, L"%s%.*s", s_v.mode == LV_SEARCH ? TR(L"Searching", L"Ich suche") : TR(L"No search right now", L"Gerade keine Suche"),
                   s_v.mode == LV_SEARCH ? dots : 0, L"...");
        t[NEL(t) - 1] = 0;
        Wk_Text(WF_ROW, -1, x + 28, y + 44, w - 56, WK_WHITE, t);
        Wk_Text(WF_TXT, -1, x + 28, y + 76, w - 56, WK_GREY, TR(L"As soon as somebody in the same network opens a lobby, it appears here.",
                                                               L"Sobald jemand im selben Netz eine Lobby eröffnet, taucht sie hier auf."));
    }
    y = y0 + h - 118;
    if (s_v.err[0] && s_v.mode != LV_MATE)
        Wk_Text(WF_VAL, -1, x, y - 26, w, WK_RED, s_v.err);
    Wk_Text(WF_VAL, -1, x, y, w, WK_GREY, TR(L"Got an invitation code? Type or paste it here. An address works too.",
                                            L"Einladungscode bekommen? Hier eintippen oder einfügen. Eine Adresse geht auch."));
    Wk_Field(x, y + 22, w - 340, 50, addr, TR(L"code or address, for example 192.168.1.20", L"Code oder Adresse, zum Beispiel 192.168.1.20"), s_type == TY_ADDR, H_ADDR);
    Wk_Button(x + w - 326, y + 22, 124, 50, WB_STILL, NULL, TR(L"Paste", L"Einfügen"), H_PASTE);
    Wk_Button(x + w - 190, y + 22, 190, 50, addr[0] && s_v.have ? kind ? WB_MAIN : WB_RUST : WB_NA, NULL, TR(L"Connect", L"Verbinden"), H_CONNECT);

    /* how it works */
    w = (s_vw - 2 * M - 48) / 3;
    y = y0 + h + 28;
    for (i = 0; i < 3; i++) {
        x = M + i * (w + 24);
        Wk_Fill(x, y, w, 134, 0xC9070708);
        Wk_Box(x, y, w, 134, 0xFF57555A);
        Wk_Text(WF_INFO, -1, x + 26, y + 32, w - 52, WK_WHITE, k_step[i][g_de != 0][0]);
        Wk_Para(WF_TXT, x + 26, y + 62, w - 52, 24, 3, 0xFFDEDBD6, k_step[i][g_de != 0][1]);
    }
    Wk_Fade(1);
    Wk_Head(WTAB_COOP, TR(L"Back", L"Zurück"), EscName());
}

/* the lobby */
static const char *const k_roleIcon[4] = { "SelectRole_Armor", "SelectRole_Infantry", "SelectRole_Support", "SelectRole_Air" };

static void Player(float x, float y, float w, float h, const wchar_t *name, const wchar_t *what, const char *icon, int soviet, const wchar_t *state, DWORD col)
{
    Wk_Plate(x, y, w, h, WK_PLATE);
    Wk_Img(Art_Picture(soviet ? ART_FLAG_SU : ART_FLAG_US), x + 4, y + 4, w - 8, 34, 0.5f, 0.5f, 0xE8FFFFFF);
    Wk_Fill(x + 22, y + 58, 66, 66, 0xFF000000);
    Wk_Box(x + 22, y + 58, 66, 66, 0xFF77746F);
    if (icon)
        Wk_Icon(icon, x + 55, y + 91, 40, 0xFFFFFFFF);
    else
        Wk_Text(WF_TITLE, 0, x + 22, y + 91, 66, WK_SOFT, L"?");
    Wk_Text(WF_TITLE, -1, x + 110, y + 74, w - 250, WK_WHITE, name);
    Wk_Text(WF_TXT, -1, x + 110, y + 105, w - 134, WK_GREY, what);
    Wk_Text(WF_ROW, 1, x + w - 224, y + 74, 200, col, state);
}

static float s_wide[LV_MISSIONS];

static void Campaign(float y)
{
    float x = M, avail = s_vw - 2 * M - 6 * (s_v.nmaps - 1), big = 312, small, sum = 0;
    static float s_last;
    float dt = s_now - s_last;
    int i, host = s_v.mode == LV_HOST;
    wchar_t t[96];
    s_last = s_now;
    if (dt < 0 || dt > 0.5f)
        dt = 1;
    for (i = 0; i < s_v.nmaps; i++) {
        float to = i == s_v.map ? 1.0f : 0.0f, k = dt * 9;
        s_wide[i] += (to - s_wide[i]) * (k > 1 ? 1 : k);
        sum += s_wide[i];
    }
    if (sum < 0.01f)
        sum = 1;
    small = (avail - big) / (s_v.nmaps > 1 ? s_v.nmaps - 1 : 1);
    Wk_Text(WF_INFO, -1, M, y - 176, 0, WK_WHITE, TR(L"The campaign", L"Die Kampagne"));
    if (s_v.nwon)
        _snwprintf(t, NEL(t) - 1, TR(L"%d of %d won together", L"%d von %d zusammen gewonnen"), s_v.nwon, s_v.nmaps);
    else
        lstrcpynW(t, s_v.map >= 0 && s_v.map < s_v.nmaps ? s_v.name[s_v.map] : L"", NEL(t));
    t[NEL(t) - 1] = 0;
    if (s_v.nwon)
        Wk_Text(WF_KEY, 1, s_vw - M - 500, y - 176, 500, WK_GREY, t);
    for (i = 0; i < s_v.nmaps; i++) {
        float a = s_wide[i] / sum, w = small + (big - small) * a, h = 118 + 32 * a, g = host ? Wk_Glow(H_MAP + i) : 0, v = i <= s_v.map || s_v.won[i] ? 1.0f : 0.62f;
        int c;
        if (v < 1)
            v += (1 - v) * (a > g ? a : g);
        c = (int)(255 * v);
        Wk_Img(Art_MissionSmall(s_v.folder[i]), x, y - h, w, h, 0.5f, 0.5f, 0xFF000000 | c << 16 | c << 8 | c);
        Wk_Ramp(x, y - 50, w, 50, WR_DOWN, 0xDD000000);
        Wk_Box(x, y - h, w, h, i == s_v.map ? WK_WHITE : g > 0.4f ? 0xFFE0C0B0 : 0xFF8B8884);
        if (i == s_v.map)
            Wk_Box(x - 1, y - h - 1, w + 2, h + 2, WK_WHITE);
        Wk_Icon(s_v.soviet[i] ? "InGame_Flag_Ussr" : "InGame_Flag_Usa", x + 20, y - h + 14, 15, 0xF2FFFFFF);
        _snwprintf(t, NEL(t) - 1, L"%d", i + 1);
        t[NEL(t) - 1] = 0;
        Wk_TextS(WF_VAL, -1, x + 8, y - 17, 0, WK_WHITE, t);
        if (a > 0.6f)
            Wk_TextS(WF_VAL, -1, x + 40, y - 17, w - 70, WK_WHITE, s_v.name[i]);
        if (s_v.won[i])
            Wk_It(WI_ICON, x + w - 15, y - 17, 0, 0, WK_LIME, 0)->icon = IC_CHECK;
        if (host)
            Wk_Hit(x, y - h, w + 6, h, H_MAP + i);
        if (g > 0.6f && i != s_v.map && !s_rules) {
            wchar_t tip[128];
            _snwprintf(tip, NEL(tip) - 1, L"%d  %s", i + 1, s_v.name[i]);
            tip[NEL(tip) - 1] = 0;
            Wk_Tip(x - 20, y - h - 130, 380, tip, About(s_v.folder[i]), NULL);
        }
        x += w + 6;
    }
}

static int RuleRow(const UiRow *r)
{
    static int on;
    if (r->kind == UR_HEAD) {
        on = Lobby_IsRule(-1, r->label);
        return on;
    }
    return r->kind == UR_NOTE ? 0 : Lobby_IsRule(r->id, NULL);
}

static void Title(const wchar_t *small, const char *flag, const wchar_t *small2, const wchar_t *big, const wchar_t *text)
{
    wchar_t up[96];
    float x = M;
    x += Wk_TextS(WF_INFO, -1, x, 142, 0, WK_RUST, small) + 14;
    if (flag) {
        Wk_Icon(flag, x + 21, 142, 24, 0xFFFFFFFF);
        x += 56;
    }
    Wk_TextS(WF_INFO, -1, x, 142, 0, WK_RUST, small2);
    Wk_Upper(up, NEL(up), big);
    Wk_TextS(WF_BIG, -1, M, 204, s_vw * 0.62f, WK_WHITE, up);
    Wk_Para(WF_INFO, M, 268, s_vw * 0.42f > 820 ? 820 : s_vw * 0.42f, 30, 3, 0xFFE9E6E1, text);
}

static void LobbyTitle(void)
{
    wchar_t t[80];
    int i = s_v.map;
    if (s_v.special[0]) {
        Title(TR(L"Instead of the campaign", L"Statt der Kampagne"), NULL, L"", s_v.special, s_v.specialSub);
        return;
    }
    if (i < 0 || i >= s_v.nmaps)
        return;
    _snwprintf(t, NEL(t) - 1, TR(L"Mission %d of %d", L"Mission %d von %d"), i + 1, s_v.nmaps);
    t[NEL(t) - 1] = 0;
    Title(t, s_v.soviet[i] ? "InGame_Flag_Ussr" : "InGame_Flag_Usa",
          s_v.soviet[i] ? TR(L"You play the USSR", L"Ihr spielt die UdSSR") : TR(L"You play the USA", L"Ihr spielt die USA"), s_v.name[i], About(s_v.folder[i]));
}

static void Under(float x, float y, float w) { Wk_Fill(x, y, w, 32, 0xB0000000); }
static int Soviet(void) { return s_v.special[0] ? s_v.side == 3 : s_v.map >= 0 && s_v.map < s_v.nmaps && s_v.soviet[s_v.map]; }

static void Line(float x, float y, const wchar_t *label) { Wk_Text(WF_VAL, -1, x, y + 28, 196, WK_TEXT, label); }

static void Rules(void)
{
    static const wchar_t *const k_brief[2][2] = { { L"Pictures and narrator", L"Skip" }, { L"Mit Bildern und Erzähler", L"Überspringen" } };
    static const wchar_t *const k_films[2][2] = { { L"Show", L"Skip" }, { L"Zeigen", L"Überspringen" } };
    static const wchar_t *const k_own[2][2] = { { L"The same as you", L"Own role" }, { L"Dieselben wie du", L"Eigene Gattung" } };
    static const wchar_t *const k_cheat[2][3] = { { L"None", L"All", L"Selection \x2026" }, { L"Keine", L"Alle", L"Auswahl \x2026" } };
    const wchar_t *diff[4];
    float more = s_v.special[0] ? 0.0f : 56.0f, x = M + 28, y = s_vh - 640 - more + 26, cx = M + 28 + 206, cw = 720 - 56 - 206, w;
    wchar_t t[160];
    int i;
    for (i = 0; i < 4; i++)
        diff[i] = Lobby_DiffName(i);
    Wk_Plate(M, y - 26, 720, 330 + more, WK_PLATE);
    Line(x, y, TR(L"Difficulty", L"Schwierigkeit"));
    if (s_v.special[0]) {
        Wk_Text(WF_VAL, -1, cx, y + 28, cw, WK_WHITE, Lobby_DiffName(s_v.diff));
        y += 40;
        Wk_Text(WF_KEY, -1, cx, y + 16, cw, WK_GREY, TR(L"With two players about 60 % more enemies come.", L"Zu zweit kommen etwa 60 % mehr Gegner."));
        y += 44;
    } else {
        Wk_Seg(cx, y + 8, cw, 40, 4, diff, s_v.diff, H_DIFF, 0);
        y += 56;
        Line(x, y, TR(L"Campaign films", L"Filme davor"));
        Wk_Seg(cx, y + 8, cw, 40, 2, k_films[g_de != 0], !s_v.films, H_FILMS, 0);
        y += 56;
        Line(x, y, TR(L"Briefing", L"Einsatzbesprechung"));
        Wk_Seg(cx, y + 8, cw, 40, 2, k_brief[g_de != 0], !s_v.brief, H_BRIEF, 0);
        y += 56;
    }
    Line(x, y, TR(L"Partner's units", L"Truppen des Partners"));
    Wk_Seg(cx, y + 8, cw, 40, 2, k_own[g_de != 0], s_v.own, H_OWN, s_v.canSame ? 0 : 1);
    y += 56;
    Line(x, y, TR(L"Partner's cheats", L"Cheats des Partners"));
    Wk_Seg(cx, y + 8, cw, 40, 3, k_cheat[g_de != 0], s_v.cheat, H_CHEAT, 0);
    y += 66;
    w = Wk_Button(x, y, 0, 40, WB_STILL, NULL, TR(L"All rules \x2026", L"Alle Regeln \x2026"), H_RULES);
    if (s_v.special[0])
        _snwprintf(t, NEL(t) - 1, L"%s \x00B7 %s", TR(L"Drop anywhere", L"Absetzen überall"), s_v.orders ? TR(L"reinforcements", L"Verstärkung erlaubt") : TR(L"no reinforcements", L"keine Verstärkung"));
    else
        _snwprintf(t, NEL(t) - 1, TR(L"%s \x00B7 %d units at the start \x00B7 %s", L"%s \x00B7 %d Einheiten beim Start \x00B7 %s"),
               s_v.anywhere ? TR(L"Drop anywhere", L"Absetzen überall") : TR(L"Drop zones only", L"Nur Absetzzonen"), s_v.tanks,
               s_v.orders ? TR(L"reinforcements", L"Verstärkung erlaubt") : TR(L"no reinforcements", L"keine Verstärkung"));
    t[NEL(t) - 1] = 0;
    Wk_Text(WF_KEY, -1, x + w + 18, y + 20, 720 - 56 - w - 18, WK_GREY, t);
}

static void AllRules(void)
{
    float h = s_vh - 96 - 272;
    Wk_Fill(0, WK_HEADH, s_vw, s_vh, 0x50000000);
    Wk_Plate(M, 96, 780, h, WK_SOLID);
    Wk_Hit(M, 96, 780, h, H_PLATE);
    Wk_Text(WF_HEAD, -1, M + 36, 96 + 48, 500, WK_WHITE, TR(L"All rules", L"Alle Regeln"));
    Wk_Button(M + 780 - 36 - 180, 96 + 26, 180, 46, WB_MAIN, NULL, TR(L"Done", L"Fertig"), H_RULES);
    FormBegin(PG_COOP, RuleRow);
    Form(M + 36, 96 + 92, 780 - 72, h - 92 - 24);
}

static float Invite(float x, float y, float w)
{
    float y0 = y;
    int n;
    int st = s_net.host ? s_net.state : NI_OFF;
    if (st == NI_LINKED || (st != NI_OFF && s_net.code[0]))
        st = NI_CODE;                        /* it stays good */
    switch (st) {
    case NI_WORKING:
        n = Wk_Para(WF_TXT, x, y + 12, w, 24, 3, WK_GREY, s_net.text[0] ? s_net.text : TR(L"Making the code \x2026", L"Der Code wird gemacht \x2026"));
        return n * 24.0f + 12;
    case NI_CODE:
    case NI_LINKING:
        Wk_Text(WF_KEY, -1, x, y + 10, w, WK_GREY, TR(L"Invitation code for your friend", L"Einladungscode für deinen Mitspieler"));
        Wk_Button(x + w - 118, y - 8, 110, 28, WB_STILL, NULL, TR(L"New code", L"Neuer Code"), H_INVITE);
        y += 26;
        Wk_Fill(x, y, w, 54, 0xFF000000);
        Wk_Box(x, y, w, 54, 0xFFF0A27C);
        Wk_Text(lstrlenW(s_net.code) > 19 ? WF_VAL : WF_SUB, -1, x + 14, y + 27, w - 140, WK_WHITE, s_net.code);
        Wk_Button(x + w - 118, y + 7, 110, 40, WB_RUST, NULL, TR(L"Copy", L"Kopieren"), H_COPY);
        y += 66;
        n = Wk_Para(WF_KEY, x, y + 8, w, 22, 4, s_net.state == NI_FAILED ? WK_RED : WK_GREY, s_net.text);
        y += n * 22 + 8;
        Wk_Field(x, y, w - 220, 40, Typed(TY_ANSWER, s_answer), TR(L"answer code, if asked", L"Antwortcode, falls nötig"), s_type == TY_ANSWER, H_ANSWER);
        Wk_Button(x + w - 212, y, 104, 40, WB_STILL, NULL, TR(L"Paste", L"Einfügen"), H_ANSPASTE);
        Wk_Button(x + w - 100, y, 100, 40, Net_IsCode(Typed(TY_ANSWER, s_answer)) == 2 ? WB_MAIN : WB_NA, NULL, L"OK", H_ANSOK);
        return y + 44 - y0;
    case NI_FAILED:
        n = Wk_Para(WF_TXT, x, y + 12, w, 24, 4, WK_RED, s_net.text);
        y += n * 24 + 14;
        Wk_Button(x, y, 0, 44, WB_RUST, NULL, TR(L"Try again", L"Noch einmal"), H_INVITE);
        return y + 48 - y0;
    default:
        n = Wk_Para(WF_TXT, x, y + 12, w, 24, 3, WK_GREY, TR(L"In your home network your partner finds this lobby automatically. Over the internet, send a code:",
                                                            L"Im Heimnetz taucht deine Lobby beim Mitspieler von selbst auf. Übers Internet verschickst du einen Code:"));
        y += n * 24 + 14;
        Wk_Button(x, y, w, 54, WB_MAIN, NULL, TR(L"Invite with a code", L"Mit Code einladen"), H_INVITE);
        n = Wk_Para(WF_KEY, x, y + 70, w, 20, 3, WK_SOFT, TR(L"For this, public servers (Google, Cloudflare and others) are asked for your internet address. It is part of the code.",
                                                             L"Dafür werden öffentliche Server (Google, Cloudflare und andere) nach deiner Internetadresse gefragt. Sie steckt im Code."));
        return y + 66 + n * 20 - y0;
    }
}

static void PageLobby(void)
{
    float a = Ease((s_now - s_t0) * 4), x = s_vw - 568, w = 496, y;
    wchar_t t[160], own[64];
    int soviet = Soviet(), armed = s_armTick && (LONG)(GetTickCount() - s_armTick) < 4000, go;
    MapBack(s_v.mapFolder);
    Wk_Fade(a);
    if (!s_rules)
        LobbyTitle();
    Player(x, 100, w, 150, s_v.me[0] ? s_v.me : TR(L"You", L"Du"), TR(L"Host, that is you", L"Host, das bist du"), "SelectRole_Armor", soviet, TR(L"Ready", L"Bereit"), WK_LIME);
    y = 266;
    if (s_v.linked) {
        _snwprintf(own, NEL(own) - 1, L"%s", s_v.own ? TR(L"Partner, own role", L"Mitspieler, eigene Gattung") : TR(L"Partner, the same units", L"Mitspieler, dieselben Truppen"));
        own[NEL(own) - 1] = 0;
        Player(x, y, w, 150, s_v.other[0] ? s_v.other : TR(L"Partner", L"Mitspieler"), own, "SelectRole_Armor", soviet,
               s_v.away ? TR(L"in a mission", L"in einer Mission") : s_v.ready ? TR(L"Ready", L"Bereit") : TR(L"not ready", L"noch nicht bereit"),
               s_v.ready && !s_v.away ? WK_LIME : WK_GOLD);
        y += 150;
        if (s_net.state == NI_LINKED && s_net.ping >= 0) {
            _snwprintf(t, NEL(t) - 1, TR(L"Over the internet, %d ms", L"Übers Internet, %d ms"), s_net.ping);
            t[NEL(t) - 1] = 0;
            Wk_Text(WF_KEY, -1, x + 110, y - 18, w - 130, WK_SOFT, t);
        }
    } else {
        float h;
        static float s_h = 230;
        Wk_Plate(x, y, w, s_h, WK_PLATE);
        Wk_Text(WF_SUB, -1, x + 24, y + 34, w - 48, WK_WHITE, TR(L"Your partner is missing", L"Es fehlt noch dein Mitspieler"));
        h = 62 + Invite(x + 24, y + 62, w - 48) + 14;
        if (s_v.mine[0]) {
            _snwprintf(t, NEL(t) - 1, TR(L"Address in the home network: %S", L"Adresse im Heimnetz: %S"), s_v.mine);
            t[NEL(t) - 1] = 0;
            Wk_Text(WF_KEY, -1, x + 24, y + h + 6, w - 48, WK_SOFT, t);
            h += 24;
        }
        s_h = h + 4;
        y += s_h;
    }
    y += 20;
    go = s_v.linked && s_v.ready && !s_v.away && s_v.inMenu && (s_v.state == LS_LOBBY || s_v.state == LS_FILM);
    Wk_Button(x, y, w, 92, go ? WB_MAIN : WB_NA, NULL, TR(L"Start the mission", L"Mission starten"), H_START);
    Under(x, y + 98, w);
    Wk_Text(WF_VAL, 0, x, y + 114, w, go ? WK_LIME : WK_GREY,
            s_v.err[0] ? s_v.err : go && s_v.state == LS_FILM ? TR(L"Your partner is still watching the film. A click: do not wait", L"Dein Mitspieler sieht noch den Film. Klick: nicht warten")
            : go ? TR(L"You are both ready", L"Ihr seid beide bereit") : !s_v.linked ? TR(L"You can start once your partner is here", L"Geht, sobald dein Mitspieler da ist")
            : s_v.away ? TR(L"Your partner is still in a mission", L"Dein Mitspieler ist noch in einer Mission") : TR(L"Your partner has to click \x201CReady\x201D", L"Dein Mitspieler muss noch auf \x201E" L"Bereit\x201C klicken"));
    Wk_Button(x + w - 200, y + 136, 200, 38, armed ? WB_ARMED : WB_STILL, NULL, armed ? TR(L"Really close?", L"Wirklich schließen?") : TR(L"Close the lobby", L"Lobby schließen"), H_CLOSE);
    if (s_v.special[0]) {
        Wk_Button(M, s_vh - 190, 0, 50, WB_STILL, NULL, TR(L"Back to the campaign", L"Zurück zur Kampagne"), H_CAMPAIGN);
        Wk_Text(WF_KEY, -1, M, s_vh - 34, 0, WK_GREY, TR(L"You find survival and your own missions behind the tabs at the top.", L"Überleben und eigene Missionen findest du oben in den Reitern."));
    } else {
        Campaign(s_vh - 62);
        Wk_Text(WF_KEY, -1, M, s_vh - 34, 0, WK_GREY, TR(L"Click a picture to choose the mission. The mouse wheel turns the pages.", L"Klick auf ein Bild wählt die Mission. Mausrad blättert."));
        Wk_Text(WF_KEY, 1, s_vw - M - 700, s_vh - 34, 700, WK_GREY, TR(L"After a victory the next one follows automatically.", L"Nach einem Sieg geht es von selbst mit der nächsten weiter."));
    }
    if (s_rules)
        AllRules();
    else
        Rules();
    Wk_Fade(1);
    Wk_Head(WTAB_COOP, TR(L"Back", L"Zurück"), EscName());
}

/* the partner */
static void Fact(float x, float y, const wchar_t *label, const wchar_t *value)
{
    Wk_Text(WF_VAL, -1, x, y, 260, WK_GREY, label);
    Wk_Text(WF_VAL, -1, x + 270, y, 380, WK_WHITE, value);
}

static void PageMate(void)
{
    float a = Ease((s_now - s_t0) * 4), x = s_vw - 568, w = 496, y;
    wchar_t t[160];
    int i, soviet = Soviet(), armed = s_armTick && (LONG)(GetTickCount() - s_armTick) < 4000;
    float more;
    MapBack(s_v.linked ? s_v.mapFolder : "usfarmland3");
    Wk_Fade(a);
    if (!s_v.linked) {
        float h = 300, px = (s_vw - 860) / 2, py = (s_vh - h) / 2 - 40;
        int n, ans = !s_net.host && s_net.state == NI_ANSWER;
        Wk_Plate(px, py, 860, h, WK_SOLID);
        Wk_Text(WF_HEAD, -1, px + 40, py + 54, 780, WK_WHITE, ans ? TR(L"One more step", L"Noch ein Schritt") : !s_net.host && s_net.state == NI_FAILED ? TR(L"No connection", L"Keine Verbindung") : TR(L"Connecting \x2026", L"Verbinde \x2026"));
        if (ans) {
            Wk_Para(WF_INFO, px + 40, py + 100, 780, 26, 2, WK_TEXT, s_net.text);
            Wk_Fill(px + 40, py + 158, 780, 58, 0xFF000000);
            Wk_Box(px + 40, py + 158, 780, 58, 0xFFF0A27C);
            Wk_Text(WF_SUB, -1, px + 56, py + 187, 600, WK_WHITE, s_net.code);
            Wk_Button(px + 40 + 780 - 150, py + 166, 142, 42, WB_MAIN, NULL, TR(L"Copy", L"Kopieren"), H_COPY);
        } else {
            const wchar_t *say = !s_net.host && s_net.state != NI_OFF && s_net.state != NI_LINKED && s_net.text[0] ? s_net.text : s_v.err[0] ? s_v.err : TR(L"I am looking for the lobby of your host.", L"Ich suche die Lobby deines Hosts.");
            n = Wk_Para(WF_INFO, px + 40, py + 104, 780, 27, 4, !s_net.host && s_net.state == NI_FAILED ? WK_RED : WK_TEXT, say);
            (void)n;
            if (!s_net.host && s_net.state == NI_FAILED)
                Wk_Button(px + 40, py + h - 68, 220, 44, WB_MAIN, NULL, TR(L"Try again", L"Noch einmal"), H_RETRY);
        }
        Wk_Button(px + 860 - 40 - 200, py + h - 68, 200, 44, WB_STILL, NULL, TR(L"Cancel", L"Abbrechen"), H_CLOSE);
        Wk_Fade(1);
        Wk_Head(WTAB_COOP, TR(L"Back", L"Zurück"), EscName());
        return;
    }
    LobbyTitle();
    Player(x, 100, w, 150, s_v.other[0] ? s_v.other : TR(L"Host", L"Host"), TR(L"Host, chooses mission and rules", L"Host, wählt Mission und Regeln"), "SelectRole_Armor", soviet,
           s_v.state == LS_LOBBY ? TR(L"in the lobby", L"in der Lobby") : s_v.state == LS_LOADING ? TR(L"is loading", L"lädt")
           : s_v.state == LS_FILM ? TR(L"at the film", L"beim Film") : TR(L"in the mission", L"in der Mission"), WK_LIME);
    _snwprintf(t, NEL(t) - 1, L"%s", s_v.own ? Lobby_RoleName(s_v.role) : TR(L"Partner, the same units", L"Mitspieler, dieselben Truppen"));
    t[NEL(t) - 1] = 0;
    Player(x, 266, w, 150, s_v.me[0] ? s_v.me : TR(L"You", L"Du"), t, k_roleIcon[s_v.own ? s_v.role & 3 : 0], soviet,
           s_v.ready ? TR(L"Ready", L"Bereit") : TR(L"not ready", L"noch nicht bereit"), s_v.ready ? WK_LIME : WK_GOLD);
    y = 436;
    if (s_v.failed && s_v.state == LS_OPEN) {
        Wk_Button(x, y, w, 92, WB_MAIN, NULL, TR(L"Back into the mission", L"Zurück in die Mission"), H_AGAIN);
        Under(x, y + 98, w);
        Wk_Text(WF_VAL, 0, x, y + 114, w, WK_GREY, TR(L"The mission is still running", L"Die Mission läuft noch"));
    } else {
        Wk_Button(x, y, w, 92, s_v.ready ? WB_STILL : WB_MAIN, NULL, s_v.ready ? TR(L"Not ready after all", L"Doch noch nicht bereit") : TR(L"I am ready", L"Ich bin bereit"), H_READY);
        Under(x, y + 98, w);
        Wk_Text(WF_VAL, 0, x, y + 114, w, s_v.ready ? WK_LIME : WK_GREY,
                s_v.state == LS_FILM && s_v.ready ? TR(L"The host is still watching the film", L"Der Host sieht noch den Film")
                : s_v.state != LS_LOBBY && s_v.ready ? TR(L"The host is loading, you follow automatically", L"Der Host lädt, du kommst von selbst nach")
                : s_v.ready ? TR(L"Your host can start now", L"Dein Host kann jetzt starten") : TR(L"Click as soon as you want to begin", L"Klick, sobald es losgehen kann"));
    }
    Wk_Button(x + w - 200, y + 136, 200, 38, armed ? WB_ARMED : WB_STILL, NULL, armed ? TR(L"Really leave?", L"Wirklich gehen?") : TR(L"Leave the lobby", L"Lobby verlassen"), H_CLOSE);

    more = s_v.special[0] ? 0.0f : 32.0f;
    y = s_vh - 640 - more;
    Wk_Plate(M, y, 720, 330 + more, WK_PLATE);
    Wk_Text(WF_ROW, -1, M + 28, y + 36, 600, WK_RUST, TR(L"Chosen by the host", L"Vom Host gewählt"));
    Fact(M + 28, y + 78, TR(L"Difficulty", L"Schwierigkeit"), Lobby_DiffName(s_v.diff));
    Fact(M + 28, y + 110, TR(L"Drop anywhere", L"Absetzen überall"), s_v.anywhere ? TR(L"yes", L"ja") : TR(L"no, only in the zones", L"nein, nur in den Zonen"));
    Fact(M + 28, y + 142, TR(L"Reinforcements", L"Verstärkung rufen"), s_v.orders ? TR(L"yes", L"ja") : TR(L"no", L"nein"));
    _snwprintf(t, NEL(t) - 1, s_v.ncheats ? TR(L"%d allowed", L"%d erlaubt") : TR(L"none", L"keine"), s_v.ncheats);
    t[NEL(t) - 1] = 0;
    Fact(M + 28, y + 174, TR(L"Cheats for you", L"Cheats für dich"), t);
    if (more > 0)
        Fact(M + 28, y + 206, TR(L"Campaign films", L"Filme davor"), s_v.films ? TR(L"yes", L"ja") : TR(L"no", L"nein"));
    y += more;
    if (s_v.own) {
        const wchar_t *r[4];
        for (i = 0; i < 4; i++)
            r[i] = Lobby_RoleName(i);
        Wk_Text(WF_ROW, -1, M + 28, y + 226, 600, WK_RUST, TR(L"Your role", L"Deine Truppengattung"));
        Wk_Seg(M + 28, y + 248, 664, 46, 4, r, s_v.role, H_ROLE, 0);
    } else
        Wk_Para(WF_TXT, M + 28, y + 230, 664, 24, 2, WK_GREY, TR(L"You can order the same units and tactical aid as the host.", L"Du kannst dieselben Einheiten und Hilfswaffen anfordern wie der Host."));
    if (!s_v.special[0])
        Campaign(s_vh - 62);
    Wk_Text(WF_KEY, -1, M, s_vh - 34, 0, WK_GREY, TR(L"The host chooses the mission. Your game loads automatically when it starts.", L"Der Host wählt die Mission. Du lädst von selbst, wenn es losgeht."));
    Wk_Fade(1);
    Wk_Head(WTAB_COOP, TR(L"Back", L"Zurück"), EscName());
}

/* survival, settings */
#include "front_surv.inc"

static void PageSettings(void)
{
    Wk_Back(0, 0.5f, 0.5f, 0);
    Wk_Head(WTAB_SETTINGS, TR(L"Back", L"Zurück"), EscName());
}

/* the workspace */
static void Build(WsFrame *w)
{
    Wk_Begin(w);
    s_now = w->now;
    s_vw = w->vw;
    s_vh = w->vh;
    if (s_t0 < 0)
        s_t0 = s_now;
    w->world = 1;
    w->back = 1;
    w->toastY = 76;
    Lobby_View(&s_v);
    Net_Info(&s_net);
    switch (s_page) {
    case WTAB_START:    PageStart(); break;
    case WTAB_COOP:
        if (s_v.mode == LV_HOST)
            PageLobby();
        else if (s_v.mode == LV_MATE)
            PageMate();
        else
            PageJoin();
        break;
    case WTAB_SURVIVAL: PageSurvival(); break;
    case WTAB_SETTINGS: PageSettings(); break;
    }
}

static void Show(int page)
{
    if (page != s_page) {
        s_t0 = -1;
        s_rules = 0;
        s_armTick = 0;
        TypeEnd(1);
    }
    s_page = page;
}

static void Leave(int page)
{
    if (page == WTAB_COOP)
        Lobby_Do(LA_SEARCH, 0);
    if (page == WTAB_SETTINGS && Menu_IsOpen())
        Menu_Close();
}

static void Go(int page, int panel)
{
    if (page == WTAB_EDITOR) {
        Leave(s_page);
        Show(P_NONE);
        Menu_WsClose();
        Editor_OpenTab();
        return;
    }
    if (page != s_page)
        Leave(s_page);
    if (!OpenPage()) {
        Menu_Open(panel >= 0 ? panel : page == WTAB_COOP ? PG_COOP : page == WTAB_SURVIVAL ? PG_SURVIVAL : -1);
        return;
    }
    if (page == WTAB_SETTINGS && s_page != WTAB_SETTINGS)
        s_from = s_page == P_NONE ? WTAB_START : s_page;
    Show(page);
    if (page == WTAB_SETTINGS)
        Menu_Open(panel >= 0 ? panel : PG_GFX);
    if (page == WTAB_COOP)
        Lobby_Do(LA_SEARCH, 1);
}

static void Close(void)
{
    Leave(s_page);
    Show(P_NONE);
    Menu_WsClose();
}

static void Back(void)
{
    if (s_type)
        TypeEnd(0);
    else if (s_rules)
        s_rules = 0;
    else if (s_page == WTAB_START)
        Close();
    else
        Go(WTAB_START, -1);
}

int Front_HeadPress(int hit)
{
    if (hit < WKH_TAB || hit > WKH_HEAD)
        return 0;
    if (hit == WKH_CLOSE) {
        if (s_page == P_NONE)                /* the editor's page */
            Go(WTAB_START, -1);
        else
            Back();
    } else if (hit < WKH_TAB + WTAB_COUNT && (hit - WKH_TAB != s_page || s_page == P_NONE))
        Go(hit - WKH_TAB, -1);
    return 1;
}

void Front_Open(int tab) { Go(tab, -1); }
int Front_IsOpen(void) { return s_page != P_NONE; }
void Front_Duo(void)
{
    static CoView v;
    if (Menu_Where() == MW_MISSION) {
        Menu_Open(PG_COOP);
        return;
    }
    Lobby_View(&v);
    if (v.have && v.mode == LV_OFF)
        Lobby_Do(LA_OPEN, 0);
    Go(WTAB_COOP, -1);
}

int Front_Key(void)
{
    if (s_page != P_NONE) {
        Close();
        return 1;
    }
    if (Menu_Where() != MW_MAIN && Menu_Where() != MW_SUB)
        return 0;
    Go(s_seen == LV_HOST || s_seen == LV_MATE ? WTAB_COOP : WTAB_START, -1);
    return s_page != P_NONE;
}

static void Connect(void)
{
    const wchar_t *t = s_type == TY_ADDR ? s_buf : s_addr[0] ? s_addr : s_v.typed;
    wchar_t b[64];
    lstrcpynW(b, t, NEL(b));
    TypeEnd(1);
    if (!b[0])
        return;
    Lobby_Do(LA_SEARCH, 0);
    Lobby_Text(LT_JOIN, b);
    Lobby_Do(LA_JOIN, 0);
}

static int Press(int hit, int right, int x, int y)
{
    int was = s_type;
    (void)y;
    if (Front_HeadPress(hit))
        return 0;
    if (right) {
        if (hit < H_FORM)
            Back();
        else
            return FormPress(hit, 1, x);
        return 0;
    }
    if (was && !((was == TY_NAME && hit == H_NAME) || (was == TY_ADDR && (hit == H_ADDR || hit == H_CONNECT)) || (was == TY_ANSWER && (hit == H_ANSWER || hit == H_ANSOK))))
        TypeEnd(1);
    if (hit != H_CLOSE)
        s_armTick = 0;
    if (hit >= H_FORM)
        return FormPress(hit, 0, x);
    if (s_page == WTAB_SURVIVAL && SurvPress(hit))
        return 0;
    if (hit >= H_CARD && hit < H_CARD + 3)
        Go(hit == H_CARD ? WTAB_COOP : hit == H_CARD + 1 ? WTAB_SURVIVAL : WTAB_EDITOR, -1);
    else if (hit >= H_QUICK && hit < H_QUICK + 4)
        Go(WTAB_SETTINGS, k_quick[hit - H_QUICK].page);
    else if (hit >= H_MAP && hit < H_MAP + LV_MISSIONS)
        Lobby_Do(LA_MAP, hit - H_MAP);
    else if (hit >= H_FOUND && hit < H_FOUND + 8)
        Lobby_Do(LA_FOUND, hit - H_FOUND);
    else if (hit >= H_DIFF && hit < H_DIFF + 4)
        Lobby_Do(LA_DIFF, hit - H_DIFF);
    else if (hit == H_BRIEF || hit == H_BRIEF + 1)
        Lobby_Do(LA_BRIEF, hit == H_BRIEF);
    else if (hit == H_FILMS || hit == H_FILMS + 1)
        Lobby_Do(LA_FILMS, hit == H_FILMS);
    else if (hit == H_OWN || hit == H_OWN + 1)
        Lobby_Do(LA_OWN, hit - H_OWN);
    else if (hit >= H_CHEAT && hit < H_CHEAT + 3) {
        Lobby_Do(LA_CHEAT, hit - H_CHEAT);
        if (hit == H_CHEAT + 2)
            s_rules = 1;
    } else if (hit >= H_ROLE && hit < H_ROLE + 4)
        Lobby_Do(LA_BRANCH, hit - H_ROLE);
    else
        switch (hit) {
        case H_NAME:    if (was != TY_NAME) TypeStart(TY_NAME, s_v.me); break;
        case H_ADDR:    if (was != TY_ADDR) TypeStart(TY_ADDR, s_addr[0] ? s_addr : s_v.typed); break;
        case H_ANSWER:  if (was != TY_ANSWER) TypeStart(TY_ANSWER, s_answer); break;
        case H_PASTE:   if (!ClipGet(s_addr, NEL(s_addr))) Cheat_Msg(3000, TR(L"There is no text to paste", L"Es ist kein Text zum Einfügen da")); break;
        case H_ANSPASTE:
            ClipGet(s_answer, NEL(s_answer));
            break;
        case H_ANSOK:
            TypeEnd(1);
            Net_Accept(s_answer);
            break;
        case H_CONNECT: Connect(); break;
        case H_OPEN:    Lobby_Do(LA_SEARCH, 0); Lobby_Do(LA_OPEN, 0); s_t0 = -1; break;
        case H_START:   Lobby_Do(LA_START, 0); break;
        case H_READY:   Lobby_Do(LA_READY, !s_v.ready); break;
        case H_AGAIN:   Lobby_Do(LA_AGAIN, 0); break;
        case H_INVITE:  s_answer[0] = 0; Net_Invite(); break;
        case H_RETRY:   Lobby_Do(LA_JOIN, 0); break;
        case H_COPY:    Copy(s_net.code); break;
        case H_CAMPAIGN: Lobby_Do(LA_CAMPAIGN, 0); break;
        case H_RULES:   s_rules = !s_rules; break;
        case H_CLOSE:
            if (s_v.mode == LV_MATE && !s_v.linked)
                s_armTick = GetTickCount();
            if (!s_armTick || (LONG)(GetTickCount() - s_armTick) >= 4000) {
                s_armTick = GetTickCount() | 1;
                break;
            }
            s_armTick = 0;
            Lobby_Do(LA_CLOSE, 0);
            Lobby_Do(LA_SEARCH, 1);
            s_t0 = -1;
            break;
        }
    return 0;
}

static void Drag(int x, int y, int end)
{
    (void)y;
    if (!s_form.drag)
        return;
    if (!end && s_form.drag <= s_form.n)
        FormSlide(s_form.drag - 1, x);
    if (end)
        s_form.drag = 0;
}

static void Hover(int hit, int x, int y) { (void)hit; (void)x; (void)y; }

static void Wheel(int hit, int notches)
{
    if (hit >= H_FORM || hit == H_PLATE) {
        FormWheel(hit, notches);
        return;
    }
    if (s_page == WTAB_COOP && s_v.mode == LV_HOST && hit >= H_MAP && hit < H_MAP + LV_MISSIONS) {
        int m = s_v.map - notches;
        if (m >= 0 && m < s_v.nmaps) {
            Lobby_Do(LA_MAP, m);
            s_v.map = m;
        }
    }
}

static int State_(void) { return s_type ? WSS_TYPING : WSS_ESC; }

static void Key(int k, wchar_t ch)
{
    int n = lstrlenW(s_buf);
    if (!s_type) {
        if (k == WSK_ESC)
            Back();
        return;
    }
    switch (k) {
    case WSK_ESC:   TypeEnd(0); break;
    case WSK_ENTER:
        if (s_type == TY_ADDR)
            Connect();
        else
            TypeEnd(1);
        break;
    case WSK_BACK:
        if (n)
            s_buf[n - 1] = 0;
        break;
    case WSK_PASTE: {
        wchar_t t[64];
        if (ClipGet(t, NEL(t))) {
            t[TypeMax()] = 0;
            lstrcpynW(s_buf, t, NEL(s_buf));
        }
        break; }
    case WSK_CHAR:
        if (n < TypeMax()) {
            s_buf[n] = ch;
            s_buf[n + 1] = 0;
        }
        break;
    }
}

/* the entry in the main menu of the game */
static void BarBuild(WsFrame *w)
{
    static float s_shown = -1, s_lastNow;
    float y = w->vh * 265 / 768, h = 74, g, a;
    Wk_Begin(w);
    if (s_shown < 0 || w->now - s_lastNow > 0.5f)
        s_shown = w->now;
    s_lastNow = w->now;
    a = Ease((w->now - s_shown - 0.3f) * 3);
    g = Wk_Glow(H_BAR);
    Wk_Fade(a);
    Wk_Ramp(0, y, w->vw * 0.387f, h, WR_LEFT, 0xFF000000 | (int)(0x6A + 0x48 * g) << 16 | (int)(0x2B + 0x1C * g) << 8 | (int)(0x14 + 0x10 * g));
    Wk_Skin("MainMenuSplash", 0, y, w->vw * 0.387f, h, 0xFFFFFFFF);
    Wk_TextS(WF_TITLE, -1, 26 + 10 * g, y + 26, 0, WK_WHITE, L"WICFIX");
    Wk_TextS(WF_TXT, -1, 26 + 10 * g, y + 54, 0, 0xFFF3DDD2, TR(L"Co-op, survival, mission editor, settings", L"Koop, Überleben, Missionseditor, Einstellungen"));
    Wk_Hit(0, y, w->vw * 0.387f, h, H_BAR);
    Wk_Fade(1);
}
static int BarPress(int hit, int right, int x, int y)
{
    (void)x; (void)y;
    if (hit == H_BAR && !right)
        Go(s_seen == LV_HOST || s_seen == LV_MATE ? WTAB_COOP : WTAB_START, -1);
    return 0;
}
static void BarDrag(int x, int y, int end) { (void)x; (void)y; (void)end; }
static void BarWheel(int hit, int notches) { (void)hit; (void)notches; }
static int BarState(void) { return 0; }
static void BarKey(int k, wchar_t ch) { (void)k; (void)ch; }

static const UiWs k_bar = { BarBuild, BarPress, BarDrag, Hover, BarWheel, BarState, BarKey };
static const UiWs k_page = { Build, Press, Drag, Hover, Wheel, State_, Key };
static int OpenBar(void) { return Menu_WsOpen(&k_bar); }
static int OpenPage(void) { return Menu_WsOpen(&k_page); }

void Front_Frame(void)
{
    static int s_barOn, s_where = -1, s_wanted;
    int where = Menu_Where();
    Lobby_View(&s_v);
    if (where == MW_NOWHERE || where == MW_MISSION) {
        if (s_page != P_NONE || s_barOn) {
            s_page = P_NONE;
            s_type = TY_NONE;
            s_barOn = 0;
            Menu_WsClose();
        }
        /* back from a mission played together */
        s_wanted = s_v.mode == LV_HOST || s_v.mode == LV_MATE;
        s_where = where;
        return;
    }
    if (s_wanted && s_page == P_NONE) {
        s_wanted = 0;
        s_barOn = 0;
        Go(WTAB_COOP, -1);
    }
    s_where = where;
    if (s_page == WTAB_SETTINGS && !Menu_IsOpen())
        Go(s_from == WTAB_SETTINGS ? WTAB_START : s_from, -1);
    if (s_page != P_NONE) {
        s_barOn = 0;
        if (!Menu_WsIsOpen()) {
            Show(P_NONE);
            s_errs++;
        } else if (s_page == WTAB_COOP && s_seen != s_v.mode) {
            if (s_v.mode == LV_OFF)
                Lobby_Do(LA_SEARCH, 1);
            if (s_v.mode == LV_HOST || s_v.mode == LV_MATE || s_seen == LV_HOST || s_seen == LV_MATE)
                s_t0 = -1;
        }
        s_seen = s_v.mode;
        return;
    }
    s_seen = s_v.mode;
    if (where == MW_MAIN && !Menu_IsOpen() && s_errs < 3) {
        if (!Menu_WsIsOpen())
            s_barOn = OpenBar();
    } else if (s_barOn) {
        s_barOn = 0;
        Menu_WsClose();
    }
}

void Front_Install(void) {}
