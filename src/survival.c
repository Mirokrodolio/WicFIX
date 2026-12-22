/* survival mode */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "wicfix.h"
#include "ui.h"
#include "mapstart.h"
#include "mission_int.h"
#include "share.h"
#include "coop.h"
#include "wskit.h"
#include "survrows.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define MAXMAPS 40

/* row ids SR_*: survrows.h, front.c uses them too */

enum { V_DIFF, V_WAVES, V_STRENGTH, V_GROWTH, V_PAUSE, V_KINDS, V_GOAL, V_AP, V_TA, V_FULL, V_EXTRAS, V_COUNT };
static const int k_waves[] = { 5, 10, 15, 20, 0 };
static const int k_growth[] = { 0, 5, 10, 15, 20, 30, 40, 50 };
static const int k_pause[] = { 20, 30, 45, 60, 90, 120, 180, 240 };
static const int k_ap[] = { 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000 };
static const int k_ta[] = { 0, 10, 20, 30, 40, 60, 80, 100 };
static const struct { const char *key; int def, max; } k_val[V_COUNT] = {
    { "Difficulty", 1, 2 }, { "Waves", 1, NEL(k_waves) - 1 }, { "Strength", 1, 4 }, { "Growth", 3, NEL(k_growth) - 1 },
    { "Pause", 4, NEL(k_pause) - 1 }, { "Enemies", 31, 31 }, { "Hold", 0, 1 }, { "Points", 3, NEL(k_ap) - 1 },
    { "TacticalAid", 3, NEL(k_ta) - 1 }, { "FullChoice", 0, 1 }, { "Extras", WX_PREVIEW | WX_BOSS, WX_PREVIEW | WX_BOSS },
};
/* easy, normal, hard; -1 = the preset does not touch it */
static const signed char k_preset[3][V_COUNT] = {
    { 0, 0, 0, 2, 5, 15, 0, 5, 4, -1, -1 },
    { 1, 1, 1, 3, 4, 31, 0, 3, 3, -1, -1 },
    { 2, 2, 3, 4, 3, 31, 1, 2, 2, -1, -1 },
};
static int s_v[V_COUNT];
static int s_map, s_ussr;
static int s_nmaps;
static DWORD s_armed;                   /* start pressed once */
static int s_armedFor;
static int s_other;
static DWORD s_tLook;
typedef struct { int waves, secs; } Best;       /* secs = when they were beaten, 0 = not known */
enum { B_ALONE, B_CHEATS, B_DUO, B_COUNT };
static const char *const k_best[B_COUNT] = { "Best", "BestCheats", "BestDuo" };
static Best s_best[MAXMAPS][3][B_COUNT];        /* map, difficulty, kind */
static wchar_t s_err[160];

/* One survival game completely: what a challenge code carries */
typedef struct Game {
    int map, ussr, diff, waves, strength, growth, pause, kinds, hold, ap, ta, full, extras, duo, seed;
    int done, secs;
} Game;
#define CODE  "WICS1-"
#define CODE_BYTES 23
static Game s_chal, s_last;
static int s_haveChal, s_haveLast;
static int s_mine, s_mineSecs;

static void SetInt(const char *key, int v)
{
    char t[16];
    sprintf(t, "%d", v);
    WritePrivateProfileStringA("Survival", key, v < 0 ? NULL : t, g_ini);
}

static const char *Folder(int i)
{
    const MapInfo *mi = Map_Get(i);
    return mi ? mi->folder : "";
}

/* challenge codes */
static DWORD MapKey(const char *folder)
{
    DWORD h = 0x811C9DC5;
    for (; *folder; folder++)
        h = (h ^ (BYTE)(*folder >= 'A' && *folder <= 'Z' ? *folder + 32 : *folder)) * 0x01000193;
    return h;
}

static int CodeOf(const Game *g, char *out, int cap)
{
    BYTE b[CODE_BYTES];
    DWORD key = MapKey(Folder(g->map));
    int done = min(g->done, 65535), secs = min(g->secs, 0xFFFFFF);
    memcpy(b, &key, 4);
    b[4] = (BYTE)(g->ussr | g->diff << 1 | g->hold << 3 | g->full << 4 | g->duo << 5);
    b[5] = (BYTE)g->waves;
    b[6] = (BYTE)(g->strength | g->extras << 4);
    b[7] = (BYTE)g->growth;
    b[8] = (BYTE)g->pause;
    b[9] = (BYTE)(g->pause >> 8);
    b[10] = (BYTE)g->kinds;
    b[11] = (BYTE)g->ap;
    b[12] = (BYTE)(g->ap >> 8);
    b[13] = (BYTE)g->ta;
    memcpy(b + 14, &g->seed, 4);
    b[18] = (BYTE)done;
    b[19] = (BYTE)(done >> 8);
    b[20] = (BYTE)secs;
    b[21] = (BYTE)(secs >> 8);
    b[22] = (BYTE)(secs >> 16);
    return Share_Pack(CODE, b, CODE_BYTES, out, cap);
}

