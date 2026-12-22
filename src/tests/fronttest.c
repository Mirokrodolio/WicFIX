/* the full screen pages (front.c, wskit.c) as pictures, outside the game */
#define UITEST_NO_MAIN
#include "uitest.c"
#include "../wskit.h"
#include "../coview.h"
#include "../net.h"
#include "../mapstart.h"
#include "../survrows.h"

static CoView s_cv;
static NetInfo s_ni;
static const UiWs *s_ws;
static int s_where = MW_MAIN, s_menu, s_menuPage, s_editor, s_do, s_doV, s_dos, s_hot;
static float s_time = 10;
static DWORD *s_px10;
static wchar_t s_txt[64], s_say[200];
static UiRow s_rows[UI_MAXROWS];
static int s_nr, s_act, s_actOp, s_actV;

const char *Wf_Version(void) { return "2.3.4"; }
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { va_list ap; (void)ms; va_start(ap, fmt); _vsnwprintf(s_say, 199, fmt, ap); va_end(ap); }
void Lobby_View(CoView *v) { *v = s_cv; }
void Lobby_Do(int what, int v)
{
    s_do = what;
    s_doV = v;
    s_dos++;
    if (what == LA_SEARCH && v && s_cv.mode == LV_OFF) s_cv.mode = LV_SEARCH;
    if (what == LA_SEARCH && !v && s_cv.mode == LV_SEARCH) s_cv.mode = LV_OFF;
    if (what == LA_OPEN) s_cv.mode = LV_HOST;
    if (what == LA_CLOSE) s_cv.mode = LV_OFF;
    if (what == LA_MAP) s_cv.map = v;
}
void Lobby_Text(int what, const wchar_t *t) { s_do = 100 + what; lstrcpynW(s_txt, t, 64); }
const wchar_t *Lobby_RoleName(int r) { static const wchar_t *const k[4] = { L"Panzer", L"Infanterie", L"Unterstützung", L"Luft" }; return k[r & 3]; }
const wchar_t *Lobby_DiffName(int d) { static const wchar_t *const k[2][4] = { { L"Easy", L"Normal", L"Hard", L"Very hard" }, { L"Leicht", L"Normal", L"Schwer", L"Sehr schwer" } }; return k[g_de != 0][d & 3]; }
int Lobby_IsRule(int id, const wchar_t *head) { (void)id; (void)head; return 1; }
void Net_Invite(void) { s_do = 200; }
int Net_IsCode(const wchar_t *t) { return wcsncmp(t, L"WIC", 3) == 0 ? 1 : 0; }
void Net_Join(const wchar_t *c) { (void)c; }
void Net_Accept(const wchar_t *a) { (void)a; s_do = 201; }
void Net_Stop(void) {}
void Net_Info(NetInfo *n) { *n = s_ni; }
static const MapInfo k_maps[] = {
#include "mapnames.inc"
};
int Map_Count(void) { return ((int)(sizeof(k_maps) / sizeof(k_maps[0]))); }
const MapInfo *Map_Get(int i) { return i >= 0 && i < ((int)(sizeof(k_maps) / sizeof(k_maps[0]))) ? &k_maps[i] : NULL; }
int Survival_Best(int map, int *secs) { static const int k[8] = { 0, 9, 0, 12, 1, 0, 24, 0 }; if (secs) *secs = 700; return k[map & 7]; }
static UiRow s_surv[UI_MAXROWS];
static int s_nsurv;
void Editor_OpenTab(void) { s_editor++; }
int Menu_WsOpen(const UiWs *ws) { s_ws = ws; return 1; }
void Menu_WsClose(void) { s_ws = NULL; }
int Menu_WsIsOpen(void) { return s_ws != NULL; }
void Menu_Open(int page) { s_menu = 1; s_menuPage = page; }
void Menu_Close(void) { s_menu = 0; }
int Menu_IsOpen(void) { return s_menu; }
int Menu_Where(void) { return s_where; }
const wchar_t *Menu_KeyName(void) { return g_de ? L"ENDE" : L"END"; }
void Menu_SetInput(const wchar_t *t) { lstrcpynW(s_txt, t, 64); }
int Menu_PageRows(int page, UiRow *o) { if (page == PG_SURVIVAL) { memcpy(o, s_surv, sizeof(s_surv)); return s_nsurv; } memcpy(o, s_rows, sizeof(s_rows)); return s_nr; }
void Menu_PageAct(int page, int id, int op, int v) { (void)page; s_act = id; s_actOp = op; s_actV = v; }

