/* mission editor */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include "wicfix.h"
#include "ui.h"
#include "mission_int.h"
#include "share.h"
#include "mapstart.h"
#include "world.h"
#include "pyrun.h"
#include "wskit.h"
#include "coop.h"

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))
/* WC_GROUP_DEAD with this ref = all groups of the enemy are destroyed */
#define REF_ALL (-1)

/* state */
static WmMission s_m;
static WmMission s_tmp;
static int s_have;                       /* 1 = s_m is in use */
static wchar_t s_file[64];
static int s_rev, s_savedRev, s_revMax;
static int s_sess, s_sessMax;

enum { P_HOME, P_ALL, P_NEW, P_OPEN, P_GEN, P_PTS, P_PT, P_GRPS, P_GRP, P_UNIT, P_UNITADD, P_TRIGS, P_TRIG, P_CONDK, P_ACT, P_ACTK,
       P_TEMPL, P_CHECK, P_REF };
typedef struct Nav { int pg, id , sub /* unit slot, action; -1 = a new one */, what /* RF_* */; } Nav;
#define MAXNAV 8
static Nav s_nav[MAXNAV];
static int s_depth;                      /* 0 = start page */

/* references that can be chosen on P_REF, and what they point to */
enum { RF_SPAWN, RF_TARGET, RF_COND, RF_ACT, RF_ACT2, RF_HOLD, RF_CONDZ /* zone of WC_GROUP_IN */ };
enum { RT_NONE, RT_POINT, RT_ZONE, RT_GROUP, RT_TRIG, RT_OBJ };

#define NUNDO 20
typedef struct Undo { WmMission m; int rev, savedRev, sess; wchar_t file[64], what[72]; } Undo;
static Undo s_undo[NUNDO];
static Undo s_redo[NUNDO];
static int s_redoN;
static int s_undo0, s_undoN;
static int s_lastKey;
static DWORD s_lastTick;

#define MAXFILES 240                     /* s_fileOrder holds bytes */
static wchar_t s_files[MAXFILES][64];
static BYTE s_example[MAXFILES];         /* built-in mission */
static int s_nfiles, s_filesMore;
static wchar_t s_replace[64];

/* what the game does now: asked in the input hook, read everywhere */
static struct {
    char map[32];
    int custom, playing;                 /* Map_IsCustom, Wm_Playing */
    int mapOk;
    int campaign;
} s_g;
static int s_test;
static DWORD s_testTick;

/* the empty map for placing points */
enum { ED_NONE, ED_WAIT, ED_ON };
static int s_ed, s_edSerial, s_edSeen;
static char s_edMap[32];
static DWORD s_edTick, s_edPoll, s_edFirst;

/* placing points with the mouse */
enum { PK_NONE, PK_ADD , PK_MOVE, PK_REF , PK_LOOK };
static struct { int mode, kind, id; Nav ref; } s_pk;
static int s_selPt;
static DWORD s_shownTick;
static int s_shown, s_marksOn;
static struct { float x, z, r, y, ry[24]; int ok; } s_gnd[WM_MAXPTS];

static int s_armId = -1;
static DWORD s_armUntil;
static int s_fNation, s_fKind;           /* unit choice: nation, WK_* (0 = all) */
static int s_allOk = -1;                 /* mission.c knows REF_ALL; -1 = not asked yet */

/* texts */
static int s_cuts;

static void Put(wchar_t *dst, int cap, const wchar_t *s)
{
    int n = lstrlenW(s);
    if (n < cap) {
        memcpy(dst, s, (n + 1) * sizeof(wchar_t));
        return;
    }
    s_cuts++;
    n = cap - 2;
    while (n > 0 && s[n - 1] == L' ')
        n--;
    memcpy(dst, s, n * sizeof(wchar_t));
    dst[n] = 0x2026;
    dst[n + 1] = 0;
}

static const wchar_t *F(const wchar_t *fmt, ...)
{
    static wchar_t s_buf[24][640];
    static int s_i;
    wchar_t *b = s_buf[s_i = (s_i + 1) % 24];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(b, 639, fmt, ap);
    b[639] = 0;
    va_end(ap);
    return b;
}

static wchar_t *W8(const char *s)
{
    static wchar_t s_buf[16][512];
    static int s_i;
    wchar_t *b = s_buf[s_i = (s_i + 1) % 16], *p;
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 512))
        b[511] = 0;
    for (p = b; *p; p++)
        if (*p < 0x20)
            *p = L' ';
    return b;
}

static const wchar_t *Name(const char *s) { return s[0] ? W8(s) : TR(L"(no name)", L"(ohne Namen)"); }

static int ToU(const wchar_t *w, char *out, int cap)
{
    char b[2048];
    wchar_t t[640];
    int n = 0, i;
    while (*w && *w <= L' ')
        w++;
    while (*w && n < 639) {
        t[n++] = *w < 0x20 && *w != L'\n' ? L' ' : *w;
        w++;
    }
    while (n > 0 && t[n - 1] <= L' ')
        n--;
    n = n ? WideCharToMultiByte(CP_UTF8, 0, t, n, b, sizeof(b) - 1, NULL, NULL) : 0;
    b[n] = 0;
    i = n;
    if (i > cap - 1)
        for (i = cap - 1; i > 0 && (b[i] & 0xC0) == 0x80; i--)
            ;
    memcpy(out, b, i);
    out[i] = 0;
    return i == n;
}

#define LINEW 60
#define MAXLINES 14
typedef struct { wchar_t s[64]; wchar_t sep; } Line;

static int Wrap(const char *u, Line *ln, int max)
{
    wchar_t t[512];
    const wchar_t *p = t;
    int n, len, cut, i;
    if (!MultiByteToWideChar(CP_UTF8, 0, u, -1, t, 512))
        t[511] = 0;
    for (i = 0; t[i]; i++)
        if (t[i] < 0x20 && t[i] != L'\n')
            t[i] = L' ';
    for (n = 0; n < max; n++) {
        while (*p == L' ' || *p == L'\n')
            p++;
        for (len = 0; p[len] && p[len] != L'\n'; len++)
            ;
        if (!len)
            break;
        cut = len;
        if (len > LINEW) {
            cut = LINEW;
            for (i = LINEW; i > LINEW / 2; i--)
                if (p[i] == L' ') {
                    cut = i;
                    break;
                }
        }
        memcpy(ln[n].s, p, cut * sizeof(wchar_t));
        ln[n].s[cut] = 0;
        ln[n].sep = p[cut] == L'\n' ? L'\n' : cut < len && p[cut] != L' ' ? 0 : L' ';
        p += cut;
    }
    return n;
}

static int SetLine(char *u, int cap, int line, const wchar_t *typed)
{
    static Line ln[MAXLINES + 1];
    wchar_t t[1024];
    int n = Wrap(u, ln, MAXLINES), i, len = 0;
    t[0] = 0;
    while (*typed == L' ')
        typed++;
    if (line >= n) {
        line = n;
        ln[n++].sep = L' ';
    }
    lstrcpynW(ln[line].s, typed, 64);
    for (i = 0; i < n; i++) {
        if (!ln[i].s[0])
            continue;
        if (len && ln[i - 1].sep)
            t[len++] = ln[i - 1].sep;
        lstrcpynW(t + len, ln[i].s, 64);
        len += lstrlenW(t + len);
    }
    return ToU(t, u, cap);
}

static void Toast(int warn, const wchar_t *text) { Menu_Toast(warn ? 6000 : 4000, warn, L"%s", text); }

/* a duration in words: 60 -> "1 Minute", 90 -> "1:30 Minuten" */
static const wchar_t *Secs(int n)
{
    if (n < 60 || (n < 120 && n % 60))
        return n == 1 ? TR(L"1 second", L"1 Sekunde") : F(TR(L"%d seconds", L"%d Sekunden"), n);
    if (n % 60)
        return F(TR(L"%d:%02d minutes", L"%d:%02d Minuten"), n / 60, n % 60);
    return n == 60 ? TR(L"1 minute", L"1 Minute") : F(TR(L"%d minutes", L"%d Minuten"), n / 60);
}

static const wchar_t *SecsShort(int n)   /* beside a slider */
{
    if (n <= 0)
        return TR(L"at once", L"sofort");
    if (n < 60)
        return F(L"%d s", n);
    return n % 60 ? F(L"%d:%02d min", n / 60, n % 60) : F(L"%d min", n / 60);
}

/* tables */
typedef const wchar_t *const Txt2[2];
static Txt2 k_side[WS_COUNT] = { { L"You", L"Du" }, { L"Allies", L"Freunde" }, { L"Enemies", L"Gegner" } };
static Txt2 k_pt[WP_COUNT] = { { L"Start", L"Start" }, { L"Drop zone", L"Landezone" }, { L"Spawn point", L"Auftauchpunkt" },
                               { L"Zone", L"Zone" }, { L"Way point", L"Wegpunkt" } };
static Txt2 k_ptAdd[WP_COUNT] = { { L"Place the start", L"Start setzen" }, { L"Place the drop zone", L"Landezone setzen" },
    { L"Place spawn points", L"Auftauchpunkte setzen" }, { L"Place zones", L"Zonen setzen" }, { L"Place way points", L"Wegpunkte setzen" } };
static Txt2 k_ptDesc[WP_COUNT] = {
    { L"Here the mission begins: the camera looks at this place. Every mission needs exactly one.",
      L"Hier beginnt die Mission: Die Kamera schaut auf diese Stelle. Jede Mission braucht genau einen Start." },
    { L"Your reinforcements land here. Without a drop zone they land at the start.",
      L"Hier landet deine Verstärkung. Ohne Landezone landet sie am Start." },
    { L"Groups and waves appear here.", L"Hier tauchen Gruppen und Wellen auf." },
    { L"A round area for goals, for example \"hold the bridge\". You can change its size.",
      L"Ein runder Bereich für Ziele, zum Beispiel „Halte die Brücke“. Die Größe kannst du ändern." },
    { L"A place groups can drive to, or where something happens.", L"Eine Stelle, zu der Gruppen fahren können oder an der etwas passiert." } };
static const BYTE k_ptIcon[WP_COUNT] = { IC_FLAG, IC_CHUTE, IC_SPAWN, IC_PIN, IC_PATH };
static const float k_ptR[WP_COUNT] = { 20.0f, 40.0f, 20.0f, 50.0f, 10.0f };
static Txt2 k_team[4] = { { L"?", L"?" }, { L"USA", L"USA" }, { L"NATO", L"NATO" }, { L"Soviet Union", L"Sowjetunion" } };
static Txt2 k_diff[3] = { { L"easy", L"leicht" }, { L"normal", L"mittel" }, { L"hard", L"schwer" } };
static Txt2 k_mode[2] = { { L"Mission", L"Mission" }, { L"Survival", L"Überleben" } };
static Txt2 k_order[WO_COUNT] = { { L"Hold", L"Halten" }, { L"Attack", L"Angreifen" }, { L"Patrol", L"Patrouille" },
                                  { L"Hunt you", L"Dich jagen" }, { L"Follow you", L"Dir folgen" } };
static Txt2 k_orderDesc[WO_COUNT] = {
    { L"The group stays at its target. Without a target it stays where it appears.",
      L"Die Gruppe bleibt an ihrem Ziel. Ohne Ziel bleibt sie dort, wo sie auftaucht." },
    { L"The group drives to its target and fights on the way.", L"Die Gruppe fährt zu ihrem Ziel und kämpft unterwegs." },
    { L"The group drives back and forth between its spawn point and its target.",
      L"Die Gruppe fährt zwischen Auftauchpunkt und Ziel hin und her." },
    { L"The group looks for your units and attacks them, wherever they are.", L"Die Gruppe sucht deine Einheiten und greift sie an, egal wo sie sind." },
    { L"The group stays close to your units and helps you.", L"Die Gruppe bleibt in deiner Nähe und hilft dir." } };
static Txt2 k_huntAlly[2] = { { L"Hunt the enemy", L"Gegner jagen" },
    { L"The group looks for enemies and attacks them, wherever they are.", L"Die Gruppe sucht Gegner und greift sie an, egal wo sie sind." } };
static Txt2 k_behave[WB_COUNT] = { { L"normal", L"normal" }, { L"aggressive", L"angriffslustig" }, { L"careful", L"vorsichtig" },
                                   { L"around the side", L"über die Seite" } };
static Txt2 k_behaveDesc[WB_COUNT] = {
    { L"Stops when it is shot at, and shoots back.", L"Hält an, wenn auf sie geschossen wird, und schießt zurück." },
    { L"Drives towards everybody who shoots at it.", L"Fährt auf jeden zu, der auf sie schießt." },
    { L"Keeps its distance when it is shot at.", L"Hält Abstand, wenn auf sie geschossen wird." },
    { L"Half of the group drives around the enemy and attacks from the side.", L"Die halbe Gruppe umfährt den Feind und greift von der Seite an." } };
static Txt2 k_arrive[WA_COUNT] = { { L"is simply there", L"steht einfach da" }, { L"by parachute", L"mit dem Fallschirm" } };
static const struct { int bit; const wchar_t *const t[2]; } k_kind[5] = {
    { WK_INFANTRY, { L"Infantry", L"Infanterie" } }, { WK_VEHICLES, { L"Vehicles", L"Fahrzeuge" } }, { WK_TANKS, { L"Tanks", L"Panzer" } },
    { WK_AIR, { L"Helicopters", L"Hubschrauber" } }, { WK_ARTILLERY, { L"Artillery", L"Artillerie" } } };

typedef struct { const wchar_t *name[2], *desc[2]; int ref, n; } Kind;
static const Kind k_cond[WC_COUNT] = {
    { { L"After some time", L"Nach einer Zeit" },
      { L"A fixed time after the mission has started.", L"Eine feste Zeit nach dem Start der Mission." }, RT_NONE, 60 },
    { { L"A group is destroyed", L"Eine Gruppe ist zerstört" },
      { L"Not a single unit of the group is left.", L"Von der Gruppe ist keine Einheit mehr übrig." }, RT_GROUP, 0 },
    { { L"A group is weakened", L"Eine Gruppe ist geschwächt" },
      { L"Only a part of the group is left. You choose how much.", L"Von der Gruppe ist nur noch ein Teil übrig. Wie viel, legst du fest." }, RT_GROUP, 50 },
    { { L"You reach a zone", L"Du erreichst eine Zone" },
      { L"One of your units is in the zone.", L"Eine deiner Einheiten ist in der Zone." }, RT_ZONE, 0 },
    { { L"The enemy takes a zone", L"Der Gegner besetzt eine Zone" },
      { L"The enemy is in the zone and none of your units, for a time you choose.",
        L"Der Gegner ist in der Zone und keine deiner Einheiten. Wie lange, legst du fest." }, RT_ZONE, 10 },
    { { L"You hold a zone", L"Du hältst eine Zone" },
      { L"Your units are in the zone for a time you choose.", L"Deine Einheiten sind eine Zeit lang in der Zone. Wie lange, legst du fest." }, RT_ZONE, 60 },
    { { L"You have no units left", L"Du hast keine Einheiten mehr" },
      { L"All your units are gone and no new ones come for a while.", L"Alle deine Einheiten sind weg, und eine Zeit lang kommen keine neuen." }, RT_NONE, 15 },
    { { L"A wave is done", L"Eine Welle ist geschafft" },
      { L"Only in the mode \"Survival\".", L"Nur im Modus „Überleben“." }, RT_NONE, 5 },
    { { L"After another event", L"Nach einem anderen Ereignis" },
      { L"Some time after another event has happened.", L"Einige Zeit, nachdem ein anderes Ereignis passiert ist." }, RT_TRIG, 10 },
    { { L"A group reaches a zone", L"Eine Gruppe erreicht eine Zone" },
      { L"At least half of what is left of the group is in the zone, for example your convoy.",
        L"Mindestens die Hälfte von dem, was von der Gruppe übrig ist, ist in der Zone, zum Beispiel dein Konvoi." }, RT_GROUP, 0 } };
static Txt2 k_condAll[2] = { { L"All enemies are destroyed", L"Alle Gegner sind zerstört" },
    { L"Not a single unit of the enemy groups is left, and no enemy group is still to come.",
      L"Von allen Gegner-Gruppen ist keine Einheit mehr übrig, und es kommt auch keine mehr." } };

static const Kind k_act[WT_COUNT] = {
    { { L"A group comes", L"Eine Gruppe kommt" },
      { L"A group that is not there from the beginning appears at its spawn point.",
        L"Eine Gruppe, die nicht von Anfang an da ist, erscheint an ihrem Auftauchpunkt." }, RT_GROUP, 0 },
    { { L"A group gets an order", L"Eine Gruppe bekommt einen Befehl" },
      { L"For example: attack, hold a position or hunt you.", L"Zum Beispiel: angreifen, eine Stellung halten oder dich jagen." }, RT_GROUP, WO_ATTACK },
    { { L"Show a message", L"Nachricht zeigen" }, { L"A text for the player.", L"Ein Text für den Spieler." }, RT_NONE, 0 },
    { { L"New goal", L"Neues Ziel" },
      { L"A goal for the player. If you choose a zone, it is marked on the map.",
        L"Ein Ziel für den Spieler. Wenn du eine Zone wählst, wird es auf der Karte markiert." }, RT_ZONE, 0 },
    { { L"Goal reached", L"Ziel geschafft" }, { L"Ticks off a goal.", L"Hakt ein Ziel ab." }, RT_OBJ, 0 },
    { { L"Goal lost", L"Ziel verloren" }, { L"Shows a goal as failed.", L"Zeigt ein Ziel als gescheitert." }, RT_OBJ, 0 },
    { { L"Give reinforcement points", L"Verstärkungspunkte geben" },
      { L"You can buy new units with them.", L"Damit kannst du neue Einheiten kaufen." }, RT_NONE, 1000 },
    { { L"Give tactical aid points", L"Hilfspunkte geben" },
      { L"You can call air strikes and artillery with them.", L"Damit kannst du Luftangriffe und Artillerie rufen." }, RT_NONE, 50 },
    { { L"Artillery or air strike", L"Artillerie oder Luftangriff" },
      { L"Hits everybody at that place, you too.", L"Trifft alle, die dort stehen, auch dich." }, RT_POINT, 0 },
    { { L"Show a countdown", L"Countdown zeigen" },
      { L"Only shows the time. What happens at the end is an event of its own: \"After another event\".",
        L"Zeigt nur die Zeit an. Was am Ende passiert, ist ein eigenes Ereignis: „Nach einem anderen Ereignis“." }, RT_NONE, 120 },
    { { L"Move the camera", L"Kamera bewegen" }, { L"The camera looks at a place.", L"Die Kamera schaut auf eine Stelle." }, RT_POINT, 0 },
    { { L"Victory", L"Sieg" }, { L"The mission ends, you have won.", L"Die Mission ist zu Ende, du hast gewonnen." }, RT_NONE, 0 },
    { { L"Defeat", L"Niederlage" }, { L"The mission ends, you have lost.", L"Die Mission ist zu Ende, du hast verloren." }, RT_NONE, 0 } };
static Txt2 k_strike[3] = { { L"light artillery", L"leichte Artillerie" }, { L"heavy artillery", L"schwere Artillerie" }, { L"air strike", L"Luftangriff" } };

static const int k_rad[] = { 10, 15, 20, 25, 30, 40, 50, 60, 70, 80, 100, 120, 150, 180, 200, 250, 300 };
static const int k_secs[] = { 0, 5, 10, 15, 20, 30, 45, 60, 75, 90, 120, 150, 180, 240, 300, 360, 420, 480, 600, 720, 900, 1200, 1500, 1800 };
static const int k_pct[] = { 10, 20, 25, 30, 40, 50, 60, 70, 75, 80, 90 };
static const int k_cnt[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16, 18, 20, 24 };
static const int k_ap[] = { 0, 500, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 9900 };
static const int k_apMin[] = { 0, 30, 60, 100, 150, 200, 250, 300, 400, 500, 600, 800, 1000 };
static const int k_ta[] = { 0, 10, 20, 30, 40, 50, 60, 80, 100, 125, 150, 200 };
static const int k_giveAp[] = { 100, 250, 500, 750, 1000, 1500, 2000, 3000, 4000, 5000, 7500, 9900 };
static const int k_giveTa[] = { 5, 10, 15, 20, 25, 30, 40, 50, 75, 100, 150, 200 };
static const int k_wave[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 15, 20, 25, 30, 40, 50 };
static const int k_waves[] = { 3, 5, 8, 10, 12, 15, 20, 25, 30, 40, 50, 0 };
static const int k_grow[] = { 0, 5, 10, 15, 20, 25, 30, 40, 50, 75, 100 };
static const int k_pause[] = { 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 240, 300 };
static const int k_12345[] = { 1, 2, 3, 4, 5 };
static const int k_012[] = { 0, 1, 2 };
static const int k_123[] = { 1, 2, 3 };
static const int k_orders[] = { WO_HOLD, WO_ATTACK, WO_PATROL, WO_HUNT, WO_FOLLOW };

/* the mission: look things up */
static WmPoint *Pt(int id)
{
    int i;
    for (i = 0; id > 0 && i < s_m.npts; i++)
        if (s_m.pts[i].id == id)
            return &s_m.pts[i];
    return NULL;
}

static WmGroup *Gr(int id)
{
    int i;
    for (i = 0; id > 0 && i < s_m.ngroups; i++)
        if (s_m.groups[i].id == id)
            return &s_m.groups[i];
    return NULL;
}

static WmTrigger *Tr(int id)
{
    int i;
    for (i = 0; id > 0 && i < s_m.ntrig; i++)
        if (s_m.trig[i].id == id)
            return &s_m.trig[i];
    return NULL;
}

static int NewPtId(void) { int i = 1; while (Pt(i)) i++; return i; }
static int NewGrId(void) { int i = 1; while (Gr(i)) i++; return i; }
static int NewTrId(void) { int i = 1; while (Tr(i)) i++; return i; }

static WmPoint *PtOfKind(int kind, int notId)
{
    int i;
    for (i = 0; i < s_m.npts; i++)
        if (s_m.pts[i].kind == kind && s_m.pts[i].id != notId)
            return &s_m.pts[i];
    return NULL;
}

/* action of t of that kind, -1 = none */
static int ActOf(const WmTrigger *t, int kind)
{
    int i;
    for (i = 0; i < t->nact; i++)
        if (t->act[i].kind == kind)
            return i;
    return -1;
}

/* the block that makes group id appear */
static WmTrigger *SpawnTrig(int id)
{
    int i, k;
    for (i = 0; i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++)
            if (s_m.trig[i].act[k].kind == WT_SPAWN && s_m.trig[i].act[k].ref == id)
                return &s_m.trig[i];
    return NULL;
}

static int Block(int team) { return team == 3; }   /* 0 = US and NATO, 1 = Soviet Union */
static int EnemyTeam(void)                        /* against the Soviets */
{
    const WmPlace *pl = Wm_Place(s_m.map);
    return !Block(s_m.team) ? 3 : pl ? pl->west : 1;
}
static int UnitFits(const WmUnitType *t, int side) { return side == WS_ENEMY || Block(t->team) == Block(s_m.team); }