/* 1 = fine; the text may come from anywhere: every number is checked */
static int GameOf(const wchar_t *text, Game *g, const wchar_t **why)
{
    BYTE b[CODE_BYTES];
    DWORD key;
    int i, r = Share_Unpack(CODE, text, b, CODE_BYTES);
    if (r != SH_OK) {
        *why = r == SH_NEWER ? TR(L"This code comes from a newer WicFix. Please update.", L"Dieser Code ist aus einem neueren WicFix. Bitte aktualisieren.")
             : r == SH_BROKEN ? TR(L"The code is incomplete. Copy it again completely.", L"Der Code ist unvollständig. Kopiere ihn noch einmal ganz.")
             : TR(L"There is no challenge code in the clipboard (it begins with WICS1-)", L"In der Zwischenablage ist kein Herausforderungs-Code (er beginnt mit WICS1-)");
        return 0;
    }
    memset(g, 0, sizeof(*g));
    memcpy(&key, b, 4);
    for (g->map = -1, i = 0; i < s_nmaps; i++)
        if (MapKey(Folder(i)) == key)
            g->map = i;
    g->ussr = b[4] & 1;
    g->diff = b[4] >> 1 & 3;
    g->hold = b[4] >> 3 & 1;
    g->full = b[4] >> 4 & 1;
    g->duo = b[4] >> 5 & 1;
    g->waves = b[5];
    g->strength = b[6] & 15;
    g->extras = b[6] >> 4;
    g->growth = b[7];
    g->pause = b[8] | b[9] << 8;
    g->kinds = b[10];
    g->ap = b[11] | b[12] << 8;
    g->ta = b[13];
    memcpy(&g->seed, b + 14, 4);
    g->done = b[18] | b[19] << 8;
    g->secs = b[20] | b[21] << 8 | b[22] << 16;
    if (g->map < 0 || g->diff > 2 || g->waves > 200 || g->strength < 1 || g->strength > 5 || g->extras > 3 || g->growth > 100 || g->pause < 5 ||
        g->pause > 900 || !g->kinds || g->kinds > 31 || g->ap > 9900 || g->ta > 200 || g->seed < 1 || g->seed > 999999999 || g->done < 1 ||
        (g->waves && g->done > g->waves)) {
        *why = g->map < 0 ? TR(L"The map of this challenge does not exist here", L"Die Karte dieser Herausforderung gibt es hier nicht")
                          : TR(L"This code does not work here", L"Dieser Code funktioniert hier nicht");
        return 0;
    }
    return 1;
}

static int SameGame(const Game *a, const Game *b) { return !memcmp(a, b, offsetof(Game, done)); }
static int Better(int waves, int secs, int oldWaves, int oldSecs)
{
    return waves > oldWaves || (waves == oldWaves && secs > 0 && (!oldSecs || secs < oldSecs));
}

static int KeepCode(const char *key, Game *g, int *have)
{
    char t[96];
    wchar_t w[96];
    const wchar_t *why;
    GetPrivateProfileStringA("Survival", key, "", t, sizeof(t), g_ini);
    MultiByteToWideChar(CP_ACP, 0, t, -1, w, NEL(w));
    *have = t[0] && GameOf(w, g, &why);
    return *have;
}

static void Load(void)
{
    char t[64], k[64];
    int i, c, d, a, b;
    for (i = 0; i < V_COUNT; i++) {
        s_v[i] = (int)GetPrivateProfileIntA("Survival", k_val[i].key, k_val[i].def, g_ini);
        if (s_v[i] < 0 || s_v[i] > k_val[i].max)
            s_v[i] = k_val[i].def;
    }
    s_nmaps = Map_Count();
    if (s_nmaps > MAXMAPS)
        s_nmaps = MAXMAPS;
    GetPrivateProfileStringA("Survival", "Map", "usfarmland2", t, sizeof(t), g_ini);
    s_map = Map_Find(t);
    if (s_map < 0 || s_map >= s_nmaps)
        s_map = 0;
    s_ussr = GetPrivateProfileIntA("Survival", "Soviet", 0, g_ini) == 1;
    memset(s_best, 0, sizeof(s_best));
    for (i = 0; i < s_nmaps; i++)
        for (c = 0; c < B_COUNT; c++) {
            for (d = 0; d < 3; d++) {
                sprintf(k, "%s_%s_%d", k_best[c], Folder(i), d);
                GetPrivateProfileStringA("Survival", k, "", t, sizeof(t), g_ini);
                if (sscanf(t, "%d,%d", &a, &b) == 2 && a > 0 && a <= 9999 && b >= 0 && b < 0xFFFFFF) {
                    s_best[i][d][c].waves = a;
                    s_best[i][d][c].secs = b;
                }
            }
            sprintf(k, "%s_%s", k_best[c], Folder(i));
            GetPrivateProfileStringA("Survival", k, "", t, sizeof(t), g_ini);
            if (sscanf(t, "%d,%d", &a, &b) == 2 && a > 0 && a <= 9999 && b >= 0 && b <= 2 && a > s_best[i][b][c].waves) {
                s_best[i][b][c].waves = a;
                s_best[i][b][c].secs = 0;
            }
        }
    KeepCode("LastGame", &s_last, &s_haveLast);
    KeepCode("Challenge", &s_chal, &s_haveChal);
    GetPrivateProfileStringA("Survival", "ChallengeMine", "", t, sizeof(t), g_ini);
    if (!s_haveChal || sscanf(t, "%d,%d", &s_mine, &s_mineSecs) != 2 || s_mine < 0 || s_mineSecs < 0)
        s_mine = s_mineSecs = 0;
}