static void Sample(void)
{
    static const char *const f[20] = { "berlin1", "seattle2", "seattle3", "usfarmland1", "ustown4", "usfarmland3", "usfarmland5", "ustown3", "europe4", "europe2",
        "norway1", "russia2", "russia4", "russia3", "newyork1", "usfarmland2", "ustown1", "usfarmland4", "seattle4", "seattle1" };
    static const wchar_t *const n[20] = { L"Berlin, an der Mauer", L"Seattle, Hafen und Kingdome", L"Seattle, I-90-Brücke", L"Weizenfelder", L"Pine Valley", L"Vorgebirge der Cascade Range",
        L"Ackerland am Wasser", L"Cascade Falls", L"Französische Riviera", L"Südfrankreich, Stadt am Hang", L"Norwegischer Fjord", L"Sowjetisches Kraftwerk", L"Sowjetischer U-Boot-Hafen",
        L"Sowjetischer Steinbruch", L"New York, Freiheitsstatue", L"Ödland nach der Bombe", L"Clearwater Creek", L"Autobahn vor Seattle", L"Insel im Puget-Sund", L"Seattle, Space Needle" };
    int i;
    memset(&s_cv, 0, sizeof(s_cv));
    memset(&s_ni, 0, sizeof(s_ni));
    s_cv.have = s_cv.inMenu = s_cv.canSame = 1;
    s_cv.nmaps = 20;
    s_cv.map = 4;
    for (i = 0; i < 20; i++) {
        s_cv.folder[i] = f[i];
        s_cv.name[i] = n[i];
        s_cv.soviet[i] = i == 0 || i == 3 || i == 6 || i == 10 || i == 13 || i == 17;
        s_cv.won[i] = i < 4;
    }
    s_cv.nwon = 4;
    strcpy(s_cv.mapFolder, "ustown4");
    lstrcpyW(s_cv.me, L"Parker");
    strcpy(s_cv.mine, "192.168.1.20");
    s_cv.diff = s_cv.anywhere = s_cv.orders = s_cv.brief = s_cv.films = 1;
    s_cv.tanks = 3;
}

static UiRow *SRow(int id, int kind, const wchar_t *label, const wchar_t *value, int pos, int n)
{
    UiRow *r = &s_surv[s_nsurv++];
    memset(r, 0, sizeof(*r));
    r->id = id;
    r->kind = kind;
    r->pos = pos;
    r->n = n;
    lstrcpynW(r->label, label, ((int)(sizeof(r->label) / sizeof(r->label[0]))));
    lstrcpynW(r->value, value, ((int)(sizeof(r->value) / sizeof(r->value[0]))));
    lstrcpynW(r->desc, L"Das ist die Erklärung zu dieser Zeile, in einem ganzen Satz.", ((int)(sizeof(r->desc) / sizeof(r->desc[0]))));
    return r;
}

