/* custom missions: file format, checks, runtime */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>
#include <float.h>
#include "wicfix.h"
#include "ui.h"
#include "pyrun.h"
#include "mapstart.h"
#include "gametext.h"
#include "coop.h"
#include "mission_int.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define WFM_VERSION 1
#define WFM_MAXFILE (256 * 1024)
#define WFM_MAXID   9999
#define MAX_PER_GROUP  24
#define MAX_AT_START   200

/* tables */
/* Type keys of the game */
#define T3(role_en, role_de, kind, us, us_n, us_c, na, na_n, na_c, su, su_n, su_c) \
    { us, { role_en L" (" us_n L")", role_de L" (" us_n L")" }, 1, kind, us_c }, \
    { na, { role_en L" (" na_n L")", role_de L" (" na_n L")" }, 2, kind, na_c }, \
    { su, { role_en L" (" su_n L")", role_de L" (" su_n L")" }, 3, kind, su_c }
#define I3(role_en, role_de, suffix, cost) \
    { "US_" suffix, { role_en, role_de }, 1, WK_INFANTRY, cost }, { "NATO_" suffix, { role_en, role_de }, 2, WK_INFANTRY, cost }, \
    { "USSR_" suffix, { role_en, role_de }, 3, WK_INFANTRY, cost }
static const WmUnitType k_types[] = {
    I3(L"Infantry squad", L"Infanterie (Trupp)", "Squad_Infantry", 650),
    I3(L"Anti-tank squad", L"Panzerabwehr-Infanterie (Trupp)", "Squad_Mechanized", 800),
    I3(L"Engineer", L"Sprengpionier", "Engineer", 900),
    I3(L"Sniper", L"Scharfschütze", "Sniper", 500),
    T3(L"Troop carrier", L"Truppentransporter", WK_VEHICLES, "US_HUMWEE", L"Humvee", 550, "NATO_LandRover", L"Land Rover", 550,
       "USSR_UAZ469", L"UAZ-469", 500),
    T3(L"Amphibious carrier", L"Amphibientransporter", WK_VEHICLES, "US_AAVP7A1", L"AAVP-7", 650, "NATO_Recon_Luchs", L"Luchs", 650,
       "USSR_Btr80", L"BTR-80", 650),
    T3(L"Armored carrier", L"Transportwagen", WK_VEHICLES, "US_Bradley_APC", L"Bradley", 750, "NATO_Warrior_APC", L"Warrior", 750,
       "USSR_Bmp_3", L"BMP-3", 750),
    T3(L"Medium anti-air", L"Mittelschwere Flak", WK_VEHICLES, "US_M163", L"M163", 650, "NATO_Gepard_AA", L"Gepard", 650,
       "USSR_ZSU_Shilka", L"Schilka", 650),
    T3(L"Heavy anti-air", L"Schwere Flak", WK_VEHICLES, "US_M730A2_AA", L"Chaparral", 900, "NATO_Marder_Roland", L"Roland", 900,
       "USSR_SA13_Gopher", L"SA-13", 900),
    T3(L"Repair tank", L"Reparaturpanzer", WK_VEHICLES, "US_M88A1_Arv", L"M88", 900, "NATO_Chieftain_AAVR_CHAARV", L"Chieftain", 900,
       "USSR_VT55", L"VT-55", 900),
    T3(L"Truck", L"Transport-LKW", WK_VEHICLES, "US_M-939_Truck", L"M939", 300, "NATO_Renault_4000", L"Renault", 300,
       "USSR_Ural_4320", L"Ural", 300),
    T3(L"Light tank", L"Leichter Panzer", WK_TANKS, "US_Sheridan", L"Sheridan", 600, "NATO_AMX30", L"AMX-30", 600,
       "USSR_Bmp_R", L"PT-76", 600),
    T3(L"Medium tank", L"Mittelschwerer Panzer", WK_TANKS, "US_M60A3", L"M60", 800, "NATO_Chieftain_MkV", L"Chieftain", 800,
       "USSR_T62", L"T-62", 800),
    T3(L"Heavy tank", L"Schwerer Panzer", WK_TANKS, "US_Tank_Abrahms", L"M1 Abrams", 1200, "NATO_Tank_Leopard2", L"Leopard 2", 1200,
       "USSR_T80U", L"T-80", 1200),
    T3(L"Medium artillery", L"Mittelschwere Artillerie", WK_ARTILLERY, "US_M125_Mortar", L"M125", 900, "NATO_Mortar_Weasel", L"Wiesel", 900,
       "USSR_2S9_Anona", L"2S9 Nona", 1200),
    T3(L"Heavy artillery", L"Schwere Artillerie", WK_ARTILLERY, "US_M270", L"M270", 1900, "NATO_LARS_SF_2", L"LARS", 1900,
       "USSR_2S7_Pion", L"2S7 Pion", 1900),
    T3(L"Scout helicopter", L"Spähhubschrauber", WK_AIR, "US_OH_6A_Cayuse", L"OH-6", 600, "NATO_PAH_1_Bo105", L"Bo 105", 600,
       "USSR_Ka-25_Hormone", L"Ka-25", 600),
    T3(L"Transport helicopter", L"Transporthubschrauber", WK_AIR, "US_Blackhawk_UH", L"Black Hawk", 650, "NATO_Superpuma_UH", L"Super Puma", 650,
       "USSR_Mi8_Hip", L"Mi-8", 650),
    T3(L"Medium attack helicopter", L"Mittelschwerer Kampfhubschrauber", WK_AIR, "US_AH1_Super_Cobra", L"Super Cobra", 900,
       "NATO_Gazelle_341", L"Gazelle", 900, "USSR_Mi28_Havoc", L"Mi-28", 900),
    T3(L"Heavy attack helicopter", L"Schwerer Kampfhubschrauber", WK_AIR, "US_AH_Apache", L"Apache", 1200, "NATO_Mangusta", L"Mangusta", 1200,
       "USSR_AH_MI24", L"Mi-24", 1200),
};

/* generated: out/b20_M/gen_places.py */
static const WmPlace k_places[] = {
    { "berlin1", 2, { 1062, 546 }, { 1207, 478, 80 }, 4, { { 666, 78 }, { 1458, 942 }, { 1368, 78 }, { 450, 1194 } } },
    { "do_apocalypse", 1, { 1146, 780 }, { 1173, 876, 80 }, 4, { { 1068, 270 }, { 768, 1314 }, { 1296, 1272 }, { 306, 672 } } },
    { "do_studio", 1, { 846, 726 }, { 837, 628, 80 }, 4, { { 1458, 594 }, { 144, 636 }, { 708, 150 }, { 654, 1458 } } },
    { "do_tequila", 1, { 492, 732 }, { 601, 660, 80 }, 3, { { 786, 1254 }, { 300, 162 }, { 1260, 630 }, { 0, 0 } } },
    { "europe1", 2, { 1092, 918 }, { 1024, 948, 80 }, 4, { { 1398, 480 }, { 1398, 1362 }, { 768, 1326 }, { 672, 510 } } },
    { "europe2", 2, { 768, 804 }, { 700, 765, 80 }, 4, { { 522, 1314 }, { 936, 228 }, { 1314, 882 }, { 228, 390 } } },
    { "europe3", 2, { 606, 648 }, { 514, 580, 80 }, 4, { { 108, 348 }, { 864, 126 }, { 108, 1056 }, { 1080, 1398 } } },
    { "europe4", 2, { 636, 690 }, { 661, 771, 75 }, 4, { { 138, 1032 }, { 1044, 240 }, { 228, 240 }, { 780, 1344 } } },
    { "europe5", 2, { 894, 804 }, { 863, 876, 80 }, 4, { { 1458, 732 }, { 804, 78 }, { 78, 786 }, { 1074, 1272 } } },
    { "newyork1", 1, { 270, 570 }, { 194, 558, 63 }, 4, { { 270, 84 }, { 36, 294 }, { 258, 864 }, { 456, 342 } } },
    { "norway1", 2, { 642, 714 }, { 638, 623, 80 }, 4, { { 78, 762 }, { 666, 1458 }, { 570, 216 }, { 1140, 726 } } },
    { "russia1", 2, { 828, 888 }, { 808, 826, 80 }, 4, { { 1446, 894 }, { 876, 90 }, { 456, 1458 }, { 246, 684 } } },
    { "russia2", 2, { 918, 864 }, { 1023, 853, 80 }, 4, { { 1410, 540 }, { 1410, 1224 }, { 708, 1416 }, { 726, 192 } } },
    { "russia3", 2, { 606, 780 }, { 514, 828, 80 }, 4, { { 150, 1104 }, { 156, 432 }, { 762, 1434 }, { 972, 120 } } },
    { "russia4", 2, { 648, 690 }, { 722, 670, 80 }, 4, { { 318, 198 }, { 1074, 198 }, { 90, 1062 }, { 1200, 918 } } },
    { "seattle1", 1, { 342, 282 }, { 405, 300, 80 }, 4, { { 642, 108 }, { 54, 90 }, { 120, 756 }, { 1044, 600 } } },
    { "seattle2", 1, { 714, 798 }, { 745, 874, 75 }, 4, { { 1044, 1284 }, { 696, 150 }, { 156, 594 }, { 1344, 804 } } },
    { "seattle3", 1, { 780, 678 }, { 777, 676, 46 }, 4, { { 810, 84 }, { 150, 882 }, { 1416, 546 }, { 846, 1464 } } },
    { "seattle4", 1, { 1002, 852 }, { 935, 921, 80 }, 3, { { 528, 1398 }, { 1368, 114 }, { 288, 612 }, { 0, 0 } } },
    { "usdesert1", 1, { 864, 840 }, { 975, 818, 80 }, 4, { { 1392, 474 }, { 1392, 1242 }, { 690, 204 }, { 612, 1428 } } },
    { "usdesert2", 1, { 612, 744 }, { 603, 869, 68 }, 4, { { 510, 1458 }, { 84, 804 }, { 852, 90 }, { 1038, 1062 } } },
    { "usfarmland1", 1, { 840, 864 }, { 763, 802, 75 }, 4, { { 720, 1452 }, { 114, 930 }, { 1416, 1020 }, { 540, 348 } } },
    { "usfarmland2", 1, { 786, 786 }, { 760, 760, 80 }, 4, { { 810, 120 }, { 150, 882 }, { 720, 1416 }, { 1416, 870 } } },
    { "usfarmland3", 1, { 768, 744 }, { 783, 848, 80 }, 4, { { 660, 1416 }, { 792, 120 }, { 1398, 786 }, { 150, 846 } } },
    { "usfarmland4", 1, { 768, 762 }, { 784, 665, 80 }, 4, { { 606, 90 }, { 1416, 618 }, { 102, 702 }, { 786, 1428 } } },
    { "usfarmland5", 1, { 660, 462 }, { 565, 464, 80 }, 4, { { 186, 264 }, { 1074, 84 }, { 186, 876 }, { 1332, 1074 } } },
    { "ustown1", 1, { 762, 792 }, { 796, 700, 80 }, 4, { { 714, 132 }, { 1434, 750 }, { 798, 1416 }, { 156, 624 } } },
    { "ustown3", 1, { 810, 744 }, { 861, 751, 80 }, 4, { { 1392, 534 }, { 984, 1350 }, { 780, 120 }, { 138, 984 } } },
    { "ustown4", 1, { 924, 774 }, { 976, 852, 71 }, 4, { { 816, 1434 }, { 1428, 1110 }, { 1062, 90 }, { 90, 846 } } },
};

const WmUnitType *Wm_UnitTypes(int *n)
{
    if (n)
        *n = NEL(k_types);
    return k_types;
}

const WmUnitType *Wm_UnitType(const char *key)
{
    int i;
    for (i = 0; key && i < NEL(k_types); i++)
        if (!strcmp(k_types[i].key, key))
            return &k_types[i];
    return NULL;
}

const WmPlace *Wm_Place(const char *map)
{
    int i;
    for (i = 0; map && i < NEL(k_places); i++)
        if (!_stricmp(k_places[i].map, map))
            return &k_places[i];
    return NULL;
}

/* small helpers */
static int ClampI(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static float ClampF(float v, float lo, float hi) { return !(v >= lo) ? lo : v > hi ? hi : v; }   /* NaN -> lo */

/* Copies valid UTF-8 without control characters */
static void CopyText(char *out, int cap, const char *s, int len, int nl)
{
    const BYTE *p = (const BYTE *)s, *e = p + len;
    int n = 0, k, i, ok;
    while (p < e && *p) {
        k = *p < 0x80 ? 1 : *p >= 0xC2 && *p <= 0xDF ? 2 : (*p & 0xF0) == 0xE0 ? 3 : *p >= 0xF0 && *p <= 0xF4 ? 4 : 0;
        ok = k && p + k <= e;
        for (i = 1; ok && i < k; i++)
            ok = (p[i] & 0xC0) == 0x80;
        if (ok && k == 3)      /* overlong, surrogates */
            ok = !(p[0] == 0xE0 && p[1] < 0xA0) && !(p[0] == 0xED && p[1] > 0x9F);
        if (ok && k == 4)
            ok = !(p[0] == 0xF0 && p[1] < 0x90) && !(p[0] == 0xF4 && p[1] > 0x8F);
        if (!ok) {
            p++;
            continue;
        }
        if (k == 1 && (*p < 0x20 || *p == 0x7F) && !(nl && *p == '\n')) {
            p++;
            continue;
        }
        if (n + k >= cap)
            break;
        memcpy(out + n, p, k);
        n += k;
        p += k;
    }
    out[n] = 0;
}

static void FixText(char *s, int cap, int nl)
{
    char t[512];
    s[cap - 1] = 0;
    CopyText(t, cap < NEL(t) ? cap : NEL(t), s, (int)strlen(s), nl);
    strcpy(s, t);
}

static void Wide(wchar_t *out, int cap, const char *utf8)
{
    if (!MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, cap))
        out[cap - 1] = 0;
    out[cap - 1] = 0;
}