static void Clock(wchar_t *out, int secs)
{
    if (secs >= 3600)
        swprintf(out, 16, L"%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60);
    else
        swprintf(out, 16, L"%d:%02d", secs / 60, secs % 60);
}

/* "10 waves in 14:32" */
static void ResultText(wchar_t *out, int cap, int waves, int secs)
{
    wchar_t c[16];
    Clock(c, secs);
    if (secs)
        _snwprintf(out, cap - 1, waves == 1 ? TR(L"%d wave in %ls", L"%d Welle in %ls") : TR(L"%d waves in %ls", L"%d Wellen in %ls"), waves, c);
    else
        _snwprintf(out, cap - 1, waves == 1 ? TR(L"%d wave", L"%d Welle") : TR(L"%d waves", L"%d Wellen"), waves);
    out[cap - 1] = 0;
}

static void Tried(const Game *g)
{
    wchar_t mine[48], his[48];
    char t[32];
    if (!s_haveChal || !SameGame(g, &s_chal))
        return;
    ResultText(mine, NEL(mine), g->done, g->secs);
    ResultText(his, NEL(his), s_chal.done, s_chal.secs);
    if (Better(g->done, g->secs, s_chal.done, s_chal.secs))
        Menu_Toast(12000, 0, TR(L"Challenge won! You: %ls. To beat: %ls. Now send your own code back.",
                                L"Herausforderung gewonnen! Du: %ls. Zu schlagen: %ls. Schick jetzt deinen eigenen Code zurück."), mine, his);
    else
        Menu_Toast(12000, 0, TR(L"Challenge: you have %ls. To beat: %ls.", L"Herausforderung: Du hast %ls. Zu schlagen: %ls."), mine, his);
    if (Better(g->done, g->secs, s_mine, s_mineSecs)) {
        s_mine = g->done;
        s_mineSecs = g->secs;
        sprintf(t, "%d,%d", s_mine, s_mineSecs);
        WritePrivateProfileStringA("Survival", "ChallengeMine", t, g_ini);
    }
}

void Survival_Result(const WmMission *m, const WmStatus *st, int won)
{
    char k[64], t[96];
    wchar_t w[48];
    int i = Map_Find(m->map), c = st->cheats ? B_CHEATS : st->duo ? B_DUO : B_ALONE, better;
    Game g;
    Best *b;
    (void)won;
    if (i < 0 || i >= s_nmaps || st->done < 1 || strcmp(m->author, "WicFix"))
        return;
    if (!st->cheats && st->seed > 0) {
        memset(&g, 0, sizeof(g));       /* SameGame compares bytes */
        g.map = i;
        g.ussr = m->team == 3;
        g.diff = m->difficulty;
        g.waves = m->waves;
        g.strength = m->strength;
        g.growth = m->growth;
        g.pause = m->pause;
        g.kinds = m->kinds;
        g.hold = m->holdZone != 0;
        g.ap = m->ap;
        g.ta = m->ta;
        g.full = m->allUnits != 0;
        g.extras = m->extras;
        g.duo = st->duo != 0;
        g.seed = st->seed;
        g.done = st->done;
        g.secs = st->secs;
        s_last = g;
        s_haveLast = CodeOf(&g, t, sizeof(t)) > 0;
        WritePrivateProfileStringA("Survival", "LastGame", s_haveLast ? t : NULL, g_ini);
    }
    b = &s_best[i][m->difficulty][c];
    better = Better(st->done, st->secs, b->waves, b->secs);
    if (better) {
        b->waves = st->done;
        b->secs = st->secs;
        sprintf(k, "%s_%s_%d", k_best[c], Folder(i), m->difficulty);
        sprintf(t, "%d,%d", b->waves, b->secs);
        WritePrivateProfileStringA("Survival", k, t, g_ini);
        ResultText(w, NEL(w), b->waves, b->secs);
        Menu_Toast(8000, 0, c == B_CHEATS ? TR(L"New best result on this map (with cheats): %ls", L"Neue Bestleistung auf dieser Karte (mit Cheats): %ls")
                            : c == B_DUO ? TR(L"New best result for two on this map: %ls", L"Neue Bestleistung zu zweit auf dieser Karte: %ls")
                                         : TR(L"New best result on this map: %ls", L"Neue Bestleistung auf dieser Karte: %ls"), w);
    }
    if (!st->cheats && st->seed > 0)
        Tried(&g);
}

void Survival_Frame(void)
{
    char map[32];
    DWORD now = GetTickCount();
    if (s_armed && (LONG)(s_armed - now) < 0)
        s_armed = 0;
    if (now - s_tLook < 500)
        return;
    s_tLook = now;
    s_other = !Map_IsCustom() && Map_Current(map, sizeof(map));
}

/* mission out of the choices */
static void FromPage(Game *g)
{
    memset(g, 0, sizeof(*g));
    g->map = s_map;
    g->ussr = s_ussr;
    g->diff = s_v[V_DIFF];
    g->waves = k_waves[s_v[V_WAVES]];
    g->strength = s_v[V_STRENGTH] + 1;
    g->growth = k_growth[s_v[V_GROWTH]];
    g->pause = k_pause[s_v[V_PAUSE]];
    g->kinds = s_v[V_KINDS];
    g->hold = s_v[V_GOAL];
    g->ap = k_ap[s_v[V_AP]];
    g->ta = k_ta[s_v[V_TA]];
    g->full = s_v[V_FULL];
    g->extras = s_v[V_EXTRAS];
}

static void Build(WmMission *m, const Game *c)
{
    static const char *const k_troop[3][4] = {
        { "US_Squad_Infantry", "US_M60A3", "US_M163", "US_M88A1_Arv" },
        { "NATO_Squad_Infantry", "NATO_Chieftain_MkV", "NATO_Gepard_AA", "NATO_Chieftain_AAVR_CHAARV" },
        { "USSR_Squad_Infantry", "USSR_T62", "USSR_ZSU_Shilka", "USSR_VT55" },
    };
    static const int k_n[4] = { 2, 2, 1, 1 };
    WmGroup *g;
    int i;
    Wm_Default(m, Folder(c->map), WM_SURVIVAL);
    strcpy(m->author, "WicFix");        /* see Survival_Result */
    if (c->ussr)
        m->team = 3;
    m->difficulty = c->diff;
    m->waves = c->waves;
    m->strength = c->strength;
    m->growth = c->growth;
    m->pause = c->pause;
    m->kinds = c->kinds;
    if (!c->hold)
        m->holdZone = 0;
    m->ap = c->ap;
    m->apPerMin = 100 - 40 * c->diff;
    m->ta = c->ta;
    m->allUnits = m->allTa = c->full;
    m->extras = c->extras;
    m->seed = c->seed;
    g = &m->groups[m->ngroups++];
    memset(g, 0, sizeof(*g));
    g->id = 1;
    strcpy(g->name, g_de ? "Deine Truppe" : "Your troops");
    g->side = WS_PLAYER;
    g->spawn = m->pts[0].id;
    g->atStart = 1;
    for (i = 0; i < 4; i++) {
        strcpy(g->units[i].type, k_troop[m->team - 1][i]);
        g->units[i].count = k_n[i];
    }
    g->nunits = 4;
}

void Survival_Mission(WmMission *m)
{
    Game g;
    FromPage(&g);
    Build(m, &g);
}

int Survival_Challenge(WmMission *m)
{
    if (!s_haveChal)
        return 0;
    Build(m, &s_chal);
    return 1;
}

int Survival_Best(int map, int *secs)
{
    static const BYTE k_of[2] = { B_ALONE, B_DUO };
    int d, c, w = 0, s = 0;
    if (map >= 0 && map < s_nmaps)
        for (d = 0; d < 3; d++)
            for (c = 0; c < 2; c++) {
                const Best *b = &s_best[map][d][k_of[c]];
                if (b->waves && Better(b->waves, b->secs, w, s)) {
                    w = b->waves;
                    s = b->secs;
                }
            }
    if (secs)
        *secs = s;
    return w;
}

static void StartDuo(int challenge)
{
    static WmMission m;
    const wchar_t *why = NULL;
    if (challenge)
        Survival_Challenge(&m);
    else
        Survival_Mission(&m);
    if (Lobby_SetMission(&m, &why))
        Front_Duo();
    else {
        wcsncpy(s_err, why ? why : L"?", NEL(s_err) - 1);
        Menu_Toast(6000, 1, L"%ls", s_err);
    }
}

static void Start(int challenge)
{
    static WmMission m;
    const wchar_t *why = NULL;
    if (challenge)
        Survival_Challenge(&m);
    else
        Survival_Mission(&m);
    if (Wm_Play(&m, &why)) {
        s_err[0] = 0;
        Menu_Close();
        Menu_Toast(5000, 0, TR(L"Loading the map ...", L"Die Karte wird geladen ..."));
    } else {
        wcsncpy(s_err, why ? why : L"?", NEL(s_err) - 1);
        Menu_Toast(6000, 1, L"%ls", s_err);
    }
}

/* page */
static const wchar_t *DiffName(int d)
{
    return d == 0 ? TR(L"easy", L"leicht") : d == 1 ? TR(L"normal", L"normal") : TR(L"hard", L"schwer");
}

static int Preset(void)                 /* 0 = own choice, 1..3 */
{
    int p, i;
    for (p = 0; p < 3; p++) {
        for (i = 0; i < V_COUNT && (k_preset[p][i] < 0 || k_preset[p][i] == s_v[i]); i++)
            ;
        if (i == V_COUNT)
            return p + 1;
    }
    return 0;
}

static UiRow *Row(UiRow *o, int *n, int max, int id, int kind, const wchar_t *label, const wchar_t *desc)
{
    static UiRow dummy;
    UiRow *r = *n < max ? &o[(*n)++] : &dummy;
    memset(r, 0, sizeof(*r));
    r->id = id;
    r->kind = kind;
    r->bar = -1.0f;
    lstrcpynW(r->label, label, NEL(r->label));
    if (desc)
        lstrcpynW(r->desc, desc, NEL(r->desc));
    return r;
}

static void Pos(UiRow *r, int pos, int n)
{
    r->pos = pos;
    r->n = n;
}

static int Rows(UiRow *o, int max)
{
    static const wchar_t *const k_kind[5][2] = { { L"Infantry", L"Fußtruppen" }, { L"Light vehicles", L"Leichte Fahrzeuge" },
        { L"Tanks", L"Panzer" }, { L"Helicopters", L"Hubschrauber" }, { L"Artillery", L"Artillerie" } };
    static const wchar_t *const k_size[5][2] = { { L"tiny", L"sehr klein" }, { L"small", L"klein" }, { L"medium", L"mittel" },
        { L"big", L"groß" }, { L"huge", L"riesig" } };
    static const wchar_t *const k_pre[4][2] = { { L"own", L"eigene" }, { L"Easy", L"Leicht" }, { L"Normal", L"Mittel" }, { L"Hard", L"Hart" } };
    const WmStatus *st = Wm_Status();
    const MapInfo *mi = Map_Get(s_map);
    const WmPlace *pl = Wm_Place(Folder(s_map));
    const Best *b;
    UiRow *r;
    int n = 0, i, d;
    wchar_t t[160], w[48];
    r = Row(o, &n, max, -1, UR_NOTE, TR(L"The enemy comes in waves, and every wave is stronger than the last. ",
                                        L"Der Gegner kommt in Wellen, und jede Welle ist stärker als die letzte. "),
            TR(L"Get reinforcements, dig in and hold out. Your campaign stays untouched.",
               L"Hol Verstärkung, bau deine Stellung auf und halte durch. Deine Kampagne bleibt unberührt."));
    if (st->playing) {
        const WmMission *m = Wm_Current();
        Row(o, &n, max, -1, UR_HEAD, TR(L"Now", L"Jetzt"), NULL);
        r = Row(o, &n, max, SR_STATE, UR_INFO, m->mode == WM_SURVIVAL ? TR(L"Survival", L"Überleben") : TR(L"Custom mission", L"Eigene Mission"),
                TR(L"This mission is running. With Esc and Restart you begin again.",
                   L"Diese Mission läuft gerade. Mit Esc und Neustart fängst du von vorn an."));
        if (!st->phase)
            wcscpy(r->value, TR(L"is loading", L"wird geladen"));
        else if (st->phase > 1)
            wcscpy(r->value, st->phase == 2 ? TR(L"won", L"gewonnen") : TR(L"lost", L"verloren"));
        else if (m->mode == WM_SURVIVAL && st->waves)
            swprintf(r->value, NEL(r->value), TR(L"wave %d of %d", L"Welle %d von %d"), st->wave, st->waves);
        else if (m->mode == WM_SURVIVAL)
            swprintf(r->value, NEL(r->value), TR(L"wave %d", L"Welle %d"), st->wave);
        else
            wcscpy(r->value, TR(L"running", L"läuft"));
        r = Row(o, &n, max, SR_QUIT, UR_ACTION, TR(L"Give up", L"Aufgeben"),
                TR(L"Ends the mission and goes back to the main menu. The waves you have beaten count.",
                   L"Beendet die Mission und geht zurück ins Hauptmenü. Die geschafften Wellen zählen."));
        i = s_armed && s_armedFor == SR_QUIT;
        r->flags |= URF_DANGER | (i ? URF_ARMED : 0);
        wcscpy(r->value, i ? TR(L"Sure?", L"Sicher?") : TR(L"End", L"Beenden"));
    }
    Row(o, &n, max, -1, UR_HEAD, TR(L"Map", L"Karte"), NULL);
    r = Row(o, &n, max, SR_MAP, UR_CHOICE, TR(L"Map", L"Karte"),
            TR(L"Where you fight. You start at a good place; the enemies come from far away.",
               L"Wo du kämpfst. Du startest an einer guten Stelle, die Gegner kommen von weit weg."));
    Pos(r, s_map, s_nmaps);
    lstrcpynW(r->value, mi ? mi->name[g_de != 0] : L"?", NEL(r->value));
    r = Row(o, &n, max, SR_SIDE, UR_CHOICE, TR(L"Side", L"Seite"),
            TR(L"Your side. Which western army you get depends on the map.", L"Deine Seite. Welche westliche Armee du bekommst, hängt von der Karte ab."));
    Pos(r, s_ussr, 2);
    wcscpy(r->value, s_ussr ? TR(L"Soviet Union", L"Sowjetunion") : pl && pl->west == 2 ? L"NATO" : L"USA");
    i = s_map < MAXMAPS ? s_map : 0;
    wcscpy(t, TR(L"Your best game on this map alone:", L"Deine beste Runde auf dieser Karte allein:"));
    for (d = 0; d < 3; d++) {
        if (s_best[i][d][B_ALONE].waves)
            ResultText(w, NEL(w), s_best[i][d][B_ALONE].waves, s_best[i][d][B_ALONE].secs);
        else
            wcscpy(w, L"-");
        swprintf(t + wcslen(t), NEL(t) - wcslen(t), L"%ls %ls: %ls", d ? L";" : L"", DiffName(d), w);
    }
    r = Row(o, &n, max, SR_BEST, UR_INFO, TR(L"Best result here", L"Beste Leistung hier"), t);
    d = s_v[V_DIFF];
    b = &s_best[i][d][s_best[i][d][B_ALONE].waves == 0];
    if (b->waves) {
        ResultText(w, NEL(w), b->waves, b->secs);
        _snwprintf(r->value, NEL(r->value) - 1, b == &s_best[i][d][B_CHEATS] ? TR(L"%ls, %ls (cheats)", L"%ls, %ls (mit Cheats)") : L"%ls, %ls", w, DiffName(d));
    } else
        swprintf(r->value, NEL(r->value), TR(L"none yet, %ls", L"noch keine, %ls"), DiffName(d));
    b = &s_best[i][d][B_DUO];
    if (b->waves) {
        r = Row(o, &n, max, SR_BESTDUO, UR_INFO, TR(L"Best result for two", L"Beste Leistung zu zweit"),
                TR(L"Your best game on this map together with a partner.", L"Deine beste Runde auf dieser Karte mit einem Mitspieler."));
        ResultText(w, NEL(w), b->waves, b->secs);
        _snwprintf(r->value, NEL(r->value) - 1, L"%ls, %ls", w, DiffName(d));
    }
    Row(o, &n, max, -1, UR_HEAD, TR(L"Difficulty", L"Wie schwer"), NULL);
    i = Preset();
    r = Row(o, &n, max, SR_PRESET, UR_CHOICE, TR(L"Quick choice", L"Schnellauswahl"),
            TR(L"Sets all the values below at once. Afterwards you can still change each one.",
               L"Stellt alle Werte darunter auf einmal ein. Danach kannst du jeden noch ändern."));
    Pos(r, i, 4);
    wcscpy(r->value, k_pre[i][g_de != 0]);
    r = Row(o, &n, max, SR_DIFF, UR_CHOICE, TR(L"Difficulty", L"Schwierigkeit"),
            TR(L"The game's own difficulty. It also changes the size of the waves and your bonus points.",
               L"Die Schwierigkeit des Spiels. Sie ändert auch die Größe der Wellen und deine Bonuspunkte."));
    Pos(r, s_v[V_DIFF], 3);
    wcscpy(r->value, DiffName(s_v[V_DIFF]));
    Row(o, &n, max, -1, UR_HEAD, TR(L"Waves", L"Wellen"), NULL);
    r = Row(o, &n, max, SR_WAVES, UR_SLIDER, TR(L"Number of waves", L"Anzahl der Wellen"),
            TR(L"After the last wave you have won. Endless: until you lose.", L"Nach der letzten Welle hast du gewonnen. Unbegrenzt: bis du verlierst."));
    Pos(r, s_v[V_WAVES], NEL(k_waves));
    if (k_waves[s_v[V_WAVES]])
        swprintf(r->value, NEL(r->value), L"%d", k_waves[s_v[V_WAVES]]);
    else
        wcscpy(r->value, TR(L"endless", L"unbegrenzt"));
    r = Row(o, &n, max, SR_STRENGTH, UR_SLIDER, TR(L"Size of the first wave", L"Stärke der ersten Welle"),
            TR(L"How many enemies come at the beginning. Every fifth wave is a big one.",
               L"Wie viele Gegner am Anfang kommen. Jede fünfte Welle ist besonders groß."));
    Pos(r, s_v[V_STRENGTH], 5);
    wcscpy(r->value, k_size[s_v[V_STRENGTH]][g_de != 0]);
    r = Row(o, &n, max, SR_GROWTH, UR_SLIDER, TR(L"Growth per wave", L"Zuwachs pro Welle"),
            TR(L"How much stronger each wave is than the one before.", L"Um wie viel jede Welle stärker ist als die davor."));
    Pos(r, s_v[V_GROWTH], NEL(k_growth));
    swprintf(r->value, NEL(r->value), L"+%d %%", k_growth[s_v[V_GROWTH]]);
    r = Row(o, &n, max, SR_PAUSE, UR_SLIDER, TR(L"Pause between the waves", L"Pause zwischen den Wellen"),
            TR(L"Time to repair and to call reinforcements.", L"Zeit zum Reparieren und um Verstärkung zu holen."));
    Pos(r, s_v[V_PAUSE], NEL(k_pause));
    swprintf(r->value, NEL(r->value), TR(L"%d s", L"%d Sek."), k_pause[s_v[V_PAUSE]]);
    r = Row(o, &n, max, SR_PREVIEW, UR_TOGGLE, TR(L"Announce what comes next", L"Nächste Welle ankündigen"),
            TR(L"In the pause you learn which enemies come next and from where. The places are marked on the map.",
               L"In der Pause erfährst du, welche Gegner als Nächstes kommen und woher. Die Stellen sind auf der Karte markiert."));
    if (s_v[V_EXTRAS] & WX_PREVIEW)
        r->flags |= URF_ON;
    r = Row(o, &n, max, SR_BOSS, UR_TOGGLE, TR(L"Elite units and supply drops", L"Elite-Einheiten und Nachschub"),
            TR(L"Every fifth wave brings a few very strong units with names. If you beat it, you get units, points and repairs.",
               L"Jede fünfte Welle bringt ein paar sehr starke Einheiten mit Namen. Schaffst du sie, bekommst du Einheiten, Punkte und Reparatur."));
    if (s_v[V_EXTRAS] & WX_BOSS)
        r->flags |= URF_ON;
    Row(o, &n, max, -1, UR_HEAD, TR(L"Enemies", L"Gegner"), NULL);
    for (i = 0; i < 5; i++) {
        r = Row(o, &n, max, SR_KIND0 + i, UR_TOGGLE, k_kind[i][g_de != 0],
                i == 4 ? TR(L"Few of them, and only in later waves.", L"Nur wenige und erst in späteren Wellen.")
                       : TR(L"May be part of the waves. Heavy ones come later.", L"Darf in den Wellen vorkommen. Schwere Einheiten kommen erst später."));
        if (s_v[V_KINDS] & (1 << i))
            r->flags |= URF_ON;
    }
    Row(o, &n, max, -1, UR_HEAD, TR(L"Your rules", L"Deine Regeln"), NULL);
    r = Row(o, &n, max, SR_GOAL, UR_CHOICE, TR(L"Goal", L"Ziel"),
            s_v[V_GOAL] ? TR(L"If the enemy stands in your position for 30 seconds without you, you have lost.",
                             L"Steht der Gegner 30 Sekunden lang ohne dich in deiner Stellung, hast du verloren.")
                        : TR(L"You lose when you have no units left and get no new ones.",
                             L"Du verlierst, wenn du keine Einheiten mehr hast und keine neuen bekommst."));
    Pos(r, s_v[V_GOAL], 2);
    wcscpy(r->value, s_v[V_GOAL] ? TR(L"hold the position", L"Stellung halten") : TR(L"just survive", L"nur überleben"));
    r = Row(o, &n, max, SR_AP, UR_SLIDER, TR(L"Points at the start", L"Punkte am Anfang"),
            TR(L"Reinforcement points. After every wave you get more.", L"Punkte für Verstärkung. Nach jeder Welle bekommst du neue."));
    Pos(r, s_v[V_AP], NEL(k_ap));
    swprintf(r->value, NEL(r->value), L"%d", k_ap[s_v[V_AP]]);
    r = Row(o, &n, max, SR_TA, UR_SLIDER, TR(L"Tactical aid at the start", L"Hilfspunkte am Anfang"),
            TR(L"Points for air strikes and artillery. You earn more by fighting.", L"Punkte für Luftschläge und Artillerie. Im Kampf verdienst du mehr."));
    Pos(r, s_v[V_TA], NEL(k_ta));
    swprintf(r->value, NEL(r->value), L"%d", k_ta[s_v[V_TA]]);
    r = Row(o, &n, max, SR_FULL, UR_TOGGLE, TR(L"All units and all tactical aid", L"Alle Einheiten und alle Hilfswaffen"),
            TR(L"On: the full choice in the menus. Off: a solid selection.", L"An: die volle Auswahl in den Menüs. Aus: eine solide Auswahl."));
    if (s_v[V_FULL])
        r->flags |= URF_ON;
    Row(o, &n, max, -1, UR_HEAD, TR(L"Ready?", L"Los geht's"), NULL);
    r = Row(o, &n, max, SR_START, UR_ACTION, st->playing ? TR(L"Start again with these choices", L"Mit dieser Auswahl neu starten")
                                                        : TR(L"Start survival", L"Überleben starten"),
            TR(L"Loads the map and begins. You have some time before the first wave.",
               L"Lädt die Karte und fängt an. Bis zur ersten Welle hast du etwas Zeit."));
    if (s_other)
        lstrcpynW(r->risk, TR(L"The running mission ends. What you have not saved is lost.",
                              L"Die laufende Mission wird beendet. Was du nicht gespeichert hast, ist weg."), NEL(r->risk));
    else if (st->playing)
        lstrcpynW(r->risk, TR(L"The running mission ends.", L"Die laufende Mission wird beendet."), NEL(r->risk));
    if (!s_v[V_KINDS]) {
        r->flags |= URF_NA;
        lstrcpynW(r->desc, TR(L"Switch on at least one kind of enemy first.", L"Schalte zuerst mindestens eine Art von Gegnern ein."), NEL(r->desc));
    } else if (s_err[0])
        lstrcpynW(r->risk, s_err, NEL(r->risk));
    i = s_armed && s_armedFor == SR_START;
    wcscpy(r->value, i ? TR(L"Sure?", L"Sicher?") : TR(L"Start", L"Starten"));
    if (i)
        r->flags |= URF_ARMED;
    r = Row(o, &n, max, SR_DUO, UR_ACTION, TR(L"Play this for two", L"Das zu zweit spielen"),
            TR(L"Opens the co-op page with this game. Your partner joins there, and about 60 % more enemies come.",
               L"Öffnet die Koop-Seite mit dieser Runde. Dein Mitspieler kommt dort dazu, und es kommen etwa 60 % mehr Gegner."));
    wcscpy(r->value, TR(L"To the lobby", L"Zur Lobby"));
    if (!s_v[V_KINDS])
        r->flags |= URF_NA;

    Row(o, &n, max, -1, UR_HEAD, TR(L"Challenge a friend", L"Freunde herausfordern"), NULL);
    r = Row(o, &n, max, SR_COPY, UR_ACTION, TR(L"Copy my last game as a code", L"Meine letzte Runde als Code kopieren"),
            TR(L"Send the code to a friend: exactly the same waves, and your result is the one to beat.",
               L"Schick den Code weiter: Es kommen genau dieselben Wellen, und dein Ergebnis ist zu schlagen."));
    wcscpy(r->value, TR(L"Copy", L"Kopieren"));
    if (s_haveLast) {
        ResultText(w, NEL(w), s_last.done, s_last.secs);
        mi = Map_Get(s_last.map);
        _snwprintf(r->desc + wcslen(r->desc), NEL(r->desc) - 1 - wcslen(r->desc), TR(L" Last game: %ls, %ls.", L" Letzte Runde: %ls, %ls."),
                   mi ? mi->name[g_de != 0] : L"?", w);
    } else {
        r->flags |= URF_NA;
        lstrcpynW(r->desc, TR(L"Play a game first and beat at least one wave, without cheats.",
                              L"Spiel zuerst eine Runde und schaff mindestens eine Welle, ohne Cheats."), NEL(r->desc));
    }
    r = Row(o, &n, max, SR_PASTE, UR_ACTION, TR(L"Insert a code", L"Code einfügen"),
            TR(L"Copy the code you got first (Ctrl+C), then press here.", L"Kopiere zuerst den Code, den du bekommen hast (Strg+C), dann drück hier."));
    wcscpy(r->value, TR(L"Insert", L"Einfügen"));
    if (s_haveChal) {
        const Game *c = &s_chal;
        mi = Map_Get(c->map);
        if (c->waves)
            swprintf(w, NEL(w), TR(L"%d waves", L"%d Wellen"), c->waves);
        else
            wcscpy(w, TR(L"endless", L"unbegrenzt"));
        _snwprintf(t, NEL(t) - 1, L"%ls, %ls, %ls, %ls%ls", mi ? mi->name[g_de != 0] : L"?", DiffName(c->diff), w,
                   c->hold ? TR(L"hold the position", L"Stellung halten") : TR(L"just survive", L"nur überleben"),
                   c->duo ? TR(L", for two", L", zu zweit") : L"");
        t[NEL(t) - 1] = 0;
        r = Row(o, &n, max, SR_CHAL, UR_INFO, TR(L"To beat", L"Zu schlagen"), t);
        ResultText(w, NEL(w), c->done, c->secs);
        lstrcpynW(r->value, w, NEL(r->value));
        if (s_mine) {
            ResultText(w, NEL(w), s_mine, s_mineSecs);
            r = Row(o, &n, max, SR_LAST, UR_INFO, TR(L"Your best try", L"Dein bester Versuch"),
                    Better(s_mine, s_mineSecs, c->done, c->secs) ? TR(L"You have won this challenge.", L"Du hast diese Herausforderung gewonnen.")
                                                                 : TR(L"Not enough yet.", L"Noch nicht genug."));
            lstrcpynW(r->value, w, NEL(r->value));
        }
        i = s_armed && s_armedFor == SR_CHALSTART;
        r = Row(o, &n, max, SR_CHALSTART, UR_ACTION, TR(L"Start the challenge", L"Herausforderung starten"), t);
        wcscpy(r->value, i ? TR(L"Sure?", L"Sicher?") : c->duo ? TR(L"To the lobby", L"Zur Lobby") : TR(L"Start", L"Starten"));
        if (i)
            r->flags |= URF_ARMED;
        if (!c->duo && (s_other || st->playing))
            lstrcpynW(r->risk, TR(L"The running mission ends.", L"Die laufende Mission wird beendet."), NEL(r->risk));
        r = Row(o, &n, max, SR_CHALDROP, UR_ACTION, TR(L"Forget the challenge", L"Herausforderung löschen"),
                TR(L"Your own results stay.", L"Deine eigenen Ergebnisse bleiben."));
        wcscpy(r->value, TR(L"Delete", L"Löschen"));
    }
    return n;
}

static int Moved(int v, int op, int arg, int n, int wrap)
{
    v = op == UO_STEP ? v + arg : arg;
    if (wrap && op == UO_STEP)
        return (v % n + n) % n;
    return v < 0 ? 0 : v >= n ? n - 1 : v;
}

static void Change(int i, int v)
{
    if (s_v[i] == v)
        return;
    s_v[i] = v;
    SetInt(k_val[i].key, v);
}

/* 1 = this was the second press */
static int Confirmed(int id)
{
    if (s_armed && s_armedFor == id) {
        s_armed = 0;
        return 1;
    }
    s_armedFor = id;
    s_armed = GetTickCount() + 4000;
    if (!s_armed)
        s_armed = 1;
    return 0;
}

static void Copy(void)
{
    char t[96];
    if (s_haveLast && CodeOf(&s_last, t, sizeof(t)) && Clip_Set(t))
        Menu_Toast(6000, 0, TR(L"The code is in the clipboard. Paste it into the chat with Ctrl+V.",
                               L"Der Code ist in der Zwischenablage. Füg ihn im Chat mit Strg+V ein."));
    else if (s_haveLast)
        Menu_Toast(6000, 1, TR(L"The clipboard is busy. Please try again.", L"Die Zwischenablage ist gerade belegt. Versuch es noch einmal."));
}

static void Paste(void)
{
    char t[96];
    wchar_t *w = Clip_Get();
    const wchar_t *why = NULL;
    Game g;
    if (!GameOf(w ? w : L"", &g, &why))
        Menu_Toast(7000, 1, L"%ls", why);
    else {
        if (!s_haveChal || memcmp(&g, &s_chal, sizeof(g))) {
            s_mine = s_mineSecs = 0;
            WritePrivateProfileStringA("Survival", "ChallengeMine", NULL, g_ini);
        }
        s_chal = g;
        s_haveChal = 1;
        CodeOf(&g, t, sizeof(t));
        WritePrivateProfileStringA("Survival", "Challenge", t, g_ini);
        Menu_Toast(6000, 0, TR(L"Challenge accepted. You can start it below.", L"Herausforderung angenommen. Du kannst sie unten starten."));
    }
    free(w);
}

static void Act(int id, int op, int v)
{
    static const struct { int id, val, n; } k_row[] = {
        { SR_DIFF, V_DIFF, 3 }, { SR_WAVES, V_WAVES, NEL(k_waves) }, { SR_STRENGTH, V_STRENGTH, 5 }, { SR_GROWTH, V_GROWTH, NEL(k_growth) },
        { SR_PAUSE, V_PAUSE, NEL(k_pause) }, { SR_GOAL, V_GOAL, 2 }, { SR_AP, V_AP, NEL(k_ap) }, { SR_TA, V_TA, NEL(k_ta) },
    };
    int i, p, bit;
    if (op != UO_SET && op != UO_STEP && op != UO_RUN)
        return;
    if (id != SR_START && id != SR_QUIT && id != SR_CHALSTART) {
        s_armed = 0;
        s_err[0] = 0;
    }
    for (i = 0; i < NEL(k_row); i++)
        if (id == k_row[i].id && op != UO_RUN) {
            Change(k_row[i].val, Moved(s_v[k_row[i].val], op, v, k_row[i].n, id == SR_DIFF || id == SR_GOAL));
            return;
        }
    if (id >= SR_KIND0 && id < SR_KIND0 + 5) {
        bit = 1 << (id - SR_KIND0);
        if (op == UO_SET)
            Change(V_KINDS, v ? s_v[V_KINDS] | bit : s_v[V_KINDS] & ~bit);
        else
            Change(V_KINDS, s_v[V_KINDS] ^ bit);
        return;
    }
    switch (id) {
    case SR_PREVIEW:
    case SR_BOSS:
        bit = id == SR_BOSS ? WX_BOSS : WX_PREVIEW;
        Change(V_EXTRAS, op == UO_SET ? (v ? s_v[V_EXTRAS] | bit : s_v[V_EXTRAS] & ~bit) : s_v[V_EXTRAS] ^ bit);
        break;
    case SR_DUO:
        if (op == UO_RUN && s_v[V_KINDS])
            StartDuo(0);
        break;
    case SR_COPY:
        if (op == UO_RUN)
            Copy();
        break;
    case SR_PASTE:
        if (op == UO_RUN)
            Paste();
        break;
    case SR_CHALSTART:
        if (op != UO_RUN || !s_haveChal)
            break;
        if (s_chal.duo) {
            StartDuo(1);
            break;
        }
        if ((s_other || Wm_Playing()) && !Confirmed(id))
            break;
        s_armed = 0;
        Start(1);
        break;
    case SR_CHALDROP:
        if (op != UO_RUN || !s_haveChal)
            break;
        s_haveChal = s_mine = s_mineSecs = 0;
        WritePrivateProfileStringA("Survival", "Challenge", NULL, g_ini);
        WritePrivateProfileStringA("Survival", "ChallengeMine", NULL, g_ini);
        break;
    case SR_FULL:
        Change(V_FULL, op == UO_SET ? v != 0 : !s_v[V_FULL]);
        break;
    case SR_MAP:
        if (op == UO_RUN || s_nmaps < 1)
            break;
        s_map = Moved(s_map, op, v, s_nmaps, 1);
        WritePrivateProfileStringA("Survival", "Map", Folder(s_map), g_ini);
        break;
    case SR_SIDE:
        if (op == UO_RUN)
            break;
        s_ussr = Moved(s_ussr, op, v, 2, 1);
        SetInt("Soviet", s_ussr);
        break;
    case SR_PRESET:
        if (op == UO_RUN)
            break;
        p = Preset();
        p = op == UO_STEP ? (p + v < 1 ? (p ? 3 : 1) : p + v > 3 ? 1 : p + v) : v < 1 ? 1 : v > 3 ? 3 : v;
        for (i = 0; i < V_COUNT; i++)
            if (k_preset[p - 1][i] >= 0)
                Change(i, k_preset[p - 1][i]);
        break;
    case SR_START:
        if (op != UO_RUN || !s_v[V_KINDS])
            break;
        if (s_other && !Confirmed(id))
            break;
        s_armed = 0;
        Start(0);
        break;
    case SR_QUIT:
        if (op == UO_RUN && Wm_Playing() && Confirmed(id))
            Wm_Stop();
        break;
    }
}

static const UiPage k_page = { PG_SURVIVAL, UIS_MISSIONS, IC_SHIELD, { L"Survival", L"Überleben" }, Rows, Act, NULL, NULL, NULL };

void Survival_Install(void)
{
    Load();
    Menu_AddPage(&k_page);
}