static void SurvRows(int chal)
{
    s_nsurv = 0;
    SRow(-1, UR_NOTE, L"Der Gegner kommt in Wellen.", L"", 0, 0);
    SRow(-1, UR_HEAD, L"Karte", L"", 0, 0);
    SRow(SR_MAP, UR_CHOICE, L"Karte", L"?", chal ? 14 : 3, 29);
    SRow(SR_SIDE, UR_CHOICE, L"Seite", L"USA", 0, 2);
    SRow(SR_BEST, UR_INFO, L"Beste Leistung hier", chal ? L"noch keine, normal" : g_de ? L"12 Wellen in 14:20, normal" : L"12 waves in 14:20, normal", 0, 0);
    SRow(-1, UR_HEAD, L"Wie schwer", L"", 0, 0);
    SRow(SR_PRESET, UR_CHOICE, L"Schnellauswahl", L"Mittel", 2, 4);
    SRow(SR_DIFF, UR_CHOICE, L"Schwierigkeit", L"normal", 1, 3);
    SRow(-1, UR_HEAD, L"Wellen", L"", 0, 0);
    SRow(SR_WAVES, UR_SLIDER, L"Anzahl der Wellen", L"10", chal ? 4 : 1, 5);
    SRow(SR_STRENGTH, UR_SLIDER, L"Stärke der ersten Welle", L"klein", 1, 5);
    SRow(SR_GROWTH, UR_SLIDER, L"Zuwachs pro Welle", L"+15 %", 3, 8);
    SRow(SR_PAUSE, UR_SLIDER, L"Pause zwischen den Wellen", g_de ? L"90 Sek." : L"90 s", 4, 8);
    SRow(SR_PREVIEW, UR_TOGGLE, L"Nächste Welle ankündigen", L"", 0, 0)->flags = URF_ON;
    SRow(SR_BOSS, UR_TOGGLE, L"Elite-Einheiten und Nachschub", L"", 0, 0)->flags = URF_ON;
    SRow(-1, UR_HEAD, L"Gegner", L"", 0, 0);
    SRow(SR_KIND0, UR_TOGGLE, L"Fußtruppen", L"", 0, 0)->flags = URF_ON;
    SRow(SR_KIND0 + 2, UR_TOGGLE, L"Panzer", L"", 0, 0)->flags = URF_ON;
    SRow(-1, UR_HEAD, L"Deine Regeln", L"", 0, 0);
    SRow(SR_GOAL, UR_CHOICE, L"Ziel", L"nur überleben", 0, 2);
    SRow(SR_AP, UR_SLIDER, L"Punkte am Anfang", L"5000", 3, 8);
    SRow(-1, UR_HEAD, L"Los geht's", L"", 0, 0);
    SRow(SR_START, UR_ACTION, L"Überleben starten", L"Starten", 0, 0);
    SRow(SR_DUO, UR_ACTION, L"Das zu zweit spielen", L"Zur Lobby", 0, 0);
    SRow(-1, UR_HEAD, L"Freunde herausfordern", L"", 0, 0);
    SRow(SR_COPY, UR_ACTION, L"Meine letzte Runde als Code kopieren", L"Kopieren", 0, 0);
    SRow(SR_PASTE, UR_ACTION, L"Code einfügen", L"Einfügen", 0, 0);
    if (chal) {
        UiRow *r = SRow(SR_CHAL, UR_INFO, L"Zu schlagen", L"12 Wellen in 14:20", 0, 0);
        lstrcpynW(r->desc, L"Sowjetischer U-Boot-Hafen, normal, unbegrenzt, Stellung halten", ((int)(sizeof(r->desc) / sizeof(r->desc[0]))));
        SRow(SR_LAST, UR_INFO, L"Dein bester Versuch", L"8 Wellen in 10:02", 0, 0);
        SRow(SR_CHALSTART, UR_ACTION, L"Herausforderung starten", L"Starten", 0, 0);
        SRow(SR_CHALDROP, UR_ACTION, L"Herausforderung löschen", L"Löschen", 0, 0);
    }
}