typedef struct { char *p; int n, cap, bad; } Buf;
static void Add(Buf *b, const char *s, int len)
{
    char *q;
    int c;
    if (b->bad)
        return;
    if (b->n + len + 1 > b->cap) {
        c = (b->cap ? b->cap * 2 : 8192) + len;
        q = (char *)realloc(b->p, c);
        if (!q) {
            b->bad = 1;
            return;
        }
        b->p = q;
        b->cap = c;
    }
    memcpy(b->p + b->n, s, len);
    b->n += len;
    b->p[b->n] = 0;
}

static void Addf(Buf *b, const char *fmt, ...)
{
    char t[1024];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = _vsnprintf(t, sizeof(t) - 1, fmt, ap);
    va_end(ap);
    if (n < 0 || n > (int)sizeof(t) - 1)
        b->bad = 1;
    else
        Add(b, t, n);
}

static const WmPoint *PointById(const WmMission *m, int id)
{
    int i;
    for (i = 0; id > 0 && i < m->npts; i++)
        if (m->pts[i].id == id)
            return &m->pts[i];
    return NULL;
}

static const WmGroup *GroupById(const WmMission *m, int id)
{
    int i;
    for (i = 0; id > 0 && i < m->ngroups; i++)
        if (m->groups[i].id == id)
            return &m->groups[i];
    return NULL;
}

static const WmTrigger *TrigById(const WmMission *m, int id)
{
    int i;
    for (i = 0; id > 0 && i < m->ntrig; i++)
        if (m->trig[i].id == id)
            return &m->trig[i];
    return NULL;
}

/* range of the number in an action / a condition */
static int ActN(int kind, int n)
{
    switch (kind) {
    case WT_ORDER:     return ClampI(n, 0, WO_COUNT - 1);
    case WT_POINTS:    return ClampI(n, -9900, 9900);
    case WT_TA_POINTS: return ClampI(n, -200, 200);
    case WT_STRIKE:    return ClampI(n, 0, 2);
    case WT_TIMER:     return ClampI(n, 0, 7200);
    }
    return ClampI(n, 0, 7200);
}

static int CondN(int kind, int n)
{
    return ClampI(n, 0, kind == WC_GROUP_BELOW ? 100 : kind == WC_GROUP_IN ? WFM_MAXID : 7200);
}

static void Normalize(WmMission *m)
{
    int i, k, n;
    m->mode = m->mode == WM_SURVIVAL ? WM_SURVIVAL : WM_STORY;
    FixText(m->name, NEL(m->name), 0);
    FixText(m->author, NEL(m->author), 0);
    FixText(m->text, NEL(m->text), 1);
    FixText(m->map, NEL(m->map), 0);
    m->team = ClampI(m->team, 1, 3);
    m->difficulty = ClampI(m->difficulty, 0, 2);
    m->ap = ClampI(m->ap, 0, 9900);
    m->apPerMin = ClampI(m->apPerMin, 0, 6000);
    m->ta = ClampI(m->ta, 0, 200);
    m->allUnits = m->allUnits != 0;
    m->allTa = m->allTa != 0;
    m->waves = ClampI(m->waves, 0, 200);
    m->strength = ClampI(m->strength, 1, 5);
    m->growth = ClampI(m->growth, 0, 100);
    m->pause = ClampI(m->pause, 5, 900);
    m->kinds &= WK_INFANTRY | WK_VEHICLES | WK_TANKS | WK_AIR | WK_ARTILLERY;
    m->extras &= WX_PREVIEW | WX_BOSS;
    m->seed = ClampI(m->seed, 0, 999999999);
    m->npts = ClampI(m->npts, 0, WM_MAXPTS);
    m->ngroups = ClampI(m->ngroups, 0, WM_MAXGROUPS);
    m->ntrig = ClampI(m->ntrig, 0, WM_MAXTRIG);
    if (Map_Find(m->map) >= 0 && Map_Get(Map_Find(m->map)))
        _snprintf(m->map, sizeof(m->map) - 1, "%s", Map_Get(Map_Find(m->map))->folder);
    for (i = n = 0; i < m->npts; i++) {
        WmPoint *p = &m->pts[i];
        for (k = 0; k < n && m->pts[k].id != p->id; k++)
            ;
        if (k < n || p->id < 1 || p->id > WFM_MAXID || p->kind < 0 || p->kind >= WP_COUNT)
            continue;
        FixText(p->name, NEL(p->name), 0);
        p->x = ClampF(p->x, 0.0f, 4096.0f);
        p->y = ClampF(p->y, -500.0f, 2000.0f);
        p->z = ClampF(p->z, 0.0f, 4096.0f);
        p->r = ClampF(p->r, 5.0f, 400.0f);
        if (n != i)
            m->pts[n] = *p;
        n++;
    }
    m->npts = n;
    for (i = n = 0; i < m->ngroups; i++) {
        WmGroup *g = &m->groups[i];
        int a, b;
        for (k = 0; k < n && m->groups[k].id != g->id; k++)
            ;
        if (k < n || g->id < 1 || g->id > WFM_MAXID)
            continue;
        FixText(g->name, NEL(g->name), 0);
        g->side = ClampI(g->side, 0, WS_COUNT - 1);
        g->spawn = ClampI(g->spawn, 0, WFM_MAXID);
        g->target = ClampI(g->target, 0, WFM_MAXID);
        g->order = ClampI(g->order, 0, WO_COUNT - 1);
        g->behave = ClampI(g->behave, 0, WB_COUNT - 1);
        g->arrive = ClampI(g->arrive, 0, WA_COUNT - 1);
        g->atStart = g->atStart != 0;
        g->nunits = ClampI(g->nunits, 0, WM_MAXUNITS);
        for (a = b = 0; a < g->nunits; a++) {
            FixText(g->units[a].type, NEL(g->units[a].type), 0);
            g->units[a].count = ClampI(g->units[a].count, 0, MAX_PER_GROUP);
            if (g->units[a].count && g->units[a].type[0])
                g->units[b++] = g->units[a];
        }
        g->nunits = b;
        if (n != i)
            m->groups[n] = *g;
        n++;
    }
    m->ngroups = n;
    for (i = n = 0; i < m->ntrig; i++) {
        WmTrigger *t = &m->trig[i];
        int a, b;
        for (k = 0; k < n && m->trig[k].id != t->id; k++)
            ;
        if (k < n || t->id < 1 || t->id > WFM_MAXID || t->cond < 0 || t->cond >= WC_COUNT)
            continue;
        FixText(t->name, NEL(t->name), 0);
        t->ref = t->cond == WC_GROUP_DEAD && t->ref == -1 ? -1 /* all enemies */ : ClampI(t->ref, 0, WFM_MAXID);
        t->n = CondN(t->cond, t->n);
        t->repeat = t->repeat != 0;
        t->nact = ClampI(t->nact, 0, WM_MAXACT);
        for (a = b = 0; a < t->nact; a++) {
            WmAction *x = &t->act[a];
            if (x->kind < 0 || x->kind >= WT_COUNT)
                continue;
            x->ref = ClampI(x->ref, 0, WFM_MAXID);
            x->ref2 = ClampI(x->ref2, 0, WFM_MAXID);
            x->n = ActN(x->kind, x->n);
            FixText(x->text, NEL(x->text), 1);
            if (b != a)
                t->act[b] = *x;
            b++;
        }
        t->nact = b;
        if (n != i)
            m->trig[n] = *t;
        n++;
    }
    m->ntrig = n;
    m->holdZone = ClampI(m->holdZone, 0, WFM_MAXID);
}

/* default mission */
static WmPoint *NewPoint(WmMission *m, int kind, const char *name, float x, float z, float r)
{
    WmPoint *p;
    int i, id = 1;
    if (m->npts >= WM_MAXPTS)
        return NULL;
    for (i = 0; i < m->npts; i++)
        if (m->pts[i].id >= id)
            id = m->pts[i].id + 1;
    p = &m->pts[m->npts++];
    memset(p, 0, sizeof(*p));
    p->id = id;
    p->kind = kind;
    CopyText(p->name, NEL(p->name), name, (int)strlen(name), 0);
    p->x = x;
    p->z = z;
    p->r = r;
    return p;
}

void Wm_Default(WmMission *m, const char *map, int mode)
{
    const WmPlace *pl = Wm_Place(map);
    float a[4];
    int i;
    char t[40];
    memset(m, 0, sizeof(*m));
    m->mode = mode == WM_SURVIVAL ? WM_SURVIVAL : WM_STORY;
    strcpy(m->name, mode == WM_SURVIVAL ? (g_de ? "Überleben" : "Survival") : (g_de ? "Neue Mission" : "New mission"));
    _snprintf(m->map, sizeof(m->map) - 1, "%s", map ? map : "");
    m->team = pl ? pl->west : 1;
    m->difficulty = 1;
    m->ap = 4000;
    m->apPerMin = 60;
    m->ta = 30;
    m->waves = 10;
    m->strength = 2;
    m->growth = 15;
    m->pause = 60;
    m->kinds = WK_INFANTRY | WK_VEHICLES | WK_TANKS | WK_AIR | WK_ARTILLERY;
    if (pl)
        NewPoint(m, WP_START, "Start", (float)pl->start[0], (float)pl->start[1], 30.0f);
    else {
        i = Map_Find(map ? map : "");
        if (i < 0 || !Map_Area(i, a)) {
            a[0] = a[1] = 0.0f;
            a[2] = a[3] = 1536.0f;
        }
        NewPoint(m, WP_START, "Start", (a[0] + a[2]) / 2, (a[1] + a[3]) / 2, 30.0f);
    }
    if (mode != WM_SURVIVAL || !pl)
        return;
    m->holdZone = NewPoint(m, WP_ZONE, g_de ? "Stellung" : "Position", (float)pl->hold[0], (float)pl->hold[1], (float)pl->hold[2])->id;
    for (i = 0; i < pl->nspawn; i++) {
        sprintf(t, g_de ? "Angriff %d" : "Attack %d", i + 1);
        NewPoint(m, WP_SPAWN, t, (float)pl->spawn[i][0], (float)pl->spawn[i][1], 30.0f);
    }
}

/* file format */
static const char *const k_mode[] = { "story", "survival" };
static const char *const k_team[] = { "us", "nato", "ussr" };
static const char *const k_pt[WP_COUNT] = { "start", "dropzone", "spawn", "zone", "way" };
static const char *const k_side[WS_COUNT] = { "player", "ally", "enemy" };
static const char *const k_order[WO_COUNT] = { "hold", "attack", "patrol", "hunt", "follow" };
static const char *const k_beh[WB_COUNT] = { "normal", "aggressive", "defensive", "flank" };
static const char *const k_arr[WA_COUNT] = { "stand", "airdrop" };
static const char *const k_cond[WC_COUNT] = { "start", "group_dead", "group_below", "player_in", "enemy_in", "player_holds",
                                              "player_dead", "wave_done", "trigger", "group_in" };
static const char *const k_act[WT_COUNT] = { "spawn", "order", "message", "objective_add", "objective_done", "objective_fail",
                                             "points", "ta_points", "strike", "timer", "camera", "win", "lose" };

static int s_lost;                      /* see Wm_Lost */
int Wm_Lost(void) { return s_lost; }

static int Word(const char *s, const char *const *tab, int n, int def)
{
    int i;
    for (i = 0; i < n; i++)
        if (!_stricmp(s, tab[i]))
            return i;
    if (def >= 0)
        s_lost++;
    return def;
}

static void AddText(Buf *b, const char *key, const char *s)
{
    Addf(b, "%s", key);
    for (; *s; s++) {
        if (*s == '\n')
            Add(b, "\\n", 2);
        else if (*s == '\\')
            Add(b, "\\\\", 2);
        else
            Add(b, s, 1);
    }
    Add(b, "\r\n", 2);
}