static const wchar_t *UnitName(const char *key)
{
    const WmUnitType *t = Wm_UnitType(key);
    return t && t->name[g_de] ? t->name[g_de] : W8(key);
}

static int GroupSize(const WmGroup *g)
{
    int i, n = 0;
    for (i = 0; i < g->nunits; i++)
        n += g->units[i].count;
    return n;
}

/* the most similar unit of another nation: same kind, closest price */
static const WmUnitType *Similar(const WmUnitType *t, int team)
{
    int i, n = 0, d, bd = 0;
    const WmUnitType *all = Wm_UnitTypes(&n), *best = NULL;
    for (i = 0; all && i < n; i++) {
        if (all[i].team != team || all[i].kind != t->kind)
            continue;
        d = all[i].cost - t->cost;
        d = d < 0 ? -d : d;
        if (!best || d < bd) {
            best = &all[i];
            bd = d;
        }
    }
    return best;
}

/* undo, repair, references */
static int Dirty(void) { return s_have && s_rev != s_savedRev; }

static void KeepIn(Undo *u, const wchar_t *what)
{
    u->m = s_m;
    u->rev = s_rev;
    u->savedRev = s_savedRev;
    u->sess = s_sess;
    lstrcpynW(u->file, s_file, 64);
    if (what != u->what)
        Put(u->what, 72, what);
}

static void PushUndo(const wchar_t *what)
{
    if (s_undoN == NUNDO) {
        s_undo0 = (s_undo0 + 1) % NUNDO;
        s_undoN--;
    }
    KeepIn(&s_undo[(s_undo0 + s_undoN++) % NUNDO], what);
}

static void TakeFrom(const Undo *u)
{
    s_m = u->m;
    s_rev = u->rev;
    s_savedRev = u->savedRev;
    s_sess = u->sess;
    lstrcpynW(s_file, u->file, 64);
    s_replace[0] = 0;
    s_lastKey = 0;
}

static void Step(const wchar_t *what, int key)
{
    DWORD now = GetTickCount();
    if (s_have && !(key && key == s_lastKey && s_undoN && now - s_lastTick < 3000))
        PushUndo(what);
    s_redoN = 0;
    s_lastKey = key;
    s_lastTick = now;
    s_rev = ++s_revMax;
}

static const wchar_t *UndoName(void) { return s_undoN ? s_undo[(s_undo0 + s_undoN - 1) % NUNDO].what : L""; }

static const wchar_t *RedoName(void) { return s_redoN ? s_redo[s_redoN - 1].what : L""; }

static void DropStep(void)
{
    if (s_undoN)
        TakeFrom(&s_undo[(s_undo0 + --s_undoN) % NUNDO]);
}

static void DoUndo(int a, int b)
{
    const Undo *u;
    (void)a, (void)b;
    if (!s_undoN)
        return;
    u = &s_undo[(s_undo0 + --s_undoN) % NUNDO];
    KeepIn(&s_redo[s_redoN++], u->what);
    TakeFrom(u);
    Menu_Toast(2500, 0, TR(L"Undone: %s", L"Zurückgenommen: %s"), u->what);
}

static void DoRedo(void)
{
    const Undo *u;
    if (!s_redoN)
        return;
    u = &s_redo[--s_redoN];
    PushUndo(u->what);
    TakeFrom(u);
    Menu_Toast(2500, 0, TR(L"Done again: %s", L"Wiederhergestellt: %s"), u->what);
}

/* Takes id out of every reference to a point */
static int ClearRefs(int what, int id, int zonesOnly)
{
    int i, k, n = 0;
#define CLR(v) ((v) == id ? ((v) = 0, n++) : 0)
    for (i = 0; what == RT_POINT && !zonesOnly && i < s_m.ngroups; i++) {
        CLR(s_m.groups[i].spawn);
        CLR(s_m.groups[i].target);
    }
    if (what == RT_POINT)
        CLR(s_m.holdZone);
    for (i = 0; i < s_m.ntrig; i++) {
        WmTrigger *t = &s_m.trig[i];
        int r = k_cond[t->cond].ref;
        if (r == what || (what == RT_POINT && r == RT_ZONE))
            CLR(t->ref);
        if (what == RT_POINT && t->cond == WC_GROUP_IN)
            CLR(t->n);
        for (k = 0; k < t->nact; k++) {
            r = k_act[t->act[k].kind].ref;
            if ((r == what && !zonesOnly) || (what == RT_POINT && r == RT_ZONE) || (what == RT_TRIG && r == RT_OBJ))
                CLR(t->act[k].ref);
            if (what == RT_POINT && !zonesOnly && t->act[k].kind == WT_ORDER)
                CLR(t->act[k].ref2);
        }
    }
#undef CLR
    return n;
}

/* a trigger lost its "new goal" */
static int ClearGoals(int trig)
{
    int i, k, n = 0;
    const WmTrigger *t = Tr(trig);
    if (t && ActOf(t, WT_OBJECTIVE_ADD) >= 0)
        return 0;
    for (i = 0; i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++) {
            WmAction *a = &s_m.trig[i].act[k];
            if (k_act[a->kind].ref == RT_OBJ && a->ref == trig) {
                a->ref = 0;
                n++;
            }
        }
    return n;
}

static void Deleted(int places)
{
    if (places)
        Toast(1, places == 1 ? TR(L"Deleted. One place needed it: look at \"Check\".", L"Gelöscht. Eine Stelle hat das gebraucht: Schau unter „Prüfen“.")
                             : F(TR(L"Deleted. %d places needed it: look at \"Check\".", L"Gelöscht. %d Stellen haben das gebraucht: Schau unter „Prüfen“."), places));
    else
        Toast(0, TR(L"Deleted. \"Undo\" brings it back.", L"Gelöscht. „Rückgängig“ holt es zurück."));
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static float ClampF(float v, float lo, float hi) { return v >= lo && v <= hi ? v : v > hi ? hi : lo; }   /* NaN -> lo */

/* Makes any struct safe to work with */
static void Repair(void)
{
    WmMission *m = &s_m;
    int i, j, k;
#define END(s) ((s)[sizeof(s) - 1] = 0)
    END(m->name); END(m->author); END(m->text); END(m->map);
    m->mode = m->mode == WM_SURVIVAL;
    m->team = Clamp(m->team, 1, 3);
    m->difficulty = Clamp(m->difficulty, 0, 2);
    m->ap = Clamp(m->ap, 0, 9900);
    m->apPerMin = Clamp(m->apPerMin, 0, 6000);
    m->ta = Clamp(m->ta, 0, 200);
    m->allUnits = m->allUnits != 0;
    m->allTa = m->allTa != 0;
    m->waves = Clamp(m->waves, 0, 200);
    m->strength = Clamp(m->strength, 1, 5);
    m->growth = Clamp(m->growth, 0, 100);
    m->pause = Clamp(m->pause, 5, 900);
    m->kinds &= WK_INFANTRY | WK_VEHICLES | WK_TANKS | WK_AIR | WK_ARTILLERY;
    m->npts = Clamp(m->npts, 0, WM_MAXPTS);
    m->ngroups = Clamp(m->ngroups, 0, WM_MAXGROUPS);
    m->ntrig = Clamp(m->ntrig, 0, WM_MAXTRIG);
    for (i = 0; i < m->npts; i++) {
        WmPoint *p = &m->pts[i];
        END(p->name);
        p->kind = p->kind < 0 || p->kind >= WP_COUNT ? WP_WAY : p->kind;
        p->x = ClampF(p->x, 0.0f, 4096.0f);
        p->y = ClampF(p->y, -500.0f, 2000.0f);
        p->z = ClampF(p->z, 0.0f, 4096.0f);
        p->r = ClampF(p->r, 5.0f, 400.0f);
        for (j = 0; j < i; j++) {
            if (m->pts[j].id == p->id)
                p->id = 0;
            if (m->pts[j].kind == p->kind && p->kind <= WP_DROPZONE)
                p->kind = WP_WAY;
        }
        if (p->id < 1 || p->id > 9999) {
            p->id = 0;
            p->id = NewPtId();
        }
    }
    for (i = 0; i < m->ngroups; i++) {
        WmGroup *g = &m->groups[i];
        END(g->name);
        g->side = g->side < 0 || g->side >= WS_COUNT ? WS_ENEMY : g->side;
        g->order = g->order < 0 || g->order >= WO_COUNT ? WO_HOLD : g->order;
        g->behave = g->behave < 0 || g->behave >= WB_COUNT ? WB_NORMAL : g->behave;
        g->arrive = g->arrive < 0 || g->arrive >= WA_COUNT ? WA_STAND : g->arrive;
        g->atStart = g->atStart != 0;
        g->nunits = Clamp(g->nunits, 0, WM_MAXUNITS);
        for (j = k = 0; j < g->nunits; j++) {
            END(g->units[j].type);
            if (!Wm_UnitType(g->units[j].type))
                continue;
            g->units[k] = g->units[j];
            g->units[k].count = Clamp(g->units[k].count, 1, 24);
            k++;
        }
        g->nunits = k;
        for (j = 0; j < i; j++)
            if (m->groups[j].id == g->id)
                g->id = 0;
        if (g->id < 1 || g->id > 9999) {
            g->id = 0;
            g->id = NewGrId();
        }
        if (!Pt(g->spawn))
            g->spawn = 0;
        if (!Pt(g->target))
            g->target = 0;
    }
    for (i = 0; i < m->ntrig; i++) {
        WmTrigger *t = &m->trig[i];
        END(t->name);
        t->cond = t->cond < 0 || t->cond >= WC_COUNT ? WC_START : t->cond;
        t->n = Clamp(t->n, 0, t->cond == WC_GROUP_BELOW ? 100 : t->cond == WC_GROUP_IN ? 9999 : 7200);
        t->repeat = t->repeat != 0;
        t->nact = Clamp(t->nact, 0, WM_MAXACT);
        for (k = 0; k < t->nact; k++) {
            WmAction *a = &t->act[k];
            END(a->text);
            a->kind = a->kind < 0 || a->kind >= WT_COUNT ? WT_MESSAGE : a->kind;
            a->n = a->kind == WT_POINTS ? Clamp(a->n, -9900, 9900) : a->kind == WT_TA_POINTS ? Clamp(a->n, -200, 200) :
                   Clamp(a->n, 0, a->kind == WT_ORDER ? WO_COUNT - 1 : a->kind == WT_STRIKE ? 2 : 7200);
        }
        for (j = 0; j < i; j++)
            if (m->trig[j].id == t->id)
                t->id = 0;
        if (t->id < 1 || t->id > 9999) {
            t->id = 0;
            t->id = NewTrId();
        }
    }
#undef END
#define KEEP(v, what) ((what) == RT_POINT || (what) == RT_ZONE ? Pt(v) != NULL : (what) == RT_GROUP ? Gr(v) != NULL : \
                       (what) == RT_TRIG || (what) == RT_OBJ ? Tr(v) != NULL : 0)
    for (i = 0; i < m->ntrig; i++) {
        WmTrigger *t = &m->trig[i];
        if (!(t->cond == WC_GROUP_DEAD && t->ref == REF_ALL) && !KEEP(t->ref, k_cond[t->cond].ref))
            t->ref = 0;
        if (t->cond == WC_GROUP_IN && !Pt(t->n))
            t->n = 0;
        for (k = 0; k < t->nact; k++) {
            WmAction *a = &t->act[k];
            if (!KEEP(a->ref, k_act[a->kind].ref))
                a->ref = 0;
            if (a->kind != WT_ORDER || !Pt(a->ref2))
                a->ref2 = 0;
        }
    }
#undef KEEP
    if (!Pt(m->holdZone))
        m->holdZone = 0;
}

/* sentences */
/* "Zone Brücke", but not "Zone Zone 1" */
static const wchar_t *Named(const wchar_t *what, const char *name)
{
    const wchar_t *n = Name(name);
    int l = lstrlenW(what);
    return _wcsnicmp(n, what, l) == 0 ? n : F(L"%s %s", what, n);
}

#define MISSING TR(L"(not chosen)", L"(noch offen)")
static const wchar_t *PtTxt(int id)
{
    const WmPoint *p = Pt(id);
    return p ? Name(p->name) : MISSING;
}
static const wchar_t *ZoneTxt(int id)
{
    const WmPoint *p = Pt(id);
    return p ? Named(TR(L"zone", L"Zone"), p->name) : F(L"%s %s", TR(L"zone", L"Zone"), MISSING);
}
static const wchar_t *GrTxt(int id)
{
    const WmGroup *g = Gr(id);
    return g ? Named(TR(L"group", L"Gruppe"), g->name) : F(L"%s %s", TR(L"group", L"Gruppe"), MISSING);
}
static const wchar_t *TrTxt(int id)
{
    const WmTrigger *t = Tr(id);
    return t ? Named(TR(L"event", L"Ereignis"), t->name) : F(L"%s %s", TR(L"event", L"Ereignis"), MISSING);
}
static const wchar_t *GoalTxt(int id)
{
    const WmTrigger *t = Tr(id);
    int i = t ? ActOf(t, WT_OBJECTIVE_ADD) : -1;
    return i < 0 ? MISSING : t->act[i].text[0] ? F(TR(L"\"%s\"", L"„%s“"), W8(t->act[i].text)) : TR(L"(no text)", L"(ohne Text)");
}

/* First half of the sentence. *plain = 1 */
static const wchar_t *CondText(const WmTrigger *t, int *plain)
{
    const wchar_t *w = t->repeat ? TR(L"Every time", L"Jedes Mal, wenn") : TR(L"When", L"Wenn");
    *plain = 0;
    switch (t->cond) {
    case WC_START:
        *plain = 1;
        if (t->repeat)
            return F(TR(L"Every %s", L"Alle %s"), Secs(t->n));
        return t->n > 0 ? F(TR(L"After %s", L"Nach %s"), Secs(t->n)) : TR(L"Right at the start", L"Gleich am Anfang");
    case WC_GROUP_DEAD:
        if (t->ref == REF_ALL)
            return F(TR(L"%s all enemies are destroyed", L"%s alle Gegner zerstört sind"), w);
        return F(TR(L"%s %s is destroyed", L"%s %s zerstört ist"), w, GrTxt(t->ref));
    case WC_GROUP_BELOW:
        return F(TR(L"%s only %d %% of %s is left", L"%s nur noch %d %% von %s übrig sind"), w, t->n, GrTxt(t->ref));
    case WC_PLAYER_IN:
        return F(TR(L"%s you reach %s", L"%s du %s erreichst"), w, ZoneTxt(t->ref));
    case WC_ENEMY_IN:
        if (t->n <= 0)
            return F(TR(L"%s the enemy is alone in %s", L"%s der Gegner allein in %s ist"), w, ZoneTxt(t->ref));
        return F(TR(L"%s the enemy has been alone in %s for %s", L"%s der Gegner allein in %s ist (%s lang)"), w, ZoneTxt(t->ref), Secs(t->n));
    case WC_PLAYER_HOLDS:
        return F(TR(L"%s you have held %s for %s", L"%s du %s %s lang hältst"), w, ZoneTxt(t->ref), Secs(t->n));
    case WC_PLAYER_DEAD:
        if (t->n <= 0)
            return F(TR(L"%s you have no units left", L"%s du keine Einheiten mehr hast"), w);
        return F(TR(L"%s you have had no units for %s", L"%s du %s lang keine Einheiten hast"), w, Secs(t->n));
    case WC_WAVE_DONE:
        return F(TR(L"%s wave %d is done", L"%s Welle %d geschafft ist"), w, t->n);
    case WC_GROUP_IN:
        return F(TR(L"%s %s reaches %s", L"%s %s %s erreicht"), w, GrTxt(t->ref), ZoneTxt(t->n));
    default:
        *plain = 1;
        if (t->n <= 0)
            return F(TR(L"Right after %s", L"Direkt nach %s"), TrTxt(t->ref));
        return F(TR(L"%s after %s", L"%s nach %s"), Secs(t->n), TrTxt(t->ref));
    }
}

/* Second half, in the word order that follows "dann" / "then" */
static const wchar_t *ActText(const WmAction *a)
{
    switch (a->kind) {
    case WT_SPAWN: return F(TR(L"%s comes", L"kommt %s"), GrTxt(a->ref));
    case WT_ORDER:
        switch (a->n) {
        case WO_HOLD:
            if (!a->ref2)
                return F(TR(L"%s holds its position", L"hält %s die Stellung"), GrTxt(a->ref));
            return F(TR(L"%s holds %s", L"hält %s die Stellung bei %s"), GrTxt(a->ref), PtTxt(a->ref2));
        case WO_PATROL: return F(TR(L"%s patrols to %s", L"fährt %s Patrouille bis %s"), GrTxt(a->ref), PtTxt(a->ref2));
        case WO_HUNT:
            if (Gr(a->ref) && Gr(a->ref)->side == WS_ALLY)
                return F(TR(L"%s hunts the enemy", L"jagt %s die Gegner"), GrTxt(a->ref));
            return F(TR(L"%s hunts you", L"jagt %s dich"), GrTxt(a->ref));
        case WO_FOLLOW: return F(TR(L"%s follows you", L"folgt %s dir"), GrTxt(a->ref));
        default:        return F(TR(L"%s attacks at %s", L"greift %s bei %s an"), GrTxt(a->ref), PtTxt(a->ref2));
        }
    case WT_MESSAGE:
        return a->text[0] ? F(TR(L"message: \"%s\"", L"Nachricht: „%s“"), W8(a->text)) : TR(L"message: (no text)", L"Nachricht: (ohne Text)");
    case WT_OBJECTIVE_ADD:
        return a->text[0] ? F(TR(L"new goal: \"%s\"", L"neues Ziel: „%s“"), W8(a->text)) : TR(L"new goal: (no text)", L"neues Ziel: (ohne Text)");
    case WT_OBJECTIVE_DONE: return F(TR(L"the goal %s is done", L"ist das Ziel %s geschafft"), GoalTxt(a->ref));
    case WT_OBJECTIVE_FAIL: return F(TR(L"the goal %s is lost", L"ist das Ziel %s verloren"), GoalTxt(a->ref));
    case WT_POINTS:
        return F(a->n < 0 ? TR(L"you lose %d reinforcement points", L"verlierst du %d Verstärkungspunkte")
                          : TR(L"you get %d reinforcement points", L"bekommst du %d Verstärkungspunkte"), a->n < 0 ? -a->n : a->n);
    case WT_TA_POINTS:
        return F(a->n < 0 ? TR(L"you lose %d tactical aid points", L"verlierst du %d Hilfspunkte")
                          : TR(L"you get %d tactical aid points", L"bekommst du %d Hilfspunkte"), a->n < 0 ? -a->n : a->n);
    case WT_STRIKE:
        if (a->n == 2)
            return F(TR(L"an air strike hits %s", L"kommt ein Luftangriff auf %s"), PtTxt(a->ref));
        return F(TR(L"%s hits %s", L"schlägt %s bei %s ein"), k_strike[a->n == 1][g_de], PtTxt(a->ref));
    case WT_TIMER:  return F(TR(L"a countdown of %s runs", L"läuft ein Countdown: %s"), Secs(a->n));
    case WT_CAMERA: return F(TR(L"the camera looks at %s", L"schaut die Kamera auf %s"), PtTxt(a->ref));
    case WT_WIN:    return TR(L"you win", L"hast du gewonnen");
    default:        return TR(L"you lose", L"hast du verloren");
    }
}

static void Sentence(const WmTrigger *t, wchar_t *a, int capA, wchar_t *b, int capB)
{
    static wchar_t s[2048];
    int plain, i;
    const wchar_t *c = CondText(t, &plain);
    Put(a, capA, plain ? c : F(L"%s,", c));
    s[0] = 0;
    for (i = 0; i < t->nact; i++) {
        if (i || !plain)
            lstrcatW(s, i == 0 ? TR(L"then ", L"dann ") : i == t->nact - 1 ? TR(L" and ", L" und ") : L", ");
        lstrcpynW(s + lstrlenW(s), ActText(&t->act[i]), 400);
    }
    if (!t->nact)
        lstrcpyW(s, plain ? TR(L"nothing happens yet", L"passiert noch nichts") : TR(L"then nothing happens yet", L"dann passiert noch nichts"));
    Put(b, capB, s);
}

static const wchar_t *FullSentence(const WmTrigger *t)
{
    static wchar_t a[256], b[400];
    Sentence(t, a, 256, b, 400);
    return F(L"%s %s.", a, b);
}

static const wchar_t *OrderName(int order, int side) { return order == WO_HUNT && side == WS_ALLY ? k_huntAlly[0][g_de] : k_order[order][g_de]; }
static const wchar_t *OrderDesc(int order, int side) { return order == WO_HUNT && side == WS_ALLY ? k_huntAlly[1][g_de] : k_orderDesc[order][g_de]; }

/* "Schwerer Panzer (T-80)" -> "T-80", "Infanterie (Trupp)" -> "Infanterie" */
static const wchar_t *UnitShort(const char *key)
{
    static wchar_t s[8][48];
    static int s_i;
    const WmUnitType *t = Wm_UnitType(key);
    const wchar_t *n = UnitName(key), *p = wcschr(n, L'(');
    wchar_t *b = s[s_i = (s_i + 1) % 8];
    int l = lstrlenW(n);
    if (!t || !p || p - n < 2 || n[l - 1] != L')')
        return n;
    if (t->kind == WK_INFANTRY)
        lstrcpynW(b, n, (int)(p - n) < 48 ? (int)(p - n) : 48);
    else {
        lstrcpynW(b, p + 1, 48);
        if (lstrlenW(b) && b[lstrlenW(b) - 1] == L')')
            b[lstrlenW(b) - 1] = 0;
    }
    return b;
}

static const wchar_t *UnitsText(const WmGroup *g)
{
    static wchar_t s[400];
    int i;
    s[0] = 0;
    for (i = 0; i < g->nunits; i++)
        lstrcpynW(s + lstrlenW(s), F(L"%s%dx %.40s", i ? L", " : L"", g->units[i].count, UnitShort(g->units[i].type)), 64);
    return s[0] ? s : TR(L"No units yet", L"Noch keine Einheiten");
}

static const wchar_t *OrderText(const WmGroup *g)
{
    if (g->side == WS_PLAYER)
        return TR(L"You command them yourself.", L"Du steuerst sie selbst.");
    switch (g->order) {
    case WO_ATTACK: return F(TR(L"Attacks at %s.", L"Greift bei %s an."), PtTxt(g->target));
    case WO_PATROL: return F(TR(L"Patrols to %s.", L"Fährt Patrouille bis %s."), PtTxt(g->target));
    case WO_HUNT:   return g->side == WS_ALLY ? TR(L"Hunts the enemy.", L"Jagt die Gegner.") : TR(L"Hunts you.", L"Jagt dich.");
    case WO_FOLLOW: return TR(L"Follows you.", L"Folgt dir.");
    default: return g->target ? F(TR(L"Holds %s.", L"Hält die Stellung bei %s."), PtTxt(g->target)) : TR(L"Holds its position.", L"Hält die Stellung.");
    }
}