static void Rows(void)
{
    UiRow *r;
    s_f.nrows = 0;
    Row(UR_HEAD, 0, L"Regeln für den Mitspieler", NULL, NULL);
    Row(UR_TOGGLE, URF_ON, L"Absetzen überall", NULL, L"An: Verstärkung landet überall auf der Karte. Aus: nur in den Zonen der Karte, oft weit weg.");
    Row(UR_TOGGLE, 0, L"Verstärkung rufen", NULL, L"An: Dein Mitspieler bekommt Punkte und kann Einheiten bestellen.");
    r = Row(UR_CHOICE, 0, L"Einheiten des Mitspielers", L"Wie der Host", L"Dein Mitspieler kann dieselben Einheiten und Hilfswaffen anfordern wie du.");
    Pos(r, 0, 2);
    r = Row(UR_SLIDER, 0, L"Einheiten beim Start", L"3", L"Panzer. Sie erscheinen bei deinen Einheiten.");
    Pos(r, 3, 7);
    Row(UR_ACTION, 0, L"Mission starten", L"Starten", L"Los geht's.");
    Row(UR_ACTION, URF_NA, L"Nicht möglich", L"Starten", L"Geht gerade nicht, weil niemand da ist.");
    Row(UR_TEXT, 0, L"Dein Name", L"Parker", L"So sieht dich dein Mitspieler.");
    Row(UR_INFO, 0, L"Deine Adresse", L"192.168.1.20", L"Nur nötig, wenn die Suche nichts findet.");
    Row(UR_HEAD, 0, L"Cheats für den Mitspieler", NULL, NULL);
    { int i; for (i = 0; i < 16; i++) { wchar_t t[40]; _snwprintf(t, 40, L"Cheat Nummer %d", i + 1); Row(UR_TOGGLE, i % 3 ? 0 : URF_ON, t, NULL, NULL); } }
    memcpy(s_rows, s_f.rows, sizeof(s_rows));
    s_nr = s_f.nrows;
}

enum { FS_BAR, FS_START, FS_JOIN, FS_JOINNONE, FS_HOST, FS_INVITE, FS_HOSTCODE, FS_RULES, FS_MATE, FS_MATEWAIT, FS_ANSWER, FS_SURV, FS_SURVALL, FS_CHAL, FS_SETTINGS, FS_HOSTFAIL, FS_MATEFAIL, FS_HOSTSURV, FS_MATEOWN, FS_N };
static const char *const k_fs[FS_N] = { "bar", "start", "join", "joinnone", "host", "invite", "hostcode", "rules", "mate", "matewait", "answer", "survival", "survall", "challenge", "settings", "hostfail", "matefail", "hostsurv", "mateown" };

static void FrameOf(int W, int H)            /* what cheats.c does */
{
    s_f.ws.n = s_f.ws.ntext = s_f.ws.world = s_f.ws.back = s_f.ws.toastY = 0;
    s_f.ws.vw = W / Ws_Unit(W, H);
    s_f.ws.vh = H / Ws_Unit(W, H);
    s_f.ws.hot = s_hot;
    s_f.ws.now = s_time;
    if (s_ws)
        s_ws->build(&s_f.ws);
}

static int Find_(int hit, float *x, float *y)
{
    int i;
    for (i = s_f.ws.n - 1; i >= 0; i--)
        if (s_f.ws.it[i].hit == hit) {
            *x = s_f.ws.it[i].x + s_f.ws.it[i].w / 2;
            *y = s_f.ws.it[i].y + s_f.ws.it[i].h / 2;
            return 1;
        }
    return 0;
}