char *Wm_ToText(const WmMission *src, int *len)
{
    WmMission *m = (WmMission *)malloc(sizeof(*m));
    Buf b = { 0 };
    int i, k;
    if (!m)
        return NULL;
    *m = *src;
    Normalize(m);
    Addf(&b, "; World in Conflict - WicFix mission. Plain text, no program code.\r\n[wfm]\r\nversion=%d\r\nmode=%s\r\n", WFM_VERSION, k_mode[m->mode]);
    AddText(&b, "name=", m->name);
    AddText(&b, "author=", m->author);
    AddText(&b, "text=", m->text);
    AddText(&b, "map=", m->map);
    Addf(&b, "team=%s\r\ndifficulty=%d\r\npoints=%d\r\nincome=%d\r\ntacticalaid=%d\r\nallunits=%d\r\nallaid=%d\r\n", k_team[m->team - 1],
         m->difficulty, m->ap, m->apPerMin, m->ta, m->allUnits, m->allTa);
    if (m->mode == WM_SURVIVAL)
        Addf(&b, "\r\n[survival]\r\nwaves=%d\r\nstrength=%d\r\ngrowth=%d\r\npause=%d\r\nkinds=%d\r\nhold=%d\r\n", m->waves, m->strength,
             m->growth, m->pause, m->kinds, m->holdZone);
    if (m->mode == WM_SURVIVAL && m->extras)        /* only if used */
        Addf(&b, "extras=%d\r\n", m->extras);
    if (m->mode == WM_SURVIVAL && m->seed)
        Addf(&b, "seed=%d\r\n", m->seed);
    for (i = 0; i < m->npts; i++) {
        const WmPoint *p = &m->pts[i];
        Addf(&b, "\r\n[point]\r\nid=%d\r\nkind=%s\r\n", p->id, k_pt[p->kind]);
        AddText(&b, "name=", p->name);
        Addf(&b, "pos=%.2f %.2f %.2f\r\nradius=%.1f\r\n", p->x, p->y, p->z, p->r);
    }
    for (i = 0; i < m->ngroups; i++) {
        const WmGroup *g = &m->groups[i];
        Addf(&b, "\r\n[group]\r\nid=%d\r\n", g->id);
        AddText(&b, "name=", g->name);
        Addf(&b, "side=%s\r\nspawn=%d\r\ntarget=%d\r\norder=%s\r\nbehave=%s\r\narrive=%s\r\natstart=%d\r\n", k_side[g->side], g->spawn,
             g->target, k_order[g->order], k_beh[g->behave], k_arr[g->arrive], g->atStart);
        for (k = 0; k < g->nunits; k++)
            Addf(&b, "unit=%d %s\r\n", g->units[k].count, g->units[k].type);
    }
    for (i = 0; i < m->ntrig; i++) {
        const WmTrigger *t = &m->trig[i];
        Addf(&b, "\r\n[trigger]\r\nid=%d\r\n", t->id);
        AddText(&b, "name=", t->name);
        Addf(&b, "when=%s %d %d\r\nrepeat=%d\r\n", k_cond[t->cond], t->ref, t->n, t->repeat);
        for (k = 0; k < t->nact; k++) {
            const WmAction *a = &t->act[k];
            Addf(&b, "do=%s %d %d %d ", k_act[a->kind], a->ref, a->ref2, a->n);
            AddText(&b, "", a->text);
        }
    }
    free(m);
    if (b.bad) {
        free(b.p);
        return NULL;
    }
    if (len)
        *len = b.n;
    return b.p;
}

static int Num(const char *s, int def)
{
    char *e;
    long v;
    while (*s == ' ')
        s++;
    v = strtol(s, &e, 10);
    if (e == s)
        return def;
    return v < -1000000 ? -1000000 : v > 1000000 ? 1000000 : (int)v;
}

static float Flt(const char **s, float def)
{
    char *e;
    double v = strtod(*s, &e);
    if (e == *s)
        return def;
    *s = e;
    return _finite(v) && v > -1e6 && v < 1e6 ? (float)v : def;
}

/* first word of *s into w, *s behind it */
static void NextWord(const char **s, char *w, int cap)
{
    const char *p = *s;
    int n = 0;
    while (*p == ' ')
        p++;
    for (; *p && *p != ' '; p++)
        if (n < cap - 1)
            w[n++] = *p;
    w[n] = 0;
    *s = *p ? p + 1 : p;
}

static void TextVal(char *out, int cap, const char *s, int nl)
{
    char t[2048];
    int n = 0;
    for (; *s && n < NEL(t) - 1; s++) {
        if (*s == '\\' && s[1] == 'n') {
            t[n++] = '\n';
            s++;
        } else if (*s == '\\' && s[1] == '\\') {
            t[n++] = '\\';
            s++;
        } else
            t[n++] = *s;
    }
    CopyText(out, cap, t, n, nl);
}

static int Parts(const WmMission *m)
{
    int i, n = m->npts + m->ngroups + m->ntrig;
    for (i = 0; i < m->ngroups; i++)
        n += m->groups[i].nunits;
    for (i = 0; i < m->ntrig; i++)
        n += m->trig[i].nact;
    return n;
}

int Wm_FromText(WmMission *m, const char *text, int len, const wchar_t **err)
{
    enum { S_NONE, S_WFM, S_SURV, S_POINT, S_GROUP, S_TRIG, S_SKIP } sec = S_NONE;
    const char *p = text, *e, *end, *s;
    char ln[2048], w[64], *v;
    int n, seen = 0, version = 0;
    WmPoint *pt = NULL;
    WmGroup *g = NULL;
    WmTrigger *t = NULL;
    s_lost = 0;
    if (err)
        *err = TR(L"This file is not a WicFix mission", L"Diese Datei ist keine WicFix-Mission");
    if (!text || len <= 0 || len > WFM_MAXFILE || memchr(text, 0, len))
        return 0;
    end = text + len;
    if (len >= 3 && !memcmp(p, "\xEF\xBB\xBF", 3))
        p += 3;
    Wm_Default(m, "", WM_STORY);
    m->name[0] = 0;
    m->npts = 0;
    for (; p < end; p = e + 1) {
        e = (const char *)memchr(p, '\n', end - p);
        if (!e)
            e = end;
        n = (int)(e - p);
        if (n > NEL(ln) - 1) {
            n = NEL(ln) - 1;
            s_lost++;
        }
        memcpy(ln, p, n);
        while (n > 0 && (ln[n - 1] == '\r' || ln[n - 1] == ' ' || ln[n - 1] == '\t'))
            n--;
        ln[n] = 0;
        s = ln;
        while (*s == ' ' || *s == '\t')
            s++;
        if (!*s || *s == ';' || *s == '#')
            continue;
        if (*s == '[') {
            pt = NULL;
            g = NULL;
            t = NULL;
            sec = S_SKIP;
            if (!_stricmp(s, "[wfm]")) {
                sec = S_WFM;
                seen = 1;
            } else if (!_stricmp(s, "[survival]"))
                sec = S_SURV;
            else if (!_stricmp(s, "[point]") && m->npts < WM_MAXPTS) {
                sec = S_POINT;
                pt = &m->pts[m->npts++];
                memset(pt, 0, sizeof(*pt));
                pt->kind = -1;
                pt->r = 30.0f;
            } else if (!_stricmp(s, "[group]") && m->ngroups < WM_MAXGROUPS) {
                sec = S_GROUP;
                g = &m->groups[m->ngroups++];
                memset(g, 0, sizeof(*g));
                g->side = WS_ENEMY;
            } else if (!_stricmp(s, "[trigger]") && m->ntrig < WM_MAXTRIG) {
                sec = S_TRIG;
                t = &m->trig[m->ntrig++];
                memset(t, 0, sizeof(*t));
                t->cond = -1;
            } else
                s_lost++;
            if (!seen)
                return 0;
            continue;
        }
        v = strchr(ln, '=');
        if (!v) {
            s_lost++;
            continue;
        }
        *v++ = 0;
        while (*v == ' ')
            v++;
        for (n = (int)strlen(s); n > 0 && s[n - 1] == ' '; n--)
            ((char *)s)[n - 1] = 0;
#define KEY(k) (!_stricmp(s, k))
        switch (sec) {
        case S_WFM:
            if (KEY("version")) version = Num(v, 0);
            else if (KEY("mode")) m->mode = Word(v, k_mode, 2, WM_STORY);
            else if (KEY("name")) TextVal(m->name, NEL(m->name), v, 0);
            else if (KEY("author")) TextVal(m->author, NEL(m->author), v, 0);
            else if (KEY("text")) TextVal(m->text, NEL(m->text), v, 1);
            else if (KEY("map")) TextVal(m->map, NEL(m->map), v, 0);
            else if (KEY("team")) m->team = Word(v, k_team, 3, 0) + 1;
            else if (KEY("difficulty")) m->difficulty = Num(v, 1);
            else if (KEY("points")) m->ap = Num(v, m->ap);
            else if (KEY("income")) m->apPerMin = Num(v, 0);
            else if (KEY("tacticalaid")) m->ta = Num(v, m->ta);
            else if (KEY("allunits")) m->allUnits = Num(v, 0);
            else if (KEY("allaid")) m->allTa = Num(v, 0);
            else s_lost++;
            break;
        case S_SURV:
            if (KEY("waves")) m->waves = Num(v, m->waves);
            else if (KEY("strength")) m->strength = Num(v, m->strength);
            else if (KEY("growth")) m->growth = Num(v, m->growth);
            else if (KEY("pause")) m->pause = Num(v, m->pause);
            else if (KEY("kinds")) m->kinds = Num(v, m->kinds);
            else if (KEY("hold")) m->holdZone = Num(v, 0);
            else if (KEY("extras")) m->extras = Num(v, 0);
            else if (KEY("seed")) m->seed = Num(v, 0);
            else s_lost++;
            break;
        case S_POINT:
            if (KEY("id")) pt->id = Num(v, 0);
            else if (KEY("kind")) pt->kind = Word(v, k_pt, WP_COUNT, -1);
            else if (KEY("name")) TextVal(pt->name, NEL(pt->name), v, 0);
            else if (KEY("pos")) {
                s = v;
                pt->x = Flt(&s, 0.0f);
                pt->y = Flt(&s, 0.0f);
                pt->z = Flt(&s, 0.0f);
            } else if (KEY("radius")) {
                s = v;
                pt->r = Flt(&s, 30.0f);
            } else
                s_lost++;
            break;
        case S_GROUP:
            if (KEY("id")) g->id = Num(v, 0);
            else if (KEY("name")) TextVal(g->name, NEL(g->name), v, 0);
            else if (KEY("side")) g->side = Word(v, k_side, WS_COUNT, WS_ENEMY);
            else if (KEY("spawn")) g->spawn = Num(v, 0);
            else if (KEY("target")) g->target = Num(v, 0);
            else if (KEY("order")) g->order = Word(v, k_order, WO_COUNT, WO_HOLD);
            else if (KEY("behave")) g->behave = Word(v, k_beh, WB_COUNT, WB_NORMAL);
            else if (KEY("arrive")) g->arrive = Word(v, k_arr, WA_COUNT, WA_STAND);
            else if (KEY("atstart")) g->atStart = Num(v, 0);
            else if (KEY("unit") && g->nunits < WM_MAXUNITS) {
                s = v;
                NextWord(&s, w, NEL(w));
                g->units[g->nunits].count = Num(w, 0);
                NextWord(&s, w, NEL(g->units[0].type));
                strcpy(g->units[g->nunits++].type, w);
            } else
                s_lost++;
            break;
        case S_TRIG:
            if (KEY("id")) t->id = Num(v, 0);
            else if (KEY("name")) TextVal(t->name, NEL(t->name), v, 0);
            else if (KEY("when")) {
                s = v;
                NextWord(&s, w, NEL(w));
                t->cond = Word(w, k_cond, WC_COUNT, -1);
                NextWord(&s, w, NEL(w));
                t->ref = Num(w, 0);
                NextWord(&s, w, NEL(w));
                t->n = Num(w, 0);
            } else if (KEY("repeat")) t->repeat = Num(v, 0);
            else if (KEY("do") && t->nact < WM_MAXACT) {
                WmAction *a = &t->act[t->nact++];
                memset(a, 0, sizeof(*a));
                s = v;
                NextWord(&s, w, NEL(w));
                a->kind = Word(w, k_act, WT_COUNT, -1);
                NextWord(&s, w, NEL(w));
                a->ref = Num(w, 0);
                NextWord(&s, w, NEL(w));
                a->ref2 = Num(w, 0);
                NextWord(&s, w, NEL(w));
                a->n = Num(w, 0);
                TextVal(a->text, NEL(a->text), s, 1);
            } else
                s_lost++;
            break;
        default:
            break;
        }
    }
    if (!seen || version < 1)
        return 0;
    if (version > WFM_VERSION) {
        if (err)
            *err = TR(L"This mission was made with a newer WicFix", L"Diese Mission wurde mit einem neueren WicFix gemacht");
        return 0;
    }
    n = Parts(m);
    Normalize(m);
    s_lost += n - Parts(m);
    if (err)
        *err = NULL;
    return 1;
}

/* folder and files */
typedef HRESULT (WINAPI *FolderA_t)(HWND, int, HANDLE, DWORD, LPSTR);

/* The function behind the game's own import of SHGetFolderPathA */
static FolderA_t GameFolderFn(void)
{
    BYTE *b = (BYTE *)GetModuleHandleW(NULL);
    FolderA_t fn = NULL;
    __try {
        IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
        DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
        IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + rva);
        for (; rva && d->Name && !fn; d++) {
            IMAGE_THUNK_DATA *n, *f;
            if (_stricmp((char *)(b + d->Name), "shell32.dll") || !d->OriginalFirstThunk)
                continue;
            n = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk);
            f = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
            for (; n->u1.AddressOfData; n++, f++)
                if (!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) &&
                    !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, "SHGetFolderPathA")) {
                    fn = (FolderA_t)f->u1.Function;
                    break;
                }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fn = NULL;
    }
    if (!fn) {
        HMODULE h = LoadLibraryW(L"shell32.dll");
        fn = h ? (FolderA_t)GetProcAddress(h, "SHGetFolderPathA") : NULL;
    }
    return fn;
}

static wchar_t s_dir[MAX_PATH];