/* state of the game */
static void Sense(void)   /* input hook only */
{
    s_g.map[0] = 0;
    if (!Map_Current(s_g.map, sizeof(s_g.map)))
        s_g.map[0] = 0;
    s_g.custom = Map_IsCustom() != 0;
    s_g.playing = Wm_Playing() != 0;
    if (!s_g.playing && s_test == 2)
        s_test = 0;
    if (s_g.playing && s_test == 1)
        s_test = 2;
    if (s_test == 1 && GetTickCount() - s_testTick > 300000)
        s_test = 0;
    s_g.campaign = (s_g.map[0] && !s_g.custom) || (s_g.playing && !s_test);
    s_g.mapOk = s_have && s_g.map[0] && !strcmp(s_g.map, s_m.map) && World_Ready();
}

static int OnEditMap(void) { return s_ed == ED_ON && s_g.mapOk && s_g.custom && !s_g.playing; }

/* free view over the whole map */
static void Overrides(void)
{
    Cheat_Override("RevealMap", 1);
    Cheat_Override("FreeCamera", 1);
    Cheat_Override("CameraZoom", 4);
    Cheat_Override("ReinforcementMenuAlways", 0);
    Cheat_Override("TacticalAidMenuAlways", 0);
}

/* the editor on the map (editmap.inc) */
static int XOpenMap(void);
static int XFromMenu(int win);
static void XFrame(void);
static void DraftDone(int stored);            /* editsave.inc */

/* Script of the empty map */
static const char k_boot[] =
    "import serverimports as si\n"
    "wf_ed = 0\n"
    "wf_ed_err = []\n"
    "def wf_ed_cam():\n"
    "    import base\n"
    "    x, z = %.1f, %.1f\n"
    "    y = base.GetY(x, z)\n"
    "    si.thePlayers[1].SetCameraPosition(si.Position(x, y + 60, z - 80), si.Position(x, y, z))\n"
    "def wf_ed_start():\n"
    "    global wf_ed\n"
    "    for f in (lambda: si.DisableAllAIs(),\n"
    "              lambda: si.theGame.PauseGameMode(),\n"
    "              lambda: si.theGame.HideGUIChunk('reinforcements'),\n"
    "              lambda: si.theGame.HideGUIChunk('support'),\n"
    "              lambda: si.theGame.ShowGUIChunk('minimap'),\n"
    "              wf_ed_cam,\n"
    "              lambda: si.theGame.FadeIn(1)):\n"
    "        try:\n"
    "            f()\n"
    "        except Exception, e:\n"
    "            wf_ed_err.append(str(e))\n"
    "    wf_ed = %d\n"
    "si.RE_OnGameStarted(si.Action(wf_ed_start))\n";

static void BootText(char *out, int cap)
{
    float a[4], x = 768.0f, z = 768.0f;
    const WmPoint *p = PtOfKind(WP_START, 0);
    if (p) {
        x = p->x;
        z = p->z;
    } else if (Map_Area(Map_Find(s_m.map), a)) {
        x = (a[0] + a[2]) / 2;
        z = (a[1] + a[3]) / 2;
    }
    _snprintf(out, cap - 1, k_boot, x, z, s_edSerial);
    out[cap - 1] = 0;
}

static void LoadMap(int a, int b)
{
    static char boot[sizeof(k_boot) + 64];
    const wchar_t *why = NULL;
    (void)a, (void)b;
    if (!s_have)
        return;
    s_edSerial = s_edSerial % 30000 + 1;
    BootText(boot, sizeof(boot));
    if (!Map_Start(s_m.map, s_m.difficulty, Block(s_m.team) ? 2 : 1, boot, &why)) {
        Toast(1, why ? why : TR(L"The map cannot be loaded now.", L"Die Karte lässt sich gerade nicht laden."));
        return;
    }
    if (s_g.playing) {
        Wm_Frame();
        if (Wm_Playing())
            Wm_Stop();
    }
    s_test = 0;
    lstrcpynA(s_edMap, s_m.map, sizeof(s_edMap));
    s_ed = ED_WAIT;
    s_edSeen = 0;
    s_edTick = GetTickCount();
    Log("Editor: loading %s as an empty map", s_edMap);
    Menu_WsClose();
    Menu_Close();
    Toast(0, TR(L"The map is loading. The editor comes back automatically.", L"Die Karte wird geladen. Der Editor kommt von selbst zurück."));
}

static void EdFrame(void)
{
    DWORD now = GetTickCount();
    int ours, ready = 0;
    if (s_ed == ED_NONE)
        return;
    ours = s_g.custom && !s_g.playing && !strcmp(s_g.map, s_edMap) && World_Ready();
    if (s_g.playing || (s_ed == ED_WAIT && now - s_edTick > 300000)) {
        s_ed = ED_NONE;
        return;
    }
    if (!ours) {
        s_edSeen = 0;
        if (s_ed == ED_ON) {   /* left or restarted */
            s_ed = ED_WAIT;
            s_edTick = now;
        }
        return;
    }
    if (s_ed == ED_ON)
        return;
    if (!s_edSeen) {
        s_edSeen = 1;
        s_edFirst = now;
        s_edPoll = now - 1000;
    }
    if (now - s_edPoll >= 250) {
        s_edPoll = now;
        ready = Py_EvalInt("wf_ed", 0) == s_edSerial;
        if (!ready && now - s_edFirst > 15000) {
            Log("Editor: the script of the empty map does not answer");
            ready = 1;
        }
    }
    if (!ready)
        return;
    {
        char err[160];
        err[0] = 0;
        if (Py_EvalInt("len(wf_ed_err)", 0) > 0 && Py_EvalStr("'; '.join(wf_ed_err)", err, sizeof(err)))
            Log("Editor: empty map %s, script problems: %s", s_edMap, err);
        else
            Log("Editor: empty map %s is ready", s_edMap);
    }
    s_ed = ED_ON;
    Overrides();
    if (XOpenMap())
        return;
    Menu_Open(PG_EDITOR);
    Toast(0, TR(L"The map is ready. Now you can place points.", L"Die Karte ist da. Jetzt kannst du Punkte setzen."));
}

/* pages: where we are */
static Nav *Cur(void) { return &s_nav[s_depth]; }

static void Go(int pg, int id, int sub, int what)
{
    if (s_depth >= MAXNAV - 1)
        return;
    s_depth++;
    Cur()->pg = pg;
    Cur()->id = id;
    Cur()->sub = sub;
    Cur()->what = what;
    s_lastKey = 0;
    s_armId = -1;
}

static void Pop(void)
{
    if (s_depth > 0)
        s_depth--;
    s_lastKey = 0;
    s_armId = -1;
}

static void Home(void)
{
    s_depth = 0;
    s_nav[0].pg = P_HOME;
    s_lastKey = 0;
    s_armId = -1;
}

static int *RefVar(const Nav *n, int *type, int *opt)
{
    WmGroup *g;
    WmTrigger *t;
    *opt = 0;
    *type = RT_POINT;
    switch (n->what) {
    case RF_SPAWN:
        g = Gr(n->id);
        *opt = 1;
        return g ? &g->spawn : NULL;
    case RF_TARGET:
        g = Gr(n->id);
        *opt = g && g->order == WO_HOLD;
        return g ? &g->target : NULL;
    case RF_COND:
        t = Tr(n->id);
        *type = t ? k_cond[t->cond].ref : RT_NONE;
        return *type ? &t->ref : NULL;
    case RF_ACT:
    case RF_ACT2:
        t = Tr(n->id);
        if (!t || n->sub < 0 || n->sub >= t->nact)
            return NULL;
        if (n->what == RF_ACT2) {
            *opt = t->act[n->sub].n == WO_HOLD;
            return t->act[n->sub].kind == WT_ORDER ? &t->act[n->sub].ref2 : NULL;
        }
        *type = k_act[t->act[n->sub].kind].ref;
        *opt = t->act[n->sub].kind == WT_OBJECTIVE_ADD;
        return *type ? &t->act[n->sub].ref : NULL;
    case RF_CONDZ:
        t = Tr(n->id);
        *type = RT_ZONE;
        return t && t->cond == WC_GROUP_IN ? &t->n : NULL;
    case RF_HOLD:
        *type = RT_ZONE;
        *opt = 1;
        return &s_m.holdZone;
    }
    return NULL;
}

static int NavOk(const Nav *n)
{
    const WmGroup *g;
    const WmTrigger *t;
    int a, b;
    if (n->pg == P_HOME || n->pg == P_NEW || n->pg == P_OPEN)
        return 1;
    if (!s_have)
        return 0;
    switch (n->pg) {
    case P_PT: return Pt(n->id) != NULL;
    case P_GRP: return Gr(n->id) != NULL;
    case P_UNIT: return (g = Gr(n->id)) != NULL && n->sub >= 0 && n->sub < g->nunits;
    case P_UNITADD: return (g = Gr(n->id)) != NULL && (n->sub < 0 ? g->nunits < WM_MAXUNITS : n->sub < g->nunits);
    case P_TRIG: case P_CONDK: return Tr(n->id) != NULL;
    case P_ACT: return (t = Tr(n->id)) != NULL && n->sub >= 0 && n->sub < t->nact;
    case P_ACTK: return (t = Tr(n->id)) != NULL && (n->sub < 0 ? t->nact < WM_MAXACT : n->sub < t->nact);
    case P_REF: return RefVar(n, &a, &b) != NULL;
    }
    return 1;
}

static void FixNav(void)
{
    int i;
    for (i = 1; i <= s_depth; i++)
        if (!NavOk(&s_nav[i])) {
            s_depth = i - 1;
            break;
        }
}

/* pages: rows */
typedef void (*EdFn)(int a, int b);
enum { BK_NONE, BK_VALUE , BK_FN , BK_NAV,
       BK_TEXT, BK_LINE };
typedef struct Bind {
    int kind, a, b;
    EdFn fn, del;
    int da;
    int *pi;
    const int *vals;
    char *ps;
    int cap;
    Nav nav;
    const wchar_t *arm;
} Bind;
static Bind s_bind[UI_MAXROWS], *s_b;
static UiRow *s_row;
static int s_n, s_max;

static UiRow *Add(int kind, int id, const wchar_t *label)
{
    static UiRow s_spare;
    static Bind s_spareB;
    int ok = s_n < s_max && s_n < UI_MAXROWS;
    UiRow *r = ok ? &s_row[s_n] : &s_spare;
    s_b = ok ? &s_bind[s_n] : &s_spareB;
    s_n += ok;
    memset(r, 0, sizeof(*r));
    memset(s_b, 0, sizeof(*s_b));
    r->kind = kind;
    r->id = id < 0 ? -1 : Cur()->pg * 20000 + id;
    r->bar = -1.0f;
    Put(r->label, 72, label);
    return r;
}

static void Desc(UiRow *r, const wchar_t *desc) { if (desc) Put(r->desc, 200, desc); }

static void Head(const wchar_t *label, const wchar_t *value) { Put(Add(UR_HEAD, -1, label)->value, 64, value ? value : L""); }

static void Note(const wchar_t *t)   /* one paragraph */
{
    wchar_t a[72];
    UiRow *r;
    int n = lstrlenW(t);
    if (n > 71)
        for (n = 71; n > 1 && t[n] != L' '; n--)
            ;
    lstrcpynW(a, t, n + 1);
    r = Add(UR_NOTE, -1, a);
    while (t[n] == L' ')
        n++;
    Desc(r, t + n);
}

static void Na(UiRow *r, const wchar_t *why)
{
    r->flags |= URF_NA;
    Put(r->desc, 200, why);
}

/* button; arm != NULL: wants a second press and says why */
static UiRow *Button(int id, const wchar_t *label, const wchar_t *cap, EdFn fn, int a, int b, const wchar_t *desc, const wchar_t *arm)
{
    UiRow *r = Add(UR_ACTION, id, label);
    Desc(r, desc);
    s_b->kind = BK_FN;
    s_b->fn = fn;
    s_b->a = a;
    s_b->b = b;
    s_b->arm = arm;
    if (arm)
        Put(r->risk, 120, arm);
    if (arm && s_armId == r->id && (int)(s_armUntil - GetTickCount()) > 0) {
        r->flags |= URF_ARMED;
        cap = TR(L"Sure?", L"Sicher?");
    }
    Put(r->value, 64, cap);
    return r;
}

static UiRow *Link(int id, const wchar_t *label, const wchar_t *value, int pg, int nid, int sub, int what, const wchar_t *desc)
{
    UiRow *r = Add(UR_LINK, id, label);
    Put(r->value, 64, value ? value : L"");
    Desc(r, desc);
    s_b->kind = BK_NAV;
    s_b->nav.pg = pg;
    s_b->nav.id = nid;
    s_b->nav.sub = sub;
    s_b->nav.what = what;
    return r;
}

static void Deletable(UiRow *r, EdFn del, int a, int b)
{
    r->flags |= URF_DELETABLE;
    s_b->del = del;
    s_b->da = a;
    s_b->b = b;
}

static UiRow *Text(int id, const wchar_t *label, char *s, int cap, const wchar_t *desc)
{
    UiRow *r = Add(UR_TEXT, id, label);
    lstrcpynW(r->value, W8(s), 64);
    Desc(r, desc);
    s_b->kind = BK_TEXT;
    s_b->ps = s;
    s_b->cap = cap;
    return r;
}

static void Lines(int id, const wchar_t *label, char *s, int cap, const wchar_t *desc)
{
    static Line ln[MAXLINES];
    int n = Wrap(s, ln, MAXLINES), i, more = n < MAXLINES && (int)strlen(s) < cap - 12;
    for (i = 0; i < n + more; i++) {
        UiRow *r = Add(UR_TEXT, id + i, i == 0 ? label : F(TR(L"%s, line %d", L"%s, Zeile %d"), label, i + 1));
        lstrcpynW(r->value, i < n ? ln[i].s : L"", 64);
        Desc(r, desc);
        s_b->kind = BK_LINE;
        s_b->ps = s;
        s_b->cap = cap;
        s_b->a = i;
    }
}

static UiRow *Toggle(int id, const wchar_t *label, int *v, const wchar_t *desc)
{
    UiRow *r = Add(UR_TOGGLE, id, label);
    if (*v)
        r->flags |= URF_ON;
    Desc(r, desc);
    s_b->kind = BK_VALUE;
    s_b->pi = v;
    return r;
}

static int Near(const int *vals, int n, int v)
{
    int i, best = 0, d, bd = 0x7FFFFFFF;
    for (i = 0; i < n; i++) {
        d = vals[i] - v;
        d = d < 0 ? -d : d;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

static UiRow *Val(int kind, int id, const wchar_t *label, int *v, const int *vals, int n, const wchar_t *value, const wchar_t *desc)
{
    UiRow *r = Add(kind, id, label);
    r->n = n;
    r->pos = Near(vals, n, *v);
    Put(r->value, 64, value);
    Desc(r, desc);
    s_b->kind = BK_VALUE;
    s_b->pi = v;
    s_b->vals = vals;
    return r;
}

static void SetFn(EdFn fn, int a)
{
    s_b->kind = BK_FN;
    s_b->fn = fn;
    s_b->a = a;
}

#define CHOOSE TR(L"Choose", L"Nehmen")
#define CHOSEN TR(L"Chosen", L"Gewählt")
static const wchar_t *NeedMap(void)
{
    return TR(L"The map must be loaded for this: \"Load map\" on the start page or under \"Points and zones\".",
              L"Dafür muss die Karte geladen sein: „Karte laden“ auf der Startseite oder unter „Punkte und Zonen“.");
}

static const wchar_t *LoseRun(void)
{
    return s_g.campaign ? TR(L"The running mission ends. What you did since the last save is lost.",
                             L"Die laufende Mission endet. Alles seit dem letzten Speichern geht verloren.") : NULL;
}
static const wchar_t *LoseWork(void)
{
    return Dirty() ? TR(L"Your mission in the editor is not saved yet.", L"Deine Mission im Editor ist noch nicht gespeichert.") : NULL;
}

/* points */
static int StartPick(int mode, int kind, int id, const wchar_t *prompt);
static int OnlyEnemy(void);
static int PickCb(int x, int y, int cancelled);

static void AddPts(int kind, int b)
{
    const wchar_t *p;
    (void)b;
    if (kind == WP_START)
        p = TR(L"Start: left click places it, right click cancels", L"Start: Linksklick setzt ihn, Rechtsklick bricht ab");
    else if (kind == WP_DROPZONE)
        p = TR(L"Drop zone: left click places it, right click cancels", L"Landezone: Linksklick setzt sie, Rechtsklick bricht ab");
    else
        p = F(TR(L"%s: every left click places one, right click: done", L"%s: Jeder Linksklick setzt einen Punkt, Rechtsklick: fertig"), k_pt[kind][g_de]);
    StartPick(PK_ADD, kind, 0, p);
}

static void MovePt(int id, int b)
{
    (void)b;
    if (Pt(id))
        StartPick(PK_MOVE, Pt(id)->kind, id, F(TR(L"Move %s: left click places it, right click cancels", L"%s verschieben: Linksklick setzt, Rechtsklick bricht ab"), Name(Pt(id)->name)));
}

static void Look(int id, int b)
{
    const WmPoint *p = Pt(id);
    float w[3];
    (void)b;
    if (p) {
        w[0] = p->x;
        w[2] = p->z;
        if (!World_Ground(p->x, p->z, &w[1]))
            w[1] = p->y;
        if (!World_LookAt(w))
            Toast(1, TR(L"The camera cannot go there now.", L"Die Kamera kann da gerade nicht hin."));
    }
    s_selPt = id;
    StartPick(PK_LOOK, 0, id, TR(L"Click a symbol to open it, right click: back to the editor", L"Klick auf ein Symbol öffnet es, Rechtsklick: zurück zum Editor"));
}

static void DelPt(int id, int b)
{
    WmPoint *p = Pt(id);
    int i, n;
    (void)b;
    if (!p)
        return;
    Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(p->name)), 0);
    n = ClearRefs(RT_POINT, id, 0);
    i = (int)(p - s_m.pts);
    memmove(p, p + 1, (s_m.npts - i - 1) * sizeof(*p));
    memset(&s_m.pts[--s_m.npts], 0, sizeof(*p));
    Deleted(n);
}

static void SetPtKind(int kind, int id)
{
    WmPoint *p = Pt(id);
    int n = 0;
    if (!p || kind == p->kind)
        return;
    if (kind != WP_ZONE && s_g.mapOk && World_OnWater(p->x, p->z)) {
        Toast(1, TR(L"That does not work on water. Move the point first.", L"Das geht nicht auf dem Wasser. Verschieb den Punkt zuerst."));
        return;
    }
    Step(TR(L"Kind of the point", L"Art des Punkts"), Cur()->pg * 20000 + 2);
    if (p->kind == WP_ZONE)
        n = ClearRefs(RT_POINT, id, 1);
    p->kind = kind;
    if (n)
        Toast(1, TR(L"This was a zone. Some events need a new one: look at \"Check\".", L"Das war eine Zone. Manche Ereignisse brauchen eine neue: Schau unter „Prüfen“."));
}

static void SetRadius(int v, int id)
{
    WmPoint *p = Pt(id);
    if (!p)
        return;
    Step(TR(L"Size of the area", L"Größe des Bereichs"), Cur()->pg * 20000 + 3);
    p->r = (float)v;
}

static int PtCount(int kind)
{
    int i, n = 0;
    for (i = 0; i < s_m.npts; i++)
        n += s_m.pts[i].kind == kind;
    return n;
}

static UiRow *MapRow(int id)
{
    if (!s_g.mapOk)
        return Button(id, TR(L"Load map", L"Karte laden"), TR(L"Load", L"Laden"), LoadMap, 0, 0,
               TR(L"Loads the empty map of your mission, so that you can place points on it. Takes a moment.",
                  L"Lädt die leere Karte deiner Mission, damit du Punkte darauf setzen kannst. Das dauert einen Moment."), LoseRun());
    return Button(id, TR(L"Look at the map", L"Karte ansehen"), TR(L"Show", L"Zeigen"), Look, 0, 0,
                  TR(L"Hides the menu, so that you see the map with all your points. Move around as usual.",
                     L"Blendet das Menü aus, damit du die Karte mit allen Punkten siehst. Bewegen wie gewohnt."), NULL);
}

static void PgPoints(void)
{
    int i, k;
    if (!s_g.mapOk)
        Note(TR(L"You place points with the mouse on the map. Load the map first.", L"Punkte setzt du mit der Maus auf der Karte. Lade zuerst die Karte."));
    MapRow(1);
    Head(TR(L"Place new points", L"Neue Punkte setzen"), NULL);
    for (k = 0; k < WP_COUNT; k++) {
        UiRow *r = Button(10 + k, k_ptAdd[k][g_de], k <= WP_DROPZONE && PtOfKind(k, 0) ? TR(L"Move", L"Verschieben") : TR(L"Place", L"Setzen"), AddPts, k, 0,
                          k_ptDesc[k][g_de], NULL);
        if (!s_g.mapOk)
            Na(r, NeedMap());
        else if (s_m.npts >= WM_MAXPTS && !(k <= WP_DROPZONE && PtOfKind(k, 0)))
            Na(r, TR(L"64 points are the limit. Delete one first.", L"Mehr als 64 Punkte gehen nicht. Lösch zuerst einen."));
    }
    Head(TR(L"Your points", L"Deine Punkte"), F(TR(L"%d of %d", L"%d von %d"), s_m.npts, WM_MAXPTS));
    for (i = 0; i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        UiRow *r = Link(100 + p->id, Name(p->name), p->kind == WP_ZONE || p->kind == WP_SPAWN ? F(L"%s, %d m", k_pt[p->kind][g_de], (int)(p->r + 0.5f)) : k_pt[p->kind][g_de],
                        P_PT, p->id, 0, 0, TR(L"Click: change. Small x: delete.", L"Klick: ändern. Kleines x: löschen."));
        Deletable(r, DelPt, p->id, 0);
    }
}