static void Setup(int sc)
{
    Base(PG_GFX);
    s_f.open = 0;
    s_f.scale = s_f.opacity = 1;
    if (getenv("FT_EN"))
        g_de = 0;
    Sample();
    Rows();
    SurvRows(sc == FS_CHAL);
    s_f.open = 0;
    s_hot = 0;
    s_menu = 0;
    if (Front_IsOpen())
        Front_Key();
    s_ws = NULL;
    Front_Frame();
    if (sc == FS_BAR)
        return;
    Front_Open(sc == FS_START ? WTAB_START : sc == FS_SURV || sc == FS_SURVALL || sc == FS_CHAL ? WTAB_SURVIVAL : sc == FS_SETTINGS ? WTAB_SETTINGS : WTAB_COOP);
    if (sc == FS_START)
        s_hot = 0x101;
    if (sc == FS_JOIN) {
        s_cv.mode = LV_SEARCH;
        s_cv.nfound = 2;
        lstrcpyW(s_cv.found[0].name, L"Parker");
        lstrcpyW(s_cv.found[0].mission, L"Mission 5, Pine Valley");
        strcpy(s_cv.found[0].folder, "ustown4");
        s_cv.found[0].same = s_cv.found[1].same = 1;
        lstrcpyW(s_cv.found[1].name, L"Bannon");
        lstrcpyW(s_cv.found[1].mission, L"Mission 12, Sowjetisches Kraftwerk");
        strcpy(s_cv.found[1].folder, "russia2");
        s_cv.found[1].full = 1;
    }
    if (sc == FS_HOST || sc == FS_INVITE || sc == FS_HOSTCODE || sc == FS_HOSTFAIL || sc == FS_RULES || sc == FS_HOSTSURV) {
        s_cv.mode = LV_HOST;
        if (sc == FS_HOST || sc == FS_RULES || sc == FS_HOSTSURV) {
            s_cv.linked = s_cv.ready = 1;
            lstrcpyW(s_cv.other, L"Sawyer");
        }
        if (sc == FS_HOST && !getenv("FT_PHOTO"))
            s_hot = 0x209;
    }
    if (sc == FS_HOSTCODE || sc == FS_HOSTFAIL) {
        s_ni.host = 1;
        s_ni.state = NI_CODE;
        lstrcpyW(s_ni.code, sc == FS_HOSTCODE ? L"7KQ2-M9XA-44TP-ZRW8" : L"7KQ2-M9XA-44TP-ZRW8-MMWW");
        lstrcpyW(s_ni.text, L"Schick diesen Code deinem Freund. Zeigt sein Spiel eine Antwort an, gib diese Antwort hier ein.");
        if (sc == FS_HOSTFAIL) {
            s_ni.state = NI_FAILED;
            lstrcpyW(s_ni.text, L"Kein Weg zu deinem Freund, beide Router sind streng. Lass dich von ihm einladen. Klappt das auch nicht: In einem Router UPnP erlauben oder ein Handy als Hotspot nehmen.");
        }
    }
    if (sc == FS_HOSTSURV || sc == FS_MATEOWN) {
        int sv = sc == FS_HOSTSURV;
        s_cv.kind = sv ? 1 : 2;
        s_cv.side = sv ? 1 : 3;
        s_cv.map = -1;
        s_cv.anywhere = s_cv.orders = 1;
        s_cv.tanks = s_cv.brief = s_cv.films = 0;
        strcpy(s_cv.mapFolder, sv ? "do_studio" : "seattle2");
        lstrcpyW(s_cv.special, g_de ? sv ? L"Überleben, 10 Wellen" : L"Haltet die Brücke bis zum Morgen!" : sv ? L"Survival, 10 waves" : L"Hold the bridge until the morning!");
        lstrcpyW(s_cv.specialSub, g_de ? sv ? L"Karte: Hollywood" : L"Karte: Erster Kontakt" : sv ? L"Map: Hollywood" : L"Map: First contact");
    }
    if (sc == FS_MATE || sc == FS_MATEOWN) {
        s_cv.mode = LV_MATE;
        s_cv.linked = s_cv.own = 1;
        s_cv.role = 3;
        lstrcpyW(s_cv.other, L"Parker");
        lstrcpyW(s_cv.me, L"Sawyer");
    }
    if (sc == FS_MATEWAIT || sc == FS_ANSWER || sc == FS_MATEFAIL) {
        s_cv.mode = LV_MATE;
        if (sc == FS_MATEFAIL) {
            s_ni.state = NI_FAILED;
            lstrcpyW(s_ni.text, L"Kein Weg zu deinem Freund, beide Router sind streng. Lass dich von ihm einladen. Klappt das auch nicht: In einem Router UPnP erlauben oder ein Handy als Hotspot nehmen.");
        }
        if (sc == FS_ANSWER) {
            s_ni.state = NI_ANSWER;
            lstrcpyW(s_ni.code, L"7KQ2-M9XA-44TP-ZRW8");
            lstrcpyW(s_ni.text, L"Schick diese Antwort deinem Freund, er gibt sie bei seiner Einladung ein. Dein Router ist streng: Klappt es nicht, lade du ihn ein.");
        }
    }
    if (sc == FS_SETTINGS) {
        Base(PG_GFX);
        Engine(0);
        s_f.dock = 1;
    }
}

static DWORD *Settle(int W, int H, int nine);
static void Press_(int hit, const char *what);
static DWORD *FScene(int s, int W, int H, int nine)
{
    Setup(s);
    if (s == FS_RULES || s == FS_SURVALL) {
        FrameOf(W, H);
        Press_(0x12B, "all rules");
    }
    return Settle(W, H, nine);
}