int Wm_Dir(wchar_t *out, int cap)
{
    char a[MAX_PATH] = "";
    wchar_t w[MAX_PATH];
    FolderA_t fn;
    if (!s_dir[0]) {
        fn = GameFolderFn();
        if (!fn || FAILED(fn(NULL, 5 /* CSIDL_PERSONAL */, NULL, 0, a)) || !a[0] ||
            !MultiByteToWideChar(CP_ACP, 0, a, -1, w, MAX_PATH) || wcslen(w) > MAX_PATH - 120)
            return 0;
        swprintf(s_dir, MAX_PATH, L"%ls\\World in Conflict\\WicFix\\Missions", w);
    }
    if (out && cap > 0) {
        wcsncpy(out, s_dir, cap - 1);
        out[cap - 1] = 0;
    }
    return 1;
}

static int MakeDirs(void)
{
    wchar_t t[MAX_PATH], *p;
    int n = 0;
    if (!Wm_Dir(t, MAX_PATH))
        return 0;
    for (p = t + wcslen(t); p > t && n < 2; p--)        /* WicFix and Missions */
        if (*p == L'\\')
            n++;
    p++;
    *p = 0;
    CreateDirectoryW(t, NULL);
    for (*p = L'\\', p++; ; p++)
        if (!*p || *p == L'\\') {
            wchar_t c = *p;
            *p = 0;
            CreateDirectoryW(t, NULL);
            if (!(*p = c))
                break;
        }
    return GetFileAttributesW(t) != INVALID_FILE_ATTRIBUTES;
}

int Wm_CleanName(const wchar_t *in, wchar_t out[64])
{
    static const wchar_t *const k_dev[] = { L"CON", L"PRN", L"AUX", L"NUL", L"COM", L"LPT" };
    int i, n = 0, k;
    for (; in && *in && n < 60; in++) {
        if (*in < 0x20 || *in == 0x7F || wcschr(L"<>:\"/\\|?*", *in) || (*in >= 0xD800 && *in <= 0xDFFF))
            continue;
        if (!n && (*in == L' ' || *in == L'.'))
            continue;
        out[n++] = *in;
    }
    while (n && (out[n - 1] == L' ' || out[n - 1] == L'.'))
        n--;
    out[n] = 0;
    for (i = 0; n && i < NEL(k_dev); i++) {
        k = 3 + (i >= 4 && out[3] >= L'0' && out[3] <= L'9');
        if (!_wcsnicmp(out, k_dev[i], 3) && (!out[k] || out[k] == L'.') && (i < 4 || k == 4)) {
            memmove(out + 1, out, (n + 1) * sizeof(wchar_t));
            out[0] = L'_';
            return 1;
        }
    }
    return n > 0;
}

static int PathOf(const wchar_t *name, wchar_t *path, int cap)
{
    wchar_t c[64], d[MAX_PATH];
    if (!Wm_CleanName(name, c) || !Wm_Dir(d, MAX_PATH))
        return 0;
    return _snwprintf(path, cap, L"%ls\\%ls.wfm", d, c) > 0;
}

static int ExampleIndex(const wchar_t *name)
{
    const wchar_t *t;
    int i;
    for (i = 0; Wm_Example(i, NULL, &t); i++)
        if (!wcscmp(t, name))
            return i;
    return -1;
}

static int __cdecl CmpName(const void *a, const void *b)
{
    return CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, (const wchar_t *)a, -1, (const wchar_t *)b, -1) - 2;
}

int Wm_List(wchar_t (*names)[64], int max)
{
    wchar_t d[MAX_PATH], c[64];
    const wchar_t *t;
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int n = 0, i, l, own = max;
    if (!names || max <= 0)
        return 0;
    for (i = 0; own > 1 && Wm_Example(i, NULL, &t); i++)
        own--;
    if (Wm_Dir(d, MAX_PATH - 8)) {
        wcscat(d, L"\\*.wfm");
        h = FindFirstFileW(d, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                l = (int)wcslen(fd.cFileName) - 4;
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || l < 1 || l > 60 || _wcsicmp(fd.cFileName + l, L".wfm"))
                    continue;
                fd.cFileName[l] = 0;
                if (Wm_CleanName(fd.cFileName, c) && !wcscmp(c, fd.cFileName))
                    wcscpy(names[n++], c);
            } while (n < own && FindNextFileW(h, &fd));
            FindClose(h);
        }
        qsort(names, n, sizeof(names[0]), CmpName);
    }
    for (i = 0; n < max && Wm_Example(i, NULL, &t); i++) {
        wcsncpy(names[n], t, 63);
        names[n++][63] = 0;
    }
    return n;
}

int Wm_Load(WmMission *m, const wchar_t *name, const wchar_t **err)
{
    wchar_t path[MAX_PATH];
    const wchar_t *why = NULL;
    HANDLE f;
    LARGE_INTEGER sz;
    DWORD got = 0;
    char *buf = NULL;
    int i, ok = 0;
    i = name ? ExampleIndex(name) : -1;
    if (i >= 0) {
        Wm_Example(i, m, NULL);
        if (err)
            *err = NULL;
        return 1;
    }
    if (!PathOf(name, path, MAX_PATH)) {
        if (err)
            *err = TR(L"Mission not found", L"Mission nicht gefunden");
        return 0;
    }
    f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        why = TR(L"Mission not found", L"Mission nicht gefunden");
    else {
        if (!GetFileSizeEx(f, &sz) || sz.QuadPart <= 0 || sz.QuadPart > WFM_MAXFILE)
            why = TR(L"This file is not a WicFix mission", L"Diese Datei ist keine WicFix-Mission");
        else if ((buf = (char *)malloc((size_t)sz.QuadPart)) == NULL || !ReadFile(f, buf, (DWORD)sz.QuadPart, &got, NULL))
            why = TR(L"The file cannot be read", L"Die Datei lässt sich nicht lesen");
        else
            ok = Wm_FromText(m, buf, (int)got, &why);
        CloseHandle(f);
    }
    free(buf);
    if (!ok)
        Log("Mission: %ls not loaded: %ls", path, why ? why : L"?");
    if (err)
        *err = why;
    return ok;
}

int Wm_Save(const WmMission *m, const wchar_t *name, const wchar_t **err)
{
    wchar_t path[MAX_PATH], tmp[MAX_PATH];
    const wchar_t *why = NULL;
    HANDLE f;
    DWORD put = 0;
    char *txt = NULL;
    int n = 0, ok;
    if (!PathOf(name, path, MAX_PATH - 4))
        why = TR(L"Please enter a name first", L"Gib zuerst einen Namen ein");
    else if (ExampleIndex(name) >= 0)
        why = TR(L"An example has this name", L"So heißt schon ein Beispiel");
    else if (!MakeDirs())
        why = TR(L"The folder cannot be created", L"Der Ordner lässt sich nicht anlegen");
    else if ((txt = Wm_ToText(m, &n)) == NULL)
        why = TR(L"Not enough memory", L"Nicht genug Speicher");
    else {
        swprintf(tmp, MAX_PATH, L"%ls.tmp", path);      /* first beside it */
        f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        ok = f != INVALID_HANDLE_VALUE;
        if (ok) {
            ok = WriteFile(f, txt, n, &put, NULL) && put == (DWORD)n;
            CloseHandle(f);
            if (ok)
                ok = MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING);
            if (!ok)
                DeleteFileW(tmp);
        }
        if (!ok)
            why = TR(L"The file cannot be written", L"Die Datei lässt sich nicht speichern");
    }
    free(txt);
    if (why)
        Log("Mission: not saved: %ls", why);
    else
        Log("Mission: saved, %d bytes", n);
    if (err)
        *err = why;
    return why == NULL;
}

int Wm_Delete(const wchar_t *name)
{
    wchar_t path[MAX_PATH];
    if (!name || ExampleIndex(name) >= 0 || !PathOf(name, path, MAX_PATH))
        return 0;
    return DeleteFileW(path) != 0;
}

/* check */
static int Men(const WmUnit *u)
{
    return u->count * (strstr(u->type, "_Squad_") ? 6 : 1);
}

static int Bad(wchar_t *why, int cap, const wchar_t *fmt, ...)
{
    va_list ap;
    if (why && cap > 0) {
        va_start(ap, fmt);
        _vsnwprintf(why, cap - 1, fmt, ap);
        va_end(ap);
        why[cap - 1] = 0;
    }
    return 0;
}

static int CheckNormal(const WmMission *m, wchar_t *why, int cap)
{
    wchar_t nm[48];
    float a[4];
    int i, k, j, map, starts = 0, zones = 0, men = 0;
    map = Map_Find(m->map);
    if (map < 0 || !Map_Get(map) || !Map_Get(map)->startable)
        return Bad(why, cap, TR(L"The map of this mission does not exist here", L"Die Karte dieser Mission gibt es hier nicht"));
    if (!Map_Area(map, a)) {
        a[0] = a[1] = 0.0f;
        a[2] = a[3] = 4096.0f;
    }
    for (i = 0; i < m->npts; i++) {
        const WmPoint *p = &m->pts[i];
        Wide(nm, NEL(nm), p->name);
        starts += p->kind == WP_START;
        zones += p->kind == WP_DROPZONE;
        if (p->x < a[0] || p->x > a[2] || p->z < a[1] || p->z > a[3])
            return Bad(why, cap, TR(L"The point \"%ls\" lies outside the map", L"Der Punkt „%ls“ liegt außerhalb der Karte"), nm);
    }
    if (starts != 1)
        return Bad(why, cap, starts ? TR(L"There may be only one start", L"Es darf nur einen Startpunkt geben")
                                    : TR(L"The start point is missing", L"Der Startpunkt fehlt"));
    if (zones > 1)
        return Bad(why, cap, TR(L"There may be only one drop zone", L"Es darf nur eine Landezone geben"));
    for (i = 0; i < m->ngroups; i++) {
        const WmGroup *g = &m->groups[i];
        Wide(nm, NEL(nm), g->name);
        if (!g->nunits)
            return Bad(why, cap, TR(L"The group \"%ls\" has no units", L"Die Gruppe „%ls“ hat keine Einheiten"), nm);
        for (k = 0; k < g->nunits; k++) {
            if (!Wm_UnitType(g->units[k].type))
                return Bad(why, cap, TR(L"The group \"%ls\" has a unit that does not exist", L"Die Gruppe „%ls“ hat eine Einheit, die es nicht gibt"), nm);
            if (g->atStart)
                men += Men(&g->units[k]);
        }
        if (g->spawn && !PointById(m, g->spawn))
            return Bad(why, cap, TR(L"The group \"%ls\" has no place to appear", L"Der Gruppe „%ls“ fehlt der Ort, an dem sie erscheint"), nm);
        if (g->side != WS_PLAYER && (g->order == WO_ATTACK || g->order == WO_PATROL || g->target) && !PointById(m, g->target))
            return Bad(why, cap, TR(L"The group \"%ls\" has no target", L"Der Gruppe „%ls“ fehlt das Ziel"), nm);
    }
    if (men > MAX_AT_START)
        return Bad(why, cap, TR(L"Too many units at the start (%d, at most %d)", L"Zu viele Einheiten am Anfang (%d, höchstens %d)"), men, MAX_AT_START);
    for (i = 0; i < m->ntrig; i++) {
        const WmTrigger *t = &m->trig[i];
        const WmTrigger *o;
        Wide(nm, NEL(nm), t->name);
        if (!t->nact)
            return Bad(why, cap, TR(L"The block \"%ls\" does nothing yet", L"Der Block „%ls“ macht noch nichts"), nm);
        if (((t->cond == WC_GROUP_DEAD || t->cond == WC_GROUP_BELOW) && !(t->cond == WC_GROUP_DEAD && t->ref == -1) && !GroupById(m, t->ref)) ||
            ((t->cond == WC_PLAYER_IN || t->cond == WC_ENEMY_IN || t->cond == WC_PLAYER_HOLDS) && !PointById(m, t->ref)) ||
            (t->cond == WC_GROUP_IN && (!GroupById(m, t->ref) || !PointById(m, t->n))) ||
            (t->cond == WC_TRIGGER && (!TrigById(m, t->ref) || t->ref == t->id)))
            return Bad(why, cap, TR(L"The block \"%ls\": the condition is incomplete", L"Beim Block „%ls“ ist die Bedingung unvollständig"), nm);
        if (t->cond == WC_WAVE_DONE && m->mode != WM_SURVIVAL)
            return Bad(why, cap, TR(L"The block \"%ls\" waits for a wave, but there are none", L"Der Block „%ls“ wartet auf eine Welle, es gibt aber keine"), nm);
        for (k = 0; k < t->nact; k++) {
            const WmAction *x = &t->act[k];
            int ok = 1;
            switch (x->kind) {
            case WT_SPAWN:         ok = GroupById(m, x->ref) != NULL; break;
            case WT_ORDER:         ok = GroupById(m, x->ref) != NULL && (PointById(m, x->ref2) || (!x->ref2 && x->n != WO_ATTACK && x->n != WO_PATROL)); break;
            case WT_MESSAGE:       ok = x->text[0] != 0; break;
            case WT_OBJECTIVE_ADD: ok = x->text[0] != 0 && (!x->ref || PointById(m, x->ref)); break;
            case WT_STRIKE:
            case WT_CAMERA:        ok = PointById(m, x->ref) != NULL; break;
            case WT_OBJECTIVE_DONE:
            case WT_OBJECTIVE_FAIL:
                o = TrigById(m, x->ref);
                for (ok = j = 0; o && j < o->nact; j++)
                    ok |= o->act[j].kind == WT_OBJECTIVE_ADD;
                break;
            }
            if (!ok)
                return Bad(why, cap, TR(L"The block \"%ls\": action %d is incomplete", L"Beim Block „%ls“ ist Aktion %d unvollständig"), nm, k + 1);
        }
    }
    if (m->mode == WM_SURVIVAL) {
        const WmPoint *z = PointById(m, m->holdZone);
        if (!m->kinds)
            return Bad(why, cap, TR(L"Choose at least one kind of enemy", L"Wähle mindestens eine Art von Gegnern"));
        if (m->holdZone && (!z || z->kind != WP_ZONE))
            return Bad(why, cap, TR(L"The zone to hold is missing", L"Die Zone, die du halten sollst, fehlt"));
    }
    return 1;
}