static void PgPoint(void)
{
    static int vals[WP_COUNT], rad;
    int n = 0, k;
    WmPoint *p = Pt(Cur()->id);
    UiRow *r;
    Text(1, TR(L"Name", L"Name"), p->name, sizeof(p->name), TR(L"You see this name on the map and in the lists.", L"Diesen Namen siehst du auf der Karte und in den Listen."));
    for (k = 0; k < WP_COUNT; k++)
        if (k > WP_DROPZONE || !PtOfKind(k, p->id))
            vals[n++] = k;
    Val(UR_CHOICE, 2, TR(L"Kind", L"Art"), &p->kind, vals, n, k_pt[p->kind][g_de], k_ptDesc[p->kind][g_de]);
    SetFn(SetPtKind, p->id);
    if (p->kind == WP_ZONE || p->kind == WP_SPAWN) {
        rad = (int)(p->r + 0.5f);
        Val(UR_SLIDER, 3, TR(L"Size (radius)", L"Größe (Radius)"), &rad, k_rad, N(k_rad), F(L"%d m", rad),
            p->kind == WP_ZONE ? TR(L"How big the zone is. You see it as a circle on the map.", L"Wie groß die Zone ist. Auf der Karte siehst du sie als Kreis.")
                               : TR(L"The units appear spread over this area.", L"In diesem Bereich verteilen sich die Einheiten beim Auftauchen."));
        SetFn(SetRadius, p->id);
    }
    r = Button(4, TR(L"Move", L"Verschieben"), TR(L"Choose place", L"Stelle wählen"), MovePt, p->id, 0, TR(L"Click the new place on the map.", L"Klick die neue Stelle auf der Karte an."), NULL);
    if (!s_g.mapOk)
        Na(r, NeedMap());
    r = Button(5, TR(L"Show on the map", L"Auf der Karte zeigen"), TR(L"Show", L"Zeigen"), Look, p->id, 0, TR(L"The camera moves there.", L"Die Kamera springt dorthin."), NULL);
    if (!s_g.mapOk)
        Na(r, NeedMap());
    Button(6, TR(L"Delete", L"Löschen"), TR(L"Delete", L"Löschen"), DelPt, p->id, 0,
           TR(L"Groups and events that use this point are listed under \"Check\".", L"Gruppen und Ereignisse, die diesen Punkt brauchen, stehen danach unter „Prüfen“."), NULL)->flags |= URF_DANGER;
}

/* groups */
static void DelGr(int id, int b)
{
    WmGroup *g = Gr(id);
    int i, n;
    (void)b;
    if (!g)
        return;
    Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(g->name)), 0);
    n = ClearRefs(RT_GROUP, id, 0);
    i = (int)(g - s_m.groups);
    memmove(g, g + 1, (s_m.ngroups - i - 1) * sizeof(*g));
    memset(&s_m.groups[--s_m.ngroups], 0, sizeof(*g));
    Deleted(n);
}

static const wchar_t *GroupsFull(void)
{
    return s_m.ngroups >= WM_MAXGROUPS ? TR(L"48 groups are the limit. Delete one first.", L"Mehr als 48 Gruppen gehen nicht. Lösch zuerst eine.") : NULL;
}

static void GroupName(WmGroup *g)
{
    static Txt2 k_n[WS_COUNT] = { { L"My units", L"Meine Einheiten" }, { L"Allies", L"Freunde" }, { L"Enemies", L"Gegner" } };
    int i, n;
    for (n = 1; n < 100; n++) {
        ToU(F(L"%s %d", k_n[g->side][g_de], n), g->name, sizeof(g->name));
        for (i = 0; i < s_m.ngroups && (&s_m.groups[i] == g || strcmp(s_m.groups[i].name, g->name)); i++)
            ;
        if (i == s_m.ngroups)
            return;
    }
}

static WmGroup *NewGroup(int side)
{
    WmGroup *g;
    int i, k;
    const WmPoint *p;
    if (s_m.ngroups >= WM_MAXGROUPS)
        return NULL;
    g = &s_m.groups[s_m.ngroups];
    memset(g, 0, sizeof(*g));
    g->id = NewGrId();
    g->side = side;
    g->order = side == WS_ENEMY ? WO_HUNT : side == WS_ALLY ? WO_FOLLOW : WO_HOLD;
    g->behave = side == WS_ENEMY ? WB_AGGRESSIVE : WB_NORMAL;
    g->atStart = 1;
    if (side != WS_PLAYER)
        for (i = 0; i < s_m.npts && !g->spawn; i++) {
            for (k = 0; k < s_m.ngroups && s_m.groups[k].spawn != s_m.pts[i].id; k++)
                ;
            if (s_m.pts[i].kind == WP_SPAWN && k == s_m.ngroups)
                g->spawn = s_m.pts[i].id;
        }
    p = PtOfKind(side == WS_ENEMY ? WP_SPAWN : WP_START, 0);
    if (!g->spawn && p)
        g->spawn = p->id;
    s_m.ngroups++;
    GroupName(g);
    return g;
}

static void AddGr(int side, int b)
{
    WmGroup *g;
    (void)b;
    if (s_m.ngroups >= WM_MAXGROUPS)
        return;
    Step(TR(L"New group", L"Neue Gruppe"), 0);
    g = NewGroup(side);
    Go(P_GRP, g->id, 0, 0);
}

static void DupGr(int id, int b)
{
    const WmGroup *o = Gr(id);
    WmGroup *g;
    (void)b;
    if (!o || s_m.ngroups >= WM_MAXGROUPS)
        return;
    Step(TR(L"Group copied", L"Gruppe verdoppelt"), 0);
    g = &s_m.groups[s_m.ngroups];
    *g = *o;
    g->id = 0;
    g->id = NewGrId();
    s_m.ngroups++;
    GroupName(g);
    Pop();
    Go(P_GRP, g->id, 0, 0);
    Toast(0, TR(L"This is the copy.", L"Das hier ist die Kopie."));
}

static void SetSide(int side, int id)
{
    WmGroup *g = Gr(id);
    int i, n = 0;
    if (!g || side == g->side)
        return;
    Step(TR(L"Side of the group", L"Seite der Gruppe"), Cur()->pg * 20000 + 2);
    g->side = side;
    if (side == WS_PLAYER) {
        g->order = WO_HOLD;
        g->behave = WB_NORMAL;
        g->target = 0;
    } else if (side == WS_ENEMY && g->order == WO_FOLLOW)
        g->order = WO_HUNT;
    for (i = 0; i < g->nunits; i++) {
        const WmUnitType *t = Wm_UnitType(g->units[i].type);
        if (t && !UnitFits(t, side) && (t = Similar(t, s_m.team)) != NULL) {
            lstrcpynA(g->units[i].type, t->key, sizeof(g->units[i].type));
            n++;
        }
    }
    if (n)
        Toast(0, TR(L"The units were swapped for similar ones of your side.", L"Die Einheiten wurden gegen ähnliche deiner Seite getauscht."));
}

static void SetOrder(int order, int id)
{
    WmGroup *g = Gr(id);
    if (!g || order == g->order)
        return;
    Step(TR(L"Order of the group", L"Auftrag der Gruppe"), Cur()->pg * 20000 + 5);
    g->order = order;
    if (order == WO_HUNT || order == WO_FOLLOW)
        g->target = 0;
}

static void DelUnit(int id, int slot)
{
    WmGroup *g = Gr(id);
    if (!g || slot < 0 || slot >= g->nunits)
        return;
    Step(F(TR(L"%s removed", L"%s entfernt"), UnitName(g->units[slot].type)), 0);
    memmove(&g->units[slot], &g->units[slot + 1], (g->nunits - slot - 1) * sizeof(g->units[0]));
    memset(&g->units[--g->nunits], 0, sizeof(g->units[0]));
    if (Cur()->pg == P_UNIT)
        Pop();
}

static void TakeUnit(int idx, int b)   /* chosen on P_UNITADD */
{
    int n = 0, slot = Cur()->sub, i;
    const WmUnitType *all = Wm_UnitTypes(&n);
    WmGroup *g = Gr(Cur()->id);
    (void)b;
    if (!g || !all || idx < 0 || idx >= n || (slot < 0 && g->nunits >= WM_MAXUNITS))
        return;
    for (i = 0; i < g->nunits && i != slot && strcmp(g->units[i].type, all[idx].key); i++)
        ;
    if (slot < 0 && i < g->nunits) {
        Pop();
        Go(P_UNIT, g->id, i, 0);
        return;
    }
    Step(F(TR(L"Unit %s", L"Einheit %s"), all[idx].name[g_de]), 0);
    if (slot < 0) {
        slot = g->nunits++;
        memset(&g->units[slot], 0, sizeof(g->units[slot]));
        g->units[slot].count = 4;
    }
    lstrcpynA(g->units[slot].type, all[idx].key, sizeof(g->units[slot].type));
    Pop();
    if (Cur()->pg != P_UNIT)
        Go(P_UNIT, g->id, slot, 0);
}

static void UnitList(int id, int slot)
{
    const WmGroup *g = Gr(id);
    const WmUnitType *t = g && slot >= 0 && slot < g->nunits ? Wm_UnitType(g->units[slot].type) : NULL;
    if (!g)
        return;
    s_fNation = t ? t->team : g->side == WS_ENEMY ? (g->nunits && (t = Wm_UnitType(g->units[0].type)) != NULL ? t->team : EnemyTeam()) : s_m.team;
    s_fKind = 0;
    Go(P_UNITADD, id, slot, 0);
}

static void NewSpawnTrig(int id, int b)
{
    WmTrigger *t;
    (void)b;
    if (!Gr(id) || s_m.ntrig >= WM_MAXTRIG)
        return;
    Step(TR(L"New event", L"Neues Ereignis"), 0);
    t = &s_m.trig[s_m.ntrig];
    memset(t, 0, sizeof(*t));
    t->id = NewTrId();
    s_m.ntrig++;
    ToU(F(TR(L"Event %d", L"Ereignis %d"), t->id), t->name, sizeof(t->name));
    t->cond = WC_START;
    t->n = 60;
    t->nact = 1;
    t->act[0].kind = WT_SPAWN;
    t->act[0].ref = id;
    Go(P_TRIG, t->id, 0, 0);
}

static const wchar_t *TrigsFull(void)
{
    return s_m.ntrig >= WM_MAXTRIG ? TR(L"48 events are the limit. Delete one first.", L"Mehr als 48 Ereignisse gehen nicht. Lösch zuerst eins.") : NULL;
}

static void PgGroups(void)
{
    static Txt2 k_add[WS_COUNT] = { { L"New units for you", L"Neue Einheiten für dich" }, { L"New allies", L"Neue Freunde" }, { L"New enemies", L"Neue Gegner" } };
    static Txt2 k_d[WS_COUNT] = { { L"Units you have from the beginning and command yourself.", L"Einheiten, die du von Anfang an hast und selbst steuerst." },
        { L"A group that fights on your side on its own.", L"Eine Gruppe, die von selbst auf deiner Seite kämpft." },
        { L"A group that fights against you.", L"Eine Gruppe, die gegen dich kämpft." } };
    static const int k_o[WS_COUNT] = { WS_ENEMY, WS_ALLY, WS_PLAYER };
    int i;
    for (i = 0; i < WS_COUNT; i++) {
        UiRow *r = Button(10 + k_o[i], k_add[k_o[i]][g_de], TR(L"Add", L"Hinzufügen"), AddGr, k_o[i], 0, k_d[k_o[i]][g_de], NULL);
        if (GroupsFull())
            Na(r, GroupsFull());
    }
    Head(TR(L"Your groups", L"Deine Gruppen"), F(TR(L"%d of %d", L"%d von %d"), s_m.ngroups, WM_MAXGROUPS));
    for (i = 0; i < s_m.ngroups; i++) {
        const WmGroup *g = &s_m.groups[i];
        int n = GroupSize(g);
        UiRow *r = Link(100 + g->id, Name(g->name), n ? F(n == 1 ? TR(L"%s, %d unit", L"%s, %d Einheit") : TR(L"%s, %d units", L"%s, %d Einheiten"), k_side[g->side][g_de], n)
                                                       : F(TR(L"%s, empty", L"%s, leer"), k_side[g->side][g_de]),
                        P_GRP, g->id, 0, 0, NULL);
        Put(r->desc, 200, F(L"%.130s. %s", UnitsText(g), OrderText(g)));
        Deletable(r, DelGr, g->id, 0);
    }
}

static void PgGroup(void)
{
    static const int k_sides[WS_COUNT] = { WS_PLAYER, WS_ALLY, WS_ENEMY };
    static const int k_0123[WB_COUNT] = { WB_NORMAL, WB_AGGRESSIVE, WB_DEFENSIVE, WB_FLANK };
    WmGroup *g = Gr(Cur()->id);
    const WmTrigger *t;
    UiRow *r;
    int i, plain;
    Text(1, TR(L"Name", L"Name"), g->name, sizeof(g->name), TR(L"So you find the group again in events.", L"Damit du die Gruppe in den Ereignissen wiederfindest."));
    Val(UR_CHOICE, 2, TR(L"Side", L"Seite"), &g->side, k_sides, WS_COUNT, k_side[g->side][g_de],
        TR(L"Your own units you command yourself, allies and enemies act on their own.", L"Deine Einheiten steuerst du selbst, Freunde und Gegner handeln allein."));
    SetFn(SetSide, g->id);
    Head(TR(L"Units", L"Einheiten"), F(TR(L"%d of %d kinds", L"%d von %d Arten"), g->nunits, WM_MAXUNITS));
    for (i = 0; i < g->nunits; i++) {
        const WmUnitType *u = Wm_UnitType(g->units[i].type);
        r = Link(20 + i, UnitName(g->units[i].type), F(L"%d x", g->units[i].count), P_UNIT, g->id, i, 0,
                 u && !UnitFits(u, g->side) ? TR(L"This unit does not fit your side.", L"Diese Einheit passt nicht zu deiner Seite.")
                                            : TR(L"Click: change the number. Small x: remove.", L"Klick: Anzahl ändern. Kleines x: entfernen."));
        Deletable(r, DelUnit, g->id, i);
    }
    r = Link(30, TR(L"Add units", L"Einheiten hinzufügen"), L"", P_UNITADD, g->id, -1, 0, TR(L"Choose a unit from the list.", L"Wähle eine Einheit aus der Liste."));
    s_b->kind = BK_FN;
    s_b->fn = UnitList;
    s_b->a = g->id;
    s_b->b = -1;
    if (g->nunits >= WM_MAXUNITS)
        Na(r, TR(L"A group can have 6 different kinds. Make a second group for more.", L"Eine Gruppe kann 6 verschiedene Arten haben. Für mehr nimm eine zweite Gruppe."));
    Head(TR(L"Where and when", L"Wo und wann"), NULL);
    Link(4, TR(L"Appears at", L"Taucht auf bei"), g->spawn ? PtTxt(g->spawn) : TR(L"the start", L"Start"), P_REF, g->id, 0, RF_SPAWN, TR(L"The point where the group appears.", L"Der Punkt, an dem die Gruppe auftaucht."));
    Toggle(7, TR(L"There from the beginning", L"Von Anfang an da"), &g->atStart,
           TR(L"Off: the group only comes when an event calls it.", L"Aus: Die Gruppe kommt erst, wenn ein Ereignis sie ruft."));
    if (!g->atStart) {
        t = SpawnTrig(g->id);
        if (t)
            Link(8, TR(L"When does it come?", L"Wann kommt sie?"), CondText(t, &plain), P_TRIG, t->id, 0, 0, FullSentence(t));
        else {
            r = Button(8, TR(L"When does it come?", L"Wann kommt sie?"), TR(L"Set up", L"Festlegen"), NewSpawnTrig, g->id, 0,
                       TR(L"Makes an event that calls the group. You can change it afterwards.", L"Legt ein Ereignis an, das die Gruppe ruft. Du kannst es danach ändern."), NULL);
            if (TrigsFull())
                Na(r, TrigsFull());
        }
    }
    Val(UR_CHOICE, 9, TR(L"Arrival", L"Ankunft"), &g->arrive, k_012, WA_COUNT, k_arrive[g->arrive][g_de],
        TR(L"By parachute: a plane drops the units. That takes some seconds.", L"Mit dem Fallschirm: Ein Flugzeug wirft die Einheiten ab. Das dauert ein paar Sekunden."));
    if (g->side != WS_PLAYER) {
        Head(TR(L"What the group does", L"Was die Gruppe tut"), NULL);
        Val(UR_CHOICE, 5, TR(L"Order", L"Auftrag"), &g->order, k_orders, g->side == WS_ENEMY ? 4 : 5, OrderName(g->order, g->side), OrderDesc(g->order, g->side));
        SetFn(SetOrder, g->id);
        if (g->order == WO_HOLD || g->order == WO_ATTACK || g->order == WO_PATROL)
            Link(6, TR(L"Target", L"Ziel"), g->target ? PtTxt(g->target) : g->order == WO_HOLD ? TR(L"where it appears", L"wo sie auftaucht") : MISSING,
                 P_REF, g->id, 0, RF_TARGET, TR(L"The point the order is about.", L"Der Punkt, um den es im Auftrag geht."));
        Val(UR_CHOICE, 10, TR(L"Behavior in a fight", L"Verhalten im Kampf"), &g->behave, k_0123, WB_COUNT, k_behave[g->behave][g_de], k_behaveDesc[g->behave][g_de]);
    }
    Head(TR(L"More", L"Mehr"), NULL);
    r = Button(11, TR(L"Copy the group", L"Gruppe verdoppeln"), TR(L"Copy", L"Verdoppeln"), DupGr, g->id, 0, TR(L"Makes a second group with the same settings.", L"Legt eine zweite Gruppe mit denselben Einstellungen an."), NULL);
    if (GroupsFull())
        Na(r, GroupsFull());
    Button(12, TR(L"Delete the group", L"Gruppe löschen"), TR(L"Delete", L"Löschen"), DelGr, g->id, 0,
           TR(L"Events that use this group are listed under \"Check\".", L"Ereignisse, die diese Gruppe brauchen, stehen danach unter „Prüfen“."), NULL)->flags |= URF_DANGER;
}

static void PgUnit(void)
{
    WmGroup *g = Gr(Cur()->id);
    WmUnit *u = &g->units[Cur()->sub];
    const WmUnitType *t = Wm_UnitType(u->type);
    UiRow *r;
    Val(UR_SLIDER, 1, UnitName(u->type), &u->count, k_cnt, N(k_cnt), F(L"%d x", u->count),
        t && t->cost > 0 ? F(TR(L"How many of them. One costs %d points in the game.", L"Wie viele davon. Eine kostet im Spiel %d Punkte."), t->cost)
                         : TR(L"How many of them.", L"Wie viele davon."));
    r = Link(2, TR(L"Take another unit", L"Andere Einheit nehmen"), L"", P_UNITADD, g->id, Cur()->sub, 0, TR(L"The number stays.", L"Die Anzahl bleibt."));
    s_b->kind = BK_FN;
    s_b->fn = UnitList;
    s_b->a = g->id;
    s_b->b = Cur()->sub;
    (void)r;
    Button(3, TR(L"Remove from the group", L"Aus der Gruppe entfernen"), TR(L"Remove", L"Entfernen"), DelUnit, g->id, Cur()->sub, NULL, NULL)->flags |= URF_DANGER;
}

static void PgUnitAdd(void)
{
    static const int k_kinds[6] = { 0, WK_INFANTRY, WK_VEHICLES, WK_TANKS, WK_AIR, WK_ARTILLERY };
    static int nations[3];
    const WmGroup *g = Gr(Cur()->id);
    const char *now = Cur()->sub >= 0 ? g->units[Cur()->sub].type : "";
    int n = 0, i, k, nn = 0, head;
    const WmUnitType *all = Wm_UnitTypes(&n);
    const wchar_t *kindName = TR(L"all", L"alle");
    for (i = 1; i <= 3; i++)
        if (g->side == WS_ENEMY || Block(i) == Block(s_m.team))
            nations[nn++] = i;
    for (i = 0; i < nn && nations[i] != s_fNation; i++)
        ;
    if (i == nn)
        s_fNation = nations[0];
    if (nn > 1)
        Val(UR_CHOICE, 1, TR(L"Nation", L"Land"), &s_fNation, nations, nn, k_team[s_fNation][g_de],
            g->side == WS_ENEMY ? TR(L"Enemies may be mixed from all nations.", L"Gegner darfst du aus allen Ländern mischen.")
                                : TR(L"Only nations that fit your side.", L"Nur Länder, die zu deiner Seite passen."));
    for (k = 0; k < 5; k++)
        if (s_fKind == k_kind[k].bit)
            kindName = k_kind[k].t[g_de];
    Val(UR_CHOICE, 2, TR(L"Show", L"Anzeigen"), &s_fKind, k_kinds, 6, kindName, TR(L"Shows only this kind of unit.", L"Zeigt nur diese Art von Einheiten."));
    for (k = 0; k < 5; k++)
        for (i = head = 0; all && i < n; i++) {
            UiRow *r;
            if (all[i].kind != k_kind[k].bit || all[i].team != s_fNation || (s_fKind && s_fKind != all[i].kind))
                continue;
            if (!head++)
                Head(k_kind[k].t[g_de], NULL);
            r = Button(100 + i, all[i].name[g_de], strcmp(all[i].key, now) ? CHOOSE : CHOSEN, TakeUnit, i, 0,
                       all[i].cost > 0 ? F(TR(L"Costs %d points in the game.", L"Kostet im Spiel %d Punkte."), all[i].cost) : NULL, NULL);
            if (!strcmp(all[i].key, now))
                r->flags |= URF_ON;
        }
}

/* choice of a point, group or event for something */
static void TakeRef(int id, int b)
{
    int type, opt, *v = RefVar(Cur(), &type, &opt);
    (void)b;
    if (v && *v != id) {
        Step(TR(L"Choice", L"Auswahl"), 0);
        *v = id;
    }
    Pop();
}

static int RefKind(const Nav *n)
{
    int type, opt;
    RefVar(n, &type, &opt);
    return type == RT_ZONE ? WP_ZONE : n->what == RF_SPAWN ? WP_SPAWN : WP_WAY;
}

static void NewRefPt(int a, int b)
{
    (void)a, (void)b;
    s_pk.ref = *Cur();
    StartPick(PK_REF, RefKind(Cur()), 0, F(TR(L"%s: left click places it, right click cancels", L"%s: Linksklick setzt ihn, Rechtsklick bricht ab"), TR(L"New point", L"Neuer Punkt")));
}

static void RefRow(int id, const wchar_t *label, int on, const wchar_t *desc)
{
    UiRow *r = Button(100 + id, label, on ? CHOSEN : CHOOSE, TakeRef, id, 0, desc, NULL);
    if (on)
        r->flags |= URF_ON;
}