static DWORD *Settle(int W, int H, int nine)
{
    DWORD *px = NULL;
    int i, k, more = 1;
    for (i = 0; i < 60 && (more || i < 14); i++) {
        s_time += 0.1f;
        Front_Frame();
        FrameOf(W, H);
        free(px);
        px = nine ? Render9(W, H) : Render10(W, H);
        for (k = more = 0; k < s_f.ws.n; k++)
            more |= (s_f.ws.it[k].kind == WI_IMAGE || s_f.ws.it[k].kind == WI_SKIN) && Art_Ready(s_f.ws.it[k].txt) == 0;
        if (more)
            Sleep(20);
    }
    Sleep(450);
    for (i = 0; i < 2; i++) {
        s_time += 0.1f;
        FrameOf(W, H);
        free(px);
        px = nine ? Render9(W, H) : Render10(W, H);
    }
    return px;
}

static void Press_(int hit, const char *what)
{
    float x, y, u;
    int W, H;
    if (!Find_(hit, &x, &y)) {
        Check(0, "%s: widget %X is not there", what, hit);
        return;
    }
    Ov_ScreenSize(&W, &H);
    u = Ws_Unit(W, H);
    s_ws->press(hit, 0, (int)(x * u), (int)(y * u));
    if (s_ws)
        s_ws->drag((int)(x * u), (int)(y * u), 1);
}

static void Behave(void)                     /* presses */
{
    int i, m;
    Setup(FS_BAR);
    free(Settle(1920, 1080, 0));
    Check(s_f.ws.n > 0 && !s_f.ws.back, "the entry in the main menu is there");
    Press_(0x300, "main menu entry");
    Check(Front_IsOpen(), "it opens the start page");
    free(Settle(1920, 1080, 0));
    Press_(0x100, "co-op card");
    Check(s_cv.mode == LV_SEARCH, "the search starts by itself");
    free(Settle(1920, 1080, 0));
    Press_(0x122, "address field");
    Check(s_ws->state() & WSS_TYPING, "typing");
    for (i = 0; i < 80; i++)
        s_ws->key(WSK_CHAR, L'7');
    FrameOf(1920, 1080);
    s_ws->key(WSK_ENTER, 0);
    Check(lstrlenW(s_txt) == 62 && s_do == LA_JOIN, "the address goes to the lobby (%d, %d)", lstrlenW(s_txt), s_do);
    Lobby_Do(LA_SEARCH, 1);
    s_ws->key(WSK_ESC, 0);
    Check(Front_IsOpen() && s_cv.mode == LV_OFF, "Esc: back to the start page, the search stops");
    Press_(WKH_TAB + WTAB_COOP, "tab co-op") ;
    free(Settle(1920, 1080, 0));
    Press_(0x121, "open a lobby");
    Check(s_cv.mode == LV_HOST, "lobby open");
    free(Settle(1920, 1080, 0));
    for (m = 0; m < 20; m++) {
        FrameOf(1920, 1080);
        Press_(0x200 + m, "mission");
        Check(s_cv.map == m, "mission %d chosen", m);
    }
    FrameOf(1920, 1080);
    s_ws->wheel(0x205, 1);
    Check(s_cv.map == 18, "the wheel turns back");
    FrameOf(1920, 1080);
    Press_(0x125, "close the lobby");
    Check(s_cv.mode == LV_HOST, "one press does not close it");
    Press_(0x125, "close the lobby");
    Check(s_cv.mode != LV_HOST, "the second one does");
    Setup(FS_RULES);
    free(Settle(1920, 1080, 0));
    Press_(0x12B, "all rules");
    free(Settle(1920, 1080, 0));
    Press_(0x4000 + 1 * 8 + 4, "toggle off");
    Check(s_act == 1 && s_actOp == UO_SET && s_actV == 0, "switch");
    Press_(0x4000 + 3 * 8 + 2, "choice on");
    Check(s_act == 3 && s_actV == 1, "choice");
    Press_(0x4000 + 4 * 8 + 3, "slider");
    Check(s_act == 4 || s_act == 3, "slider (%d %d)", s_act, s_actV);
    Press_(0x4000 + 7 * 8 + 3, "text");
    s_ws->key(WSK_CHAR, L'x');
    s_ws->key(WSK_ENTER, 0);
    Check(s_act == 7 && s_actOp == UO_TEXT && !lstrcmpW(s_txt, L"Parkerx"), "text of a row");
    Check(Front_Key() && !Front_IsOpen(), "the menu key closes everything");
    Setup(FS_START);
    free(Settle(1920, 1080, 0));
    Press_(0x111, "graphics");
    Check(s_menu && s_menuPage == PG_GFX, "settings open the panel");
    s_menu = 0;
    Front_Frame();
    free(Settle(1920, 1080, 0));
    Press_(0x102, "editor");
    Check(s_editor == 1 && !Front_IsOpen(), "the editor takes over");
    Setup(FS_START);
    s_where = MW_NOWHERE;
    Front_Frame();
    Check(!Front_IsOpen() && !s_ws, "a mission loads: nothing of ours");
    s_cv.mode = LV_HOST;
    Front_Frame();
    s_where = MW_MAIN;
    Front_Frame();
    Check(Front_IsOpen(), "back from a co-op mission: the lobby is there again");
}