int Wm_Check(const WmMission *src, wchar_t *why, int cap)
{
    WmMission *m = (WmMission *)malloc(sizeof(*m));
    int ok;
    if (!m)
        return Bad(why, cap, TR(L"Not enough memory", L"Nicht genug Speicher"));
    *m = *src;
    Normalize(m);
    ok = CheckNormal(m, why, cap);
    free(m);
    return ok;
}

/* boot text */
static char *RuntimeSource(void)
{
    HMODULE mod = NULL;
    HRSRC r;
    HGLOBAL g;
    const char *s;
    char *out;
    DWORD n, i, k = 0;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&s_dir, &mod);
    r = FindResourceW(mod, L"WF_RT", MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    g = r ? LoadResource(mod, r) : NULL;
    s = g ? (const char *)LockResource(g) : NULL;
    n = r ? SizeofResource(mod, r) : 0;
    if (!s || !n || (out = (char *)malloc(n + 2)) == NULL)
        return NULL;
    for (i = 0; i < n; i++)
        if (s[i] != '\r')
            out[k++] = s[i];
    out[k++] = '\n';
    out[k] = 0;
    return out;
}

static void AddQuoted(Buf *b, const char *s)
{
    int cap = (int)strlen(s) * 4 + 8, n;
    char *t = (char *)malloc(cap);
    n = t ? Py_Quote(s, 0, t, cap) : 0;
    if (!n)
        b->bad = 1;
    else
        Add(b, t, n);
    free(t);
}

char *Wm_ToBoot(const WmMission *m, int gt)
{
    return Wm_ToBootEx(m, gt, 0, 0);
}

char *Wm_ToBootEx(const WmMission *src, int gt, int duo, int at)
{
    WmMission *m = (WmMission *)malloc(sizeof(*m));
    char *rt = RuntimeSource();
    const WmPlace *pl = Wm_Place(src->map);
    const WmPoint *st = NULL;
    Buf b = { 0 };
    float a[4];
    int i, k, map, spawns = 0;
    if (!m || !rt) {
        Log("Mission: the runtime is missing in version.dll");
        free(m);
        free(rt);
        return NULL;
    }
    *m = *src;
    Normalize(m);
    map = Map_Find(m->map);
    if (map < 0 || !Map_Area(map, a)) {
        a[0] = a[1] = 0.0f;
        a[2] = a[3] = 1536.0f;
    }
    Addf(&b, "import sys\ndef wf_load(src):\n    m = type(sys)('wf_rt')\n    exec compile(src, 'wf_rt.py', 'exec') in m.__dict__\n"
             "    sys.modules['wf_rt'] = m\n    return m\nwf_load(");
    AddQuoted(&b, rt);
    Addf(&b, ").boot({\n'mode': %d, 'team': %d, 'west': %d, 'diff': %d, 'ap': %d, 'inc': %d, 'ta': %d, 'allTa': %d, 'gt': %d,\n", m->mode,
         m->team, pl ? pl->west : m->team == 2 ? 2 : 1, m->difficulty, m->ap, m->apPerMin, m->ta, m->allTa, gt != 0);
    Addf(&b, "'waves': %d, 'strength': %d, 'growth': %d, 'pause': %d, 'kinds': %d, 'hold': %d,\n", m->waves, m->strength, m->growth,
         m->pause, m->kinds, m->holdZone);
    if (m->mode == WM_SURVIVAL && (m->extras || m->seed))
        Addf(&b, "'extras': %d, 'seed': %d,\n", m->extras, m->seed);
    if (duo || at > 0)
        Addf(&b, "'duo': %d, 'at': %d,\n", duo != 0, at > 0 ? at : 0);
    Addf(&b, "'area': (%.1f, %.1f, %.1f, %.1f),\n'pts': [\n", a[0], a[1], a[2], a[3]);
    for (i = 0; i < m->npts; i++) {
        const WmPoint *p = &m->pts[i];
        if (p->kind == WP_START && !st)
            st = p;
        spawns += p->kind == WP_SPAWN;
        Addf(&b, "(%d, %d, %.2f, %.2f, %.2f, %.1f),\n", p->id, p->kind, p->x, p->y, p->z, p->r);
    }
    Addf(&b, "],\n'spawns': [");
    if (m->mode == WM_SURVIVAL && !spawns && pl && st)
        for (i = 0; i < pl->nspawn; i++) {
            float dx = pl->spawn[i][0] - st->x, dz = pl->spawn[i][1] - st->z;
            if (dx * dx + dz * dz > 250.0f * 250.0f)
                Addf(&b, "(%d.0, 0.0, %d.0), ", pl->spawn[i][0], pl->spawn[i][1]);
        }
    Addf(&b, "],\n'groups': [\n");
    for (i = 0; i < m->ngroups; i++) {
        const WmGroup *g = &m->groups[i];
        Addf(&b, "(%d, %d, %d, %d, %d, %d, %d, %d, [", g->id, g->side, g->spawn, g->target, g->order, g->behave, g->arrive, g->atStart);
        for (k = 0; k < g->nunits; k++) {
            const WmUnitType *t = Wm_UnitType(g->units[k].type);
            if (!t)
                continue;
            Addf(&b, "(");
            AddQuoted(&b, t->key);
            Addf(&b, ", %d), ", g->units[k].count);
        }
        Addf(&b, "]),\n");
    }
    Addf(&b, "],\n'trig': [\n");
    for (i = 0; i < m->ntrig; i++) {
        const WmTrigger *t = &m->trig[i];
        Addf(&b, "(%d, %d, %d, %d, %d, [", t->id, t->cond, t->ref, t->n, t->repeat);
        for (k = 0; k < t->nact; k++)
            Addf(&b, "(%d, %d, %d, %d), ", t->act[k].kind, t->act[k].ref, t->act[k].ref2, t->act[k].n);
        Addf(&b, "]),\n");
    }
    Addf(&b, "],\n})\n");
    free(m);
    free(rt);
    if (b.bad) {
        free(b.p);
        return NULL;
    }
    return b.p;
}

/* running mission */
/* message codes of wf_rt.py (M_*) */
enum { WFM_TEXT = 1, WFM_WAVE, WFM_WAVE_DONE, WFM_NO_UNITS, WFM_ZONE_LOST, WFM_ZONE_BACK, WFM_LAST_WAVE, WFM_NEXT, WFM_BOSS,
       WFM_BOSS_DEAD, WFM_SUPPLY };
#define WF_BIG   256
#define WF_ELITE 512
#define WF_DIRS(b) ((b) >> 16 & 255)    /* bit 0 = north, 1 = north-east ... clockwise */
enum { R_NONE, R_WAIT , R_LOAD, R_RUN };

static WmMission s_m;
static int s_run;                       /* R_* */
static WmStatus s_stat;
static DWORD s_t0, s_tPoll, s_tEnd;
static int s_gt;
static int s_stamp, s_ack, s_errSeen, s_fails, s_maxLeft, s_pauseMax, s_scored, s_hint, s_hudOn;
static int s_at;
static int s_next;
static int s_two;
static int s_mateOn;
static char s_line[160];
static DWORD s_tLine;

const WmStatus *Wm_Status(void) { return &s_stat; }
const WmMission *Wm_Current(void) { return &s_m; }
int Wm_Playing(void) { return s_run >= R_LOAD; }

static void Hud(const wchar_t *a, const wchar_t *b, float bar)
{
    if (s_hudOn || a[0] || b[0])
        Menu_SetHud(a, b, bar);
    s_hudOn = a[0] || b[0];
}

static int RegisterTexts(void)
{
    char key[32];
    wchar_t t[256];
    int i, k, ok = 1;
    Gt_Clear();
    if (s_m.mode == WM_SURVIVAL) {
        if (s_m.waves)
            swprintf(t, NEL(t), TR(L"Survive %d waves", L"Überlebe %d Wellen"), s_m.waves);
        else
            wcscpy(t, TR(L"Hold out as long as you can", L"Halte so lange durch, wie du kannst"));
        ok = Gt_Objective("WF_SURV", t, TR(L"Between the waves you get new points. Call reinforcements in time.",
                                           L"Zwischen den Wellen bekommst du neue Punkte. Ruf rechtzeitig Verstärkung."));
        if (s_m.holdZone)
            ok &= Gt_Objective("WF_HOLD", TR(L"Hold the position", L"Halte die Stellung"),
                               TR(L"If the enemy stands there for 30 seconds without you, you have lost.",
                                  L"Steht der Gegner dort 30 Sekunden lang ohne dich, hast du verloren."));
        for (i = 0; ok && i < 10 && (s_m.extras & WX_BOSS); i++) {
            sprintf(key, "WF_BOSS_%d", i);
            ok &= Gt_Objective(key, TR(L"Destroy the elite units", L"Zerstöre die Elite-Einheiten"),
                               TR(L"They are marked on the map. They take much more than other units. After this wave you get a supply drop.",
                                  L"Sie sind auf der Karte markiert. Sie halten viel mehr aus als andere. Nach dieser Welle kommt Nachschub."));
        }
    }
    for (i = 0; ok && i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++)
            if (s_m.trig[i].act[k].kind == WT_OBJECTIVE_ADD) {
                sprintf(key, "WF_%d_%d", s_m.trig[i].id, k);
                Wide(t, NEL(t), s_m.trig[i].act[k].text);
                ok &= Gt_Objective(key, t, t);
            }
    return ok;
}

/* The second at which the clock alone ends the mission, -1 = never */
static int ClockEnd(const WmMission *m)
{
    int at[WM_MAXTRIG], i, k, n, res = -1;
    for (i = 0; i < m->ntrig; i++)
        at[i] = m->trig[i].cond == WC_START ? m->trig[i].n : -1;
    for (n = 0; n < m->ntrig; n++)
        for (i = 0; i < m->ntrig; i++)
            for (k = 0; at[i] < 0 && m->trig[i].cond == WC_TRIGGER && k < m->ntrig; k++)
                if (m->trig[k].id == m->trig[i].ref && at[k] >= 0)
                    at[i] = at[k] + m->trig[i].n;
    for (i = 0; i < m->ntrig; i++)
        for (k = 0; at[i] >= 0 && k < m->trig[i].nact; k++)
            if ((m->trig[i].act[k].kind == WT_WIN || m->trig[i].act[k].kind == WT_LOSE) && (res < 0 || at[i] < res))
                res = at[i];
    return res;
}

static int Play(const WmMission *m, int at, int two, const wchar_t **err);
int Wm_Play(const WmMission *m, const wchar_t **err) { return Play(m, 0, 0, err); }
int Wm_HostLan(const WmMission *m, const wchar_t **err) { return Play(m, 0, 1, err); }

int Wm_PlayAt(const WmMission *m, int sec, const wchar_t **err)
{
    static wchar_t why[160];
    int end;
    if (m->mode == WM_SURVIVAL)
        sec = sec < 2000 ? 0 : sec / 1000 * 1000;       /* wave 1 = from the beginning */
    else if (sec > 0 && (end = ClockEnd(m)) >= 0 && sec >= end) {
        swprintf(why, NEL(why), TR(L"This mission is already over after %d:%02d minutes", L"Diese Mission ist nach %d:%02d Minuten schon zu Ende"),
                 end / 60, end % 60);
        if (err)
            *err = why;
        return 0;
    }
    return Play(m, sec > 0 ? sec : 0, 0, err);
}

static int Play(const WmMission *m, int at, int two, const wchar_t **err)
{
    static wchar_t why[160];
    static WmMission old;
    const wchar_t *r = NULL;
    char *boot;
    int ok;
    if (err)
        *err = why;
    if (!Wm_Check(m, why, NEL(why)))
        return 0;
    old = s_m;
    if (m != &s_m)
        s_m = *m;
    Normalize(&s_m);
    s_gt = RegisterTexts();
    boot = Wm_ToBootEx(&s_m, s_gt, two, at);
    if (!boot) {
        wcscpy(why, TR(L"The mission cannot be started", L"Die Mission lässt sich nicht starten"));
        return 0;
    }
    Log("Mission: \"%s\" on %s, %s, %d points, %d groups, %d blocks, own texts %s%s", s_m.name, s_m.map, k_mode[s_m.mode], s_m.npts,
        s_m.ngroups, s_m.ntrig, s_gt ? "yes" : "no", two ? ", for two" : "");
    ok = (two ? Map_HostOwn : Map_Start)(s_m.map, s_m.difficulty, s_m.team == 3 ? 2 : 1, boot, &r);
    free(boot);
    if (!ok) {
        wcsncpy(why, r ? r : TR(L"Not possible right now", L"Gerade nicht möglich"), NEL(why) - 1);
        s_m = old;
        Gt_Clear();
        if (s_run != R_NONE)
            RegisterTexts();
        return 0;
    }
    if (s_run == R_RUN && !s_scored && s_stat.done > 0 && old.mode == WM_SURVIVAL && !s_at)
        Survival_Result(&old, &s_stat, 0);
    s_at = at;
    s_two = two;
    s_mateOn = 0;
    memset(&s_stat, 0, sizeof(s_stat));
    s_run = R_WAIT;
    s_t0 = GetTickCount();
    if (err)
        *err = NULL;
    return 1;
}