static void PgRef(void)
{
    const Nav *c = Cur();
    int type, opt, *v = RefVar(c, &type, &opt), i, n = 0;
    UiRow *r;
    if (opt) {
        r = Button(1, c->what == RF_SPAWN ? TR(L"At the start", L"Am Start") : c->what == RF_HOLD ? TR(L"None: only survive", L"Keine: nur überleben") : c->what == RF_TARGET ? TR(L"Where it appears", L"Wo sie auftaucht") :
                   c->what == RF_ACT2 ? TR(L"Where it is", L"Wo sie gerade ist") : TR(L"No mark on the map", L"Keine Markierung auf der Karte"), *v ? CHOOSE : CHOSEN, TakeRef, 0, 0, NULL, NULL);
        if (!*v)
            r->flags |= URF_ON;
    }
    if (type == RT_POINT || type == RT_ZONE) {
        r = Button(2, type == RT_ZONE ? TR(L"Place a new zone", L"Neue Zone setzen") : TR(L"Place a new point", L"Neuen Punkt setzen"), TR(L"Place", L"Setzen"), NewRefPt, 0, 0,
                   TR(L"Click the place on the map. The point is taken at once.", L"Klick die Stelle auf der Karte an. Der Punkt wird gleich genommen."), NULL);
        if (!s_g.mapOk)
            Na(r, NeedMap());
        else if (s_m.npts >= WM_MAXPTS)
            Na(r, TR(L"64 points are the limit. Delete one first.", L"Mehr als 64 Punkte gehen nicht. Lösch zuerst einen."));
        Head(type == RT_ZONE ? TR(L"Your zones", L"Deine Zonen") : TR(L"Your points", L"Deine Punkte"), NULL);
        for (i = 0; i < s_m.npts; i++) {
            const WmPoint *p = &s_m.pts[i];
            if (type == RT_ZONE && p->kind != WP_ZONE)
                continue;
            RefRow(p->id, type == RT_ZONE ? Name(p->name) : F(L"%s (%s)", Name(p->name), k_pt[p->kind][g_de]), *v == p->id, NULL);
            n++;
        }
        if (!n)
            Note(type == RT_ZONE ? TR(L"There is no zone yet.", L"Es gibt noch keine Zone.") : TR(L"There is no point yet.", L"Es gibt noch keinen Punkt."));
    } else if (type == RT_GROUP) {
        if (c->what == RF_COND && Tr(c->id)->cond == WC_GROUP_DEAD && s_allOk == 1)
            RefRow(REF_ALL, TR(L"All enemies", L"Alle Gegner"), *v == REF_ALL, k_condAll[1][g_de]);
        for (i = 0; i < s_m.ngroups; i++, n++)
            RefRow(s_m.groups[i].id, F(L"%s (%s)", Name(s_m.groups[i].name), k_side[s_m.groups[i].side][g_de]), *v == s_m.groups[i].id, UnitsText(&s_m.groups[i]));
        if (!n)
            Note(TR(L"There is no group yet. Make one under \"Groups\" first.", L"Es gibt noch keine Gruppe. Leg zuerst unter „Gruppen“ eine an."));
    } else {
        for (i = 0; i < s_m.ntrig; i++) {
            const WmTrigger *t = &s_m.trig[i];
            if (t->id == c->id && type == RT_TRIG)
                continue;
            if (type == RT_OBJ && ActOf(t, WT_OBJECTIVE_ADD) < 0)
                continue;
            RefRow(t->id, type == RT_OBJ ? GoalTxt(t->id) : Name(t->name), *v == t->id, FullSentence(t));
            n++;
        }
        if (!n)
            Note(type == RT_OBJ ? TR(L"There is no goal yet. First make an event with \"New goal\".", L"Es gibt noch kein Ziel. Leg zuerst ein Ereignis mit „Neues Ziel“ an.")
                                : TR(L"There is no other event yet.", L"Es gibt noch kein anderes Ereignis."));
    }
}

static WmTrigger *NewTrig(int cond, int ref, int n)
{
    WmTrigger *t;
    if (s_m.ntrig >= WM_MAXTRIG)
        return NULL;
    t = &s_m.trig[s_m.ntrig];
    memset(t, 0, sizeof(*t));
    t->id = NewTrId();
    s_m.ntrig++;
    ToU(F(TR(L"Event %d", L"Ereignis %d"), t->id), t->name, sizeof(t->name));
    t->cond = cond;
    t->ref = ref;
    t->n = n;
    return t;
}

static WmAction *NewAct(WmTrigger *t, int kind, int ref, int n, const wchar_t *text)
{
    WmAction *a;
    if (!t || t->nact >= WM_MAXACT)
        return NULL;
    a = &t->act[t->nact++];
    memset(a, 0, sizeof(*a));
    a->kind = kind;
    a->ref = ref;
    a->n = n;
    if (text)
        ToU(text, a->text, sizeof(a->text));
    return a;
}

static void DelTr(int id, int b)
{
    WmTrigger *t = Tr(id);
    int i, n;
    (void)b;
    if (!t)
        return;
    Step(F(TR(L"%s deleted", L"%s gelöscht"), Name(t->name)), 0);
    n = ClearRefs(RT_TRIG, id, 0);
    t = Tr(id);
    i = (int)(t - s_m.trig);
    memmove(t, t + 1, (s_m.ntrig - i - 1) * sizeof(*t));
    memset(&s_m.trig[--s_m.ntrig], 0, sizeof(*t));
    Deleted(n);
}

static void AddTr(int a, int b)
{
    WmTrigger *t;
    (void)a, (void)b;
    if (s_m.ntrig >= WM_MAXTRIG)
        return;
    Step(TR(L"New event", L"Neues Ereignis"), 0);
    t = NewTrig(WC_START, 0, 60);
    Go(P_TRIG, t->id, 0, 0);
}

static void DupTr(int id, int b)
{
    const WmTrigger *o = Tr(id);
    WmTrigger *t;
    (void)b;
    if (!o || s_m.ntrig >= WM_MAXTRIG)
        return;
    Step(TR(L"Event copied", L"Ereignis verdoppelt"), 0);
    t = &s_m.trig[s_m.ntrig];
    *t = *o;
    t->id = 0;
    t->id = NewTrId();
    s_m.ntrig++;
    ToU(F(TR(L"Event %d", L"Ereignis %d"), t->id), t->name, sizeof(t->name));
    Pop();
    Go(P_TRIG, t->id, 0, 0);
    Toast(0, TR(L"This is the copy.", L"Das hier ist die Kopie."));
}

static int FirstRef(int type, int kind, int trig)
{
    int i;
    for (i = 0; type == RT_ZONE && i < s_m.npts; i++)
        if (s_m.pts[i].kind == WP_ZONE)
            return s_m.pts[i].id;
    for (i = 0; type == RT_GROUP && i < s_m.ngroups; i++) {
        const WmGroup *g = &s_m.groups[i];
        if (kind == WT_SPAWN ? !g->atStart && !SpawnTrig(g->id) : kind == WT_ORDER ? g->side != WS_PLAYER : g->side == WS_ENEMY)
            return g->id;
    }
    for (i = 0; (type == RT_TRIG || type == RT_OBJ) && i < s_m.ntrig; i++)
        if (s_m.trig[i].id != trig && (type == RT_TRIG || ActOf(&s_m.trig[i], WT_OBJECTIVE_ADD) >= 0))
            return s_m.trig[i].id;
    return 0;
}

static void SetCond(int cond, int all)
{
    WmTrigger *t = Tr(Cur()->id);
    if (t && (t->cond != cond || (all != 0) != (t->ref == REF_ALL))) {
        Step(TR(L"Condition", L"Bedingung"), 0);
        t->cond = cond;
        t->n = k_cond[cond].n;
        t->ref = all ? REF_ALL : FirstRef(k_cond[cond].ref, -1, t->id);
        if (cond == WC_GROUP_IN)
            t->n = FirstRef(RT_ZONE, -1, 0);
    }
    Pop();
}

static void DelAct(int id, int k)
{
    WmTrigger *t = Tr(id);
    int n;
    if (!t || k < 0 || k >= t->nact)
        return;
    Step(TR(L"Action removed", L"Aktion entfernt"), 0);
    memmove(&t->act[k], &t->act[k + 1], (t->nact - k - 1) * sizeof(t->act[0]));
    memset(&t->act[--t->nact], 0, sizeof(t->act[0]));
    n = ClearGoals(id);
    if (Cur()->pg == P_ACT)
        Pop();
    if (n)
        Deleted(n);
}

static void SetAct(int kind, int b)   /* chosen on P_ACTK */
{
    WmTrigger *t = Tr(Cur()->id);
    int k = Cur()->sub, id = Cur()->id;
    char text[sizeof(t->act[0].text)];
    WmAction *a;
    (void)b;
    if (!t || (k < 0 && t->nact >= WM_MAXACT))
        return;
    if (k < 0 || t->act[k].kind != kind) {
        Step(TR(L"Action", L"Aktion"), 0);
        text[0] = 0;
        if (k < 0)
            k = t->nact++;
        else
            memcpy(text, t->act[k].text, sizeof(text));
        a = &t->act[k];
        memset(a, 0, sizeof(*a));
        a->kind = kind;
        if (kind == WT_MESSAGE || kind == WT_OBJECTIVE_ADD)
            memcpy(a->text, text, sizeof(text));
        a->n = k_act[kind].n;
        if (kind != WT_OBJECTIVE_ADD)
            a->ref = FirstRef(k_act[kind].ref, kind, id);
        if (kind == WT_ORDER && Gr(a->ref) && Gr(a->ref)->side == WS_ALLY)
            a->n = WO_FOLLOW;
        else if (kind == WT_ORDER)
            a->n = WO_HUNT;
        ClearGoals(id);
    }
    Pop();
    if (Cur()->pg == P_TRIG && kind != WT_WIN && kind != WT_LOSE)
        Go(P_ACT, id, k, 0);
}

static void PgTrigs(void)
{
    UiRow *r;
    int i;
    Note(TR(L"An event says what happens when: \"When the tanks are destroyed, then you win.\"", L"Ein Ereignis sagt, wann was passiert: „Wenn die Panzer zerstört sind, dann hast du gewonnen.“"));
    r = Button(1, TR(L"New event", L"Neues Ereignis"), TR(L"Add", L"Hinzufügen"), AddTr, 0, 0, TR(L"You choose the condition and what happens.", L"Du wählst die Bedingung und was dann passiert."), NULL);
    if (TrigsFull())
        Na(r, TrigsFull());
    r = Link(2, TR(L"Ready-made events", L"Fertige Vorlagen"), NULL, P_TEMPL, 0, 0, 0, TR(L"Victory, defeat, attack and reinforcements with one click.", L"Sieg, Niederlage, Angriff und Verstärkung mit einem Klick."));
    if (TrigsFull())
        Na(r, TrigsFull());
    Head(TR(L"Your events", L"Deine Ereignisse"), F(TR(L"%d of %d", L"%d von %d"), s_m.ntrig, WM_MAXTRIG));
    for (i = 0; i < s_m.ntrig; i++) {
        const WmTrigger *t = &s_m.trig[i];
        wchar_t a[72], b[64];
        Sentence(t, a, 72, b, 64);
        r = Link(100 + t->id, a, b, P_TRIG, t->id, 0, 0, F(L"%s: %s", Name(t->name), FullSentence(t)));
        Deletable(r, DelTr, t->id, 0);
    }
}

static void PgTrig(void)
{
    WmTrigger *t = Tr(Cur()->id);
    int i, plain, ref = k_cond[t->cond].ref;
    UiRow *r;
    Note(FullSentence(t));
    Head(TR(L"When", L"Wenn"), NULL);
    Link(1, t->ref == REF_ALL ? k_condAll[0][g_de] : k_cond[t->cond].name[g_de], TR(L"change", L"ändern"), P_CONDK, t->id, 0, 0, t->ref == REF_ALL ? k_condAll[1][g_de] : k_cond[t->cond].desc[g_de]);
    if (ref == RT_GROUP)
        Link(2, TR(L"Which group", L"Welche Gruppe"), t->ref == REF_ALL ? TR(L"all enemies", L"alle Gegner") : Gr(t->ref) ? Name(Gr(t->ref)->name) : MISSING, P_REF, t->id, 0, RF_COND, NULL);
    else if (ref == RT_ZONE)
        Link(2, TR(L"Which zone", L"Welche Zone"), PtTxt(t->ref), P_REF, t->id, 0, RF_COND, NULL);
    else if (ref == RT_TRIG)
        Link(2, TR(L"After which event", L"Nach welchem Ereignis"), Tr(t->ref) ? Name(Tr(t->ref)->name) : MISSING, P_REF, t->id, 0, RF_COND, Tr(t->ref) ? FullSentence(Tr(t->ref)) : NULL);
    if (t->cond == WC_GROUP_IN)
        Link(3, TR(L"Which zone", L"Welche Zone"), PtTxt(t->n), P_REF, t->id, 0, RF_CONDZ, NULL);
    else if (t->cond == WC_GROUP_BELOW)
        Val(UR_SLIDER, 3, TR(L"How much is left", L"Wie viel übrig ist"), &t->n, k_pct, N(k_pct), F(L"%d %%", t->n), TR(L"Share of the units the group had when it came.", L"Anteil der Einheiten, die die Gruppe beim Auftauchen hatte."));
    else if (t->cond == WC_WAVE_DONE)
        Val(UR_SLIDER, 3, TR(L"Which wave", L"Welche Welle"), &t->n, k_wave, N(k_wave), F(L"%d", t->n), NULL);
    else if (t->cond != WC_GROUP_DEAD && t->cond != WC_PLAYER_IN)
        Val(UR_SLIDER, 3, t->cond == WC_START && !t->repeat ? TR(L"After", L"Nach") : t->cond == WC_START ? TR(L"Every", L"Alle") : t->cond == WC_TRIGGER ? TR(L"How long after it", L"Wie lange danach") : TR(L"For how long", L"Wie lange"),
            &t->n, k_secs, N(k_secs), SecsShort(t->n), NULL);
    Toggle(4, TR(L"Again and again", L"Immer wieder"), &t->repeat, TR(L"Off: it happens only once. On: every time the condition is true again.", L"Aus: Es passiert nur einmal. An: jedes Mal, wenn die Bedingung wieder stimmt."));
    Head(TR(L"Then", L"Dann"), F(TR(L"%d of %d", L"%d von %d"), t->nact, WM_MAXACT));
    CondText(t, &plain);
    for (i = 0; i < t->nact; i++) {
        r = Link(10 + i, F(L"%s%s", i ? TR(L"and ", L"und ") : plain ? L"" : TR(L"then ", L"dann "), ActText(&t->act[i])), TR(L"change", L"ändern"), P_ACT, t->id, i, 0, ActText(&t->act[i]));
        Deletable(r, DelAct, t->id, i);
    }
    r = Link(20, t->nact ? TR(L"Something else happens", L"Noch etwas passiert") : TR(L"What happens?", L"Was passiert?"), TR(L"choose", L"wählen"), P_ACTK, t->id, -1, 0, TR(L"Up to 4 things can happen at once.", L"Bis zu 4 Dinge können zusammen passieren."));
    if (t->nact >= WM_MAXACT)
        Na(r, TR(L"4 things are the limit. Make a second event with the same condition for more.", L"Mehr als 4 Dinge gehen nicht. Für mehr nimm ein zweites Ereignis mit derselben Bedingung."));
    Head(TR(L"More", L"Mehr"), NULL);
    Text(30, TR(L"Name", L"Name"), t->name, sizeof(t->name), TR(L"Other events can refer to this name.", L"Unter diesem Namen finden andere Ereignisse diesen hier."));
    r = Button(31, TR(L"Copy the event", L"Ereignis verdoppeln"), TR(L"Copy", L"Verdoppeln"), DupTr, t->id, 0, NULL, NULL);
    if (TrigsFull())
        Na(r, TrigsFull());
    Button(32, TR(L"Delete the event", L"Ereignis löschen"), TR(L"Delete", L"Löschen"), DelTr, t->id, 0, NULL, NULL)->flags |= URF_DANGER;
}

static void PgCondKind(void)
{
    const WmTrigger *t = Tr(Cur()->id);
    int i, all = t->cond == WC_GROUP_DEAD && t->ref == REF_ALL;
    UiRow *r;
    for (i = 0; i < WC_COUNT; i++) {
        int on = t->cond == i && !all;
        if (!k_cond[i].name[0])
            continue;
        r = Button(100 + i, k_cond[i].name[g_de], on ? CHOSEN : CHOOSE, SetCond, i, 0, k_cond[i].desc[g_de], NULL);
        r->flags |= on ? URF_ON : 0;
        if (i == WC_GROUP_DEAD && s_allOk == 1) {
            r = Button(99, k_condAll[0][g_de], all ? CHOSEN : CHOOSE, SetCond, i, 1, k_condAll[1][g_de], NULL);
            r->flags |= all ? URF_ON : 0;
        }
    }
}

static void PgActKind(void)
{
    const WmTrigger *t = Tr(Cur()->id);
    int i, now = Cur()->sub >= 0 ? t->act[Cur()->sub].kind : -1;
    for (i = 0; i < WT_COUNT; i++) {
        UiRow *r;
        if (!k_act[i].name[0])
            continue;
        r = Button(100 + i, k_act[i].name[g_de], i == now ? CHOSEN : CHOOSE, SetAct, i, 0, k_act[i].desc[g_de], NULL);
        r->flags |= i == now ? URF_ON : 0;
    }
}

static void SetOrderAct(int order, int id)
{
    WmTrigger *t = Tr(id);
    int k = Cur()->sub;
    if (!t || Cur()->pg != P_ACT || k < 0 || k >= t->nact || t->act[k].n == order)
        return;
    Step(TR(L"Order", L"Befehl"), Cur()->pg * 20000 + 3);
    t->act[k].n = order;
    if (order == WO_HUNT || order == WO_FOLLOW)
        t->act[k].ref2 = 0;
}

static void PgAct(void)
{
    WmTrigger *t = Tr(Cur()->id);
    int k = Cur()->sub, side;
    WmAction *a = &t->act[k];
    Link(1, k_act[a->kind].name[g_de], TR(L"change", L"ändern"), P_ACTK, t->id, k, 0, k_act[a->kind].desc[g_de]);
    switch (k_act[a->kind].ref) {
    case RT_GROUP:
        Link(2, TR(L"Which group", L"Welche Gruppe"), Gr(a->ref) ? Name(Gr(a->ref)->name) : MISSING, P_REF, t->id, k, RF_ACT, Gr(a->ref) ? UnitsText(Gr(a->ref)) : NULL);
        break;
    case RT_POINT:
        Link(2, TR(L"Where", L"Wo"), PtTxt(a->ref), P_REF, t->id, k, RF_ACT, NULL);
        break;
    case RT_ZONE:
        Link(2, TR(L"Mark on the map", L"Markierung auf der Karte"), a->ref ? PtTxt(a->ref) : TR(L"none", L"keine"), P_REF, t->id, k, RF_ACT, TR(L"This zone is marked as the goal.", L"Diese Zone wird als Ziel markiert."));
        break;
    case RT_OBJ:
        Link(2, TR(L"Which goal", L"Welches Ziel"), GoalTxt(a->ref), P_REF, t->id, k, RF_ACT, NULL);
        break;
    }
    switch (a->kind) {
    case WT_ORDER:
        side = Gr(a->ref) ? Gr(a->ref)->side : WS_ENEMY;
        Val(UR_CHOICE, 3, TR(L"Order", L"Befehl"), &a->n, k_orders, side == WS_ENEMY ? 4 : 5, OrderName(a->n, side), OrderDesc(a->n, side));
        SetFn(SetOrderAct, t->id);
        if (a->n == WO_HOLD || a->n == WO_ATTACK || a->n == WO_PATROL)
            Link(4, TR(L"Target", L"Ziel"), a->ref2 ? PtTxt(a->ref2) : a->n == WO_HOLD ? TR(L"where it is", L"wo sie gerade ist") : MISSING, P_REF, t->id, k, RF_ACT2, NULL);
        break;
    case WT_MESSAGE:
    case WT_OBJECTIVE_ADD:
        Lines(50, TR(L"Text", L"Text"), a->text, sizeof(a->text), a->kind == WT_MESSAGE ? TR(L"The player reads this text.", L"Diesen Text liest der Spieler.") : TR(L"For example: Hold the bridge", L"Zum Beispiel: Halte die Brücke"));
        break;
    case WT_POINTS:
        Val(UR_SLIDER, 3, TR(L"How many", L"Wie viele"), &a->n, k_giveAp, N(k_giveAp), F(L"%d", a->n), NULL);
        break;
    case WT_TA_POINTS:
        Val(UR_SLIDER, 3, TR(L"How many", L"Wie viele"), &a->n, k_giveTa, N(k_giveTa), F(L"%d", a->n), NULL);
        break;
    case WT_STRIKE:
        Val(UR_CHOICE, 3, TR(L"What", L"Was"), &a->n, k_012, 3, k_strike[Clamp(a->n, 0, 2)][g_de], k_act[WT_STRIKE].desc[g_de]);
        break;
    case WT_TIMER:
        Val(UR_SLIDER, 3, TR(L"How long", L"Wie lange"), &a->n, k_secs + 1, N(k_secs) - 1, SecsShort(a->n), k_act[WT_TIMER].desc[g_de]);
        break;
    }
    Button(5, TR(L"Remove", L"Entfernen"), TR(L"Remove", L"Entfernen"), DelAct, t->id, k, NULL, NULL)->flags |= URF_DANGER;
}

/* ready-made events */
enum { TP_ATTACK, TP_WINALL, TP_WINZONE, TP_LOSEZONE, TP_LOSEALL, TP_REINF, TP_COUNT };

static const WmUnitType *TypeFor(int team, int kind, int cost)
{
    WmUnitType t;
    memset(&t, 0, sizeof(t));
    t.kind = kind;
    t.cost = cost;
    return Similar(&t, team);
}

static void GiveUnits(WmGroup *g, int team)
{
    static const struct { int kind, cost, count; } k_u[2] = { { WK_TANKS, 800, 4 }, { WK_VEHICLES, 600, 2 } };
    int i;
    for (i = 0; i < 2 && g->nunits < WM_MAXUNITS; i++) {
        const WmUnitType *t = TypeFor(team, k_u[i].kind, k_u[i].cost);
        if (!t)
            continue;
        lstrcpynA(g->units[g->nunits].type, t->key, sizeof(g->units[0].type));
        g->units[g->nunits++].count = k_u[i].count;
    }
}

static int GroupUsed(int id)
{
    int i, k;
    for (i = 0; i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++)
            if (k_act[s_m.trig[i].act[k].kind].ref == RT_GROUP && s_m.trig[i].act[k].ref == id)
                return 1;
    return 0;
}

