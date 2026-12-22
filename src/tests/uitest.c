/* the menu renderer (overlay.c) outside the game */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

/* overlay.c looks for wic1.sdf next to the exe of the process */
static char s_game[MAX_PATH] = "E:\\GOG\\World in Conflict - Complete Edition\\wic.exe";
static DWORD WINAPI FakeGMFN(HMODULE m, LPSTR buf, DWORD n)
{
    if (!m) {
        lstrcpynA(buf, s_game, (int)n);
        return (DWORD)lstrlenA(buf);
    }
    return GetModuleFileNameA(m, buf, n);
}
#define GetModuleFileNameA FakeGMFN
#include "../art.h"
static int s_noSkins;
#define Art_Ready(n) (s_noSkins ? -1 : Art_Ready(n))
#include "../overlay.c"
#undef Art_Ready
#include "../art.c"
#undef GetModuleFileNameA

char g_dir[MAX_PATH] = "Q:\\none\\";
char g_ini[MAX_PATH];
int g_de = 1;
int g_noLaa;
static int s_quiet;
void Log(const char *fmt, ...)
{
    va_list ap;
    if (s_quiet)
        return;
    va_start(ap, fmt);
    printf("  log: ");
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
static UiFrame s_f;
static int s_wheel, s_hide, s_throw;
const UiFrame *Menu_Frame(void)
{
    if (s_throw)
        RaiseException(0xE0001234, 0, 0, NULL);
    return &s_f;
}
int Menu_TakeScrollRows(void)
{
    int n = s_wheel;
    s_wheel = 0;
    return n;
}
int ModSave_HideOverlay(void) { return s_hide; }

static int s_bad, s_ok;
static int s_textOnly;
static void Check(int ok, const char *fmt, ...)
{
    va_list ap;
    if (ok) {
        s_ok++;
        return;
    }
    s_bad++;
    va_start(ap, fmt);
    printf("FAIL: ");
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

/* sample frames */
static UiRow *Row(int kind, DWORD flags, const wchar_t *label, const wchar_t *value, const wchar_t *desc)
{
    UiRow *r = &s_f.rows[s_f.nrows];
    if (s_f.nrows >= UI_MAXROWS)
        return r - 1;
    ZeroMemory(r, sizeof(*r));
    r->id = kind == UR_HEAD || kind == UR_NOTE ? -1 : s_f.nrows;
    r->kind = kind;
    r->flags = flags;
    r->bar = -1.0f;
    lstrcpynW(r->label, label, 72);
    lstrcpynW(r->value, value ? value : L"", 64);
    lstrcpynW(r->desc, desc ? desc : L"", 200);
    s_f.nrows++;
    return r;
}
static void Pos(UiRow *r, int pos, int n)
{
    r->pos = pos;
    r->n = n;
}
static void Nav(int page, int sec, int icon, int badge, DWORD fl, const wchar_t *name)
{
    UiNav *p = &s_f.nav[s_f.nnav++];
    p->page = page;
    p->section = sec;
    p->icon = icon;
    p->badge = badge;
    p->flags = fl;
    lstrcpynW(p->name, name, 32);
}
static void Btn(int id, DWORD fl, const wchar_t *t, const wchar_t *key)
{
    UiBtn *b = &s_f.btn[s_f.nbtn++];
    b->id = id;
    b->flags = fl;
    lstrcpynW(b->text, t, 40);
    lstrcpynW(b->key, key, 16);
}
static void Stat(const wchar_t *l, const wchar_t *v)
{
    lstrcpynW(s_f.stat[s_f.nstat].label, l, 20);
    lstrcpynW(s_f.stat[s_f.nstat++].value, v, 40);
}

static void Base(int page)
{
    ZeroMemory(&s_f, sizeof(s_f));
    s_f.open = 1;
    s_f.scale = 1.0f;
    s_f.opacity = 1.0f;
    s_f.fx = s_f.fy = -1.0f;
    s_f.sel = s_f.hotRow = s_f.hotPart = -1;
    s_f.hudBar = -1.0f;
    lstrcpyW(s_f.title, L"WICFIX");
    lstrcpyW(s_f.sub, TR(L"Cheats and settings", L"Cheats und Einstellungen"));
    Stat(TR(L"Mission", L"Mission"), L"russia2");
    Stat(TR(L"Side", L"Seite"), L"NATO");
    Stat(TR(L"Memory", L"Speicher"), TR(L"1.17 of 4 GB", L"1,17 von 4 GB"));
    Stat(TR(L"Graphics", L"Grafik"), L"DX10");
    s_f.section[UIS_CHEATS] = L"CHEATS";
    s_f.section[UIS_MISSIONS] = TR(L"MISSIONS", L"MISSIONEN");
    s_f.section[UIS_WICFIX] = L"WICFIX";
#define ACT(p) (page == (p) ? UNF_ACTIVE : 0)
    Nav(PG_FAV, UIS_FAV, IC_STAR, 0, ACT(PG_FAV), TR(L"Favorites", L"Favoriten"));
    Nav(PG_REINF, UIS_CHEATS, IC_CHUTE, 5, ACT(PG_REINF), TR(L"Reinforcements", L"Verstärkung"));
    Nav(PG_UNITS, UIS_CHEATS, IC_TANK, 3, ACT(PG_UNITS), TR(L"Units", L"Einheiten"));
    Nav(PG_TA, UIS_CHEATS, IC_TARGET, 12, ACT(PG_TA), TR(L"Tactical aid", L"Hilfswaffen"));
    Nav(PG_COMBAT, UIS_CHEATS, IC_BURST, 1, ACT(PG_COMBAT), TR(L"Combat", L"Kampf"));
    Nav(PG_VIEW, UIS_CHEATS, IC_EYE, 0, ACT(PG_VIEW) | UNF_HOT, TR(L"View", L"Ansicht"));
    Nav(PG_GAME, UIS_CHEATS, IC_CLOCK, 0, ACT(PG_GAME) | UNF_NA, TR(L"Game", L"Spiel"));
    Nav(PG_SURVIVAL, UIS_MISSIONS, IC_SHIELD, 0, ACT(PG_SURVIVAL), TR(L"Survival", L"Überleben"));
    Nav(PG_EDITOR, UIS_MISSIONS, IC_PENCIL, 0, ACT(PG_EDITOR), TR(L"Mission editor", L"Missionseditor"));
    Nav(PG_COOP, UIS_MISSIONS, IC_MAN, 0, ACT(PG_COOP), TR(L"Co-op", L"Koop"));
    Nav(PG_GFX, UIS_WICFIX, IC_MONITOR, 0, ACT(PG_GFX), TR(L"Graphics", L"Grafik"));
    Nav(PG_ENGINE, UIS_WICFIX, IC_CHIP, 0, ACT(PG_ENGINE), L"Engine");
    Nav(PG_LOG, UIS_WICFIX, IC_DOC, 0, ACT(PG_LOG), TR(L"Log", L"Protokoll"));
    Nav(PG_MENU, UIS_WICFIX, IC_SLIDERS, 0, ACT(PG_MENU), TR(L"Menu", L"Menü"));
    Nav(PG_INFO, UIS_WICFIX, IC_INFO, 0, ACT(PG_INFO), L"Info");
    Btn(1, 0, L"Pause", L"P");
    Btn(2, 0, TR(L"Save", L"Speichern"), L"F11");
    Btn(3, 0, TR(L"All cheats off", L"Alle Cheats aus"), L"");
    Btn(4, 0, TR(L"Close", L"Schließen"), TR(L"End", L"Ende"));
}

static void Engine(int draft)
{
    Base(PG_ENGINE);
    if (draft) {
        int i, k;
        for (i = k = 0; i < s_f.nnav; i++)
            if (s_f.nav[i].section != UIS_FAV && s_f.nav[i].section != UIS_MISSIONS && s_f.nav[i].page != PG_GFX) {
                s_f.nav[k] = s_f.nav[i];
                s_f.nav[k].flags &= UNF_ACTIVE;
                if (s_f.nav[k].page == PG_TA)
                    s_f.nav[k].badge = 4;
                k++;
            }
        s_f.nnav = k;
    }
    Row(UR_HEAD, 0, L"Start und Laden", 0, 0);
    Row(UR_TOGGLE, URF_ON | URF_RESTART, L"Logo-Videos überspringen", 0, L"Das Spiel geht beim Start gleich ins Hauptmenü.");
    Pos(Row(UR_CHOICE, URF_NEW | URF_NEXTMISSION, L"Nach der Lagebesprechung", L"auf Klick warten",
            L"Auf Klick warten: Du hörst die Besprechung bis zum Ende."), 0, 3);
    Row(UR_HEAD, 0, L"Bild", 0, 0);
    Pos(Row(UR_SLIDER, 0, L"Bildraten-Grenze", L"aus", L"Hält die Grafikkarte kühler."), 0, 9);
    Row(UR_TOGGLE, 0, L"Bildrate anzeigen", 0, L"Zeigt die Bilder pro Sekunde im Spiel an.");
    Row(UR_TOGGLE, URF_ON | URF_RESTART, L"DX10-Haken merken", 0, L"");
    Row(UR_HEAD, 0, L"Fenster und Maus", 0, 0);
    Row(UR_TOGGLE, URF_ON, L"Alt+Enter sperren", 0, L"");
    Row(UR_TOGGLE, 0, L"Bei Alt+Tab weiterlaufen", 0, L"");
    Row(UR_TOGGLE, URF_RESTART, L"Mausgeschwindigkeit von Windows", 0, L"");
    s_f.sel = 2;
}

static void AllKinds(void)
{
    UiRow *r;
    Base(PG_UNITS);
    lstrcpyW(s_f.notice, L"2 Änderungen wirken nach einem Neustart");
    lstrcpyW(s_f.help, L"Pfeile wählen und ändern · F merkt als Favorit · Esc schließt");
    Row(UR_HEAD, 0, L"Schutz", 0, 0);
    Row(UR_TOGGLE, URF_ON | URF_FAVABLE | URF_FAV, L"Unverwundbar", 0, L"Deine Einheiten nehmen keinen Schaden.");
    Pos(Row(UR_CHOICE, URF_ON | URF_FAVABLE, L"Erlittener Schaden", L"1/4", L""), 2, 4);
    r = Row(UR_ACTION, URF_FAVABLE | URF_FAV, L"Alle heilen und reparieren", L"Ausführen", L"Bringt alle eigenen Einheiten auf volle Gesundheit.");
    lstrcpyW(r->key, L"F9");
    Row(UR_HEAD, 0, L"Werte", 0, 0);
    Pos(Row(UR_SLIDER, URF_ON | URF_FAVABLE, L"Spieltempo", L"1,5x", L"Von Zeitlupe bis 4x. Zeitlupe gilt nicht in Zwischensequenzen, weil die Kamerafahrten "
            L"sonst aus dem Takt kommen und Gespräche abgeschnitten werden."), 4, 8);
    lstrcpyW(s_f.rows[s_f.nrows - 1].risk, L"Bei 4x rechnet das Spiel viermal so viel: Auf langsamen Rechnern ruckelt es dann.");
    r = Row(UR_ACTION, URF_DANGER | URF_ARMED, L"Mission gewinnen", L"Sicher?", L"");
    Row(UR_ACTION, URF_NA | URF_FAVABLE, L"Schnellladen", L"Laden", L"Noch kein Spielstand da.");
    Row(UR_TOGGLE, URF_NA | URF_ON | URF_RESTART, L"Nicht verfügbar", 0, L"");
    Row(UR_KEY, URF_NEW, L"Taste für das Menü", L"Ende", L"");
    Row(UR_KEY, URF_CAPTURE, L"Taste für Schnellspeichern", L"F11", L"");
    r = Row(UR_INFO, 0, L"Speicher", L"1,17 von 4 GB", L"");
    r->bar = 0.29f;
    s_f.sel = 5;
    s_f.hotRow = 3;
    s_f.hotPart = UP_BUTTON;
    s_f.btn[0].flags = UNF_ACTIVE;
    s_f.btn[1].flags = UNF_HOT;
    s_f.btn[3].flags = UNF_NA;
    lstrcpyW(s_f.toast, L"Schnellspeichern fertig (Platz 1)");
}

static void Survival(void)
{
    UiRow *r;
    Base(PG_SURVIVAL);
    Row(UR_NOTE, 0, L"Wehre Welle um Welle ab. Verstärkung gibt es nach jeder Welle.",
        0, L"Kampagne, Medaillen und Spielstände bleiben unberührt. Dieser Absatz ist lang genug, um in die zweite Zeile zu laufen.");
    Row(UR_HEAD, 0, L"Karte", 0, 0);
    Pos(Row(UR_CHOICE, 0, L"Karte", L"Seattle: Hafen und Innenstadt", L""), 0, 12);
    Pos(Row(UR_CHOICE, 0, L"Seite", L"Sowjetunion", L""), 0, 3);
    Pos(Row(UR_SLIDER, 0, L"Wellen", L"unbegrenzt", L""), 5, 6);
    Pos(Row(UR_SLIDER, 0, L"Stärke der ersten Welle", L"3", L""), 2, 5);
    Pos(Row(UR_SLIDER, 0, L"Pause zwischen den Wellen", L"120 Sek.", L""), 60, 121);
    Row(UR_HEAD, 0, L"Gegner", 0, 0);
    Row(UR_TOGGLE, URF_ON, L"Fußtruppen", 0, L"");
    Row(UR_TOGGLE, URF_ON, L"Panzer", 0, L"");
    Row(UR_TOGGLE, 0, L"Hubschrauber", 0, L"");
    Row(UR_HEAD, 0, L"Los geht's", 0, 0);
    Row(UR_TEXT, URF_CAPTURE, L"Name", L"Meine erste Mission mit einem sehr langen Namen xyz", L"");
    Row(UR_TEXT, 0, L"Autor", L"Anna", L"");
    r = Row(UR_ACTION, 0, L"Mission starten", L"Starten", L"");
    Row(UR_INFO, 0, L"Beste Runde", L"Welle 17, Seattle, 24. Dezember", L"");
    s_f.sel = 3;
    s_f.hotRow = 3;
    s_f.hotPart = UP_RIGHT;
    lstrcpyW(s_f.hud1, L"Welle 3 von 10");   /* a mission runs */
    lstrcpyW(s_f.hud2, L"Noch 14 Gegner");
    s_f.hudBar = 0.3f;
}

static void SubPage(int n)
{
    int i;
    wchar_t a[72], b[64];
    Base(PG_EDITOR);
    lstrcpyW(s_f.crumb, L"Missionseditor · Brücke von Seattle · Gruppen");
    Row(UR_HEAD, 0, L"Gruppen", 0, 0);
    for (i = 0; i < n; i++) {
        _snwprintf(a, 72, L"%d. Gruppe %s", i + 1, i % 3 ? L"Panzerzug Nord" : L"Späher");
        _snwprintf(b, 64, L"%d Einheiten, %s", 2 + i % 7, i % 2 ? L"ab Start" : L"nur durch Auslöser");
        Row(UR_LINK, URF_DELETABLE | (i % 5 == 4 ? URF_NA : 0), a, b, L"Anklicken zum Ändern, x zum Löschen.");
    }
    Row(UR_HEAD, 0, L"Neu", 0, 0);
    Row(UR_ACTION, URF_NEW, L"Gruppe hinzufügen", L"Hinzufügen", L"");
    Row(UR_LINK, 0, L"Auslöser (Wenn-Dann-Blöcke)", L"", L"");
    s_f.sel = 4;
    s_f.hotRow = 5;
    s_f.hotPart = UP_DELETE;
}

static void LongTexts(void)
{
    UiRow *r;
    int i;
    Base(PG_MENU);
    lstrcpyW(s_f.sub, L"Cheats, Einstellungen, Missionen und noch ein paar Sachen mehr");
    lstrcpyW(s_f.notice, L"12 Änderungen wirken erst nach einem Neustart des Spiels, bitte daran denken");
    lstrcpyW(s_f.stat[0].value, L"Brücke von Seattle mit langem Namen");
    Stat(L"Sitzung", L"LAN gegen Bots");
    lstrcpyW(s_f.nav[8].name, L"Missionseditor und Skripte 2.0");
    for (i = 0; i < 2; i++) {
        DWORD st = i ? URF_FAVABLE : 0;
        Row(UR_HEAD, 0, i ? L"Dasselbe mit Stern und Taste, dazu eine Überschrift, die niemand so lang machen sollte" : L"Lange Texte", 0, 0);
        r = Row(UR_TOGGLE, st | URF_ON | URF_NEW | URF_NEXTMISSION, L"Ein Schalter mit einer Beschriftung, die wirklich alle Zeichen ausnutzt", 0, L"");
        if (i)
            lstrcpyW(r->key, L"Strg+F11");
        r = Row(UR_CHOICE, st | URF_ON | URF_RESTART | URF_NEW, L"Auswahl mit sehr langem Namen und langem Wert daneben", L"von selbst los nach dem letzten Satz der Besprechung", L"");
        Pos(r, 1, 3);
        Pos(Row(UR_SLIDER, st | URF_ON | URF_RESTART, L"Regler mit einer langen Beschriftung, die Platz braucht", L"144 Bilder/Sek.", L""), 3, 9);
        Row(UR_ACTION, st | URF_DANGER, L"Alle alten Protokolle und Fehlerberichte von WicFix löschen", L"Jetzt alles unwiderruflich löschen", L"");
        Row(UR_INFO, st, L"Version des Spiels und der Grafikkarte", L"1.0.1.1 b35, NVIDIA GeForce RTX 5090, Treiber 591.22, 3840 x 2160", L"");
        Row(UR_KEY, st | URF_CAPTURE | URF_NEW | URF_RESTART, L"Taste für eine Funktion mit einem langen Namen", L"", L"");
        Row(UR_TEXT, st, L"Beschreibung deiner Mission für andere Spieler", L"Halte die Brücke, bis die Verstärkung aus dem Süden eintrifft", L"");
        Row(UR_LINK, st | URF_DELETABLE, L"Auslöser: Wenn die Gruppe Panzerzug Nord vernichtet ist", L"dann Meldung, dann Luftschlag auf den Hafen, dann Sieg", L"");
    }
    s_f.sel = 1;
    lstrcpyW(s_f.rows[1].desc, L"Dieser Erklärtext nutzt fast alle zweihundert Zeichen, die es für die Beschreibung gibt. Er muss umbrechen und darf "
             L"trotzdem nirgends über den Rand laufen, auch nicht auf kleinen Bildschirmen.");
    lstrcpyW(s_f.rows[1].risk, L"Und dazu kommt noch eine lange Warnung, die ebenfalls ganz sichtbar bleiben sollte, wenn es geht. Achtung, Absturz.");
    lstrcpyW(s_f.help, L"Pfeile wählen und ändern · Tab wechselt die Seite · F merkt als Favorit · Entf löscht · Esc schließt");
    lstrcpyW(s_f.btn[2].text, L"Alle Cheats ausschalten und speichern");
    Btn(5, UNF_ACTIVE, L"Fünfter Knopf", L"Strg+F5");
    lstrcpyW(s_f.toast, L"Eine sehr lange Meldung, die auch nicht in eine Zeile passt: Der Spielstand konnte nicht geladen werden, weil er zu einer "
             L"anderen Mission gehört.");
    s_f.toastWarn = 1;
}

static void Mark(int kind, int icon, float x, float y, DWORD col, int sel, const wchar_t *t)
{
    UiMark *m = &s_f.marks[s_f.nmarks++];
    ZeroMemory(m, sizeof(*m));
    m->kind = kind;
    m->icon = icon;
    m->x = x;
    m->y = y;
    m->col = col;
    m->sel = sel;
    lstrcpynW(m->text, t, 32);
}
static void World(int W, int H)
{
    static const DWORD k_nan = 0x7FC00000;
    float k = H / 1080.0f, nan;
    int i;
    UiMark *m;
    memcpy(&nan, &k_nan, 4);
    Mark(UM_ICON, IC_FLAG, 900 * k, 500 * k, 0xFFFFB878, 0, L"Start");
    Mark(UM_ICON, IC_SPAWN, 1300 * k, 380 * k, 0xFFFF5A3C, 1, L"Gegner Nord");
    Mark(UM_ICON, IC_PIN, 700 * k, 760 * k, 0xFF6FD0FF, 0, L"Punkt 3");
    Mark(UM_ICON, IC_SHIELD, 1500 * k, 800 * k, 0xFFA9E05A, 0, L"Brücke halten");
    Mark(UM_ICON, IC_PATH, 1150 * k, 700 * k, 0xFFFFFFFF, 0, L"");
    Mark(UM_ICON, IC_CHUTE, 500 * k, 600 * k, 0xFF6FD0FF, 1, L"Absetzzone");
    Mark(UM_ICON, IC_NONE, 1000 * k, 880 * k, 0xFFFFFFFF, 0, L"");
    Mark(UM_LINE, 0, 1300 * k, 380 * k, 0xFFFF5A3C, 0, L"Angriff");
    m = &s_f.marks[s_f.nmarks - 1];
    m->x2 = 1500 * k;
    m->y2 = 800 * k;
    Mark(UM_LINE, 0, 900 * k, 500 * k, 0xFFFFB878, 1, L"");
    m = &s_f.marks[s_f.nmarks - 1];
    m->x2 = 90000.0f;
    m->y2 = -50000.0f;
    Mark(UM_LINE, 0, 10.0f, 10.0f, 0xFFFFFFFF, 0, L"nie");
    m = &s_f.marks[s_f.nmarks - 1];
    m->x2 = m->y2 = nan;
    Mark(UM_RING, 0, 0, 0, 0xFFA9E05A, 1, L"Zone Brücke");
    m = &s_f.marks[s_f.nmarks - 1];
    m->npts = 24;
    for (i = 0; i < 24; i++) {
        m->pts[i][0] = 1500 * k + (float)cos(i * 0.2617994) * 170 * k;
        m->pts[i][1] = 800 * k + (float)sin(i * 0.2617994) * 80 * k;
    }
    Mark(UM_RING, 0, 0, 0, 0xFFFF5A3C, 0, L"");
    m = &s_f.marks[s_f.nmarks - 1];
    m->npts = 24;
    for (i = 0; i < 24; i++) {
        m->pts[i][0] = i > 8 && i < 13 ? nan : 1300 * k + (float)cos(i * 0.2617994) * 110 * k;
        m->pts[i][1] = 380 * k + (float)sin(i * 0.2617994) * 45 * k;
    }
    (void)W;
}

enum { SC_DRAFT, SC_ENGINE, SC_KINDS, SC_SURVIVAL, SC_SUB, SC_LONG, SC_CLOSED, SC_PICK, SC_DRAG, SC_ENGLISH, SC_COVER, SC_EMPTY, SC_N };
static const char *const k_scene[SC_N] = { "draft", "engine", "kinds", "survival", "sub", "long", "closed", "pick", "drag", "english", "cover", "empty" };
static void Scene(int sc, int W, int H)
{
    g_de = sc != SC_ENGLISH;
    switch (sc) {
    case SC_DRAFT: Engine(1); break;
    case SC_ENGINE: Engine(0); break;
    case SC_KINDS: AllKinds(); break;
    case SC_SURVIVAL: Survival(); break;
    case SC_SUB: SubPage(24); break;
    case SC_LONG: LongTexts(); break;
    case SC_CLOSED:
        Base(PG_FAV);
        s_f.open = 0;
        World(W, H);
        lstrcpyW(s_f.status, L"Unverwundbar · Hilfspunkte 999 · Tempo 1,5x · Keine Limits");
        lstrcpyW(s_f.toast, L"WicFix: Ende öffnet das Menü (3 Cheats an)");
        lstrcpyW(s_f.fps, L"144 FPS");
        break;
    case SC_PICK:
        Base(PG_EDITOR);
        World(W, H);
        lstrcpyW(s_f.pick, L"Wegpunkte für Panzerzug Nord: Linksklick setzt einen Punkt, Rechtsklick beendet");
        lstrcpyW(s_f.hud1, L"Welle 3 von 10");
        lstrcpyW(s_f.hud2, L"Noch 14 Gegner · nächste Welle in 1:25");
        s_f.hudBar = 0.62f;
        lstrcpyW(s_f.toast, L"Hier ist kein Boden, such dir eine andere Stelle.");
        s_f.toastWarn = 1;
        break;
    case SC_DRAG:
        AllKinds();
        World(W, H);
        s_f.fx = 1.0f;
        s_f.fy = 1.0f;
        s_f.opacity = 0.6f;
        break;
    case SC_COVER:                          /* between two missions */
        Base(PG_FAV);
        s_f.open = 0;
        World(W, H);
        lstrcpyW(s_f.fps, L"144 FPS");
        lstrcpyW(s_f.status, L"Unverwundbar");
        lstrcpyW(s_f.cover[0], L"Vorgebirge der Cascade Range");
        lstrcpyW(s_f.cover[1], L"Der Host startet die Mission, du kommst gleich nach");
        break;
    case SC_ENGLISH:
        Base(PG_FAV);
        Row(UR_HEAD, 0, L"Your selection", 0, 0);
        Row(UR_TOGGLE, URF_ON | URF_FAVABLE | URF_FAV, L"Invulnerable", 0, L"Your units take no damage.");
        Pos(Row(UR_SLIDER, URF_FAVABLE | URF_FAV | URF_NEXTMISSION | URF_NEW, L"View distance", L"2.5x", L"How far you can see."), 3, 5);
        Row(UR_ACTION, URF_FAVABLE | URF_FAV | URF_RESTART, L"Create an error report", L"", L"");
        s_f.sel = 2;
        break;
    default: Base(PG_FAV); break;
    }
}

/* PNG through the flat GDI+ interface */
typedef struct { UINT32 ver; void *cb; BOOL a, b; } GpInput;
int WINAPI GdiplusStartup(ULONG_PTR *token, const GpInput *in, void *out);
int WINAPI GdipCreateBitmapFromScan0(INT w, INT h, INT stride, INT fmt, BYTE *scan0, void **bmp);
int WINAPI GdipCreateBitmapFromFile(const WCHAR *name, void **bmp);
int WINAPI GdipSaveImageToFile(void *img, const WCHAR *name, const CLSID *enc, const void *par);
int WINAPI GdipDisposeImage(void *img);
int WINAPI GdipGetImageGraphicsContext(void *img, void **g);
int WINAPI GdipDrawImageRectI(void *g, void *img, INT x, INT y, INT w, INT h);
int WINAPI GdipSetInterpolationMode(void *g, int mode);
int WINAPI GdipDeleteGraphics(void *g);
static const CLSID k_png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };

static char s_out[MAX_PATH];
static DWORD *s_bg;   /* background in the current size, 0xFFRRGGBB */
static void LoadBg(int W, int H)
{
    WCHAR p[MAX_PATH];
    void *img = NULL, *bmp = NULL, *g = NULL;
    int i;
    free(s_bg);
    s_bg = (DWORD *)malloc((size_t)W * H * 4);
    for (i = 0; i < W * H; i++)
        s_bg[i] = 0xFF6B805C;
    _snwprintf(p, MAX_PATH, L"%hs\\bg.jpg", s_out);
    if (GdipCreateBitmapFromFile(p, &img) || !img)
        return;
    if (!GdipCreateBitmapFromScan0(W, H, W * 4, 0x22009 /* 32bppRGB */, (BYTE *)s_bg, &bmp) && !GdipGetImageGraphicsContext(bmp, &g)) {
        GdipSetInterpolationMode(g, 7);
        GdipDrawImageRectI(g, img, 0, 0, W, H);
        GdipDeleteGraphics(g);
    }
    GdipDisposeImage(bmp);
    GdipDisposeImage(img);
    for (i = 0; i < W * H; i++)
        s_bg[i] |= 0xFF000000;
}
static void Save(const char *name, DWORD *px, int W, int H)
{
    WCHAR p[MAX_PATH];
    void *bmp = NULL;
    _snwprintf(p, MAX_PATH, L"%hs\\%hs.png", s_out, name);
    if (GdipCreateBitmapFromScan0(W, H, W * 4, 0x22009, (BYTE *)px, &bmp) || GdipSaveImageToFile(bmp, p, &k_png, NULL))
        printf("cannot write %s\n", name);
    GdipDisposeImage(bmp);
}

/* devices */
static ID3D10Device *s_d10;
static IDirect3D9 *s_d3d9;
static IDirect3DDevice9 *s_d9;
static int s_w9, s_h9;

static DWORD *Render10(int W, int H)   /* frame s_f over the background, 0xFFRRGGBB */
{
    ID3D10Texture2D *rt = NULL, *st = NULL;
    ID3D10RenderTargetView *rtv = NULL;
    D3D10_TEXTURE2D_DESC td;
    D3D10_SUBRESOURCE_DATA sd;
    D3D10_MAPPED_TEXTURE2D m;
    DWORD *out = (DWORD *)malloc((size_t)W * H * 4);
    int x, y;
    for (x = 0; x < W * H; x++)
        out[x] = (s_bg[x] & 0xFF00FF00) | ((s_bg[x] >> 16) & 0xFF) | ((s_bg[x] & 0xFF) << 16);
    ZeroMemory(&td, sizeof(td));
    td.Width = W;
    td.Height = H;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.BindFlags = D3D10_BIND_RENDER_TARGET;
    sd.pSysMem = out;
    sd.SysMemPitch = W * 4;
    sd.SysMemSlicePitch = 0;
    ID3D10Device_CreateTexture2D(s_d10, &td, &sd, &rt);
    ID3D10Device_CreateRenderTargetView(s_d10, (ID3D10Resource *)rt, NULL, &rtv);
    td.Usage = D3D10_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D10_CPU_ACCESS_READ;
    ID3D10Device_CreateTexture2D(s_d10, &td, NULL, &st);
    if (rtv && st) {
        Draw10(s_d10, rtv, W, H, &s_f);
        Check(g_panel10 || s_textOnly, "%dx%d scale %.2f: only text, no surfaces (DX10)", W, H, g_u);
        ID3D10Device_CopyResource(s_d10, (ID3D10Resource *)st, (ID3D10Resource *)rt);
        if (SUCCEEDED(ID3D10Texture2D_Map(st, 0, D3D10_MAP_READ, 0, &m))) {
            for (y = 0; y < H; y++)
                for (x = 0; x < W; x++) {
                    DWORD c = ((DWORD *)((BYTE *)m.pData + y * m.RowPitch))[x];
                    out[y * W + x] = 0xFF000000 | (c & 0xFF00) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
                }
            ID3D10Texture2D_Unmap(st, 0);
        }
    }
    Rel(&st);
    Rel(&rtv);
    Rel(&rt);
    return out;
}

static void Drop9(void)
{
    if (s_d9) {
        ResourceCallback(0, NULL);
        Check(IDirect3DDevice9_Release(s_d9) == 0, "DX9 device still referenced");
    }
    s_d9 = NULL;
}

static DWORD *Render9(int W, int H)
{
    IDirect3DSurface9 *bb = NULL, *sys = NULL;
    D3DSURFACE_DESC desc;
    D3DLOCKED_RECT lr;
    DWORD *out = (DWORD *)calloc((size_t)W * H, 4);
    int y, x;
    if (!s_d9 || s_w9 != W || s_h9 != H) {
        D3DPRESENT_PARAMETERS pp;
        HWND wnd = CreateWindowA("STATIC", "t", WS_POPUP, 0, 0, 64, 64, NULL, NULL, NULL, NULL);
        Drop9();
        ZeroMemory(&pp, sizeof(pp));
        pp.Windowed = TRUE;
        pp.SwapEffect = D3DSWAPEFFECT_COPY;
        pp.BackBufferFormat = D3DFMT_X8R8G8B8;
        pp.BackBufferWidth = W;
        pp.BackBufferHeight = H;
        pp.hDeviceWindow = wnd;
        if (FAILED(IDirect3D9_CreateDevice(s_d3d9, 0, D3DDEVTYPE_HAL, wnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &s_d9))) {
            printf("no D3D9 device %dx%d\n", W, H);
            s_d9 = NULL;
            return out;
        }
        s_w9 = W;
        s_h9 = H;
    }
    IDirect3DDevice9_GetBackBuffer(s_d9, 0, 0, D3DBACKBUFFER_TYPE_MONO, &bb);
    IDirect3DSurface9_GetDesc(bb, &desc);
    IDirect3DDevice9_CreateOffscreenPlainSurface(s_d9, W, H, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, NULL);
    IDirect3DSurface9_LockRect(sys, &lr, NULL, 0);
    for (y = 0; y < H; y++)
        memcpy((BYTE *)lr.pBits + y * lr.Pitch, s_bg + y * W, (size_t)W * 4);
    IDirect3DSurface9_UnlockRect(sys);
    IDirect3DDevice9_UpdateSurface(s_d9, sys, NULL, bb, NULL);
    IDirect3DDevice9_BeginScene(s_d9);
    Draw9(s_d9, bb, &desc, &s_f);
    Check(g_panel9 || s_textOnly, "%dx%d scale %.2f: only text, no surfaces (DX9)", W, H, g_u);
    IDirect3DDevice9_EndScene(s_d9);
    IDirect3DDevice9_GetRenderTargetData(s_d9, bb, sys);
    if (SUCCEEDED(IDirect3DSurface9_LockRect(sys, &lr, NULL, D3DLOCK_READONLY))) {
        for (y = 0; y < H; y++)
            for (x = 0; x < W; x++)
                out[y * W + x] = 0xFF000000 | ((DWORD *)((BYTE *)lr.pBits + y * lr.Pitch))[x];
        IDirect3DSurface9_UnlockRect(sys);
    }
    IDirect3DSurface9_Release(sys);
    IDirect3DSurface9_Release(bb);
    return out;
}

/* checks on the last layout */
static int SameSrc(const Spr *q, const Src *t) { return q->t.x == t->x && q->t.y == t->y && q->t.w == t->w && q->t.h == t->h; }
static int InP(const Spr *q) { return q->x >= g_hit.panel.left && q->y >= g_hit.panel.top && q->x + q->w <= g_hit.panel.right && q->y + q->h <= g_hit.panel.bottom; }

static void CheckHits(const char *what)
{
    int i, n[8] = { 0 };
    UiHit h;
    const RECT *p = &g_hit.panel;
    Check(p->left >= 0 && p->top >= 0 && p->right <= g_scrW && p->bottom <= g_scrH, "%s: panel %ld,%ld..%ld,%ld outside of %dx%d",
          what, p->left, p->top, p->right, p->bottom, g_scrW, g_scrH);
    for (i = 0; i < g_nspr; i++) {
        const Spr *q = &g_spr[i];
        int cx = (int)(q->x + q->w / 2), cy = (int)(q->y + q->h / 2);
        const UiRow *r;
        if (!InP(q))
            continue;
        Ui_Hit(cx, cy, &h);
        r = h.zone == UZ_ROW && h.id >= 0 && h.id < s_f.nrows ? &s_f.rows[h.id] : NULL;
        if (SameSrc(q, &g_tile[T_STAR]))
            n[0]++, Check(r && h.part == UP_STAR && (r->flags & URF_FAVABLE), "%s: star at %d,%d -> zone %d part %d", what, cx, cy, h.zone, h.part);
        else if (SameSrc(q, &g_tile[T_CLOSE]))
            n[1]++, Check(h.zone == UZ_CLOSE, "%s: close button -> zone %d", what, h.zone);
        else if (SameSrc(q, &g_tile[T_DEL]))
            n[2]++, Check(r && h.part == UP_DELETE, "%s: delete at %d,%d -> zone %d part %d", what, cx, cy, h.zone, h.part);
        else if (SameSrc(q, &g_tile[T_TRI_L]))
            n[3]++, Check(h.zone == UZ_BACK || (r && r->kind == UR_CHOICE && h.part == UP_LEFT), "%s: left arrow at %d,%d -> zone %d part %d", what, cx, cy, h.zone, h.part);
        else if (SameSrc(q, &g_tile[T_TRI_R]))
            n[3]++, Check(r && ((r->kind == UR_CHOICE && h.part == UP_RIGHT) || (r->kind == UR_LINK && h.part == UP_BODY)), "%s: right arrow at %d,%d -> zone %d part %d", what, cx, cy, h.zone, h.part);
        else if (SameSrc(q, &g_gradSrc[G_BTN]) || SameSrc(q, &g_gradSrc[G_ARMED]))
            n[4]++, Check(r && r->kind == UR_ACTION && h.part == UP_BUTTON, "%s: button at %d,%d -> zone %d part %d", what, cx, cy, h.zone, h.part);
        else if (SameSrc(q, &g_gradSrc[G_BAR]) && q->y > g_hit.view.bottom)
            n[5]++, Check(h.zone == UZ_BTN && h.id >= 1 && h.id <= 5, "%s: quick bar at %d,%d -> zone %d", what, cx, cy, h.zone);
        else if (q->w == S(10) && q->h == S(18) && r && r->kind == UR_SLIDER)
            n[6]++, Check(h.part == UP_TRACK && fabs(h.frac - r->pos / (float)(r->n - 1)) < 0.02f, "%s: knob of row %d: part %d frac %.3f", what, h.id, h.part, h.frac);
    }
    for (i = 0; i < g_hit.nNav; i++) {
        const RECT *r = &g_hit.nav[i].r;
        Ui_Hit(r->left + 2, r->top, &h);
        Check(h.zone == UZ_NAV && h.id == g_hit.nav[i].id, "%s: navigation %d", what, i);
        Check(r->bottom <= g_hit.view.bottom, "%s: navigation entry %d below the page area", what, i);
    }
    Check(g_hit.nNav == s_f.nnav, "%s: %d of %d pages", what, g_hit.nNav, s_f.nnav);
    Ui_Hit(p->left - 1, p->top + 5, &h);
    Check(h.zone == UZ_NONE, "%s: left of the panel", what);
    Ui_Hit(p->left + 30, p->top + 5, &h);
    Check(h.zone == UZ_TITLE, "%s: title", what);
    for (i = 0; i < s_f.nrows; i++)
        if (g_hit.row[i].live && s_f.rows[i].kind == UR_SLIDER) {
            const RECT *t = &g_hit.row[i].track;
            Check(Ui_TrackFrac(i, t->left) == 0.0f && Ui_TrackFrac(i, t->right) == 1.0f && Ui_TrackFrac(i, -5000) == 0.0f, "%s: slider ends of row %d", what, i);
        }
}

static void CheckTexts(const char *what, int W, int H)
{
    int i, k;
    RECT a, b, x;
    g_textOnly = 1;
    Layout(&s_f, W, H);
    if (s_f.open && s_f.toast[0] && g_ntx && g_tx[g_ntx - 1].y > g_hit.view.top && g_tx[g_ntx - 1].y < g_hit.view.bottom) {
        s_f.toast[0] = 0;
        Layout(&s_f, W, H);
    }
    g_textOnly = 0;
    for (i = 0; i < g_ntx; i++) {
        const OText *t = &g_tx[i];
        int base = t->y + g_asc[t->font];
        SetRect(&a, t->x, base - g_cap[t->font], t->x + TextW(t->font, t->s), base);
        Check(s_f.nmarks || (a.left >= 0 && a.right <= W && a.top >= 0 && a.bottom <= H), "%s: '%ls' outside of the screen", what, t->s);
        if (s_f.open && !s_f.pick[0] && !s_f.nmarks && !s_f.toast[0] && IntersectRect(&x, &a, &g_hit.panel))
            Check(a.left >= g_hit.panel.left + S(8) && a.right <= g_hit.panel.right - S(8), "%s: '%ls' at the panel edge", what, t->s);
        for (k = 0; k < i && !s_f.nmarks; k++) {
            const OText *u = &g_tx[k];
            if (t->y == u->y && t->x - u->x == 0 && !lstrcmpW(t->s, u->s))
                continue;
            base = u->y + g_asc[u->font];
            SetRect(&b, u->x, base - g_cap[u->font], u->x + TextW(u->font, u->s), base);
            Check(!IntersectRect(&x, &a, &b), "%s: '%ls' over '%ls'", what, t->s, u->s);
        }
    }
}

static void Compare(const char *what, const DWORD *a, const DWORD *b, int n)
{
    int i, s, worst = 0, cnt = 0;
    for (i = 0; i < n; i++)
        for (s = 0; s < 24; s += 8) {
            int d = abs((int)(a[i] >> s & 0xFF) - (int)(b[i] >> s & 0xFF));
            if (d > worst)
                worst = d;
            if (d > 12 && s == 8)
                cnt++;
        }
    printf("%s: DX9 and DX10 differ by at most %d of 255, %d pixels by more than 12\n", what, worst, cnt);
    Check(cnt < n / 2000, "%s: DX9 and DX10 pictures differ", what);
}

static void Shot(int sc, int W, int H, float scale, int png, int both)
{
    char name[96];
    DWORD *a, *b;
    LARGE_INTEGER f, t0, t1;
    Scene(sc, W, H);
    s_f.scale = scale;
    _snprintf(name, sizeof(name), "%s_%dx%d_%d", k_scene[sc], W, H, (int)(scale * 100 + 0.5f));
    if (sc == SC_SUB)
        Ui_ScrollTo(0.4f);
    a = Render10(W, H);
    if (s_f.open && !s_f.pick[0])
        CheckHits(name);
    if (png)
        Save(name, a, W, H);
    if (both) {
        strcat(name, "_dx9");
        s_noSkins = 1;
        free(a);
        a = Render10(W, H);
        b = Render9(W, H);
        s_noSkins = 0;
        if (png)
            Save(name, b, W, H);
        Compare(name, a, b, W * H);
        free(b);
    }
    free(a);
    CheckTexts(name, W, H);
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    Layout(&s_f, W, H);
    QueryPerformanceCounter(&t1);
    if (png)
        printf("%-28s %4d quads, layout %.0f us, u %.3f, fonts %d/%d/%d\n", name, g_nspr, (t1.QuadPart - t0.QuadPart) * 1e6 / f.QuadPart, g_u,
               g_fh[F_TITLE], g_fh[F_ROW], g_fh[F_SMALL]);
}

static HRESULT WINAPI FailSprite9(IDirect3DDevice9 *dev, XSprite9 **sp)
{
    (void)dev;
    *sp = NULL;
    return E_FAIL;
}

static void Perf(int W, int H)
{
    ID3D10Texture2D *rt = NULL;
    ID3D10RenderTargetView *rtv = NULL;
    D3D10_TEXTURE2D_DESC td;
    LARGE_INTEGER f, t0, t1;
    int i;
    Scene(SC_KINDS, W, H);
    ZeroMemory(&td, sizeof(td));
    td.Width = W;
    td.Height = H;
    td.MipLevels = td.ArraySize = td.SampleDesc.Count = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.BindFlags = D3D10_BIND_RENDER_TARGET;
    ID3D10Device_CreateTexture2D(s_d10, &td, NULL, &rt);
    ID3D10Device_CreateRenderTargetView(s_d10, (ID3D10Resource *)rt, NULL, &rtv);
    QueryPerformanceFrequency(&f);
    t0.QuadPart = 0;
    for (i = 0; i < 330; i++) {
        if (i == 30)
            QueryPerformanceCounter(&t0);
        Draw10(s_d10, rtv, W, H, &s_f);
        ID3D10Device_Flush(s_d10);
    }
    QueryPerformanceCounter(&t1);
    printf("DX10 frame %dx%d: %.2f ms CPU for %d quads\n", W, H, (t1.QuadPart - t0.QuadPart) * 1e3 / f.QuadPart / 300, g_nspr);
    Rel(&rtv);
    Rel(&rt);
}

/* scrolling: wheel, scroll bar, keyboard */
static void ScrollTest(int W, int H)
{
    UiHit h;
    int i, seen;
    Scene(SC_SUB, W, H);
    g_scPage = -1;
    ZeroMemory(g_pageScroll, sizeof(g_pageScroll));
    Layout(&s_f, W, H);
    Check(g_scroll == 0.0f && g_hit.scroll.right > 0, "long page starts at the top with a scroll bar");
    s_wheel = 3;
    Layout(&s_f, W, H);
    Check(fabs(g_scroll - 3 * ROW_H) < 2.0f, "3 rows down by the wheel: %.1f", g_scroll);
    s_wheel = -50;
    Layout(&s_f, W, H);
    Check(g_scroll == 0.0f, "wheel stops at the top");
    for (i = s_f.nrows - 1; i >= 0; i--) {
        if (s_f.rows[i].id < 0)
            continue;
        Ui_EnsureVisible(i);
        Layout(&s_f, W, H);
        seen = g_hit.row[i].live && g_hit.row[i].row.top >= g_hit.view.top && g_hit.row[i].row.bottom <= g_hit.view.bottom;
        Check(seen, "row %d visible after Ui_EnsureVisible", i);
    }
    Check(g_scroll == 0.0f, "first row shows its heading too: %.1f", g_scroll);
    for (i = 0; i <= 10; i++) {
        Ui_ScrollTo(i / 10.0f);
        Layout(&s_f, W, H);
        Ui_Hit(g_hit.scroll.left + 4, g_hit.scroll.top + g_hit.thumb / 2 + (g_hit.scroll.bottom - g_hit.scroll.top - g_hit.thumb) * i / 10, &h);
        Check(h.zone == UZ_SCROLL && fabs(h.frac - i / 10.0f) < 0.02f, "scroll bar at %d/10: zone %d frac %.3f", i, h.zone, h.frac);
    }
    Check(g_hit.row[s_f.nrows - 1].live && g_hit.row[s_f.nrows - 1].row.bottom <= g_hit.view.bottom, "last row visible at the end");
    Engine(0);
    Layout(&s_f, W, H);
    Check(g_scroll == 0.0f && g_hit.scroll.right == 0, "short page has no scroll bar");
    Scene(SC_SUB, W, H);
    s_f.crumb[0] = 0;
    Ui_ScrollTo(0.5f);
    Layout(&s_f, W, H);
    i = (int)g_scroll;
    Engine(0);
    Layout(&s_f, W, H);
    Scene(SC_SUB, W, H);
    s_f.crumb[0] = 0;
    Layout(&s_f, W, H);
    Check(i > 0 && (int)g_scroll == i, "page remembers its place: %d %d", i, (int)g_scroll);
    Scene(SC_CLOSED, W, H);
    Layout(&s_f, W, H);
    Ui_Hit(W / 2, H / 3, &h);
    Check(h.zone == UZ_NONE, "closed menu takes no clicks");
}

#ifndef UITEST_NO_MAIN
int main(int argc, char **argv)
{
    static const int size[4][2] = { { 1920, 1080 }, { 3840, 2160 }, { 1280, 720 }, { 1024, 768 } };
    static const int more[][2] = { { 1366, 768 }, { 1280, 1024 }, { 1600, 1200 }, { 2560, 1440 }, { 3440, 1440 }, { 1680, 1050 } };
    static const float sc3[3] = { 1.0f, 0.8f, 1.3f };
    GpInput in = { 1, NULL, FALSE, FALSE };
    ULONG_PTR tok;
    HRESULT hr;
    int i, k, s, only = -1;
    lstrcpynA(s_out, argc > 1 ? argv[1] : ".", MAX_PATH - 40);
    for (i = 0; argc > 2 && i < SC_N; i++)
        if (!strcmp(argv[2], k_scene[i]))
            only = i;
    GdiplusStartup(&tok, &in, NULL);
    hr = D3D10CreateDevice(NULL, D3D10_DRIVER_TYPE_HARDWARE, NULL, 0, D3D10_SDK_VERSION, &s_d10);
    s_d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (FAILED(hr) || !s_d3d9 || !LoadD3DX10() || !LoadD3DX9()) {
        printf("no device or D3DX missing: %08lX\n", hr);
        return 99;
    }
    if (argc > 4) {
        int W = atoi(argv[3]), H = atoi(argv[4]);
        LoadBg(W, H);
        for (s = 0; s < SC_N; s++)
            if (only < 0 || s == only)
                Shot(s, W, H, argc > 5 ? (float)atof(argv[5]) : 1.0f, 1, 0);
        printf("RESULT %d checks ok, %d failed\n", s_ok, s_bad);
        return s_bad;
    }
    for (i = 0; i < 4; i++) {   /* pictures */
        LoadBg(size[i][0], size[i][1]);
        for (s = 0; s < SC_N; s++)
            if (only < 0 || s == only)
                Shot(s, size[i][0], size[i][1], 1.0f, 1, i == 0 || s == SC_PICK);
        for (k = 1; k < 3; k++) {
            Shot(SC_KINDS, size[i][0], size[i][1], sc3[k], 1, 0);
            Shot(SC_LONG, size[i][0], size[i][1], sc3[k], 1, 0);
        }
        s_quiet = 1;
    }
    for (i = 0; i < 6; i++) {
        LoadBg(more[i][0], more[i][1]);
        for (k = 0; k < 3; k++)
            for (s = 0; s < SC_N; s++)
                Shot(s, more[i][0], more[i][1], sc3[k], 0, 0);
    }
    s_quiet = 0;
    LoadBg(1920, 1080);
    Scene(SC_KINDS, 1920, 1080);
    free(Render10(1920, 1080));
    ScrollTest(1920, 1080);

    /* resource callback of the game */
    ResourceCallback(0, NULL);
    Check(!g_dev10 && !g_sp10 && !g_tex10 && !g_sb, "DX10 objects released");
    Scene(SC_KINDS, 1920, 1080);
    free(Render10(1920, 1080));
    Check(g_panel10, "DX10 rebuilt after the callback");

    s_textOnly = 1;
    {
        CreateSprite10_t keep10 = p_CreateSprite10;
        CreateSprite9_t keep9 = p_CreateSprite9;
        DWORD *a;
        Scene(SC_KINDS, 1920, 1080);
        ResourceCallback(0, NULL);
        p_CreateSprite10 = NULL;
        a = Render10(1920, 1080);
        Check(!g_panel10 && g_f10[0] != NULL, "DX10 text-only fallback");
        Save("fallback_dx10", a, 1920, 1080);
        free(a);
        ResourceCallback(0, NULL);
        p_CreateSprite10 = keep10;
        p_CreateSprite9 = FailSprite9;
        a = Render9(1920, 1080);
        Check(!g_panel9 && g_f9[0] != NULL, "DX9 text-only fallback");
        Save("fallback_dx9", a, 1920, 1080);
        free(a);
        ResourceCallback(0, NULL);
        p_CreateSprite9 = keep9;
    }
    Perf(1920, 1080);
    Perf(3840, 2160);

    s_throw = 1;
    Check(TakeFrame() == NULL && g_frameErr == 1, "exception in Menu_Frame is caught");
    s_throw = 0;
    Check(TakeFrame() == &s_f, "next frame is drawn again");
    s_hide = 1;
    Check(TakeFrame() == NULL, "hidden while a quicksave takes its picture");
    s_hide = 0;
    ZeroMemory(&s_f, sizeof(s_f));
    Check(TakeFrame() == NULL, "empty frame draws nothing");

    Drop9();
    ResourceCallback(0, NULL);
    ID3D10Device_ClearState(s_d10);
    ID3D10Device_Flush(s_d10);
    Check(ID3D10Device_Release(s_d10) == 0, "DX10 device still referenced");
    printf("RESULT %d checks ok, %d failed\n", s_ok, s_bad);
    return s_bad;
}
#endif