static void Score(int won)
{
    if (s_scored)
        return;
    s_scored = 1;
    if (s_m.mode == WM_SURVIVAL && !s_at)
        Survival_Result(&s_m, &s_stat, won);
}

static void Clean(void)
{
    if (s_run == R_RUN && s_stat.done > 0)
        Score(0);
    s_run = R_NONE;
    s_stat.playing = 0;
    Hud(L"", L"", -1.0f);
    Cheat_OverrideClear();
    Gt_Clear();
    Log("Mission: left");
}

void Wm_Stop(void)
{
    if (s_run < R_LOAD)
        return;
    Map_Leave();
}

static void ResetRun(int stamp)
{
    memset(&s_stat, 0, sizeof(s_stat));
    s_stat.playing = 1;
    s_stamp = stamp;
    s_stat.elite = -1;
    s_ack = s_errSeen = s_maxLeft = s_pauseMax = s_scored = s_hint = s_next = 0;
    s_line[0] = 0;
}

static void KindText(wchar_t *out, int cap, int kinds, int most)
{
    static const struct { int bit; const wchar_t *t[2]; } k[] = {
        { WK_TANKS, { L"tanks", L"Panzer" } }, { WK_AIR, { L"helicopters", L"Hubschrauber" } }, { WK_ARTILLERY, { L"artillery", L"Artillerie" } },
        { WK_VEHICLES, { L"light vehicles", L"leichte Fahrzeuge" } }, { WK_INFANTRY, { L"infantry", L"Fußtruppen" } } };
    int i, n = 0, all = 0;
    out[0] = 0;
    for (i = 0; i < NEL(k); i++)
        all += (kinds & k[i].bit) != 0;
    if (most && all > most)
        all = most;
    for (i = 0; i < NEL(k) && n < all; i++)
        if (kinds & k[i].bit) {
            _snwprintf(out + wcslen(out), cap - 1 - wcslen(out), L"%ls%ls", !n ? L"" : n + 1 == all ? TR(L" and ", L" und ") : L", ", k[i].t[g_de != 0]);
            out[cap - 1] = 0;
            n++;
        }
}

/* "from the north and the east", "from several sides (north, east, south)" */
static void WayText(wchar_t *out, int cap, int dirs, int brief)
{
    static const wchar_t *const k[8][2] = { { L"the north", L"Norden" }, { L"the north-east", L"Nordosten" }, { L"the east", L"Osten" },
        { L"the south-east", L"Südosten" }, { L"the south", L"Süden" }, { L"the south-west", L"Südwesten" }, { L"the west", L"Westen" },
        { L"the north-west", L"Nordwesten" } };
    const wchar_t *d[8];
    int i, n = 0;
    for (i = 0; i < 8; i++)
        if (dirs >> i & 1)
            d[n++] = k[i][g_de != 0];
    out[0] = 0;
    if (n == 1)
        _snwprintf(out, cap - 1, TR(L"from %ls", L"von %ls"), d[0]);
    else if (n == 2)
        _snwprintf(out, cap - 1, TR(L"from %ls and %ls", L"von %ls und %ls"), d[0], d[1]);
    else if (n > 2) {
        wcsncpy(out, TR(L"from several sides", L"von mehreren Seiten"), cap - 1);
        for (i = 0; !brief && i < n; i++) {
            out[cap - 1] = 0;
            _snwprintf(out + wcslen(out), cap - 1 - wcslen(out), L"%ls%ls%ls", i ? L", " : L" (", d[i] + (g_de ? 0 : 4), i + 1 == n ? L")" : L"");
        }
    }
    out[cap - 1] = 0;
}

static const wchar_t *EliteName(int i)
{
    static const wchar_t *const k[10][2] = { { L"Iron Hammer", L"Eiserner Hammer" }, { L"Red Bear", L"Roter Bär" }, { L"Steel Fist", L"Stahlfaust" },
        { L"Thunder", L"Donner" }, { L"Winter Wolf", L"Winterwolf" }, { L"Black Storm", L"Schwarzer Sturm" }, { L"Old Guard", L"Alte Garde" },
        { L"Viper", L"Viper" }, { L"Night Owl", L"Nachteule" }, { L"Scythe", L"Sense" } };
    return k[(i % 10 + 10) % 10][g_de != 0];
}

static void Say(int goal, int id, const char *text)
{
    wchar_t t[256];
    int n, ok;
    Wide(t, NEL(t), text);
    if (goal) {
        Menu_Toast(9000, 0, TR(L"New goal: %ls", L"Neues Ziel: %ls"), t);
        return;
    }
    n = (int)wcslen(t);
    if (s_mateOn)
        Sp_Enter();
    ok = Gt_Message(t, TR(L"Radio", L"Funk"), NULL, NULL, 4.0f + n * 0.06f, 9000 + id);
    if (s_mateOn)
        Sp_Leave();
    if (!ok)
        Menu_Toast(4000 + n * 60, 0, L"%ls", t);
}

static void Message(int code, int a, int b)
{
    wchar_t t[256], kinds[96], way[128];
    const WmTrigger *tr;
    int n;
    switch (code) {
    case WFM_TEXT:
        tr = TrigById(&s_m, a);
        if (tr && b >= 0 && b < tr->nact)
            Say(tr->act[b].kind == WT_OBJECTIVE_ADD, a, tr->act[b].text);
        break;
    case WFM_WAVE:
    case WFM_LAST_WAVE:
        kinds[0] = 0;
        if (b & WK_AIR)
            wcscat(kinds, TR(L", with helicopters", L", mit Hubschraubern"));
        if (b & WK_ARTILLERY)
            wcscat(kinds, TR(L", with artillery", L", mit Artillerie"));
        if (code == WFM_LAST_WAVE)
            Menu_Toast(6000, 1, TR(L"Wave %d is the last one%ls!", L"Welle %d ist die letzte%ls!"), a, kinds);
        else if (b & WF_ELITE)
            Menu_Toast(6000, 1, TR(L"Wave %d: elite units are coming%ls!", L"Welle %d: Elite-Einheiten kommen%ls!"), a, kinds);
        else if (b & WF_BIG)
            Menu_Toast(6000, 1, TR(L"Wave %d: a big attack%ls", L"Welle %d: ein großer Angriff%ls"), a, kinds);
        else
            Menu_Toast(5000, 0, TR(L"Wave %d is coming%ls", L"Welle %d kommt%ls"), a, kinds);
        break;
    case WFM_WAVE_DONE:
        Menu_Toast(6000, 0, TR(L"Wave %d beaten. %d points for you.", L"Welle %d geschafft. Du bekommst %d Punkte."), a, b);
        break;
    case WFM_NO_UNITS:
        Menu_Toast(6000, 1, TR(L"You have no units left! Call reinforcements.", L"Du hast keine Einheiten mehr! Ruf Verstärkung."));
        break;
    case WFM_ZONE_LOST:
        Menu_Toast(6000, 1, TR(L"The enemy is in your position! %d seconds left.", L"Der Gegner steht in deiner Stellung! Noch %d Sekunden."), a);
        break;
    case WFM_ZONE_BACK:
        Menu_Toast(4000, 0, TR(L"Position retaken", L"Stellung zurückerobert"));
        break;
    case WFM_NEXT:
        s_next = b;
        KindText(kinds, NEL(kinds), b, 0);
        WayText(way, NEL(way), WF_DIRS(b), 0);
        if (b & WF_ELITE)
            Menu_Toast(9000, 1, TR(L"Next wave (%d): elite units, plus %ls, %ls. After it you get a supply drop.",
                                   L"Nächste Welle (%d): Elite-Einheiten, dazu %ls, %ls. Danach kommt Nachschub."), a, kinds, way);
        else
            Menu_Toast(8000, 0, TR(L"Next wave (%d): %ls %ls", L"Nächste Welle (%d): %ls %ls"), a, kinds, way);
        break;
    case WFM_BOSS:
        t[0] = 0;
        for (n = 0; n < (b >> 8 & 15); n++)
            _snwprintf(t + wcslen(t), NEL(t) - 1 - wcslen(t), L"%ls%ls", !n ? L"" : n + 1 == (b >> 8 & 15) ? TR(L" and ", L" und ") : L", ", EliteName((b & 255) + n));
        t[NEL(t) - 1] = 0;
        Menu_Toast(9000, 1, TR(L"Elite: %ls. They are marked on the map and take a lot.", L"Elite: %ls. Sie sind auf der Karte markiert und halten viel aus."), t);
        break;
    case WFM_BOSS_DEAD:
        if (b > 0)
            Menu_Toast(5000, 0, TR(L"%ls is destroyed, %d left", L"%ls ist zerstört, noch %d"), EliteName(a), b);
        else
            Menu_Toast(6000, 0, TR(L"%ls is destroyed. That was the last of the elite!", L"%ls ist zerstört. Das war der Letzte der Elite!"), EliteName(a));
        break;
    case WFM_SUPPLY:
        Menu_Toast(9000, 0, TR(L"Supply drop: new units land at your drop zone, %d points, %d for tactical aid, all units repaired.",
                               L"Nachschub: Neue Einheiten landen in deiner Landezone, %d Punkte, %d Hilfspunkte, alle Einheiten repariert."), a, b);
        break;
    }
}

static void Clock(wchar_t *out, int secs)
{
    swprintf(out, 16, L"%d:%02d", secs / 60, secs % 60);
}

static void ShowHud(int kind, int secs, int dead, int zone)
{
    wchar_t a[64] = L"", b[96] = L"", c[16], kinds[64], way[64];
    float bar = -1.0f;
    Clock(c, secs);
    if (s_m.mode == WM_SURVIVAL) {
        if (!s_stat.wave)
            wcscpy(a, TR(L"Get ready", L"Mach dich bereit"));
        else if (s_stat.waves)
            swprintf(a, NEL(a), TR(L"Wave %d of %d", L"Welle %d von %d"), s_stat.wave, s_stat.waves);
        else
            swprintf(a, NEL(a), TR(L"Wave %d", L"Welle %d"), s_stat.wave);
        if (kind == 1) {
            if (secs > s_pauseMax)
                s_pauseMax = secs;
            s_maxLeft = 0;
            swprintf(b, NEL(b), s_stat.wave ? TR(L"Next wave in %ls", L"Nächste Welle in %ls") : TR(L"First wave in %ls", L"Erste Welle in %ls"), c);
            if (s_next) {
                KindText(kinds, NEL(kinds), s_next, 2);
                WayText(way, NEL(way), WF_DIRS(s_next), 1);
                swprintf(b, NEL(b), s_next & WF_ELITE ? TR(L"In %ls: elite, %ls %ls", L"In %ls: Elite, %ls %ls") : TR(L"In %ls: %ls %ls", L"In %ls: %ls %ls"),
                         c, kinds, way);
            }
            if (s_pauseMax > 0)
                bar = 1.0f - (float)secs / s_pauseMax;
        } else {
            s_pauseMax = 0;
            s_next = 0;
            if (s_stat.left > s_maxLeft)
                s_maxLeft = s_stat.left;
            if (s_stat.left > 0)
                swprintf(b, NEL(b), s_stat.left == 1 ? TR(L"%d enemy left", L"Noch %d Gegner") : TR(L"%d enemies left", L"Noch %d Gegner"), s_stat.left);
            if (s_stat.elite >= 0)
                swprintf(b + wcslen(b), NEL(b) - wcslen(b), TR(L", elite: %d %%", L", Elite: %d %%"), s_stat.elite);
            if (s_maxLeft > 0)
                bar = 1.0f - (float)s_stat.left / s_maxLeft;
        }
    }
    if (kind == 2) {
        if (a[0])
            swprintf(b, NEL(b), TR(L"Time left: %ls", L"Noch %ls"), c);
        else
            swprintf(a, NEL(a), TR(L"Time left: %ls", L"Noch %ls"), c);
    }
    if (zone >= 0)
        swprintf(b, NEL(b), TR(L"Position lost in %d s!", L"Stellung verloren in %d Sek.!"), zone);
    else if (dead >= 0)
        swprintf(b, NEL(b), TR(L"No units left: %d s", L"Keine Einheiten mehr: noch %d Sek."), dead);
    Hud(a, b, bar);
}

static void Over(void)
{
    s_tEnd = GetTickCount();
    Hud(L"", L"", -1.0f);
    Score(s_stat.phase == 2);
    Log("Mission: %s, %d waves beaten%s", s_stat.phase == 2 ? "won" : "lost", s_stat.done, s_stat.cheats ? ", with cheats" : "");
    if (s_m.mode == WM_SURVIVAL && !s_m.waves)
        Menu_Toast(10000, 0, TR(L"It is over. You beat %d waves.", L"Es ist vorbei. Du hast %d Wellen geschafft."), s_stat.done);
    else if (s_stat.phase == 2)
        Menu_Toast(10000, 0, s_m.mode == WM_SURVIVAL ? TR(L"You made it! All %d waves beaten.", L"Geschafft! Alle %d Wellen besiegt.")
                                                     : TR(L"Mission won!", L"Mission gewonnen!"), s_stat.done);
    else if (s_m.mode == WM_SURVIVAL)
        Menu_Toast(10000, 1, TR(L"Lost. You beat %d of %d waves.", L"Verloren. Du hast %d von %d Wellen geschafft."), s_stat.done, s_m.waves);
    else if (s_mateOn)
        Menu_Toast(10000, 1, TR(L"Mission lost.", L"Mission verloren."));
    else
        Menu_Toast(10000, 1, TR(L"Mission lost. With Esc and Restart you can try again.", L"Mission verloren. Mit Esc und Neustart kannst du es noch einmal versuchen."));
}