static void Template(int which, int b)
{
    WmTrigger *t = NULL;
    WmGroup *g = NULL;
    Nav ref;
    int i, zone = FirstRef(RT_ZONE, 0, 0);
    const wchar_t *ask = NULL;
    (void)b;
    if (s_m.ntrig >= WM_MAXTRIG)
        return;
    memset(&ref, 0, sizeof(ref));
    ref.pg = P_REF;
    for (i = 0; which == TP_ATTACK && i < s_m.ngroups && !g; i++)
        if (s_m.groups[i].side == WS_ENEMY && s_m.groups[i].nunits && !GroupUsed(s_m.groups[i].id))
            g = &s_m.groups[i];
    if (which == TP_ATTACK && !g && s_m.ngroups >= WM_MAXGROUPS) {
        Toast(1, GroupsFull());
        return;
    }
    Step(TR(L"Ready-made event", L"Fertige Vorlage"), 0);
    switch (which) {
    case TP_ATTACK:
        if (!g) {
            g = NewGroup(WS_ENEMY);
            g->atStart = 0;
            for (i = 1, b = 0; i < 100 && !b; i++) {
                int k;
                ToU(i == 1 ? TR(L"Attackers", L"Angreifer") : F(TR(L"Attackers %d", L"Angreifer %d"), i), g->name, sizeof(g->name));
                for (k = 0, b = 1; k < s_m.ngroups; k++)
                    b &= &s_m.groups[k] == g || strcmp(s_m.groups[k].name, g->name);
            }
            GiveUnits(g, EnemyTeam());
        }
        t = NewTrig(WC_START, 0, 60);
        NewAct(t, g->atStart ? WT_ORDER : WT_SPAWN, g->id, g->atStart ? WO_HUNT : 0, NULL);
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"The enemy attacks!", L"Der Gegner greift an!"));
        if (!g->spawn) {
            ref.id = g->id;
            ref.what = RF_SPAWN;
            ask = TR(L"Where does the enemy appear? Left click places the point", L"Wo taucht der Gegner auf? Linksklick setzt den Punkt");
        }
        break;
    case TP_WINALL:
        t = NewTrig(WC_GROUP_DEAD, s_allOk == 1 ? REF_ALL : OnlyEnemy(), 0);
        NewAct(t, WT_WIN, 0, 0, NULL);
        break;
    case TP_WINZONE:
        t = NewTrig(WC_PLAYER_HOLDS, zone, 120);
        NewAct(t, WT_WIN, 0, 0, NULL);
        break;
    case TP_LOSEZONE:
        t = NewTrig(WC_ENEMY_IN, zone, 15);
        NewAct(t, WT_LOSE, 0, 0, NULL);
        break;
    case TP_LOSEALL:
        t = NewTrig(WC_PLAYER_DEAD, 0, 15);
        NewAct(t, WT_LOSE, 0, 0, NULL);
        break;
    default:
        t = NewTrig(WC_START, 0, 180);
        NewAct(t, WT_POINTS, 0, 1500, NULL);
        NewAct(t, WT_MESSAGE, 0, 0, TR(L"You get new reinforcement points.", L"Du bekommst neue Verstärkungspunkte."));
        break;
    }
    if (k_cond[t->cond].ref == RT_ZONE && !t->ref) {
        ref.id = t->id;
        ref.what = RF_COND;
        ask = TR(L"Where is the zone? Left click places it", L"Wo ist die Zone? Linksklick setzt sie");
    }
    Pop();
    Go(P_TRIG, t->id, 0, 0);
    if (!ask)
        return;
    if (s_g.mapOk && s_m.npts < WM_MAXPTS) {
        s_pk.ref = ref;
        StartPick(PK_REF, RefKind(&ref), 0, ask);
    } else
        Toast(1, which == TP_ATTACK ? TR(L"The enemy still needs a spawn point. Load the map to place it.", L"Dem Gegner fehlt noch ein Auftauchpunkt. Lade die Karte, um ihn zu setzen.")
                                    : TR(L"The zone is still missing. Load the map to place it.", L"Die Zone fehlt noch. Lade die Karte, um sie zu setzen."));
}

static void PgTempl(void)
{
    static Txt2 k_t[TP_COUNT] = {
        { L"Enemies attack after 60 seconds", L"Gegner greifen nach 60 Sekunden an" },
        { L"Victory when all enemies are destroyed", L"Sieg, wenn alle Gegner zerstört sind" },
        { L"Victory when you hold a zone", L"Sieg, wenn du eine Zone hältst" },
        { L"Defeat when a zone is lost", L"Niederlage, wenn eine Zone verloren geht" },
        { L"Defeat when you have no units left", L"Niederlage, wenn du keine Einheiten mehr hast" },
        { L"Reinforcements after some time", L"Verstärkung nach einiger Zeit" } };
    static Txt2 k_d[TP_COUNT] = {
        { L"Takes an enemy group that has no event yet, or makes a new one with tanks.", L"Nimmt eine Gegner-Gruppe ohne Ereignis oder legt eine neue mit Panzern an." },
        { L"The classic: destroy everything and win.", L"Der Klassiker: alles zerstören und gewinnen." },
        { L"You have to keep the zone for 2 minutes.", L"Du musst die Zone 2 Minuten lang halten." },
        { L"The enemy must be alone in the zone for 15 seconds.", L"Der Gegner muss 15 Sekunden allein in der Zone sein." },
        { L"After 15 seconds without a unit the mission is lost.", L"Nach 15 Sekunden ohne Einheit ist die Mission verloren." },
        { L"After 3 minutes you get 1500 reinforcement points and a message.", L"Nach 3 Minuten bekommst du 1500 Verstärkungspunkte und eine Nachricht." } };
    int i;
    Note(TR(L"One click makes the event. Afterwards you can change everything in it.", L"Ein Klick legt das Ereignis an. Danach kannst du alles darin ändern."));
    for (i = 0; i < TP_COUNT; i++) {
        UiRow *r = Button(1 + i, k_t[i][g_de], CHOOSE, Template, i, 0, k_d[i][g_de], NULL);
        if (TrigsFull())
            Na(r, TrigsFull());
        else if (i == TP_WINALL && s_allOk != 1 && !OnlyEnemy())
            Na(r, TR(L"This needs exactly one enemy group. Put all enemies into one group.", L"Dafür darf es nur eine Gegner-Gruppe geben. Nimm alle Gegner in eine Gruppe."));
    }
}

/* general */
static void SetTeam(int team, int b)
{
    int old = s_m.team, i, k, n = 0;
    (void)b;
    if (team == old || team < 1 || team > 3)
        return;
    Step(TR(L"Your side", L"Deine Seite"), Cur()->pg * 20000 + 2);
    s_m.team = team;
    if (Block(old) == Block(team))
        return;
    for (i = 0; i < s_m.ngroups; i++)
        for (k = 0; k < s_m.groups[i].nunits; k++) {
            WmUnit *u = &s_m.groups[i].units[k];
            const WmUnitType *t = Wm_UnitType(u->type);
            int want = s_m.groups[i].side == WS_ENEMY ? EnemyTeam() : team;
            if (!t || Block(t->team) == Block(want) || (t = Similar(t, want)) == NULL)
                continue;
            lstrcpynA(u->type, t->key, sizeof(u->type));
            n++;
        }
    if (n)
        Toast(0, TR(L"The units of all groups were swapped for similar ones.", L"Die Einheiten aller Gruppen wurden gegen ähnliche getauscht."));
}

static void SetKinds(int on, int bit)
{
    int v = on ? s_m.kinds | bit : s_m.kinds & ~bit;
    if (v == s_m.kinds)
        return;
    Step(TR(L"Kinds of enemies", L"Arten der Gegner"), 0);
    s_m.kinds = v;
}

static void PgGeneral(void)
{
    static const int k_01[2] = { WM_STORY, WM_SURVIVAL };
    static int on[5];
    int i = Map_Find(s_m.map);
    const MapInfo *mi = i >= 0 ? Map_Get(i) : NULL;
    UiRow *r;
    Text(1, TR(L"Name of the mission", L"Name der Mission"), s_m.name, sizeof(s_m.name), NULL);
    Text(3, TR(L"Made by", L"Gemacht von"), s_m.author, sizeof(s_m.author), TR(L"Your name, if you want to share the mission.", L"Dein Name, falls du die Mission weitergeben willst."));
    Lines(50, TR(L"Description", L"Beschreibung"), s_m.text, sizeof(s_m.text), TR(L"What is it about? The player reads this before starting.", L"Worum geht es? Das liest der Spieler vor dem Start."));
    r = Add(UR_INFO, 4, TR(L"Map", L"Karte"));
    Put(r->value, 64, mi ? mi->name[g_de] : W8(s_m.map));
    Desc(r, TR(L"The map belongs to the mission. For another map start a new mission.", L"Die Karte gehört fest zur Mission. Für eine andere Karte fang eine neue Mission an."));
    Val(UR_CHOICE, 5, TR(L"Mode", L"Modus"), &s_m.mode, k_01, 2, k_mode[s_m.mode][g_de],
        s_m.mode == WM_STORY ? TR(L"Mission: your events say what happens.", L"Mission: Deine Ereignisse bestimmen, was passiert.")
                             : TR(L"Survival: wave after wave comes. Your events work as well.", L"Überleben: Es kommt Welle um Welle. Deine Ereignisse wirken zusätzlich."));
    Head(TR(L"You", L"Du"), NULL);
    Val(UR_CHOICE, 2, TR(L"Your side", L"Deine Seite"), &s_m.team, k_123, 3, k_team[s_m.team][g_de], TR(L"You fight on this side.", L"Auf dieser Seite kämpfst du."));
    SetFn(SetTeam, 0);
    Val(UR_CHOICE, 6, TR(L"Difficulty", L"Schwierigkeit"), &s_m.difficulty, k_012, 3, k_diff[s_m.difficulty][g_de], NULL);
    Val(UR_SLIDER, 7, TR(L"Reinforcement points at the start", L"Verstärkungspunkte am Anfang"), &s_m.ap, k_ap, N(k_ap), F(L"%d", s_m.ap), TR(L"You buy units with them. 0: you cannot order any.", L"Damit kaufst du Einheiten. 0: Du kannst keine bestellen."));
    Val(UR_SLIDER, 8, TR(L"New points per minute", L"Neue Punkte pro Minute"), &s_m.apPerMin, k_apMin, N(k_apMin), F(L"%d", s_m.apPerMin), NULL);
    Val(UR_SLIDER, 9, TR(L"Tactical aid points at the start", L"Hilfspunkte am Anfang"), &s_m.ta, k_ta, N(k_ta), F(L"%d", s_m.ta), TR(L"For artillery and air strikes.", L"Für Artillerie und Luftangriffe."));
    Toggle(10, TR(L"All units to choose from", L"Alle Einheiten zur Auswahl"), &s_m.allUnits, TR(L"On: every unit of your side can be ordered.", L"An: Du kannst jede Einheit deiner Seite bestellen."));
    Toggle(11, TR(L"All tactical aid to choose from", L"Alle Hilfswaffen zur Auswahl"), &s_m.allTa, TR(L"On: every strike can be called if you have the points.", L"An: Du kannst jede Hilfswaffe rufen, wenn die Punkte reichen."));
    if (s_m.mode != WM_SURVIVAL)
        return;
    Head(TR(L"Waves", L"Wellen"), NULL);
    Val(UR_CHOICE, 12, TR(L"Number of waves", L"Anzahl der Wellen"), &s_m.waves, k_waves, N(k_waves), s_m.waves ? F(L"%d", s_m.waves) : TR(L"endless", L"endlos"),
        TR(L"When the last wave is done, you have won.", L"Wenn die letzte Welle geschafft ist, hast du gewonnen."));
    Val(UR_SLIDER, 13, TR(L"Strength of the first wave", L"Stärke der ersten Welle"), &s_m.strength, k_12345, 5, F(TR(L"%d of 5", L"%d von 5"), s_m.strength), NULL);
    Val(UR_SLIDER, 14, TR(L"Every wave is stronger by", L"Jede Welle wird stärker um"), &s_m.growth, k_grow, N(k_grow), F(L"%d %%", s_m.growth), NULL);
    Val(UR_SLIDER, 15, TR(L"Pause between the waves", L"Pause zwischen den Wellen"), &s_m.pause, k_pause, N(k_pause), SecsShort(s_m.pause), NULL);
    for (i = 0; i < 5; i++) {
        on[i] = (s_m.kinds & k_kind[i].bit) != 0;
        Toggle(20 + i, F(TR(L"Enemies: %s", L"Gegner: %s"), k_kind[i].t[g_de]), &on[i], NULL);
        SetFn(SetKinds, k_kind[i].bit);
    }
    Link(16, TR(L"Zone you must not lose", L"Zone, die du nicht verlieren darfst"), s_m.holdZone ? PtTxt(s_m.holdZone) : TR(L"none", L"keine"), P_REF, 0, 0, RF_HOLD,
         TR(L"If the enemy takes it, you have lost.", L"Wenn der Gegner sie einnimmt, hast du verloren."));
}

/* check */
typedef struct Prob { int tip; Nav nav; wchar_t text[72]; } Prob;
#define MAXPROB 80
static Prob s_prob[MAXPROB];
static int s_nProb, s_nErr, s_nTip, s_probRev = -1, s_probDe;
static int s_wmRev = -1, s_wmDe, s_wmOk;
static wchar_t s_wmWhy[200];

static void Bad(int tip, int pg, int id, int sub, const wchar_t *fmt, ...)
{
    Prob *p;
    va_list ap;
    wchar_t t[512];
    s_nErr += !tip;
    s_nTip += tip;
    if (s_nProb >= MAXPROB)
        return;
    p = &s_prob[s_nProb++];
    va_start(ap, fmt);
    _vsnwprintf(t, 511, fmt, ap);
    t[511] = 0;
    va_end(ap);
    Put(p->text, 72, t);
    p->tip = tip;
    memset(&p->nav, 0, sizeof(p->nav));
    p->nav.pg = pg;
    p->nav.id = id;
    p->nav.sub = sub;
}

static const wchar_t *Sh(const wchar_t *s)
{
    wchar_t t[28];
    Put(t, 25, s);
    return F(L"%s", t);
}

/* 1 = the chain of "after another event" leads back to itself */
static int Loops(const WmTrigger *t)
{
    int i;
    const WmTrigger *x = t;
    for (i = 0; i <= s_m.ntrig && x && x->cond == WC_TRIGGER; i++) {
        x = Tr(x->ref);
        if (x == t)
            return 1;
    }
    return 0;
}

static void CheckTrig(const WmTrigger *t, int *win, int *lose)
{
    wchar_t nm[32];
    int k, ref = k_cond[t->cond].ref;
    lstrcpynW(nm, Sh(Name(t->name)), 32);
    if (ref == RT_GROUP && t->ref != REF_ALL && !Gr(t->ref))
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: which group is it about?", L"%s: Um welche Gruppe geht es?"), nm);
    if (ref == RT_ZONE && !Pt(t->ref))
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: which zone is it about?", L"%s: Um welche Zone geht es?"), nm);
    else if (ref == RT_ZONE && Pt(t->ref)->kind != WP_ZONE)
        Bad(1, P_TRIG, t->id, 0, TR(L"%s: %s is not a zone", L"%s: %s ist keine Zone"), nm, Sh(PtTxt(t->ref)));
    if (t->cond == WC_GROUP_IN && !Pt(t->n))
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: which zone is it about?", L"%s: Um welche Zone geht es?"), nm);
    if (ref == RT_TRIG && !Tr(t->ref))
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: after which event?", L"%s: Nach welchem Ereignis?"), nm);
    if (Loops(t))
        Bad(0, P_TRIG, t->id, 0, TR(L"%s waits for itself and never happens", L"%s wartet auf sich selbst und passiert nie"), nm);
    if (t->cond == WC_GROUP_DEAD || t->cond == WC_GROUP_BELOW || t->cond == WC_GROUP_IN) {
        const WmGroup *g = Gr(t->ref);
        if (g && !g->atStart && !SpawnTrig(g->id))
            Bad(1, P_GRP, g->id, 0, TR(L"%s waits for a group that never comes", L"%s wartet auf eine Gruppe, die nie kommt"), nm);
    }
    if (t->cond == WC_GROUP_DEAD || t->cond == WC_GROUP_BELOW || t->cond == WC_GROUP_IN)
        for (k = 0; k < t->nact; k++)
            if (t->act[k].kind == WT_SPAWN && t->act[k].ref == t->ref && Gr(t->ref) && !Gr(t->ref)->atStart)
                Bad(0, P_TRIG, t->id, 0, TR(L"%s waits for the group it brings itself and never happens", L"%s wartet auf die Gruppe, die es selbst ruft, und passiert nie"), nm);
    if (t->cond == WC_GROUP_DEAD && t->ref == REF_ALL) {
        for (k = 0; k < s_m.ngroups && s_m.groups[k].side != WS_ENEMY; k++)
            ;
        if (k == s_m.ngroups)
            Bad(1, P_GRPS, 0, 0, TR(L"%s: there are no enemies", L"%s: Es gibt keine Gegner"), nm);
    }
    if (t->cond == WC_WAVE_DONE && s_m.mode != WM_SURVIVAL)
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: waves only exist in the mode Survival", L"%s: Wellen gibt es nur im Modus Überleben"), nm);
    if (t->cond == WC_WAVE_DONE && s_m.mode == WM_SURVIVAL && s_m.waves && t->n > s_m.waves)
        Bad(1, P_TRIG, t->id, 0, TR(L"%s: there are only %d waves", L"%s: Es gibt nur %d Wellen"), nm, s_m.waves);
    if (!t->nact)
        Bad(0, P_TRIG, t->id, 0, TR(L"%s: nothing happens", L"%s: Es passiert nichts"), nm);
    for (k = 0; k < t->nact; k++) {
        const WmAction *a = &t->act[k];
        const WmGroup *g = Gr(a->ref);
        ref = k_act[a->kind].ref;
        if (a->kind == WT_WIN)
            *win = 1;
        if (a->kind == WT_LOSE)
            *lose = 1;
        if (ref == RT_GROUP && !g)
            Bad(0, P_ACT, t->id, k, a->kind == WT_SPAWN ? TR(L"%s: which group comes?", L"%s: Welche Gruppe kommt?") : TR(L"%s: which group gets the order?", L"%s: Welche Gruppe bekommt den Befehl?"), nm);
        if (ref == RT_POINT && !Pt(a->ref))
            Bad(0, P_ACT, t->id, k, TR(L"%s: where does it happen?", L"%s: Wo passiert es?"), nm);
        if (ref == RT_ZONE && a->ref && Pt(a->ref) && Pt(a->ref)->kind != WP_ZONE)
            Bad(1, P_ACT, t->id, k, TR(L"%s: %s is not a zone", L"%s: %s ist keine Zone"), nm, Sh(PtTxt(a->ref)));
        if (ref == RT_OBJ && (!Tr(a->ref) || ActOf(Tr(a->ref), WT_OBJECTIVE_ADD) < 0))
            Bad(0, P_ACT, t->id, k, TR(L"%s: which goal is meant?", L"%s: Welches Ziel ist gemeint?"), nm);
        if ((a->kind == WT_MESSAGE || a->kind == WT_OBJECTIVE_ADD) && !a->text[0])
            Bad(0, P_ACT, t->id, k, TR(L"%s: the text is missing", L"%s: Der Text fehlt"), nm);
        if (a->kind == WT_ORDER && (a->n == WO_ATTACK || a->n == WO_PATROL) && !Pt(a->ref2))
            Bad(0, P_ACT, t->id, k, TR(L"%s: the target of the order is missing", L"%s: Dem Befehl fehlt das Ziel"), nm);
        if (a->kind == WT_ORDER && g && g->side == WS_PLAYER)
            Bad(1, P_ACT, t->id, k, TR(L"%s: you command your own units yourself", L"%s: Deine Einheiten steuerst du selbst"), nm);
        if (a->kind == WT_SPAWN && g && g->atStart)
            Bad(1, P_GRP, g->id, 0, TR(L"%s calls %s, but it is there already", L"%s ruft %s, die Gruppe ist aber schon da"), nm, Sh(Name(g->name)));
    }
}

static void RunCheck(void)
{
    int i, k, win = 0, lose = 0, own = 0, enemies = 0, total = 0, mi = Map_Find(s_m.map);
    float a[4];
    if (s_probRev == s_rev && s_probDe == g_de)
        return;
    s_probRev = s_rev;
    s_probDe = g_de;
    s_nProb = s_nErr = s_nTip = 0;
    if (mi < 0)
        Bad(0, P_GEN, 0, 0, TR(L"This game does not have the map", L"Diese Karte gibt es in deinem Spiel nicht"));
    if (!s_m.name[0])
        Bad(1, P_GEN, 0, 0, TR(L"The mission has no name", L"Die Mission hat keinen Namen"));
    if (!PtCount(WP_START))
        Bad(0, P_PTS, 0, 0, TR(L"The start is missing", L"Der Start fehlt"));
    for (i = 0; mi >= 0 && Map_Area(mi, a) && i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        if (p->x < a[0] || p->z < a[1] || p->x > a[2] || p->z > a[3])
            Bad(0, P_PT, p->id, 0, TR(L"%s is outside of the map", L"%s liegt außerhalb der Karte"), Sh(Name(p->name)));
    }
    for (i = 0; i < s_m.ngroups; i++) {
        const WmGroup *g = &s_m.groups[i];
        wchar_t nm[40];
        {   /* "Gruppe Panzer Nord" */
            const wchar_t *n = Sh(Name(g->name)), *w = TR(L"Group", L"Gruppe");
            lstrcpynW(nm, _wcsnicmp(n, w, lstrlenW(w)) ? F(L"%s %s", w, n) : n, 40);
        }
        for (k = 0; g->atStart && k < g->nunits; k++)
            total += g->units[k].count * (strstr(g->units[k].type, "_Squad_") ? 6 : 1);
        own += g->side == WS_PLAYER && g->nunits;
        enemies += g->side == WS_ENEMY;
        if (!g->nunits)
            Bad(0, P_GRP, g->id, 0, TR(L"%s has no units", L"%s hat keine Einheiten"), nm);
        if (!g->spawn && g->side == WS_ENEMY)
            Bad(1, P_GRP, g->id, 0, TR(L"%s appears right at your start", L"%s taucht direkt an deinem Start auf"), nm);
        if (g->side != WS_PLAYER && (g->order == WO_ATTACK || g->order == WO_PATROL) && !Pt(g->target))
            Bad(0, P_GRP, g->id, 0, TR(L"%s: the order has no target", L"%s: Dem Auftrag fehlt das Ziel"), nm);
        else if (g->side != WS_PLAYER && g->order == WO_PATROL && g->target == g->spawn)
            Bad(1, P_GRP, g->id, 0, TR(L"%s patrols on the spot", L"%s fährt auf der Stelle hin und her"), nm);
        if (!g->atStart && !SpawnTrig(g->id))
            Bad(1, P_GRP, g->id, 0, TR(L"%s never comes: no event calls it", L"%s kommt nie: Kein Ereignis ruft sie"), nm);
        for (k = 0; k < g->nunits; k++) {
            const WmUnitType *t = Wm_UnitType(g->units[k].type);
            if (t && !UnitFits(t, g->side)) {
                Bad(1, P_GRP, g->id, 0, TR(L"%s: some units do not fit your side", L"%s: Manche Einheiten passen nicht zu deiner Seite"), nm);
                break;
            }
        }
    }
    for (i = 0; i < s_m.ntrig; i++)
        CheckTrig(&s_m.trig[i], &win, &lose);
    if (s_m.mode == WM_SURVIVAL) {
        if (!s_m.kinds)
            Bad(0, P_GEN, 0, 0, TR(L"Choose at least one kind of enemies for the waves", L"Wähle mindestens eine Art von Gegnern für die Wellen"));
        if (s_m.holdZone && Pt(s_m.holdZone) && Pt(s_m.holdZone)->kind != WP_ZONE)
            Bad(0, P_GEN, 0, 0, TR(L"The zone you must not lose is not a zone", L"Die Zone, die du halten sollst, ist keine Zone"));
        if (!PtCount(WP_SPAWN))
            Bad(1, P_PTS, 0, 0, TR(L"No spawn points: the waves come from the edge of the map", L"Keine Auftauchpunkte: Die Wellen kommen vom Kartenrand"));
    } else {
        if (!win)
            Bad(1, P_TEMPL, 0, 0, TR(L"You cannot win: an event with \"Victory\" is missing", L"Du kannst nicht gewinnen: Ein Ereignis mit „Sieg“ fehlt"));
        if (!lose)
            Bad(1, P_TEMPL, 0, 0, TR(L"You cannot lose: there is no event with \"Defeat\"", L"Du kannst nicht verlieren: Kein Ereignis mit „Niederlage“"));
        if (!enemies)
            Bad(1, P_GRPS, 0, 0, TR(L"There are no enemies", L"Es gibt keine Gegner"));
    }
    if (!own && s_m.ap <= 0 && s_m.apPerMin <= 0)
        Bad(1, P_GEN, 0, 0, TR(L"You have neither units nor reinforcement points", L"Du hast weder Einheiten noch Verstärkungspunkte"));
    if (total > 200)
        Bad(0, P_GRPS, 0, 0, TR(L"Too many units at the start: %d men and vehicles, 200 at most", L"Zu viele Einheiten am Anfang: %d Mann und Fahrzeuge, höchstens 200"), total);
}