int main(int argc, char **argv)
{
    static const int size[5][2] = { { 1920, 1080 }, { 3840, 2160 }, { 1280, 720 }, { 1024, 768 }, { 3440, 1440 } };
    GpInput in = { 1, NULL, FALSE, FALSE };
    ULONG_PTR tok;
    HRESULT hr;
    int i, s, only = -1, W0 = argc > 4 ? atoi(argv[3]) : 0, H0 = argc > 4 ? atoi(argv[4]) : 0;
    lstrcpynA(s_out, argc > 1 ? argv[1] : ".", MAX_PATH - 40);
    for (i = 0; argc > 2 && i < FS_N; i++)
        if (!strcmp(argv[2], k_fs[i]))
            only = i;
    GdiplusStartup(&tok, &in, NULL);
    hr = D3D10CreateDevice(NULL, D3D10_DRIVER_TYPE_HARDWARE, NULL, 0, D3D10_SDK_VERSION, &s_d10);
    s_d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (FAILED(hr) || !s_d3d9 || !LoadD3DX10() || !LoadD3DX9()) {
        printf("no device or D3DX missing: %08lX\n", hr);
        return 99;
    }
    for (i = 0; i < 5; i++) {
        int W = W0 ? W0 : size[i][0], H = H0 ? H0 : size[i][1], nine;
        if (W0 && i)
            break;
        LoadBg(W, H);
        for (s = 0; s < FS_N; s++) {
            if (only >= 0 && s != only)
                continue;
            for (nine = 0; nine < 1 + (i == 0); nine++) {
                char name[80];
                DWORD *px;
                FreeArt(1);
                px = FScene(s, W, H, nine);
                Check(s_f.ws.n < WS_MAXITEMS && s_f.ws.ntext < WS_MAXTEXT, "%s: list full (%d items, %d letters)", k_fs[s], s_f.ws.n, s_f.ws.ntext);
                sprintf(name, "f_%s_%dx%d%s", k_fs[s], W, H, nine ? "_dx9" : "");
                Save(name, px, W, H);
                if (nine) {
                    DWORD *b = s_px10;
                    int d = 0, n;
                    for (n = 0; n < W * H; n++)
                        d += abs((int)(px[n] >> 8 & 255) - (int)(b[n] >> 8 & 255)) > 24;
                    Check(d < W * H / 200, "%s: DX9 and DX10 differ in %d pixels", k_fs[s], d);
                    free(s_px10);
                    s_px10 = NULL;
                } else if (i == 0) {
                    s_px10 = px;
                    px = NULL;
                }
                free(px);
            }
        }
        s_quiet = 1;
    }
    if (only < 0) {
        LoadBg(1920, 1080);
        Behave();
    }
    printf("RESULT %d checks ok, %d failed\n", s_ok, s_bad);
    return s_bad;
}