/* for two, host */
static int Mates(DWORD *ip, int max)
{
    return s_two && Coop_Own() ? Coop_MatePlayers(ip, max) : 0;
}

static void Tell(const DWORD *ip, int n, const char *fmt, ...)
{
    char c[170];
    va_list ap;
    int i;
    va_start(ap, fmt);
    _vsnprintf(c, sizeof(c) - 1, fmt, ap);
    va_end(ap);
    c[sizeof(c) - 1] = 0;
    for (i = 0; i < n; i++)
        Story_Command(ip[i], c);
}

static void TellText(const DWORD *ip, int n, const char *text)
{
    int k = 0;
    do {
        Tell(ip, n, "wf!xt %d %.140s", k > 0, text + k);
        k += 140;
    } while (k < (int)strlen(text));
}

void Wm_MateBegin(DWORD ip)
{
    int i, k, n = 0;
    if (!s_two)
        return;
    Tell(&ip, 1, "wf!xbegin %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", s_m.mode, s_m.waves, s_m.holdZone != 0, s_m.extras, s_m.team,
         s_m.difficulty, s_m.strength, s_m.growth, s_m.pause, s_m.kinds, s_m.ap, s_m.ta, s_m.allUnits, s_m.allTa, !strcmp(s_m.author, "WicFix"));
    for (i = 0; s_gt && i < s_m.ntrig; i++)
        for (k = 0; k < s_m.trig[i].nact; k++)
            if (s_m.trig[i].act[k].kind == WT_OBJECTIVE_ADD) {
                TellText(&ip, 1, s_m.trig[i].act[k].text);
                Tell(&ip, 1, "wf!xgoal %d %d", s_m.trig[i].id, k);
                n++;
            }
    if (s_line[0])
        Tell(&ip, 1, "%s", s_line);
    Log("Mission: the partner's game knows the mission (%d goals)", n);
}

void Wm_MateRestart(void)
{
    DWORD ip[15];
    int i, n = Coop_MatePlayers(ip, NEL(ip));
    for (i = 0; i < n; i++)
        Story_Now(ip[i], "wf!xagain");
}

static void TellMessage(int code, int a, int b)
{
    DWORD ip[15];
    const WmTrigger *tr;
    int n = Mates(ip, NEL(ip));
    if (!n)
        return;
    if (code != WFM_TEXT) {
        Tell(ip, n, "wf!xmsg %d %d %d", code, a, b);
        return;
    }
    tr = TrigById(&s_m, a);
    if (!tr || b < 0 || b >= tr->nact)
        return;
    TellText(ip, n, tr->act[b].text);
    Tell(ip, n, "wf!xsay %d %d", tr->act[b].kind == WT_OBJECTIVE_ADD, a);
}

static void TellLine(const int *v)
{
    DWORD ip[15], now = GetTickCount();
    char c[160];
    int n = Mates(ip, NEL(ip));
    _snprintf(c, sizeof(c) - 1, "wf!xhud %d %d %d %d %d %d %d %d %d %d %d %d %d %d", v[1], v[2], v[3], v[4], v[7], v[5], v[6], v[8], v[9], v[13],
              v[12], v[14], s_stat.cheats, s_next);
    c[sizeof(c) - 1] = 0;
    if (!strcmp(c, s_line) && now - s_tLine < 5000)
        return;
    strcpy(s_line, c);
    s_tLine = now;
    if (n)
        Tell(ip, n, "%s", c);
}

static int PartnerCheats(void)
{
    int k;
    for (k = 0; k < MC_COUNT; k++)
        if (k != MC_VIEW && k != MC_ZOOM && k != MC_CAMERA && CoCheat_On(k))
            return 1;
    return 0;
}

/* for two, partner */
static char s_text[256];

void Wm_MateEnd(void)
{
    if (!s_mateOn)
        return;
    if (s_stat.done > 0)
        Score(s_stat.phase == 2);
    s_mateOn = 0;
    Hud(L"", L"", -1.0f);
    Gt_Clear();
}

/* All of it comes from the host's WicFix over the network */
int Wm_MateCommand(const char *c)
{
    int v[15], old;
    char key[32];
    wchar_t t[256];
    if (!strncmp(c, "xbegin ", 7)) {
        if (sscanf(c + 7, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9],
                   &v[10], &v[11], &v[12], &v[13], &v[14]) != 15 || s_run != R_NONE)
            return 1;
        memset(&s_m, 0, sizeof(s_m));
        if (!Map_Current(s_m.map, sizeof(s_m.map)))
            s_m.map[0] = 0;
        s_m.mode = v[0], s_m.waves = v[1], s_m.extras = v[3], s_m.team = v[4], s_m.difficulty = v[5], s_m.strength = v[6], s_m.growth = v[7];
        s_m.pause = v[8], s_m.kinds = v[9], s_m.ap = v[10], s_m.ta = v[11], s_m.allUnits = v[12], s_m.allTa = v[13];
        if (v[14])
            strcpy(s_m.author, "WicFix");
        Normalize(&s_m);
        s_m.holdZone = v[2] != 0;
        ResetRun(0);
        s_stat.playing = 0;
        s_stat.duo = 1;
        s_at = s_two = 0;
        s_mateOn = 1;
        s_text[0] = 0;
        Log("Mission: %s for two, own texts %s", k_mode[s_m.mode], RegisterTexts() ? "yes" : "no");
        return 1;
    }
    if (!strcmp(c, "xagain")) {
        Log("Mission: the host starts it again");
        End_Again();
        return 1;
    }
    if (!s_mateOn)
        return 1;
    if (!strncmp(c, "xt ", 3) && (c[3] == '0' || c[3] == '1') && c[4] == ' ') {
        if (c[3] == '0')
            s_text[0] = 0;
        strncat(s_text, c + 5, sizeof(s_text) - 1 - strlen(s_text));
    } else if (!strncmp(c, "xgoal ", 6)) {
        if (sscanf(c + 6, "%d %d", &v[0], &v[1]) == 2 && v[0] > 0 && v[0] <= WFM_MAXID && v[1] >= 0 && v[1] < WM_MAXACT) {
            sprintf(key, "WF_%d_%d", v[0], v[1]);
            Wide(t, NEL(t), s_text);
            Gt_Objective(key, t, t);
        }
    } else if (!strncmp(c, "xsay ", 5)) {
        if (sscanf(c + 5, "%d %d", &v[0], &v[1]) == 2 && s_text[0])
            Say(v[0], ClampI(v[1], 0, WFM_MAXID), s_text);
    } else if (!strncmp(c, "xmsg ", 5)) {
        if (sscanf(c + 5, "%d %d %d", &v[0], &v[1], &v[2]) == 3 && v[0] != WFM_TEXT)
            Message(v[0], v[1], v[2]);
    } else if (!strncmp(c, "xhud ", 5)) {
        if (sscanf(c + 5, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10],
                   &v[11], &v[12], &v[13]) != 14)
            return 1;
        old = s_stat.phase;
        s_stat.phase = ClampI(v[0], 0, 3);
        s_stat.wave = ClampI(v[1], 0, 9999);
        s_stat.waves = ClampI(v[2], 0, 9999);
        s_stat.left = ClampI(v[3], 0, 9999);
        s_stat.done = ClampI(v[4], 0, 9999);
        s_stat.elite = ClampI(v[9], -1, 100);
        s_stat.secs = ClampI(v[10], 0, 0xFFFFFF);
        s_stat.seed = ClampI(v[11], 0, 0x7FFFFFFF);
        s_stat.cheats = v[12] != 0;
        s_next = v[13];
        if (s_stat.phase == 1)
            ShowHud(v[5], ClampI(v[6], 0, 359999), ClampI(v[7], -1, 9999), ClampI(v[8], -1, 9999));
        else if (s_stat.phase >= 2 && old < 2)
            Over();
    }
    return 1;
}

static void Poll(void)
{
    char q[160], out[512], *p;
    int v[15], id, code, a, b, n, old, mate = 0;
    if (s_two) {
        mate = Coop_MateOwner();
        mate = mate > 0 ? mate : 0;
        sprintf(q, "(lambda m: m and m.poll(%d, %d, %d) or '0')(__import__('sys').modules.get('wf_rt'))", s_stamp, s_ack, mate);
    } else
        sprintf(q, "(lambda m: m and m.poll(%d, %d) or '0')(__import__('sys').modules.get('wf_rt'))", s_stamp, s_ack);
    if (!Py_EvalStr(q, out, sizeof(out))) {
        if (++s_fails == 20) {
            Log("Mission: no answer from the mission script, giving up");
            Menu_Toast(10000, 1, TR(L"The mission script has stopped. Please send wicfix.log.", L"Das Missionsskript ist stehen geblieben. Bitte schick wicfix.log."));
        }
        return;
    }
    p = strchr(out, '|');
    v[12] = v[14] = 0;
    v[13] = -1;
    if (!p || sscanf(out, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9],
                     &v[10], &v[11], &v[12], &v[13], &v[14]) < 12) {
        if (++s_fails == 20) {
            Log("Mission: the mission script did not start (%.80s)", out);
            Menu_Toast(10000, 1, TR(L"The mission script did not start. Please send wicfix.log.", L"Das Missionsskript ist nicht gestartet. Bitte schick wicfix.log."));
        }
        return;
    }
    s_fails = 0;
    if (v[0] != s_stamp) {
        Log("Mission: script runs (%08X)", v[0]);
        if (s_stat.done > 0)
            Score(0);
        ResetRun(v[0]);
    }
    old = s_stat.phase;
    s_stat.phase = v[1];
    s_stat.wave = v[2];
    s_stat.waves = v[3];
    s_stat.left = v[4];
    s_stat.done = v[7];
    s_stat.secs = v[12];
    s_stat.elite = v[13];
    s_stat.seed = v[14];
    if (v[1] == 1 && !s_stat.cheats && (Cheat_AnyUsed() || (s_two && PartnerCheats())))
        s_stat.cheats = 1;
    if (v[1] == 1 && mate)
        s_stat.duo = 1;
    for (p++; *p; ) {
        if (sscanf(p, "%d:%d:%d:%d%n", &id, &code, &a, &b, &n) < 4)
            break;
        if (id > s_ack) {
            s_ack = id;
            Message(code, a, b);
            if (s_two)
                TellMessage(code, a, b);
        }
        p += n;
        if (*p == ';')
            p++;
    }
    if (v[10] > s_errSeen) {
        sprintf(q, "__import__('sys').modules['wf_rt'].error_text(%d)", s_errSeen++);
        if (Py_EvalStr(q, out, sizeof(out)))
            Log("Mission script: %.300s", out);
    }
    if (v[1] == 1)
        ShowHud(v[5], v[6], v[8], v[9]);
    else if (v[1] >= 2 && old < 2)
        Over();
    if (s_two)
        TellLine(v);
    if (v[1] >= 2 && v[11] && !s_hint && GetTickCount() - s_tEnd > 25000) {
        s_hint = 1;
        Menu_Toast(12000, 0, TR(L"Back to the main menu: Esc, or \"Give up\" on the survival page", L"Zurück ins Hauptmenü: Esc oder „Aufgeben“ auf der Seite Überleben"));
    }
}

void Wm_Frame(void)
{
    DWORD now;
    Survival_Frame();
    if (s_run == R_NONE)
        return;
    now = GetTickCount();
    if (s_run == R_WAIT) {
        if (Map_IsCustom()) {
            s_run = R_LOAD;
            s_stamp = 0;
            ResetRun(0);
            s_fails = 0;
            Cheat_OverrideClear();
            Cheat_Override("DropZoneAnywhere", 1);
            if (s_m.allUnits)
                Cheat_Override("AllUnits", 1);
            if (s_m.allTa) {
                Cheat_Override("AllTacticalAid", 1);
                Cheat_Override("TacticalAidTabs", 1);
            }
        } else if (now - s_t0 > 15000) {
            s_run = R_NONE;
            Hud(L"", L"", -1.0f);
            Cheat_OverrideClear();
            Gt_Clear();
        }
        return;
    }
    if (!Map_IsCustom()) {
        Clean();
        return;
    }
    if (!Py_Ready()) {
        s_fails = 0;                    /* loading (Restart) */
        return;
    }
    if (now - s_tPoll < 250 || s_fails > 20)
        return;
    s_tPoll = now;
    s_run = R_RUN;
    Poll();
}

/* examples */
/* Read-only missions that show the when-then blocks */
#define U8(en, de) (g_de ? de : en)

static WmGroup *NewGroup(WmMission *m, const char *name, int side, int spawn, int target, int order, int behave, int atStart)
{
    WmGroup *g = &m->groups[m->ngroups++];
    memset(g, 0, sizeof(*g));
    g->id = m->ngroups;
    strncpy(g->name, name, NEL(g->name) - 1);
    g->side = side;
    g->spawn = spawn;
    g->target = target;
    g->order = order;
    g->behave = behave;
    g->atStart = atStart;
    return g;
}