static void AskWm(void)
{
    if (!s_have || (s_wmRev == s_rev && s_wmDe == g_de))
        return;
    s_wmRev = s_rev;
    s_wmDe = g_de;
    s_wmWhy[0] = 0;
    s_wmOk = Wm_Check(&s_m, s_wmWhy, 200);
    s_wmWhy[199] = 0;
}

static const wchar_t *FirstProblem(void)
{
    int i;
    RunCheck();
    for (i = 0; i < s_nProb; i++)
        if (!s_prob[i].tip)
            return s_prob[i].text;
    return s_wmWhy[0] ? s_wmWhy : TR(L"The mission cannot be played yet. Look at \"Check\".", L"Die Mission lässt sich noch nicht spielen. Schau unter „Prüfen“.");
}

/* Does mission.c know "all enemies" (REF_ALL)? A tiny mission shows it */
static void AskAll(void)
{
    static WmMission m;
    wchar_t why[200];
    int n = 0;
    const WmUnitType *u = Wm_UnitTypes(&n);
    if (s_allOk >= 0 || !s_have || !u || n < 1 || Map_Find(s_m.map) < 0)
        return;
    Wm_Default(&m, s_m.map, WM_STORY);
    m.ngroups = m.ntrig = 1;
    m.groups[0].id = m.trig[0].id = 1;
    m.groups[0].side = WS_ENEMY;
    m.groups[0].nunits = m.groups[0].atStart = 1;
    lstrcpynA(m.groups[0].units[0].type, u[0].key, sizeof(m.groups[0].units[0].type));
    m.groups[0].units[0].count = 1;
    m.trig[0].nact = 1;
    m.trig[0].act[0].kind = WT_WIN;
    if (!Wm_Check(&m, why, 200))
        return;
    m.trig[0].cond = WC_GROUP_DEAD;
    m.trig[0].ref = REF_ALL;
    s_allOk = Wm_Check(&m, why, 200) != 0;
    Log("Editor: condition \"all enemies\": %s", s_allOk ? "yes" : "not supported by the mission runtime");
}

static int OnlyEnemy(void)
{
    int i, id = 0, n = 0;
    for (i = 0; i < s_m.ngroups; i++)
        if (s_m.groups[i].side == WS_ENEMY) {
            id = s_m.groups[i].id;
            n++;
        }
    return n == 1 ? id : 0;
}

static int WmExtra(void)
{
    return s_wmRev == s_rev && !s_wmOk && !s_nErr;
}

static void Jump(int i, int b)
{
    (void)b;
    if (i < 0 || i >= s_nProb)
        return;
    if (s_prob[i].nav.pg == P_ACT)
        Go(P_TRIG, s_prob[i].nav.id, 0, 0);
    Go(s_prob[i].nav.pg, s_prob[i].nav.id, s_prob[i].nav.sub, 0);
    FixNav();
}

static const wchar_t *CheckSummary(void)
{
    int e;
    RunCheck();
    e = s_nErr + WmExtra();
    if (!e && !s_nTip)
        return TR(L"all fine", L"alles gut");
    if (!e)
        return F(s_nTip == 1 ? TR(L"%d hint", L"%d Tipp") : TR(L"%d hints", L"%d Tipps"), s_nTip);
    if (!s_nTip)
        return F(e == 1 ? TR(L"%d mistake", L"%d Fehler") : TR(L"%d mistakes", L"%d Fehler"), e);
    return F(TR(L"mistakes: %d, hints: %d", L"Fehler: %d, Tipps: %d"), e, s_nTip);
}

static void PgCheck(void)
{
    int i, pass;
    RunCheck();
    if (!s_nErr && !s_nTip && !WmExtra()) {
        Note(TR(L"Everything is fine. Go back and press \"Test\" to try your mission.", L"Alles in Ordnung. Geh zurück und drück auf „Testen“, um deine Mission auszuprobieren."));
        return;
    }
    Note(TR(L"Click a line to get to the place. Mistakes must be fixed, hints are only advice.", L"Klick auf eine Zeile, dann kommst du zu der Stelle. Fehler musst du beheben, Tipps sind nur ein Rat."));
    if (WmExtra())
        Note(F(L"%s", s_wmWhy[0] ? s_wmWhy : TR(L"The mission cannot be played yet.", L"Die Mission lässt sich noch nicht spielen.")));
    for (pass = 0; pass < 2; pass++) {
        if (!(pass ? s_nTip : s_nErr))
            continue;
        Head(pass ? TR(L"Hints", L"Tipps") : TR(L"Mistakes", L"Fehler"), F(L"%d", pass ? s_nTip : s_nErr));
        for (i = 0; i < s_nProb; i++)
            if (s_prob[i].tip == pass) {
                Link(100 + i, s_prob[i].text, TR(L"go there", L"hingehen"), P_HOME, 0, 0, 0, s_prob[i].text);
                s_b->kind = BK_FN;
                s_b->fn = Jump;
                s_b->a = i;
            }
    }
}

/* files */
static void ReadFiles(void)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    int n;
    memset(s_files, 0, sizeof(s_files));
    n = Wm_List(s_files, MAXFILES);
    s_filesMore = n >= MAXFILES;
    s_nfiles = Clamp(n, 0, MAXFILES);
    if (!Wm_Dir(dir, MAX_PATH - 80))
        dir[0] = 0;
    for (n = 0; n < s_nfiles; n++) {
        s_files[n][63] = 0;
        _snwprintf(path, MAX_PATH - 1, L"%s\\%s.wfm", dir, s_files[n]);
        path[MAX_PATH - 1] = 0;
        s_example[n] = (BYTE)(dir[0] && GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES);
    }
}

static int FileThere(const wchar_t *name)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH + 80];
    int i, there = 0;
    if (Wm_Dir(dir, MAX_PATH)) {
        _snwprintf(path, N(path) - 1, L"%s\\%s.wfm", dir, name);
        path[N(path) - 1] = 0;
        there = GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
    }
    for (i = 0; i < s_nfiles; i++)
        if (!lstrcmpiW(s_files[i], name))
            there |= s_example[i] ? 2 : 1;
    return there & 2 ? 2 : there;
}

static const wchar_t *AutoName(void) { return TR(L"Autosave", L"Automatische Sicherung"); }
static int IsAutoName(const wchar_t *n) { return !lstrcmpiW(n, L"Autosave") || !lstrcmpiW(n, L"Automatische Sicherung"); }   /* written by TestRun */

static void FileName(const wchar_t *s, wchar_t *out)
{
    static const wchar_t *const k_dev[] = { L"CON", L"PRN", L"AUX", L"NUL", L"COM", L"LPT" };
    wchar_t t[64];
    int n = 0, i, l;
    for (; *s && n < 60; s++)
        if (*s >= 0x20 && *s != 0x7F && (*s < 0xD800 || *s > 0xDFFF) && !wcschr(L"\\/:*?\"<>|", *s) && (n || (*s != L' ' && *s != L'.')))
            t[n++] = *s;
    while (n > 0 && (t[n - 1] == L' ' || t[n - 1] == L'.'))
        n--;
    t[n] = 0;
    for (i = 0; i < N(k_dev); i++) {
        l = lstrlenW(k_dev[i]);
        if (_wcsnicmp(t, k_dev[i], l))
            continue;
        if (i >= 4 && t[l] >= L'0' && t[l] <= L'9')
            l++;
        else if (i >= 4)
            continue;
        if (!t[l] || t[l] == L'.' || t[l] == L' ') {
            memmove(t + 1, t, (n + 1) * sizeof(wchar_t));
            t[0] = L'_';
            break;
        }
    }
    lstrcpynW(out, t, 64);
}

static int WriteFileAs(const wchar_t *name)
{
    const wchar_t *err = NULL;
    int i;
    if (!Wm_Save(&s_m, name, &err)) {
        Toast(1, err ? err : TR(L"The mission could not be saved.", L"Die Mission konnte nicht gespeichert werden."));
        return 0;
    }
    if (name != s_file)
        lstrcpynW(s_file, name, 64);
    s_savedRev = s_rev;
    for (i = 0; i < s_undoN + s_redoN; i++) {
        Undo *u = i < s_undoN ? &s_undo[(s_undo0 + i) % NUNDO] : &s_redo[i - s_undoN];
        if (u->sess == s_sess) {
            lstrcpynW(u->file, s_file, 64);
            u->savedRev = s_rev;
        }
    }
    s_replace[0] = 0;
    DraftDone(1);
    Log("Editor: mission saved as %ls", s_file);
    Menu_Toast(4000, 0, TR(L"Saved as \"%s\".", L"Gespeichert als „%s“."), s_file);
    return 1;
}

static void SaveNow(int a, int b)
{
    wchar_t n[64], base[64];
    int i;
    (void)a, (void)b;
    if (s_file[0]) {
        WriteFileAs(s_file);
        return;
    }
    FileName(W8(s_m.name), n);
    if (!n[0])
        lstrcpyW(n, TR(L"My mission", L"Meine Mission"));
    ReadFiles();
    lstrcpynW(base, n, 56);
    for (i = 2; FileThere(n) == 2 && i < 100; i++)
        lstrcpynW(n, F(L"%s %d", base, i), 64);
    if (FileThere(n)) {
        lstrcpynW(s_replace, n, 64);
        Toast(1, F(TR(L"There is already a mission \"%s\". Replace it or take another name.", L"Es gibt schon eine Mission „%s“. Ersetze sie oder nimm einen anderen Namen."), n));
        return;
    }
    WriteFileAs(n);
}

static void SaveAs(const wchar_t *typed)
{
    wchar_t n[64];
    FileName(typed, n);
    if (!n[0] || IsAutoName(n)) {
        Toast(1, TR(L"Please take another name.", L"Bitte nimm einen anderen Namen."));
        return;
    }
    ReadFiles();
    if (FileThere(n) == 2) {
        Toast(1, TR(L"An example has this name. Please take another one.", L"So heißt schon ein Beispiel. Bitte nimm einen anderen Namen."));
        return;
    }
    if (FileThere(n) && lstrcmpiW(n, s_file)) {
        lstrcpynW(s_replace, n, 64);
        Toast(1, F(TR(L"There is already a mission \"%s\".", L"Es gibt schon eine Mission „%s“."), n));
        return;
    }
    WriteFileAs(n);
}

static void ReplaceOld(int a, int b)
{
    wchar_t n[64];
    (void)a, (void)b;
    lstrcpynW(n, s_replace, 64);
    if (n[0])
        WriteFileAs(n);
}

static void OpenPage(int a, int b)
{
    (void)a, (void)b;
    ReadFiles();
    Go(P_OPEN, 0, 0, 0);
}

static void OpenFile_(int i, int b)
{
    const wchar_t *err = NULL;
    static int s_ask = -1;
    static DWORD s_askTick;
    (void)b;
    if (i < 0 || i >= s_nfiles)
        return;
    if (Dirty() && !(s_ask == i && GetTickCount() - s_askTick < 5000)) {
        s_ask = i;
        s_askTick = GetTickCount();
        Toast(1, TR(L"Your mission is not saved yet. Click again to open this one anyway.", L"Deine Mission ist noch nicht gespeichert. Klick nochmal, um diese trotzdem zu öffnen."));
        return;
    }
    s_ask = -1;
    memset(&s_tmp, 0, sizeof(s_tmp));
    if (!Wm_Load(&s_tmp, s_files[i], &err)) {
        Toast(1, err ? err : TR(L"The file cannot be read.", L"Die Datei lässt sich nicht lesen."));
        return;
    }
    Step(TR(L"Mission opened", L"Mission geöffnet"), 0);
    s_m = s_tmp;
    s_have = 1;
    s_sess = ++s_sessMax;
    Repair();
    lstrcpynW(s_file, IsAutoName(s_files[i]) || s_example[i] ? L"" : s_files[i], 64);
    s_savedRev = s_file[0] || s_example[i] ? s_rev : 0;
    s_replace[0] = 0;
    Home();
    Log("Editor: mission %ls opened (%d points, %d groups, %d events)", s_files[i], s_m.npts, s_m.ngroups, s_m.ntrig);
    Menu_Toast(4000, 0, TR(L"Opened: %s", L"Geöffnet: %s"), s_files[i]);
}

static void DelFile(int i, int b)
{
    wchar_t n[64];
    (void)b;
    if (i < 0 || i >= s_nfiles)
        return;
    lstrcpynW(n, s_files[i], 64);
    if (!Wm_Delete(n)) {
        Toast(1, TR(L"The file could not be deleted.", L"Die Datei konnte nicht gelöscht werden."));
        return;
    }
    Log("Editor: mission %ls deleted", n);
    if (s_have && !lstrcmpiW(n, s_file)) {
        s_file[0] = 0;
        s_savedRev = 0;
    }
    ReadFiles();
    Menu_Toast(4000, 0, TR(L"Deleted: %s", L"Gelöscht: %s"), n);
}

static void NewMission(int map, int b)
{
    const MapInfo *mi = Map_Get(map);
    (void)b;
    if (!mi)
        return;
    Step(TR(L"New mission", L"Neue Mission"), 0);
    Wm_Default(&s_m, mi->folder, WM_STORY);
    s_have = 1;
    s_sess = ++s_sessMax;
    Repair();
    s_file[0] = s_replace[0] = 0;
    s_savedRev = s_rev;
    Home();
    Log("Editor: new mission on %s", mi->folder);
    Sense();
    if (!OnEditMap())
        LoadMap(0, 0);
}

static void PgNew(void)
{
    int i, n = Map_Count();
    Note(TR(L"Choose a map. It is loaded empty at once, then you can place points and groups.", L"Wähle eine Karte. Sie wird gleich leer geladen, dann kannst du Punkte und Gruppen setzen."));
    for (i = 0; i < n && i < UI_MAXROWS - 4; i++) {
        const MapInfo *mi = Map_Get(i);
        const wchar_t *arm = LoseRun() ? LoseRun() : LoseWork();
        UiRow *r;
        if (!mi || !mi->name[0] || !mi->name[1])
            continue;
        r = Button(100 + i, mi->name[g_de], CHOOSE, NewMission, i, 0,
                   mi->sizeX > 0 ? F(TR(L"%d x %d meters (%s)", L"%d x %d Meter (%s)"), (int)mi->sizeX, (int)mi->sizeZ, W8(mi->folder)) : W8(mi->folder), arm);
        if (!mi->startable)
            Na(r, TR(L"This map cannot be started.", L"Diese Karte kann nicht gestartet werden."));
    }
}

static void PgOpen(void)
{
    int i, pass, head;
    if (!s_nfiles)
        Note(TR(L"There are no saved missions yet.", L"Es gibt noch keine gespeicherten Missionen."));
    for (pass = 0; pass < 2; pass++)
      for (i = head = 0; i < s_nfiles; i++) {
        UiRow *r;
        if (s_example[i] != pass || head >= 80)
            continue;
        if (!head++)
            Head(pass ? TR(L"Examples", L"Beispiele") : TR(L"Your missions", L"Deine Missionen"), NULL);
        r = Link(100 + i, s_files[i], s_have && !lstrcmpiW(s_files[i], s_file) ? TR(L"is open", L"ist offen") : L"", P_OPEN, 0, 0, 0,
                 pass ? TR(L"A finished mission to play with and to change.", L"Eine fertige Mission zum Ausprobieren und Umbauen.")
                      : TR(L"Click: open. Small x: delete the file for good.", L"Klick: öffnen. Kleines x: Datei endgültig löschen."));
        s_b->kind = BK_FN;
        s_b->fn = OpenFile_;
        s_b->a = i;
        if (!pass)
            Deletable(r, DelFile, i, 0);
        if (LoseWork())
            Put(r->risk, 120, LoseWork());
    }
    if (s_filesMore || s_nfiles > 80)
        Note(TR(L"There are more missions in the folder.", L"Im Ordner sind noch mehr Missionen."));
}

/* test run */
static int DraftSave(void);              /* editsave.inc */
static void TestRun(int sec, int b)
{
    const wchar_t *err = NULL;
    (void)b;
    AskWm();
    if (!s_wmOk) {
        Toast(1, FirstProblem());
        if (Cur()->pg != P_CHECK)
            Go(P_CHECK, 0, 0, 0);
        return;
    }
    if (Dirty())
        DraftSave();
    Cheat_OverrideClear();
    if (!(sec > 0 ? Wm_PlayAt(&s_m, sec, &err) : Wm_Play(&s_m, &err))) {
        if (OnEditMap())
            Overrides();
        Toast(1, err ? err : TR(L"The test cannot start now.", L"Der Test kann gerade nicht starten."));
        return;
    }
    s_ed = ED_NONE;
    s_test = 1;
    s_testTick = GetTickCount();
    Log("Editor: test run started (%d)", sec);
    Menu_WsClose();
    Menu_Close();
}

static void NewWin(int a, int b)
{
    (void)a, (void)b;
    if (!XFromMenu(1))
        Go(P_NEW, 0, 0, 0);
}

static void OpenWin_(int a, int b)
{
    if (!XFromMenu(2))
        OpenPage(a, b);
}

static void ShareWin(int a, int b)
{
    (void)a, (void)b;
    if (!XFromMenu(s_have && OnEditMap() ? 4 : 3))   /* XW_SHARE, XW_CODE */
        Toast(1, TR(L"This needs the mouse in the menu. Switch it on under \"Menu\".", L"Dafür muss die Maus im Menü an sein. Schalte sie unter „Menü“ ein."));
}

static void MapWin(int a, int b)
{
    if (OnEditMap())
        XFromMenu(0);
    else
        LoadMap(a, b);
}

static void PgAll(void)
{
    Link(9, TR(L"1. General", L"1. Allgemein"), F(L"%s, %s", k_team[s_m.team][g_de], k_mode[s_m.mode][g_de]), P_GEN, 0, 0, 0, TR(L"Name, side, points and mode.", L"Name, Seite, Punkte und Modus."));
    Link(10, TR(L"2. Points and zones", L"2. Punkte und Zonen"), F(L"%d", s_m.npts), P_PTS, 0, 0, 0, TR(L"Start, spawn points, zones and ways on the map.", L"Start, Auftauchpunkte, Zonen und Wege auf der Karte."));
    Link(11, TR(L"3. Groups", L"3. Gruppen"), F(L"%d", s_m.ngroups), P_GRPS, 0, 0, 0, TR(L"Enemies, allies and your own units.", L"Gegner, Freunde und deine eigenen Einheiten."));
    Link(12, TR(L"4. Events", L"4. Ereignisse"), F(L"%d", s_m.ntrig), P_TRIGS, 0, 0, 0, TR(L"When something happens, then what? Victory and defeat too.", L"Wenn etwas passiert, was dann? Auch Sieg und Niederlage."));
}

static void PgHome(void)
{
    UiRow *r;
    if (!s_have) {
        Note(TR(L"Here you build your own missions: load a map, place points, add groups and say what happens when. \"Test\" starts the mission, then you can continue building.",
                L"Hier baust du eigene Missionen: Karte laden, Punkte setzen, Gruppen aufstellen und festlegen, wann was passiert. „Testen“ startet die Mission, danach baust du weiter."));
        Link(1, TR(L"New mission", L"Neue Mission"), TR(L"choose map and type", L"Karte und Art wählen"), P_NEW, 0, 0, 0, TR(L"Choose a map and what it is about. The mission is set up and playable at once.", L"Karte und Thema wählen. Die Mission wird fertig aufgestellt und ist sofort spielbar."));
        s_b->kind = BK_FN;
        s_b->fn = NewWin;
        Link(2, TR(L"Open", L"Öffnen"), L"", P_OPEN, 0, 0, 0, TR(L"Your saved missions and the examples.", L"Deine gespeicherten Missionen und die Beispiele."));
        s_b->kind = BK_FN;
        s_b->fn = OpenWin_;
        Link(17, TR(L"Paste a mission from a friend", L"Mission von einem Freund einfügen"), L"", P_HOME, 0, 0, 0, TR(L"Takes a mission code, for example from Discord.", L"Nimmt einen Missions-Code, zum Beispiel aus Discord."));
        s_b->kind = BK_FN;
        s_b->fn = ShareWin;
        return;
    }
    Head(Name(s_m.name), Dirty() ? TR(L"not saved", L"ungespeichert") : s_file[0] ? TR(L"saved", L"gespeichert") : TR(L"new", L"neu"));
    if (s_g.playing && s_test) {
        Button(6, TR(L"Stop the test and go on building", L"Test beenden und weiter bearbeiten"), TR(L"Stop", L"Beenden"), LoadMap, 0, 0,
               TR(L"Loads the empty map again. Your mission stays as it is.", L"Lädt wieder die leere Karte. Deine Mission bleibt, wie sie ist."), NULL);
        Button(16, TR(L"Start the test again", L"Test neu starten"), TR(L"Again", L"Nochmal"), TestRun, 0, 0, TR(L"From the beginning, with your latest changes.", L"Von vorn, mit deinen letzten Änderungen."), NULL);
    } else {
        Button(18, TR(L"Edit the map", L"Auf der Karte bauen"), s_g.mapOk ? TR(L"Go there", L"Hingehen") : TR(L"Load", L"Laden"), MapWin, 0, 0,
               TR(L"The editor with everything on the map. The lines below are the same mission as a list.", L"Der Editor mit allem auf der Karte. Die Zeilen darunter sind dieselbe Mission als Liste."), OnEditMap() ? NULL : LoseRun());
        r = MapRow(7);
        if (!s_g.mapOk)
            Put(r->label, 72, TR(L"Load map and place points", L"Karte laden und Punkte setzen"));
    }
    Link(17, TR(L"Share missions", L"Missionen teilen"), TR(L"code or file", L"Code oder Datei"), P_HOME, 0, 0, 0, TR(L"Give this mission to a friend, or paste one you got.", L"Gib diese Mission einem Freund oder füg eine ein, die du bekommen hast."));
    s_b->kind = BK_FN;
    s_b->fn = ShareWin;
    Link(20, TR(L"Everything as a list", L"Alles als Liste"), L"", P_ALL, 0, 0, 0, TR(L"The same mission in pages with lines, for example without a mouse.", L"Dieselbe Mission als Seiten mit Zeilen, zum Beispiel ohne Maus."));
    r = Link(13, TR(L"Check", L"Prüfen"), CheckSummary(), P_CHECK, 0, 0, 0, TR(L"Shows what is still missing.", L"Zeigt, was noch fehlt."));
    if (s_nErr)
        r->flags |= URF_ON;
    if (!(s_g.playing && s_test))
        Button(5, TR(L"Test", L"Testen"), TR(L"Start", L"Starten"), TestRun, 0, 0, TR(L"Starts your mission. This menu brings you back here at any time.", L"Startet deine Mission. Über dieses Menü kommst du jederzeit hierher zurück."), LoseRun());
    Head(TR(L"File", L"Datei"), NULL);
    Button(3, TR(L"Save", L"Speichern"), TR(L"Save", L"Speichern"), SaveNow, 0, 0, s_file[0] ? F(TR(L"Saves as \"%s\".", L"Speichert als „%s“."), s_file) : TR(L"Saves under the name of the mission.", L"Speichert unter dem Namen der Mission."), NULL);
    if (s_replace[0])
        Button(15, F(TR(L"Replace \"%s\"", L"„%s“ ersetzen"), Sh(s_replace)), TR(L"Replace", L"Ersetzen"), ReplaceOld, 0, 0, TR(L"The old mission with this name is lost.", L"Die alte Mission mit diesem Namen ist dann weg."), NULL)->flags |= URF_DANGER;
    r = Add(UR_TEXT, 4, TR(L"Save as", L"Speichern unter"));
    lstrcpynW(r->value, s_file, 64);
    Desc(r, TR(L"Click, type a name, press Enter.", L"Anklicken, Namen tippen, Enter drücken."));
    s_b->kind = BK_TEXT;
    Link(2, TR(L"Open", L"Öffnen"), L"", P_OPEN, 0, 0, 0, TR(L"Your saved missions and the examples.", L"Deine gespeicherten Missionen und die Beispiele."));
    s_b->kind = BK_FN;
    s_b->fn = OpenWin_;
    Link(1, TR(L"New mission", L"Neue Mission"), L"", P_NEW, 0, 0, 0, TR(L"Choose a map and what it is about.", L"Karte und Thema wählen."));
    s_b->kind = BK_FN;
    s_b->fn = NewWin;
}

/* the page as the menu sees it */
static int Build(UiRow *out, int max)
{
    s_row = out;
    s_max = max;
    s_n = 0;
    FixNav();
    switch (Cur()->pg) {
    case P_ALL:     PgAll(); break;
    case P_NEW:     PgNew(); break;
    case P_OPEN:    PgOpen(); break;
    case P_GEN:     PgGeneral(); break;
    case P_PTS:     PgPoints(); break;
    case P_PT:      PgPoint(); break;
    case P_GRPS:    PgGroups(); break;
    case P_GRP:     PgGroup(); break;
    case P_UNIT:    PgUnit(); break;
    case P_UNITADD: PgUnitAdd(); break;
    case P_TRIGS:   PgTrigs(); break;
    case P_TRIG:    PgTrig(); break;
    case P_CONDK:   PgCondKind(); break;
    case P_ACT:     PgAct(); break;
    case P_ACTK:    PgActKind(); break;
    case P_TEMPL:   PgTempl(); break;
    case P_CHECK:   PgCheck(); break;
    case P_REF:     PgRef(); break;
    default:        PgHome(); break;
    }
    if (s_have || s_undoN) {
        UiRow *r = Button(98, TR(L"Undo", L"Rückgängig"), TR(L"Undo", L"Zurücknehmen"), DoUndo, 0, 0, F(TR(L"Undoes the last step: %s", L"Nimmt den letzten Schritt zurück: %s"), UndoName()), NULL);
        if (!s_undoN)
            Na(r, TR(L"There is nothing to undo.", L"Es gibt nichts zurückzunehmen."));
    }
    return s_n;
}

static int Rows(UiRow *out, int max) { return Build(out, max); }

static void TypedText(const Bind *b)
{
    const wchar_t *t = Menu_InputText();
    char old[512], now[512];
    int fit;
    if (!b->ps) {
        SaveAs(t);
        return;
    }
    lstrcpynA(old, b->ps, sizeof(old));
    lstrcpynA(now, b->ps, sizeof(now));
    fit = b->kind == BK_LINE ? SetLine(now, b->cap, b->a, t) : ToU(t, now, b->cap);
    if (strcmp(old, now)) {
        Step(TR(L"Text", L"Text"), 0);
        memcpy(b->ps, now, strlen(now) + 1);
    }
    if (!fit)
        Toast(1, TR(L"The text was too long and has been shortened.", L"Der Text war zu lang und wurde gekürzt."));
}

static void Act(int id, int op, int v)
{
    static UiRow rows[UI_MAXROWS];
    UiRow *r;
    Bind b;
    int i, n, now, want;
    Sense();
    n = Build(rows, UI_MAXROWS);
    for (i = 0; i < n && rows[i].id != id; i++)
        ;
    if (id < 0 || i == n || (rows[i].flags & URF_NA))
        return;
    r = &rows[i];
    b = s_bind[i];
    switch (r->kind) {
    case UR_TOGGLE:
    case UR_CHOICE:
    case UR_SLIDER:
        if (op != UO_SET && op != UO_STEP && !(op == UO_RUN && r->kind == UR_TOGGLE))
            break;
        now = *b.pi;
        if (r->kind == UR_TOGGLE)
            want = op == UO_SET ? v != 0 : !now;
        else
            want = b.vals[op == UO_STEP ? Clamp(r->pos + Clamp(v, -1, 1), 0, r->n - 1) : Clamp(v, 0, r->n - 1)];
        if (want == now)
            break;
        if (b.kind == BK_FN)
            b.fn(want, b.a);
        else if (b.pi == &s_fNation || b.pi == &s_fKind)   /* only the view */
            *b.pi = want;
        else {
            Step(r->label, r->kind == UR_TOGGLE ? 0 : r->id);
            *b.pi = want;
        }
        break;
    case UR_TEXT:
        if (op == UO_TEXT)
            TypedText(&b);
        break;
    case UR_ACTION:
    case UR_LINK:
        if (op == UO_DELETE && (r->flags & URF_DELETABLE)) {
            b.del(b.da, b.b);
            break;
        }
        if (op != UO_RUN)
            break;
        if (b.kind == BK_NAV) {
            Go(b.nav.pg, b.nav.id, b.nav.sub, b.nav.what);
            break;
        }
        if (b.arm && !(r->flags & URF_ARMED)) {
            s_armId = r->id;
            s_armUntil = GetTickCount() + 5000;
            Toast(1, F(TR(L"%s Click again if that is all right.", L"%s Klick nochmal, wenn das in Ordnung ist."), b.arm));
            break;
        }
        s_armId = -1;
        b.fn(b.a, b.b);
        break;
    }
    FixNav();
    Sense();
}

static int Back(void)
{
    if (!s_depth)
        return 0;
    Pop();
    return 1;
}

static const wchar_t *Crumb(void)
{
    static wchar_t s[96];
    const Nav *n = Cur();
    const wchar_t *t = NULL;
    s_shown = 1;
    s_shownTick = GetTickCount();
    FixNav();
    n = Cur();
    switch (n->pg) {
    case P_HOME:    return NULL;
    case P_ALL:     t = TR(L"Everything as a list", L"Alles als Liste"); break;
    case P_NEW:     t = TR(L"New mission", L"Neue Mission"); break;
    case P_OPEN:    t = TR(L"Open a mission", L"Mission öffnen"); break;
    case P_GEN:     t = TR(L"General", L"Allgemein"); break;
    case P_PTS:     t = TR(L"Points and zones", L"Punkte und Zonen"); break;
    case P_PT:      t = F(TR(L"Point: %s", L"Punkt: %s"), Name(Pt(n->id)->name)); break;
    case P_GRPS:    t = TR(L"Groups", L"Gruppen"); break;
    case P_GRP:     t = F(TR(L"Group: %s", L"Gruppe: %s"), Name(Gr(n->id)->name)); break;
    case P_UNIT:    t = F(TR(L"Group %s: %s", L"Gruppe %s: %s"), Name(Gr(n->id)->name), UnitName(Gr(n->id)->units[n->sub].type)); break;
    case P_UNITADD: t = F(TR(L"Group %s: choose a unit", L"Gruppe %s: Einheit wählen"), Name(Gr(n->id)->name)); break;
    case P_TRIGS:   t = TR(L"Events", L"Ereignisse"); break;
    case P_TRIG:    t = F(TR(L"Event: %s", L"Ereignis: %s"), Name(Tr(n->id)->name)); break;
    case P_CONDK:   t = F(TR(L"%s: when?", L"%s: Wann?"), Name(Tr(n->id)->name)); break;
    case P_ACT:     t = F(TR(L"%s: what happens (%d)", L"%s: Was passiert (%d)"), Name(Tr(n->id)->name), n->sub + 1); break;
    case P_ACTK:    t = F(TR(L"%s: what happens?", L"%s: Was passiert?"), Name(Tr(n->id)->name)); break;
    case P_TEMPL:   t = TR(L"Ready-made events", L"Fertige Vorlagen"); break;
    case P_CHECK:   t = TR(L"Check", L"Prüfen"); break;
    case P_REF:     t = n->what == RF_SPAWN ? TR(L"Where does it appear?", L"Wo taucht sie auf?") : TR(L"Choose", L"Auswählen"); break;
    }
    Put(s, 96, t ? t : L"?");
    return s;
}

/* placing points */
static int StartPick(int mode, int kind, int id, const wchar_t *prompt)
{
    if (!s_g.mapOk) {
        Toast(1, NeedMap());
        return 0;
    }
    s_pk.mode = mode;
    s_pk.kind = kind;
    s_pk.id = id;
    if (mode != PK_LOOK)
        s_selPt = id;
    Menu_Pick(prompt, PickCb);
    if (!Menu_Picking())
        s_pk.mode = PK_NONE;
    return s_pk.mode != PK_NONE;
}

static const wchar_t *SpotWhy(int x, int y, int kind, float w[3])
{
    float x0, z0, x1, z1, a[4];
    const wchar_t *why = NULL;
    if (!World_FromScreen(x, y, w))
        why = TR(L"There is no ground. Try another place.", L"Da ist kein Boden. Such dir eine andere Stelle.");
    else if (World_MapRect(&x0, &z0, &x1, &z1) && (w[0] < x0 || w[0] > x1 || w[2] < z0 || w[2] > z1))
        why = TR(L"That is outside of the map.", L"Das liegt außerhalb der Karte.");
    else if (Map_Area(Map_Find(s_m.map), a) && (w[0] < a[0] || w[0] > a[2] || w[2] < a[1] || w[2] > a[3]))
        why = TR(L"That is too close to the edge of the map.", L"Das ist zu nah am Kartenrand.");
    else if (kind != WP_ZONE && World_OnWater(w[0], w[2]))
        why = TR(L"That is water. Choose a place on land.", L"Da ist Wasser. Such dir eine Stelle an Land.");
    return why;
}

static int Spot(int x, int y, int kind, float w[3])
{
    const wchar_t *why = SpotWhy(x, y, kind, w);
    if (why)
        Menu_Toast(2500, 1, L"%s", why);
    return !why;
}

static void PtName(WmPoint *p)
{
    static Txt2 k_n[WP_COUNT] = { { L"Start", L"Start" }, { L"Drop zone", L"Landezone" }, { L"Spawn", L"Auftauchpunkt" }, { L"Zone", L"Zone" }, { L"Way", L"Weg" } };
    int i, n;
    for (n = 1; n < 100; n++) {
        ToU(p->kind <= WP_DROPZONE ? k_n[p->kind][g_de] : F(L"%s %d", k_n[p->kind][g_de], n), p->name, sizeof(p->name));
        for (i = 0; i < s_m.npts && (&s_m.pts[i] == p || strcmp(s_m.pts[i].name, p->name)); i++)
            ;
        if (i == s_m.npts || p->kind <= WP_DROPZONE)
            return;
    }
}

static int AddPoint(int kind, const float w[3])
{
    WmPoint *p = kind <= WP_DROPZONE ? PtOfKind(kind, 0) : NULL;
    if (!p) {
        if (s_m.npts >= WM_MAXPTS)
            return 0;
        p = &s_m.pts[s_m.npts];
        memset(p, 0, sizeof(*p));
        p->id = NewPtId();
        p->kind = kind;
        p->r = k_ptR[kind];
        s_m.npts++;
        PtName(p);
    }
    p->x = w[0];
    p->y = w[1];
    p->z = w[2];
    return p->id;
}

static int PtScreen(int i, float *x, float *y);
static float IconUp(int kind, float u) { return k_ptIcon[kind] == IC_FLAG || k_ptIcon[kind] == IC_PIN ? 24.0f * u : 0.0f; }

static int PointAt(int x, int y)
{
    int i, best = 0, W, H;
    float u = 1.0f, bd = 0;
    if (Ov_ScreenSize(&W, &H) && H > 0)
        u = (float)H / 1080.0f;
    for (i = 0; i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        float sx, sy, d;
        if (!PtScreen(i, &sx, &sy))
            continue;
        sy -= IconUp(p->kind, u);
        d = (sx - x) * (sx - x) + (sy - y) * (sy - y);
        if (d < 26 * u * 26 * u && (!best || d < bd)) {
            best = p->id;
            bd = d;
        }
    }
    return best;
}

static int PickCb(int x, int y, int cancelled)
{
    float w[3];
    int id, type, opt, *v;
    WmPoint *p;
    if (cancelled || !s_pk.mode) {
        s_pk.mode = PK_NONE;
        s_selPt = 0;
        return 0;
    }
    Sense();
    if (!s_g.mapOk) {
        s_pk.mode = PK_NONE;
        return 0;
    }
    if (s_pk.mode == PK_LOOK) {
        id = PointAt(x, y);
        if (!id)
            return 1;
        Home();
        Go(P_PTS, 0, 0, 0);
        Go(P_PT, id, 0, 0);
        s_pk.mode = PK_NONE;
        return 0;
    }
    if (!Spot(x, y, s_pk.kind, w))
        return 1;
    if (s_pk.mode == PK_MOVE) {
        if ((p = Pt(s_pk.id)) != NULL) {
            Step(F(TR(L"%s moved", L"%s verschoben"), Name(p->name)), 0);
            p->x = w[0];
            p->y = w[1];
            p->z = w[2];
        }
        s_pk.mode = PK_NONE;
        return 0;
    }
    if (s_m.npts >= WM_MAXPTS && !(s_pk.kind <= WP_DROPZONE && PtOfKind(s_pk.kind, 0))) {
        Toast(1, TR(L"64 points are the limit.", L"Mehr als 64 Punkte gehen nicht."));
        s_pk.mode = PK_NONE;
        return 0;
    }
    Step(F(TR(L"%s placed", L"%s gesetzt"), k_pt[s_pk.kind][g_de]), 0);
    s_selPt = id = AddPoint(s_pk.kind, w);
    Menu_Toast(2500, 0, TR(L"%s placed", L"%s gesetzt"), PtTxt(id));
    if (s_pk.mode == PK_REF) {
        v = RefVar(&s_pk.ref, &type, &opt);
        if (v)
            *v = id;
        if (Cur()->pg == P_REF)
            Pop();
        s_pk.mode = PK_NONE;
        return 0;
    }
    if (s_pk.kind <= WP_DROPZONE) {
        s_pk.mode = PK_NONE;
        return 0;
    }
    return 1;
}

/* marks in the world */
#define COL_YOU   0xFF5CB4FF
#define COL_ALLY  0xFFAEFF00
#define COL_ENEMY 0xFFFF5A3C
#define COL_ZONE  0xFFAEFF00
#define COL_WAY   0xFFD8D8D8
static DWORD SideCol(int side) { return side == WS_PLAYER ? COL_YOU : side == WS_ALLY ? COL_ALLY : COL_ENEMY; }

static DWORD PtCol(const WmPoint *p)
{
    int i;
    if (p->kind == WP_START || p->kind == WP_DROPZONE)
        return COL_YOU;
    if (p->kind == WP_ZONE)
        return COL_ZONE;
    for (i = 0; i < s_m.ngroups; i++)
        if ((p->kind == WP_SPAWN ? s_m.groups[i].spawn : s_m.groups[i].target) == p->id)
            return SideCol(s_m.groups[i].side);
    return p->kind == WP_SPAWN ? COL_ENEMY : COL_WAY;
}

static void Heights(void)
{
    static char s_map[32];
    int i, k;
    if (strcmp(s_map, s_g.map)) {
        memset(s_gnd, 0, sizeof(s_gnd));
        lstrcpynA(s_map, s_g.map, sizeof(s_map));
    }
    for (i = 0; i < s_m.npts; i++) {
        const WmPoint *p = &s_m.pts[i];
        float y;
        if (s_gnd[i].ok && s_gnd[i].x == p->x && s_gnd[i].z == p->z && s_gnd[i].r == p->r)
            continue;
        s_gnd[i].x = p->x;
        s_gnd[i].z = p->z;
        s_gnd[i].r = p->r;
        s_gnd[i].ok = 1;
        s_gnd[i].y = World_Ground(p->x, p->z, &y) ? y : p->y;
        for (k = 0; k < 24; k++)
            s_gnd[i].ry[k] = World_Ground(p->x + p->r * cosf(k * 0.261799f), p->z + p->r * sinf(k * 0.261799f), &y) ? y : s_gnd[i].y;
    }
}

static int PtScreen(int i, float *x, float *y)
{
    const WmPoint *p = &s_m.pts[i];
    float w[3];
    w[0] = p->x;
    w[1] = s_gnd[i].ok && s_gnd[i].x == p->x && s_gnd[i].z == p->z ? s_gnd[i].y : p->y;
    w[2] = p->z;
    return World_ToScreen(w, x, y);
}

static int Ring(UiMark *m, int i, int sel)   /* 0 = nothing of it can be seen */
{
    const WmPoint *p = &s_m.pts[i];
    int k, n = 0, own = s_gnd[i].ok && s_gnd[i].x == p->x && s_gnd[i].z == p->z && s_gnd[i].r == p->r;
    memset(m, 0, sizeof(*m));
    m->kind = UM_RING;
    m->col = PtCol(p);
    m->sel = sel;
    m->npts = 24;
    for (k = 0; k < 24; k++) {
        float w[3], x, y;
        w[0] = p->x + p->r * cosf(k * 0.261799f);
        w[1] = (own ? s_gnd[i].ry[k] : p->y) + 0.5f;
        w[2] = p->z + p->r * sinf(k * 0.261799f);
        if (World_ToScreen(w, &x, &y) && fabsf(x) < 20000.0f && fabsf(y) < 20000.0f) {
            m->pts[k][0] = x;
            m->pts[k][1] = y;
            n++;
        } else
            m->pts[k][0] = m->pts[k][1] = NAN;
    }
    return n >= 2;
}

static int Marks(UiMark *out, int max)   /* render hook */
{
    int i, pass, n = 0, show = s_shown || (s_pk.mode && Menu_Picking()), sel = s_pk.mode ? s_selPt : 0, selGr = 0, W, H;
    s_shown = 0;
    if (!show || !s_have || !s_g.mapOk || s_g.playing)
        return 0;
    if (!Ov_ScreenSize(&W, &H))
        W = H = 20000;
    if (!s_pk.mode && Cur()->pg == P_PT)
        sel = Cur()->id;
    if (Cur()->pg == P_GRP || Cur()->pg == P_UNIT || Cur()->pg == P_UNITADD || (Cur()->pg == P_REF && Cur()->what <= RF_TARGET))
        selGr = Cur()->id;
    if (!sel && Gr(selGr))
        sel = Gr(selGr)->spawn;
    for (pass = 0; pass < 4; pass++)
        for (i = 0; i < s_m.npts && n < max; i++) {
            const WmPoint *p = &s_m.pts[i];
            UiMark *m = &out[n];
            float x, y;
            if ((pass < 2) != (p->id == sel))
                continue;
            if (pass & 1) {
                if ((p->kind == WP_ZONE || p->kind == WP_SPAWN) && p->r > 0)
                    n += Ring(m, i, pass == 1);
                continue;
            }
            if (!PtScreen(i, &x, &y) || x < -40 || y < -40 || x > W + 40 || y > H + 60)
                continue;
            memset(m, 0, sizeof(*m));
            m->kind = UM_ICON;
            m->icon = k_ptIcon[p->kind];
            m->x = x;
            m->y = y;
            m->col = PtCol(p);
            m->sel = pass == 0;
            lstrcpynW(m->text, Name(p->name), 32);
            n++;
        }
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < s_m.ngroups && n < max; i++) {
            const WmGroup *g = &s_m.groups[i];
            const WmPoint *a = Pt(g->spawn), *b = Pt(g->target);
            UiMark *m = &out[n];
            if ((g->id == selGr) == pass || !a || !b || a == b || g->side == WS_PLAYER)
                continue;
            memset(m, 0, sizeof(*m));
            if (!PtScreen((int)(a - s_m.pts), &m->x, &m->y) || !PtScreen((int)(b - s_m.pts), &m->x2, &m->y2) ||
                fabsf(m->x) > 20000 || fabsf(m->y) > 20000 || fabsf(m->x2) > 20000 || fabsf(m->y2) > 20000)
                continue;
            m->kind = UM_LINE;
            m->col = SideCol(g->side);
            m->sel = pass == 0;
            if (m->sel)
                lstrcpynW(m->text, Name(g->name), 32);
            n++;
        }
    return n;
}

#include "editmap.inc"
#include "editplan.inc"
#include "editmap_ui.inc"
#include "editnew.inc"
#include "edittip.inc"
#include "editsave.inc"
#include "editmap_act.inc"

static int XOpenMap(void) { return XShow(XV_MAP, XW_NONE); }
static int XMapOn(void) { return Menu_WsIsOpen() && s_view == XV_MAP; }
static int AnyMarks(UiMark *out, int max) { return XMapOn() && !Menu_IsOpen() && !Menu_Picking() ? XMarks(out, max) : Marks(out, max); }

/* interface */
void Editor_Frame(void)
{
    int open = GetTickCount() - s_shownTick < 500 && s_shownTick && Menu_IsOpen(), show;
    Sense();
    EdFrame();
    if (s_pk.mode && !Menu_Picking())
        s_pk.mode = PK_NONE;
    if (open) {
        AskAll();
        if (Cur()->pg == P_HOME || Cur()->pg == P_CHECK)
            AskWm();
    }
    XFrame();
    show = s_have && s_g.mapOk && !s_g.playing && (open || s_pk.mode || XMapOn());
    if (show) {
        Heights();
        Menu_SetMarks(AnyMarks);
        s_marksOn = 1;
    } else if (s_marksOn) {
        if (!s_g.playing)
            Menu_SetMarks(NULL);
        s_marksOn = 0;
    }
}

static const UiPage k_page = { PG_EDITOR, UIS_MISSIONS, IC_PENCIL, { L"Mission editor", L"Missionseditor" }, Rows, Act, Back, Crumb, NULL };

void Editor_Install(void)
{
    Home();
    s_have = s_depth = s_undoN = 0;
    Menu_AddPage(&k_page);
    Log("  [ok] Mission editor");
}