static void Unit(WmGroup *g, const char *type, int count)
{
    strcpy(g->units[g->nunits].type, type);
    g->units[g->nunits++].count = count;
}

static WmTrigger *NewTrig(WmMission *m, const char *name, int cond, int ref, int n)
{
    WmTrigger *t = &m->trig[m->ntrig++];
    memset(t, 0, sizeof(*t));
    t->id = m->ntrig;
    strncpy(t->name, name, NEL(t->name) - 1);
    t->cond = cond;
    t->ref = ref;
    t->n = n;
    return t;
}

static void Act(WmTrigger *t, int kind, int ref, int ref2, int n, const char *text)
{
    WmAction *a = &t->act[t->nact++];
    a->kind = kind;
    a->ref = ref;
    a->ref2 = ref2;
    a->n = n;
    strncpy(a->text, text, NEL(a->text) - 1);
}

static void ExampleBase(WmMission *m, const char *map, const char *name, const char *text, int ap, int ta)
{
    Wm_Default(m, map, WM_STORY);
    m->npts = 0;
    strncpy(m->name, name, NEL(m->name) - 1);
    strcpy(m->author, "WicFix");
    strncpy(m->text, text, NEL(m->text) - 1);
    m->ap = ap;
    m->ta = ta;
    m->apPerMin = 0;
}

static void ExBridge(WmMission *m)
{
    WmGroup *g;
    WmTrigger *t;
    int start, zone, north, south, inf, tanks, push;
    ExampleBase(m, "seattle3", U8("Hold the bridge", "Brücke halten"),
                U8("The enemy comes from both banks. Hold the bridge for six minutes until help arrives.",
                   "Der Gegner kommt von beiden Ufern. Halte die Brücke sechs Minuten lang, bis Hilfe kommt."), 4000, 30);
    start = NewPoint(m, WP_START, "Start", 780, 678, 30)->id;
    zone = NewPoint(m, WP_ZONE, U8("Bridge", "Brücke"), 777, 676, 60)->id;
    south = NewPoint(m, WP_SPAWN, U8("South bank", "Südufer"), 786, 1296, 30)->id;
    north = NewPoint(m, WP_SPAWN, U8("North bank", "Nordufer"), 786, 222, 30)->id;
    g = NewGroup(m, U8("Your troops", "Deine Truppe"), WS_PLAYER, start, 0, WO_HOLD, WB_NORMAL, 1);
    Unit(g, "US_Squad_Infantry", 2);
    Unit(g, "US_M60A3", 2);
    Unit(g, "US_M163", 1);
    g = NewGroup(m, U8("First attack", "Erster Angriff"), WS_ENEMY, south, zone, WO_ATTACK, WB_NORMAL, 0);
    inf = g->id;
    Unit(g, "USSR_Squad_Infantry", 2);
    Unit(g, "USSR_Btr80", 2);
    g = NewGroup(m, U8("Tanks", "Panzer"), WS_ENEMY, north, zone, WO_ATTACK, WB_AGGRESSIVE, 0);
    tanks = g->id;
    Unit(g, "USSR_Bmp_R", 2);
    Unit(g, "USSR_T62", 2);
    g = NewGroup(m, U8("Last push", "Letzter Ansturm"), WS_ENEMY, south, zone, WO_ATTACK, WB_AGGRESSIVE, 0);
    push = g->id;
    Unit(g, "USSR_Squad_Infantry", 2);
    Unit(g, "USSR_T62", 3);
    Unit(g, "USSR_Mi28_Havoc", 1);
    t = NewTrig(m, U8("Start", "Beginn"), WC_START, 0, 3);
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Hold this bridge for six minutes. They will come from the south first.",
                                   "Haltet diese Brücke sechs Minuten lang. Zuerst kommen sie von Süden."));
    Act(t, WT_OBJECTIVE_ADD, zone, 0, 0, U8("Hold the bridge", "Halte die Brücke"));
    Act(t, WT_TIMER, 0, 0, 360, "");
    t = NewTrig(m, U8("First attack", "Erster Angriff"), WC_START, 0, 40);
    Act(t, WT_SPAWN, inf, 0, 0, "");
    t = NewTrig(m, U8("Tanks", "Panzer"), WC_START, 0, 120);
    Act(t, WT_SPAWN, tanks, 0, 0, "");
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Tanks on the north bank! Here are more points for reinforcements.",
                                   "Panzer am Nordufer! Hier sind neue Punkte für Verstärkung."));
    Act(t, WT_POINTS, 0, 0, 1500, "");
    t = NewTrig(m, U8("Last push", "Letzter Ansturm"), WC_START, 0, 230);
    Act(t, WT_STRIKE, zone, 0, 0, "");
    Act(t, WT_SPAWN, push, 0, 0, "");
    t = NewTrig(m, U8("Time is up", "Zeit ist um"), WC_START, 0, 363);
    Act(t, WT_OBJECTIVE_DONE, 1, 0, 0, "");
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Well done! The bridge is ours.", "Gut gemacht! Die Brücke gehört uns."));
    Act(t, WT_WIN, 0, 0, 0, "");
    t = NewTrig(m, U8("Bridge lost", "Brücke verloren"), WC_ENEMY_IN, zone, 30);
    Act(t, WT_OBJECTIVE_FAIL, 1, 0, 0, "");
    Act(t, WT_LOSE, 0, 0, 0, "");
}

static void ExConvoy(WmMission *m)
{
    WmGroup *g;
    WmTrigger *t;
    int start, from, to, convoy, escort;
    ExampleBase(m, "usfarmland1", U8("Stop the convoy", "Konvoi abfangen"),
                U8("A supply convoy is on its way north. Destroy it before one of the trucks gets through.",
                   "Ein Nachschubkonvoi fährt nach Norden. Zerstöre ihn, bevor ein Fahrzeug durchkommt."), 3000, 25);
    start = NewPoint(m, WP_START, "Start", 402, 624, 30)->id;
    from = NewPoint(m, WP_SPAWN, U8("Convoy", "Konvoi"), 720, 1440, 30)->id;
    to = NewPoint(m, WP_ZONE, U8("Exit", "Ausfahrt"), 540, 348, 50)->id;
    g = NewGroup(m, U8("Your troops", "Deine Truppe"), WS_PLAYER, start, 0, WO_HOLD, WB_NORMAL, 1);
    Unit(g, "US_Squad_Mechanized", 1);
    Unit(g, "US_Sheridan", 2);
    Unit(g, "US_HUMWEE", 1);
    g = NewGroup(m, U8("Convoy", "Konvoi"), WS_ENEMY, from, to, WO_ATTACK, WB_NORMAL, 0);
    convoy = g->id;
    Unit(g, "USSR_Ural_4320", 5);
    g = NewGroup(m, U8("Escort", "Geleitschutz"), WS_ENEMY, from, 0, WO_HUNT, WB_AGGRESSIVE, 0);
    escort = g->id;
    Unit(g, "USSR_Btr80", 2);
    Unit(g, "USSR_T62", 2);
    t = NewTrig(m, U8("Start", "Beginn"), WC_START, 0, 3);
    Act(t, WT_MESSAGE, 0, 0, 0, U8("The convoy starts in one minute. Choose a good place for the ambush.",
                                   "In einer Minute fährt der Konvoi los. Such dir einen guten Platz für den Hinterhalt."));
    Act(t, WT_OBJECTIVE_ADD, to, 0, 0, U8("The convoy must not reach the exit", "Der Konvoi darf die Ausfahrt nicht erreichen"));
    Act(t, WT_TIMER, 0, 0, 60, "");
    t = NewTrig(m, U8("Convoy leaves", "Abfahrt"), WC_START, 0, 63);
    Act(t, WT_SPAWN, convoy, 0, 0, "");
    Act(t, WT_SPAWN, escort, 0, 0, "");
    Act(t, WT_MESSAGE, 0, 0, 0, U8("There they go!", "Da kommen sie!"));
    t = NewTrig(m, U8("Half is gone", "Die Hälfte ist weg"), WC_GROUP_BELOW, convoy, 50);
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Half of them are burning. Keep going!", "Die Hälfte brennt. Weiter so!"));
    t = NewTrig(m, U8("All destroyed", "Alle zerstört"), WC_GROUP_DEAD, convoy, 0);
    Act(t, WT_OBJECTIVE_DONE, 1, 0, 0, "");
    Act(t, WT_WIN, 0, 0, 0, "");
    /* the trucks themselves */
    t = NewTrig(m, U8("They got through", "Sie sind durch"), WC_GROUP_IN, convoy, to);
    Act(t, WT_OBJECTIVE_FAIL, 1, 0, 0, "");
    Act(t, WT_LOSE, 0, 0, 0, "");
}

static void ExBattery(WmMission *m)
{
    WmGroup *g;
    WmTrigger *t;
    int start, base, pass, guns, guards, patrol, para;
    ExampleBase(m, "usdesert1", U8("Silence the guns", "Geschütze ausschalten"),
                U8("Two heavy guns stand in the east. Destroy them. The guards get help when they are in trouble.",
                   "Im Osten stehen zwei schwere Geschütze. Zerstöre sie. Die Wachen bekommen Hilfe, wenn es eng wird."), 5000, 40);
    start = NewPoint(m, WP_START, "Start", 1002, 816, 30)->id;
    base = NewPoint(m, WP_ZONE, U8("Gun position", "Geschützstellung"), 456, 726, 70)->id;
    pass = NewPoint(m, WP_WAY, U8("Pass", "Pass"), 726, 540, 20)->id;
    g = NewGroup(m, U8("Your troops", "Deine Truppe"), WS_PLAYER, start, 0, WO_HOLD, WB_NORMAL, 1);
    Unit(g, "US_Tank_Abrahms", 2);
    Unit(g, "US_M60A3", 2);
    Unit(g, "US_M88A1_Arv", 1);
    g = NewGroup(m, U8("Guns", "Geschütze"), WS_ENEMY, base, 0, WO_HOLD, WB_NORMAL, 1);
    guns = g->id;
    Unit(g, "USSR_2S7_Pion", 2);
    g = NewGroup(m, U8("Guards", "Wachen"), WS_ENEMY, base, 0, WO_HOLD, WB_DEFENSIVE, 1);
    guards = g->id;
    Unit(g, "USSR_Squad_Infantry", 1);
    Unit(g, "USSR_ZSU_Shilka", 2);
    g = NewGroup(m, U8("Patrol", "Streife"), WS_ENEMY, base, pass, WO_PATROL, WB_FLANK, 1);
    patrol = g->id;
    Unit(g, "USSR_T62", 3);
    g = NewGroup(m, U8("Paratroopers", "Fallschirmjäger"), WS_ENEMY, base, 0, WO_HUNT, WB_AGGRESSIVE, 0);
    para = g->id;
    g->arrive = WA_AIRDROP;
    Unit(g, "USSR_Squad_Mechanized", 2);
    t = NewTrig(m, U8("Start", "Beginn"), WC_START, 0, 3);
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Two guns in the east are shelling our people. Take them out.",
                                   "Zwei Geschütze im Osten beschießen unsere Leute. Schalte sie aus."));
    Act(t, WT_OBJECTIVE_ADD, base, 0, 0, U8("Destroy both guns", "Zerstöre beide Geschütze"));
    t = NewTrig(m, U8("Patrol destroyed", "Streife zerstört"), WC_GROUP_DEAD, patrol, 0);
    Act(t, WT_MESSAGE, 0, 0, 0, U8("The way is clear. Here is more tactical aid.", "Der Weg ist frei. Hier sind mehr Hilfspunkte."));
    Act(t, WT_TA_POINTS, 0, 0, 20, "");
    t = NewTrig(m, U8("Guards call for help", "Wachen rufen Hilfe"), WC_GROUP_BELOW, guards, 60);
    Act(t, WT_SPAWN, para, 0, 0, "");
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Careful, paratroopers!", "Vorsicht, Fallschirmjäger!"));
    t = NewTrig(m, U8("Guns destroyed", "Geschütze zerstört"), WC_GROUP_DEAD, guns, 0);
    Act(t, WT_OBJECTIVE_DONE, 1, 0, 0, "");
    Act(t, WT_MESSAGE, 0, 0, 0, U8("Direct hit! The guns are silent.", "Volltreffer! Die Geschütze schweigen."));
    t = NewTrig(m, U8("Won", "Gewonnen"), WC_TRIGGER, 4, 4);
    Act(t, WT_WIN, 0, 0, 0, "");
    t = NewTrig(m, U8("All lost", "Alles verloren"), WC_PLAYER_DEAD, 0, 60);
    Act(t, WT_LOSE, 0, 0, 0, "");
}

int Wm_Example(int i, WmMission *m, const wchar_t **title)
{
    static const struct { const wchar_t *t[2]; void (*make)(WmMission *); } k_ex[] = {
        { { L"Example: Hold the bridge", L"Beispiel: Brücke halten" }, ExBridge },
        { { L"Example: Stop the convoy", L"Beispiel: Konvoi abfangen" }, ExConvoy },
        { { L"Example: Silence the guns", L"Beispiel: Geschütze ausschalten" }, ExBattery },
    };
    if (i < 0 || i >= NEL(k_ex))
        return 0;
    if (title)
        *title = k_ex[i].t[g_de != 0];
    if (m)
        k_ex[i].make(m);
    return 1;
}
