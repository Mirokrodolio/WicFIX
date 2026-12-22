/* settings pages */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>
#include <intrin.h>
#include "cheatmod.h"
#include "ui.h"
#include "settings.h"
#include "settings_int.h"
#include "pyrun.h"
#include "mapstart.h"

#define G_WORLD     0x00E14724   /* EX3D_World* */
#define G_MASSGATE  0x00E30D40   /* internet session object, 0 = none */
#define G_RENDERER  0x00E14FB4   /* +0x14 / +0x18 = width / height */
#define G_RENDTYPE  0x00E14FAC   /* 2 = DirectX 10, 1 = DirectX 9 */

static int g_installed;

/* graphics: multipliers */
/* The game keeps one table of LOD values */
enum { GR_OBJ, GR_UNIT, GR_TREE, GR_SHADOW, GR_FAR, GR_COUNT };
static const char *const k_grKey[GR_COUNT] = { "ViewObjects", "ViewUnits", "ViewTrees", "ViewShadows", "ViewHorizon" };
static int g_mul[GR_COUNT] = { 100, 100, 100, 100, 100 };   /* percent, 100 = original */

static const struct { DWORD va; int gr; } k_lod[] = {
    { 0x00E015D8, GR_OBJ }, { 0x00E015DC, GR_OBJ }, { 0x00E015E0, GR_OBJ },
    { 0x00E015E4, GR_OBJ }, { 0x00E015E8, GR_OBJ }, { 0x00E015EC, GR_OBJ },      /* PropsSmall */
    { 0x00E015F4, GR_OBJ }, { 0x00E015F8, GR_OBJ },
    { 0x00E01614, GR_OBJ }, { 0x00E01618, GR_OBJ },
    { 0x00E01620, GR_OBJ }, { 0x00E01624, GR_OBJ },
    { 0x00E0168C, GR_OBJ }, { 0x00E01694, GR_OBJ },
    { 0x00E015FC, GR_UNIT }, { 0x00E01600, GR_UNIT }, { 0x00E01604, GR_UNIT },   /* units */
    { 0x00E01608, GR_UNIT }, { 0x00E0160C, GR_UNIT }, { 0x00E01610, GR_UNIT },   /* infantry */
    { 0x00E01690, GR_TREE },                                                     /* SpeedTree scale */
};
#define NLOD ((int)(sizeof(k_lod) / sizeof(k_lod[0])))
#define VA_WIRES    0x00E010A0
#define VA_RELOD    0x00E1E691   /* Autolod.RecalculateLod */
#define VA_RESHADOW 0x00E1E68A   /* Shadows.RecalculateShadows */
#define VA_SHNEW    0x00E0130D   /* 1 = shadows of a new map not worked out yet */
#define VA_SHSMALL  0x00E01320
#define VA_SHLARGE  0x00E01324
#define VA_FAR      0x00E012E8
#define VA_GRASS    0x00E1ED54

static float g_lodBase[NLOD];
static int g_lodKnown, g_shKnown;
static float g_shBase[2];
static int g_gfxOk, g_shOk;              /* hooks installed */
static volatile LONG g_dirtyLod, g_dirtySh;
static int g_farKnown;
static float g_farBase, g_farSet;
#define MAXGRASS 8
static struct { DWORD layer; float base, set; } g_gr[MAXGRASS];
static int g_blocked;                    /* Massgate session seen */
static int g_gfxErr;

static int Sane(float v, float lo, float hi) { return v >= lo && v <= hi; }

static int Massgate(void) { return RD(G_MASSGATE) != 0; }

static float Factor(int gr) { return Massgate() ? 1.0f : g_mul[gr] / 100.0f; }

static void WriteLods(void)
{
    int i;
    for (i = 0; i < NLOD; i++)
        if (Sane(g_lodBase[i], 1e-4f, 1e7f))
            RDF(k_lod[i].va) = g_lodBase[i] * Factor(k_lod[i].gr);
}

/* Right after the game filled the table for a new map */
static void __cdecl AfterLods(void)
{
    int i;
    __try {
        g_shKnown = g_farKnown = 0;
        g_dirtySh = 0;
        memset(g_gr, 0, sizeof(g_gr));
        for (i = 0; i < NLOD; i++)
            g_lodBase[i] = RDF(k_lod[i].va);
        g_lodKnown = 1;
        if (Factor(GR_OBJ) != 1.0f || Factor(GR_UNIT) != 1.0f || Factor(GR_TREE) != 1.0f) {
            WriteLods();
            RDF(VA_WIRES) = RDF(0x00E0168C);
            g_dirtyLod = 1;
        } else
            g_dirtyLod = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_lodKnown = 0;
    }
}

static void __cdecl AfterRelod(void)
{
    RDB(VA_RELOD) = 0;
    if (g_shKnown)
        g_dirtySh = 1;
}

static void __cdecl AfterShadows(void)
{
    RDB(VA_RESHADOW) = 0;
    if (g_shKnown)
        return;
    g_shBase[0] = RDF(VA_SHSMALL);
    g_shBase[1] = RDF(VA_SHLARGE);
    g_shKnown = 1;
    if (Factor(GR_SHADOW) != 1.0f)
        g_dirtySh = 1;
}

/* All three wrapped functions are stdcall with one argument (world) */
#define WRAP(name, addr, after) \
    static DWORD k_##name = addr; \
    static __declspec(naked) void name(void) \
    { \
        __asm { push dword ptr [esp + 4] } \
        __asm { call dword ptr [k_##name] } \
        __asm { pushad } \
        __asm { call after } \
        __asm { popad } \
        __asm { ret 4 } \
    }
WRAP(LodLoadStub, 0x00B19390, AfterLods)
WRAP(RelodStub, 0x00B16B10, AfterRelod)
WRAP(ShadowStub, 0x00B17FF0, AfterShadows)

/* A map is there and no loading thread works on it */
static int InWorld(void)
{
    return RD(G_WORLD) && RD(G_PLAYER) && (LONG)RD(0x00EA9E30) <= 0 && (LONG)RD(0x00EA9E34) <= 0 &&
           (LONG)RD(0x00EA9E38) <= 0 && (LONG)RD(0x00EA9E3C) <= 0;
}

/* Far plane: reset to 2500 m for every map (0xB2B690), some maps set their own */
static void FarFrame(DWORD world)
{
    float cur, want;
    if (RDB(world + 0x2CC))
        return;
    cur = RDF(VA_FAR);
    if (!Sane(cur, 100.0f, 20000.0f))
        return;
    if (!g_farKnown || cur != g_farSet) {
        g_farBase = cur;
        g_farKnown = 1;
    }
    want = g_farBase * Factor(GR_FAR);
    if (want > 10000.0f)
        want = g_farBase > 10000.0f ? g_farBase : 10000.0f;
    if (want != cur)
        RDF(VA_FAR) = want;
    g_farSet = want;
}

static void GrassFrame(void)
{
    DWORD list = RD(VA_GRASS), arr, l;
    float cur, want;
    int i, n;
    if (!list)
        return;
    n = RDI(list);
    arr = RD(list + 0x0C);
    if (n < 1 || n > MAXGRASS || !arr)
        return;
    for (i = 0; i < n; i++) {
        l = RD(arr + i * 4);
        if (!l || !Sane(RDF(l + 0x14C), 0.1f, 2000.0f))
            continue;
        cur = RDF(l + 0x174);
        if (!Sane(cur, 1.0f, 20000.0f))
            continue;
        if (g_gr[i].layer != l || cur != g_gr[i].set) {
            g_gr[i].layer = l;
            g_gr[i].base = cur;
        }
        want = g_gr[i].base * Factor(GR_TREE);
        if (want != cur)
            RDF(l + 0x174) = want;
        g_gr[i].set = want;
    }
}

static void GfxFrame(void)
{
    DWORD world;
    int b;
    if (!InWorld())
        return;
    world = RD(G_WORLD);
    b = Massgate();
    if (b != g_blocked) {
        g_blocked = b;
        g_dirtyLod = 1;
        if (b)
            Log("Graphics: internet game, all view distances are the game's own");
    }
    FarFrame(world);
    GrassFrame();
    if (!g_gfxOk)
        return;
    if (g_dirtyLod && g_lodKnown && !RDB(VA_RELOD)) {
        g_dirtyLod = 0;
        WriteLods();
        RDB(VA_RELOD) = 1;
        return;
    }
    if (g_dirtySh && g_shOk && g_shKnown && !RDB(VA_RELOD) && !RDB(VA_RESHADOW) && !RDB(VA_SHNEW)) {
        g_dirtySh = 0;
        RDF(VA_SHSMALL) = g_shBase[0] * Factor(GR_SHADOW);
        RDF(VA_SHLARGE) = g_shBase[1] * Factor(GR_SHADOW);
        RDB(VA_RESHADOW) = 1;
    }
}

static void GfxInstall(void)
{
    static const BYTE eLoad[] = { 0xE8, 0x8A, 0x3B, 0xFF, 0xFF };
    static const BYTE eRelod[] = { 0xE8, 0x88, 0xB9, 0xFE, 0xFF };
    static const BYTE eSh[] = { 0xE8, 0x77, 0xCE, 0xFE, 0xFF };
    g_gfxOk = PatchCall(0x00B25801, (void *)LodLoadStub, eLoad, sizeof(eLoad), "view distances: values of the map") &&
              PatchCall(0x00B2B183, (void *)RelodStub, eRelod, sizeof(eRelod), "view distances: work out again");
    g_shOk = g_gfxOk && PatchCall(0x00B2B174, (void *)ShadowStub, eSh, sizeof(eSh), "view distances: shadows");
}

/* presets of the first slider: percent per group */
static const int k_preset[4][GR_COUNT] = {
    { 100, 100, 100, 100, 100 }, { 150, 150, 150, 150, 100 }, { 200, 200, 200, 200, 150 }, { 300, 300, 300, 300, 200 } };
static const int k_pct[] = { 100, 150, 200, 300 };
#define NPCT ((int)(sizeof(k_pct) / sizeof(k_pct[0])))

static int PresetPos(const int *mul, int *exact)
{
    int p, g, best = 0;
    for (p = 1; p < 4; p++) {
        for (g = 0; g < GR_COUNT; g++)
            if (mul[g] < k_preset[p][g])
                break;
        if (g == GR_COUNT)
            best = p;
    }
    *exact = !memcmp(mul, k_preset[best], sizeof(k_preset[best]));
    return best;
}

/* Position of v in an ascending list: the last entry <= v */
static int ListPos(const int *list, int n, int v, int *exact)
{
    int i, p = 0;
    for (i = 0; i < n; i++)
        if (list[i] <= v)
            p = i;
    *exact = list[p] == v;
    return p;
}

/* 150 -> "1.5x" / "1,5x", 200 -> "2x" */
static void MulText(int pct, wchar_t *out, int cap)
{
    int f = pct % 100;
    if (!f)
        _snwprintf(out, cap, L"%dx", pct / 100);
    else if (f % 10)
        _snwprintf(out, cap, L"%d%lc%02dx", pct / 100, g_de ? L',' : L'.', f);
    else
        _snwprintf(out, cap, L"%d%lc%dx", pct / 100, g_de ? L',' : L'.', f / 10);
    out[cap - 1] = 0;
}

/* "help your allies": the Disobey rule of the campaign scripts */
static const char k_helpSrc[] =
    "def _wf_help(allow):\n"
    "    import sys\n"
    "    def Execute(self):\n"
    "        if self.__class__._wfAllow and self._Disobey__gvDisobeyCounter.Test(2):\n"
    "            return\n"
    "        return self._wfExecute()\n"
    "    seen = []\n"
    "    for m in sys.modules.values():\n"
    "        c = getattr(m, 'Disobey', None)\n"
    "        for k in getattr(c, '__mro__', (c,)):\n"
    "            f = getattr(k, '__dict__', {}).get('Execute')\n"
    "            if f is None:\n"
    "                continue\n"
    "            if '_wfExecute' not in k.__dict__:\n"
    "                if '_Disobey__gvDisobeyCounter' not in f.func_code.co_names or f.func_code.co_freevars:\n"
    "                    continue\n"
    "                k._wfExecute = type(f)(f.func_code, f.func_globals, 'Execute', f.func_defaults)\n"
    "                f.func_code = Execute.func_code\n"
    "            k._wfAllow = allow\n"
    "            if k not in seen:\n"
    "                seen.append(k)\n"
    "    sys._wfHelp = len(seen)\n"
    "_wf_help(%d)\n"
    "del _wf_help\n";

static int g_help;                       /* [WicFix] HelpAllies */
static int g_helpBad;
static struct { int run, tries, found; DWORD t0, game; } g_hs;
static const DWORD k_helpAt[] = { 0, 1000, 3000, 8000, 20000, 60000 };   /* ms after the start: late imports, saves */
#define NHELP ((int)(sizeof(k_helpAt) / sizeof(k_helpAt[0])))

static int CampaignMission(void)
{
    DWORD p = Cheat_Player();
    return Cheat_SpGame() && p && !RDB(p + 0x11418) && !Massgate() && !Map_IsCustom();
}

static int HelpApply(void)
{
    char src[sizeof(k_helpSrc) + 8], err[200];
    int n;
    _snprintf(src, sizeof(src), k_helpSrc, g_help != 0);
    src[sizeof(src) - 1] = 0;
    if (!Py_Exec(src, "help allies", err, sizeof(err)))
        return -1;
    n = Py_EvalInt("__import__('sys')._wfHelp", 0);
    if (n != g_hs.found)
        Log("Help allies: rule 'mission lost after helping an ally' %s (%d place%s)", g_help ? "off" : "as in the game", n,
            n == 1 ? "" : "s");
    g_hs.found = n;
    return n;
}

static void HelpStart(DWORD now)
{
    memset(&g_hs, 0, sizeof(g_hs));
    g_hs.run = 1;
    g_hs.t0 = now;
}

static void HelpFrame(DWORD now)
{
    DWORD game = Cheat_SpGame();
    int r;
    if (!game) {
        g_hs.run = 0;
        g_hs.game = 0;
        return;
    }
    if (game != g_hs.game) {
        HelpStart(now);
        g_hs.game = game;
    }
    if (!g_hs.run || now - g_hs.t0 < k_helpAt[g_hs.tries])
        return;
    if (!CampaignMission()) {
        g_hs.run = 0;
        return;
    }
    r = !g_help && !g_hs.found ? 0 : Py_Ready() ? HelpApply() : -1;
    if (++g_hs.tries < NHELP)
        return;
    g_hs.run = 0;
    g_helpBad = r < 0;
    if (r < 0)
        Log("Help allies: the scripts of this mission could not be reached");
}

/* logs: folder, delete, error report */
static int g_oldCount;
static DWORD g_oldKb;
static DWORD g_armed;                    /* "delete" pressed once */
static int g_dbgAtStart;

/* del = 0: only counts */
static int OldLogs(int del, DWORD *kb)
{
    static const char *const k_pre[] = { "wicfix", "wicdebug" };
    char path[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE f;
    int n = 0;
    *kb = 0;
    _snprintf(path, MAX_PATH, "%s" WF_OLDLOGS "\\*.log", Wf_LogDir());
    path[MAX_PATH - 1] = 0;
    f = FindFirstFileA(path, &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                (!Wf_IsOldLog(fd.cFileName, k_pre[0]) && !Wf_IsOldLog(fd.cFileName, k_pre[1])))
                continue;
            if (del) {
                _snprintf(path, MAX_PATH, "%s" WF_OLDLOGS "\\%s", Wf_LogDir(), fd.cFileName);
                path[MAX_PATH - 1] = 0;
                if (!DeleteFileA(path))
                    continue;
            }
            n++;
            *kb += (fd.nFileSizeLow + 1023) / 1024;
        } while (FindNextFileA(f, &fd));
        FindClose(f);
    }
    if (!g_dbgAtStart) {
        WIN32_FILE_ATTRIBUTE_DATA a;
        _snprintf(path, MAX_PATH, "%swicdebug.log", Wf_LogDir());
        path[MAX_PATH - 1] = 0;
        if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && (!del || DeleteFileA(path))) {
            n++;
            *kb += (a.nFileSizeLow + 1023) / 1024;
        }
    }
    if (del) {
        _snprintf(path, MAX_PATH, "%s" WF_OLDLOGS, Wf_LogDir());
        path[MAX_PATH - 1] = 0;
        RemoveDirectoryA(path);
    }
    return n;
}

/* text buffer */
typedef struct { char *p; size_t n, cap; } Buf;

static void BufAdd(Buf *b, const char *s, size_t n)
{
    if (b->n + n + 1 > b->cap) {
        size_t cap = (b->n + n + 1) * 2 + 4096;
        char *q = b->p ? (char *)HeapReAlloc(GetProcessHeap(), 0, b->p, cap) : (char *)HeapAlloc(GetProcessHeap(), 0, cap);
        if (!q)
            return;
        b->p = q;
        b->cap = cap;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = 0;
}

static void BufFree(Buf *b)
{
    if (b->p)
        HeapFree(GetProcessHeap(), 0, b->p);
    memset(b, 0, sizeof(*b));
}

/* private data: user name, profile folder, computer name */
#define MAXSECRET 8
typedef struct { char s[MAX_PATH]; int n, path; const char *repl; } Secret;
static Secret g_sec[MAXSECRET];
static int g_nsec;

static int Lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c == '/' ? '\\' : c; }

static int WordChar(int c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (c & 0x80);
}

static int SameText(const char *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (Lower((BYTE)a[i]) != Lower((BYTE)b[i]))
            return 0;
    return 1;
}

static void AddSecret(const char *s, int path, const char *repl)
{
    int n = lstrlenA(s), i;
    while (path && n > 3 && (s[n - 1] == '\\' || s[n - 1] == '/'))
        n--;
    if (n < 2 || n >= MAX_PATH || g_nsec >= MAXSECRET)
        return;
    for (i = 0; i < g_nsec; i++)
        if (g_sec[i].n == n && SameText(g_sec[i].s, s, n))
            return;
    memcpy(g_sec[g_nsec].s, s, n);
    g_sec[g_nsec].s[n] = 0;
    g_sec[g_nsec].n = n;
    g_sec[g_nsec].path = path;
    g_sec[g_nsec].repl = repl;
    g_nsec++;
}

static void AddSecret2(const char *s, int path, const char *repl)
{
    wchar_t w[MAX_PATH];
    char u[MAX_PATH * 3];
    int i;
    AddSecret(s, path, repl);
    for (i = 0; s[i]; i++)
        if (s[i] & 0x80)
            break;
    if (s[i] && MultiByteToWideChar(CP_ACP, 0, s, -1, w, MAX_PATH) &&
        WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof(u), NULL, NULL))
        AddSecret(u, path, repl);
}

static const char *UserRepl(void) { return TR("<user>", "<Benutzer>"); }

static void FindSecrets(void)
{
    char b[MAX_PATH], sh[MAX_PATH], *q;
    DWORD n;
    g_nsec = 0;
    n = GetEnvironmentVariableA("USERPROFILE", b, MAX_PATH);
    if (n && n < MAX_PATH) {
        AddSecret2(b, 1, UserRepl());
        n = GetShortPathNameA(b, sh, MAX_PATH);
        if (n && n < MAX_PATH)
            AddSecret(sh, 1, UserRepl());
        q = strrchr(b, '\\');
        if (q)
            AddSecret2(q + 1, 0, UserRepl());
    }
    n = GetEnvironmentVariableA("USERNAME", b, MAX_PATH);
    if (n && n < MAX_PATH)
        AddSecret2(b, 0, UserRepl());
    n = GetEnvironmentVariableA("COMPUTERNAME", b, MAX_PATH);
    if (n && n < MAX_PATH)
        AddSecret2(b, 0, "<PC>");
    if (GetPrivateProfileStringA("Coop", "Name", "", b, 64, g_ini) > 1)
        AddSecret2(b, 0, TR("<player>", "<Spieler>"));
}

/* an address like 192.168.1.20: number of characters, 0 = none */
static size_t IpLen(const char *s, size_t n)
{
    size_t i = 0;
    int k, d, v, first = 0;
    for (k = 0; k < 4; k++) {
        for (d = v = 0; i < n && s[i] >= '0' && s[i] <= '9' && d < 4; i++, d++)
            v = v * 10 + s[i] - '0';
        if (!d || d > 3 || v > 255)
            return 0;
        if (!k)
            first = v;
        if (k < 3 && (i >= n || s[i++] != '.'))
            return 0;
    }
    if (i < n && (s[i] == '.' ? i + 1 < n && s[i + 1] >= '0' && s[i + 1] <= '9' : WordChar((BYTE)s[i])))
        return 0;
    return first == 127 || first == 0 || (i == 7 && !memcmp(s, "1.0.1.1", 7)) ? 0 : i;
}

/* Appends n bytes of s without the private data */
static void ScrubAdd(Buf *out, const char *s, size_t n)
{
    static const char *const k_home[] = { "\\users\\", "\\home\\" };
    static const char k_od[] = "OneDrive - ", k_cl[] = "Client ('";
    size_t i = 0, from = 0;
    int k, pass;
    while (i < n) {
        const char *repl = NULL;
        size_t skip = 0, keep = 0;
        int before = i == 0 || !WordChar((BYTE)s[i - 1]);
        for (pass = 1; pass >= 0 && !repl; pass--)
            for (k = 0; k < g_nsec; k++) {
                const Secret *x = &g_sec[k];
                if (x->path != pass || (size_t)x->n > n - i || !SameText(s + i, x->s, x->n) || !before ||
                    (i + x->n < n && WordChar((BYTE)s[i + x->n])))
                    continue;
                repl = x->repl;
                skip = x->n;
                break;
            }
        for (k = 0; k < 2 && !repl; k++) {
            size_t h = strlen(k_home[k]), e;
            if (n - i <= h || !SameText(s + i, k_home[k], (int)h))
                continue;
            for (e = i + h; e < n && !strchr("\\/\"'\r\n;:*?<>|", s[e]); e++)
                ;
            if (e == i + h || (e - i - h == 6 && SameText(s + i + h, "public", 6)))
                continue;
            repl = UserRepl();
            keep = h;
            skip = e - i;
        }
        if (!repl && before && s[i] >= '0' && s[i] <= '9' && (i == 0 || s[i - 1] != '.') && (skip = IpLen(s + i, n - i)) != 0)
            repl = TR("<address>", "<Adresse>");
        if (!repl && n - i > sizeof(k_cl) - 1 && SameText(s + i, k_cl, sizeof(k_cl) - 1)) {
            size_t e;
            for (e = i + sizeof(k_cl) - 1; e < n && !strchr("'\r\n", s[e]); e++)
                ;
            if (e > i + sizeof(k_cl) - 1) {
                repl = TR("<player>", "<Spieler>");
                keep = sizeof(k_cl) - 1;
                skip = e - i;
            }
        }
        if (!repl && n - i > sizeof(k_od) - 1 && SameText(s + i, k_od, sizeof(k_od) - 1)) {
            size_t e;
            for (e = i + sizeof(k_od) - 1; e < n && !strchr("\\/\"\r\n", s[e]); e++)
                ;
            repl = "<...>";
            keep = sizeof(k_od) - 1;
            skip = e - i;
        }
        if (!repl) {
            i++;
            continue;
        }
        BufAdd(out, s + from, i - from + keep);
        BufAdd(out, repl, strlen(repl));
        i += skip;
        from = i;
    }
    BufAdd(out, s + from, n - from);
}

static void Line(Buf *out, const char *fmt, ...)
{
    char b[1200];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(b, sizeof(b) - 3, fmt, ap);
    va_end(ap);
    b[sizeof(b) - 3] = 0;
    strcat(b, "\r\n");
    ScrubAdd(out, b, strlen(b));
}

/* Appends the last `max` bytes of a text file under a heading */
static void AddFile(Buf *out, const char *title, const char *path, DWORD max)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size, got = 0, i, cut = 0;
    FILETIME ft, lt;
    SYSTEMTIME st;
    char *b;
    if (h == INVALID_HANDLE_VALUE)
        return;
    memset(&st, 0, sizeof(st));
    if (GetFileTime(h, NULL, NULL, &ft) && FileTimeToLocalFileTime(&ft, &lt))
        FileTimeToSystemTime(&lt, &st);
    size = GetFileSize(h, NULL);
    if (size > max) {
        cut = size - max;
        SetFilePointer(h, (LONG)cut, NULL, FILE_BEGIN);
        size = max;
    }
    b = (char *)HeapAlloc(GetProcessHeap(), 0, size + 1);
    if (b) {
        if (!ReadFile(h, b, size, &got, NULL))
            got = 0;
        for (i = 0; i < got; i++)
            if (!b[i])
                b[i] = ' ';
        for (i = 0; cut && i < got && b[i] != '\n'; i++)
            ;
        if (cut && i < got)
            i++;
        else if (cut)
            i = 0;
        Line(out, "");
        Line(out, "==== %s (%s, %04d-%02d-%02d %02d:%02d, %lu bytes%s) ====", title, path, st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, size + cut, cut ? ", only the end" : "");
        ScrubAdd(out, b + i, got - i);
        if (got && b[got - 1] != '\n')
            Line(out, "");
        HeapFree(GetProcessHeap(), 0, b);
    }
    CloseHandle(h);
}

typedef struct { DWORD a[4]; BYTE buf[64]; DWORD n; ULONGLONG len; } Md5;

static void Md5Block(DWORD *st, const BYTE *p)
{
    static const BYTE r[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
    static const DWORD k[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    DWORD a = st[0], b = st[1], c = st[2], d = st[3], f, t, m[16];
    int i, g;
    memcpy(m, p, 64);
    for (i = 0; i < 64; i++) {
        if (i < 16)      { f = (b & c) | (~b & d); g = i; }
        else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = b ^ c ^ d;          g = (3 * i + 5) & 15; }
        else             { f = c ^ (b | ~d);       g = (7 * i) & 15; }
        t = d; d = c; c = b;
        b += _rotl(a + f + k[i] + m[g], r[(i / 16) * 4 + (i & 3)]);
        a = t;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d;
}

static void Md5Init(Md5 *m)
{
    memset(m, 0, sizeof(*m));
    m->a[0] = 0x67452301; m->a[1] = 0xefcdab89; m->a[2] = 0x98badcfe; m->a[3] = 0x10325476;
}

static void Md5Add(Md5 *m, const BYTE *p, DWORD n)
{
    m->len += n;
    while (n) {
        DWORD c = 64 - m->n;
        if (c > n)
            c = n;
        memcpy(m->buf + m->n, p, c);
        m->n += c;
        p += c;
        n -= c;
        if (m->n == 64) {
            Md5Block(m->a, m->buf);
            m->n = 0;
        }
    }
}

static void Md5End(Md5 *m, char *hex)
{
    ULONGLONG bits = m->len * 8;
    BYTE x = 0x80;
    int i;
    Md5Add(m, &x, 1);
    x = 0;
    while (m->n != 56)
        Md5Add(m, &x, 1);
    Md5Add(m, (const BYTE *)&bits, 8);
    for (i = 0; i < 16; i++)
        sprintf(hex + i * 2, "%02x", ((const BYTE *)m->a)[i]);
}

static int FileMd5(const char *path, char *hex, DWORD *size)
{
    static BYTE b[65536];
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    DWORD n;
    Md5 m;
    hex[0] = 0;
    *size = 0;
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    *size = GetFileSize(h, NULL);
    Md5Init(&m);
    while (ReadFile(h, b, sizeof(b), &n, NULL) && n)
        Md5Add(&m, b, n);
    CloseHandle(h);
    Md5End(&m, hex);
    return 1;
}

/* what the info page shows (refreshed once per second) */
static struct {
    DWORD t;
    int dx, w, h;                        /* 0 = not known */
    DWORD usedMb, limitMb;
    char map[32];
    int team;                            /* 1 US, 2 NATO, 3 USSR, 0 = unknown */
} g_inf;

static void InfoUpdate(DWORD now)
{
    MEMORYSTATUSEX ms;
    DWORD r, p, slot;
    int t;
    g_inf.t = now;
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        g_inf.usedMb = (DWORD)((ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20);
        g_inf.limitMb = (DWORD)(ms.ullTotalVirtual >> 20);
    }
    g_inf.dx = g_inf.w = g_inf.h = g_inf.team = 0;
    g_inf.map[0] = 0;
    __try {
        r = RD(G_RENDERER);
        if (r && Sane((float)RDI(r + 0x14), 320, 32768) && Sane((float)RDI(r + 0x18), 200, 32768)) {
            g_inf.w = RDI(r + 0x14);
            g_inf.h = RDI(r + 0x18);
            g_inf.dx = RDI(G_RENDTYPE) == 2 ? 10 : 9;
        }
        if (InWorld() && Map_Current(g_inf.map, sizeof(g_inf.map))) {
            p = RD(G_PLAYER);
            slot = RDB(p + 0x0C);
            t = RDI(RD(p + 8) + (slot == 0xFF ? 0x2740 : slot * 0x274) + 0x234);   /* IsSameTeam 0x970920 */
            g_inf.team = t >= 1 && t <= 3 ? t : 0;
        } else
            g_inf.map[0] = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_inf.map[0] = 0;
    }
    g_inf.map[sizeof(g_inf.map) - 1] = 0;
}

static const wchar_t *TeamName(int t)
{
    return t == 1 ? L"USA" : t == 2 ? L"NATO" : t == 3 ? TR(L"USSR", L"UdSSR") : L"?";
}

static void WindowsVersion(char *out, int cap)
{
    typedef LONG(WINAPI *RtlGetVersion_t)(OSVERSIONINFOW *);
    typedef const char *(__cdecl *WineVersion_t)(void);
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    RtlGetVersion_t gv = (RtlGetVersion_t)GetProcAddress(nt, "RtlGetVersion");
    WineVersion_t wv = (WineVersion_t)GetProcAddress(nt, "wine_get_version");
    OSVERSIONINFOW v;
    memset(&v, 0, sizeof(v));
    v.dwOSVersionInfoSize = sizeof(v);
    if (gv)
        gv(&v);
    _snprintf(out, cap, "%lu.%lu build %lu%s%s%s", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber,
              v.dwMajorVersion == 10 ? v.dwBuildNumber >= 22000 ? " (Windows 11)" : " (Windows 10)" : "", wv ? ", Wine " : "",
              wv ? wv() : "");
    out[cap - 1] = 0;
}

static void CpuName(char out[49])
{
    int r[4], i;
    memset(out, 0, 49);
    __cpuid(r, 0x80000000);
    if ((DWORD)r[0] < 0x80000004)
        return;
    for (i = 0; i < 3; i++) {
        __cpuid(r, 0x80000002 + i);
        memcpy(out + i * 16, r, 16);
    }
    for (i = lstrlenA(out); i > 0 && out[i - 1] == ' '; i--)
        out[i - 1] = 0;
}

/* Newest old log of that kind ("" = none) */
static void NewestOldLog(const char *prefix, char *path, int cap)
{
    char best[MAX_PATH] = "";
    WIN32_FIND_DATAA fd;
    HANDLE f;
    _snprintf(path, cap, "%s" WF_OLDLOGS "\\%s_*.log", Wf_LogDir(), prefix);
    path[cap - 1] = 0;
    f = FindFirstFileA(path, &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do
            if (Wf_IsOldLog(fd.cFileName, prefix) && _stricmp(fd.cFileName, best) > 0)
                lstrcpynA(best, fd.cFileName, MAX_PATH);
        while (FindNextFileA(f, &fd));
        FindClose(f);
    }
    if (best[0])
        _snprintf(path, cap, "%s" WF_OLDLOGS "\\%s", Wf_LogDir(), best);
    else
        path[0] = 0;
    path[cap - 1] = 0;
}

static void BuildReport(Buf *out)
{
    char b[MAX_PATH], b2[MAX_PATH], hex[33], cpu[49];
    DISPLAY_DEVICEA dd;
    MEMORYSTATUSEX ms;
    SYSTEM_INFO si;
    SYSTEMTIME st;
    DWORD size, i;
    int ok, skipped;
    FindSecrets();
    Wf_Counts(&ok, &skipped);
    GetLocalTime(&st);
    Line(out, "WicFix %s report, %04d-%02d-%02d %02d:%02d", Wf_Version(), st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
    Line(out, "User name, profile folder, computer name, player names and network addresses are replaced in this file.");
    Line(out, "");
    Line(out, "Fixes:      %d active, %d skipped", ok, skipped);
    if (GetModuleFileNameA(NULL, b, MAX_PATH)) {
        b[MAX_PATH - 1] = 0;
        FileMd5(b, hex, &size);
        Line(out, "Game:       World in Conflict 1.0.1.1, %s, %lu bytes, md5 %s", b, size, hex[0] ? hex : "?");
    }
    WindowsVersion(b, sizeof(b));
    Line(out, "Windows:    %s", b);
    CpuName(cpu);
    GetSystemInfo(&si);
    Line(out, "Processor:  %s, %lu logical processors", cpu[0] ? cpu : "?", si.dwNumberOfProcessors);
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms))
        Line(out, "Memory:     %lu MB installed, game uses %lu of %lu MB address space%s", (DWORD)(ms.ullTotalPhys >> 20),
             (DWORD)((ms.ullTotalVirtual - ms.ullAvailVirtual) >> 20), (DWORD)(ms.ullTotalVirtual >> 20),
             g_noLaa ? " (no 4 GB patch)" : "");
    for (i = 0; i < 16; i++) {
        memset(&dd, 0, sizeof(dd));
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesA(NULL, i, &dd, 0))
            break;
        if (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)
            Line(out, "Graphics:   %s%s", dd.DeviceString, dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE ? " (main screen)" : "");
    }
    if (g_inf.dx)
        Line(out, "Renderer:   DirectX %d, %d x %d", g_inf.dx, g_inf.w, g_inf.h);
    Line(out, "Mission:    %s%s%ls", g_inf.map[0] ? g_inf.map : "none", g_inf.map[0] ? ", " : "",
         g_inf.map[0] ? TeamName(g_inf.team) : L"");
    Line(out, "View:       objects %d, units %d, trees %d, shadows %d, horizon %d (%%)", g_mul[0], g_mul[1], g_mul[2], g_mul[3],
         g_mul[4]);

    AddFile(out, "settings", g_ini, 64 * 1024);
    _snprintf(b, MAX_PATH, "%swicfix.log", Wf_LogDir());
    b[MAX_PATH - 1] = 0;
    AddFile(out, "log of this session", b, 256 * 1024);
    NewestOldLog("wicfix", b, MAX_PATH);
    if (b[0])
        AddFile(out, "log of the session before", b, 256 * 1024);
    _snprintf(b, MAX_PATH, "%swicdebug.log", Wf_LogDir());
    b[MAX_PATH - 1] = 0;
    AddFile(out, "messages of the game", b, 128 * 1024);
    NewestOldLog("wicdebug", b, MAX_PATH);
    if (b[0])
        AddFile(out, "messages of the game, session before", b, 128 * 1024);
    if (Wf_LogFallback(b2, sizeof(b2) - 16)) {
        lstrcatA(b2, "Debug\\boom.txt");
        AddFile(out, "last crash the game noted", b2, 16 * 1024);
    }
}

static int WriteReport(char *path, int cap)
{
    char dir[MAX_PATH], fb[MAX_PATH];
    SYSTEMTIME st;
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD n = 0;
    Buf out = { 0 };
    int i, ok;
    BuildReport(&out);
    if (!out.n)
        return 0;
    GetLocalTime(&st);
    for (i = 0; i < 2 && h == INVALID_HANDLE_VALUE; i++) {
        if (i && !Wf_LogFallback(fb, sizeof(fb)))
            break;
        _snprintf(dir, MAX_PATH, "%s" WF_OLDLOGS, i ? fb : Wf_LogDir());
        dir[MAX_PATH - 1] = 0;
        CreateDirectoryA(dir, NULL);
        _snprintf(path, cap, "%s\\WicFix-%s_%04d-%02d-%02d_%02d-%02d-%02d.txt", dir, TR("Report", "Bericht"), st.wYear, st.wMonth,
                  st.wDay, st.wHour, st.wMinute, st.wSecond);
        path[cap - 1] = 0;
        h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    ok = h != INVALID_HANDLE_VALUE && WriteFile(h, out.p, (DWORD)out.n, &n, NULL) && n == out.n;
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    BufFree(&out);
    Log(ok ? "Error report written: %s" : "Error report could not be written (%s)", path);
    return ok;
}

static int OpenFolder(const char *dir, const char *file)
{
    char cmd[MAX_PATH * 2 + 32], win[MAX_PATH];
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    if (!GetWindowsDirectoryA(win, MAX_PATH - 16))
        return 0;
    lstrcatA(win, "\\explorer.exe");
    if (file)
        _snprintf(cmd, sizeof(cmd), "explorer.exe /select,\"%s\"", file);
    else
        _snprintf(cmd, sizeof(cmd), "explorer.exe \"%s\"", dir);
    cmd[sizeof(cmd) - 1] = 0;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessA(win, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        Log("Explorer could not be started (error %lu)", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

/* pages */
enum { S_PRESET = 1, S_OBJ, S_UNIT, S_TREE, S_SHADOW, S_FAR,
       S_INTRO = 21, S_BRIEF, S_HELP, S_FPS, S_SHOWFPS, S_DX10, S_ALTENTER, S_ALTTAB, S_MOUSE,
       S_LOG = 41, S_MEM, S_GDBG, S_KEEP, S_REPORT, S_FOLDER, S_DELETE,
       S_VER = 61, S_FIXES, S_GAMEVER, S_GFX, S_RAM, S_MISSION };

typedef struct { int page, id, kind; DWORD flags; const wchar_t *label[2], *desc[2], *risk[2]; } Ent;
#define F_NEW   (URF_FAVABLE | URF_NEW)
#define NONE    { NULL, NULL }
static const Ent k_ent[] = {
    { PG_GFX, -1, UR_HEAD, 0, { L"Beyond the game's highest level", L"Über die höchste Stufe hinaus" }, NONE, NONE },
    { PG_GFX, S_PRESET, UR_SLIDER, F_NEW, { L"View distance and detail", L"Sichtweite und Details" },
      { L"Everything stays sharp and visible further away. Sets all the rows below at once. First set the game's own graphics options to the highest level.",
        L"Alles bleibt weiter weg scharf und sichtbar. Stellt alle Zeilen darunter auf einmal. Stell vorher die Grafik im Spiel auf die höchste Stufe." },
      { L"Costs frame rate in big battles.", L"Kostet in großen Schlachten Bildrate." } },
    { PG_GFX, -1, UR_HEAD, 0, { L"One by one", L"Einzeln" }, NONE, NONE },
    { PG_GFX, S_OBJ, UR_SLIDER, F_NEW, { L"Buildings, objects, ground", L"Gebäude, Gegenstände, Boden" },
      { L"How far away they keep their full detail, and when small things disappear.",
        L"Wie weit weg sie ihre feinen Formen behalten und ab wann Kleinkram verschwindet." }, NONE },
    { PG_GFX, S_UNIT, UR_SLIDER, F_NEW, { L"Units and soldiers", L"Einheiten und Soldaten" },
      { L"How far away tanks and soldiers look good. Soldiers normally disappear at about 300 m.",
        L"Wie weit weg Panzer und Soldaten gut aussehen. Soldaten verschwinden sonst ab etwa 300 m." }, NONE },
    { PG_GFX, S_TREE, UR_SLIDER, F_NEW, { L"Trees and grass", L"Bäume und Gras" },
      { L"Trees turn into flat pictures later, grass grows further away.",
        L"Bäume werden später zu flachen Bildern, Gras wächst weiter weg." }, NONE },
    { PG_GFX, S_SHADOW, UR_SLIDER, F_NEW, { L"Shadows", L"Schatten" },
      { L"How far away shadows are drawn. They never reach further than the object itself.",
        L"Wie weit weg noch Schatten gezeichnet werden. Höchstens so weit wie der Gegenstand selbst." }, NONE },
    { PG_GFX, S_FAR, UR_SLIDER, F_NEW, { L"Horizon", L"Horizont" },
      { L"Where the world ends. Only helps on maps with little fog, e.g. the missions in Europe and New York.",
        L"Wo die Welt aufhört. Bringt nur auf Karten mit wenig Nebel etwas, z. B. in Europa und New York." }, NONE },

    { PG_ENGINE, -1, UR_HEAD, 0, { L"Start and loading", L"Start und Laden" }, NONE, NONE },
    { PG_ENGINE, S_INTRO, UR_TOGGLE, URF_FAVABLE | URF_RESTART, { L"Skip the logo videos", L"Logo-Videos überspringen" },
      { L"The game goes straight to the main menu.", L"Das Spiel geht beim Start gleich ins Hauptmenü." }, NONE },
    { PG_ENGINE, S_BRIEF, UR_CHOICE, F_NEW | URF_NEXTMISSION, { L"After the briefing", L"Nach der Lagebesprechung" },
      { L"Wait for a click: you hear the briefing to the end. Automatically: as in the original game, the last sentences can be cut off.",
        L"Auf Klick warten: Du hörst die Besprechung bis zum Ende. Von selbst los: wie im Original, da fehlen oft die letzten Sätze." }, NONE },
    { PG_ENGINE, -1, UR_HEAD, 0, { L"Missions", L"Missionen" }, NONE, NONE },
    { PG_ENGINE, S_HELP, UR_TOGGLE, F_NEW, { L"Helping allies is allowed", L"Verbündeten helfen erlaubt" },
      { L"Some missions end when you help an ally against orders. With this you only get the warnings.",
        L"Manche Missionen brechen ab, wenn du gegen den Befehl einem Verbündeten hilfst. So bleibt es bei den Warnungen." }, NONE },
    { PG_ENGINE, -1, UR_HEAD, 0, { L"Picture", L"Bild" }, NONE, NONE },
    { PG_ENGINE, S_FPS, UR_SLIDER, URF_FAVABLE, { L"Frame rate limit", L"Bildraten-Grenze" },
      { L"Keeps the graphics card cooler. The game speed stays the same.", L"Hält die Grafikkarte kühler. Das Spieltempo bleibt gleich." }, NONE },
    { PG_ENGINE, S_SHOWFPS, UR_TOGGLE, URF_FAVABLE, { L"Show the frame rate", L"Bildrate anzeigen" },
      { L"A small number in the top right corner.", L"Eine kleine Zahl oben rechts in der Ecke." }, NONE },
    { PG_ENGINE, S_DX10, UR_TOGGLE, URF_FAVABLE | URF_RESTART, { L"Remember the DX10 option", L"DX10-Haken merken" },
      { L"The GOG version forgets the DX10 setting otherwise.", L"Die GOG-Version vergisst die DX10-Einstellung sonst." }, NONE },
    { PG_ENGINE, -1, UR_HEAD, 0, { L"Window and mouse", L"Fenster und Maus" }, NONE, NONE },
    { PG_ENGINE, S_ALTENTER, UR_TOGGLE, URF_FAVABLE, { L"Block Alt+Enter", L"Alt+Enter sperren" },
      { L"Prevents the black screen after switching by accident.", L"Verhindert den schwarzen Bildschirm beim versehentlichen Umschalten." }, NONE },
    { PG_ENGINE, S_ALTTAB, UR_TOGGLE, URF_FAVABLE, { L"Keep running on Alt+Tab", L"Bei Alt+Tab weiterlaufen" },
      { L"The game does not pause when you change the window.", L"Das Spiel pausiert nicht, wenn du das Fenster wechselst." },
      { L"Experimental.", L"Experimentell." } },
    { PG_ENGINE, S_MOUSE, UR_TOGGLE, URF_FAVABLE | URF_RESTART, { L"Windows mouse speed", L"Mausgeschwindigkeit von Windows" },
      { L"The game no longer changes your pointer speed.", L"Das Spiel verstellt deine Zeigergeschwindigkeit nicht mehr." }, NONE },

    { PG_LOG, -1, UR_HEAD, 0, { L"Recording", L"Aufzeichnen" }, NONE, NONE },
    { PG_LOG, S_LOG, UR_TOGGLE, URF_FAVABLE, { L"WicFix log", L"WicFix-Protokoll" },
      { L"Writes down what WicFix does. Small, and helpful when something goes wrong.",
        L"Schreibt mit, was WicFix macht. Klein und hilfreich bei Problemen." }, NONE },
    { PG_LOG, S_MEM, UR_TOGGLE, URF_FAVABLE, { L"Record the memory use", L"Speicherverbrauch mitschreiben" },
      { L"Notes regularly how much memory the game needs.", L"Notiert regelmäßig, wie viel Speicher das Spiel braucht." }, NONE },
    { PG_LOG, S_GDBG, UR_TOGGLE, URF_FAVABLE | URF_RESTART, { L"Messages of the game", L"Meldungen des Spiels" },
      { L"Detailed diagnosis, can grow to 32 MB.", L"Ausführliche Diagnose, kann bis 32 MB groß werden." }, NONE },
    { PG_LOG, S_KEEP, UR_CHOICE, F_NEW, { L"Keep old logs", L"Alte Protokolle behalten" },
      { L"How many old logs stay in the folder. Until now every start replaced the old log.",
        L"So viele alte Protokolle bleiben im Ordner. Bisher überschreibt jeder Start das alte Protokoll." }, NONE },
    { PG_LOG, -1, UR_HEAD, 0, { L"When something goes wrong", L"Bei Problemen" }, NONE, NONE },
    { PG_LOG, S_REPORT, UR_ACTION, F_NEW, { L"Make an error report", L"Fehlerbericht erstellen" },
      { L"Puts version, settings and log into one file, without your Windows name. Then opens the folder.",
        L"Fasst Version, Einstellungen und Protokoll in einer Datei zusammen, ohne deinen Windows-Namen. Öffnet danach den Ordner." },
      { L"The game goes to the background. Alt+Tab brings you back.", L"Das Spiel geht in den Hintergrund. Mit Alt+Tab kommst du zurück." } },
    { PG_LOG, S_FOLDER, UR_ACTION, F_NEW, { L"Folder with the logs", L"Ordner mit den Protokollen" },
      { L"Opens the folder in Windows.", L"Öffnet den Ordner in Windows." },
      { L"The game goes to the background. Alt+Tab brings you back.", L"Das Spiel geht in den Hintergrund. Mit Alt+Tab kommst du zurück." } },
    { PG_LOG, S_DELETE, UR_ACTION, F_NEW | URF_DANGER, { L"Delete old logs", L"Alte Protokolle löschen" },
      { L"Removes only the logs of WicFix.", L"Entfernt nur die Protokolle von WicFix." },
      { L"Press twice to be safe.", L"Zur Sicherheit zweimal drücken." } },

    { PG_INFO, -1, UR_HEAD, 0, { L"WicFix", L"WicFix" }, NONE, NONE },
    { PG_INFO, S_VER, UR_INFO, 0, { L"Version", L"Version" },
      { L"Installed version of WicFix.", L"Installierte Version von WicFix." }, NONE },
    { PG_INFO, S_FIXES, UR_INFO, 0, { L"Fixes", L"Korrekturen" },
      { L"This many changes to the game's code are active.", L"So viele Änderungen am Spielcode haben geklappt." }, NONE },
    { PG_INFO, -1, UR_HEAD, 0, { L"Game", L"Spiel" }, NONE, NONE },
    { PG_INFO, S_GAMEVER, UR_INFO, 0, { L"Version of the game", L"Version des Spiels" },
      { L"Version 1.0.1.1 is supported.", L"Unterstützt wird die Version 1.0.1.1." }, NONE },
    { PG_INFO, S_GFX, UR_INFO, 0, { L"Graphics", L"Grafik" },
      { L"The graphics interface the game uses.", L"Womit das Spiel gerade zeichnet." }, NONE },
    { PG_INFO, S_RAM, UR_INFO, 0, { L"Memory", L"Speicher" },
      { L"The game cannot use more than 4 GB.", L"Mehr als 4 GB kann das Spiel nicht nutzen." }, NONE },
    { PG_INFO, S_MISSION, UR_INFO, 0, { L"Mission", L"Mission" },
      { L"Name of the map and your side.", L"Kartenname und deine Seite." }, NONE },
};
#define NENT ((int)(sizeof(k_ent) / sizeof(k_ent[0])))

static const int k_fps[] = { 0, 30, 60, 75, 90, 120, 144, 165, 240 };
static const int k_keep[] = { 0, 3, 5, 10 };
static const wchar_t *const k_presetName[4][2] = { { L"Original", L"Original" }, { L"More", L"Mehr" }, { L"A lot", L"Viel" },
                                                  { L"Maximum", L"Maximum" } };
static const wchar_t *const k_brief[3][2] = { { L"wait for a click", L"auf Klick warten" }, { L"start automatically", L"von selbst los" },
                                              { L"start at once", L"gleich starten" } };   /* order = WBR_* */

/* Settings that are only read at the start of the game */
static struct { int id; const char *key; int def, start, now, told; } g_rs[] = {
    { S_INTRO, "SkipIntro", 1, 0, 0, 0 }, { S_DX10, "KeepDX10Setting", 1, 0, 0, 0 },
    { S_MOUSE, "KeepMouseSpeed", 0, 0, 0, 0 }, { S_GDBG, "GameDebugLog", 0, 0, 0, 0 } };
#define NRS ((int)(sizeof(g_rs) / sizeof(g_rs[0])))

static int Restart(int id)
{
    int i;
    for (i = 0; i < NRS; i++)
        if (g_rs[i].id == id)
            return i;
    return -1;
}

static void SaveInt(const char *key, int v)
{
    Cfg_SetInt(key, v);
    if (!Wf_IniWritable())
        Menu_Toast(5000, 1, TR(L"wicfix.ini cannot be written: the setting ends with the game.",
                               L"wicfix.ini lässt sich nicht schreiben: Die Einstellung gilt nur bis zum Spielende."));
}

/* 0 = this row cannot work with the code the game has in memory */
static int Usable(int id)
{
    switch (id) {
    case S_PRESET: case S_OBJ: case S_UNIT: case S_TREE: return g_gfxOk;
    case S_FAR:      return !g_gfxErr;
    case S_SHADOW:   return g_shOk;
    case S_HELP:     return !g_helpBad;
    case S_BRIEF:    return Wf_Can(WL_BRIEF);
    case S_FPS:      return Wf_Can(WL_MAXFPS);
    case S_SHOWFPS:  return Wf_Can(WL_SHOWFPS);
    case S_ALTENTER: return Wf_Can(WL_ALTENTER);
    case S_ALTTAB:   return Wf_Can(WL_ALTTAB);
    }
    return 1;
}

static int Pos(int id, int *n, int *exact)
{
    int i;
    *n = 2;
    *exact = 1;
    switch (id) {
    case S_PRESET: *n = 4; return PresetPos(g_mul, exact);
    case S_OBJ: case S_UNIT: case S_TREE: case S_SHADOW: case S_FAR:
        *n = NPCT;
        return ListPos(k_pct, NPCT, g_mul[id - S_OBJ], exact);
    case S_BRIEF:    *n = 3; return Wf_Get(WL_BRIEF);
    case S_HELP:     return g_help != 0;
    case S_FPS:      *n = (int)(sizeof(k_fps) / sizeof(k_fps[0])); return ListPos(k_fps, *n, Wf_Get(WL_MAXFPS), exact);
    case S_SHOWFPS:  return Wf_Get(WL_SHOWFPS);
    case S_ALTENTER: return Wf_Get(WL_ALTENTER);
    case S_ALTTAB:   return Wf_Get(WL_ALTTAB);
    case S_LOG:      return Wf_Get(WL_LOG);
    case S_MEM:      return Wf_Get(WL_MEMLOG);
    case S_KEEP:     *n = (int)(sizeof(k_keep) / sizeof(k_keep[0])); return ListPos(k_keep, *n, Wf_Get(WL_KEEPLOGS), exact);
    }
    i = Restart(id);
    return i >= 0 && g_rs[i].now;
}

static void SetMul(int g, int pct)
{
    if (g_mul[g] == pct)
        return;
    g_mul[g] = pct;
    SaveInt(k_grKey[g], pct);
    if (g == GR_SHADOW)
        g_dirtySh = 1;
    else if (g != GR_FAR)
        g_dirtyLod = 1;
}

static void Apply(int id, int p)
{
    int i;
    switch (id) {
    case S_PRESET:
        for (i = 0; i < GR_COUNT; i++)
            SetMul(i, k_preset[p][i]);
        Log("Setting: view distance and detail %d (objects %d, units %d, trees %d, shadows %d, horizon %d %%)", p, g_mul[0],
            g_mul[1], g_mul[2], g_mul[3], g_mul[4]);
        return;
    case S_OBJ: case S_UNIT: case S_TREE: case S_SHADOW: case S_FAR:
        SetMul(id - S_OBJ, k_pct[p]);
        Log("Setting: %s=%d", k_grKey[id - S_OBJ], k_pct[p]);
        return;
    case S_BRIEF:
        Wf_Set(WL_BRIEF, p);
        SaveInt("WaitForClick", p == WBR_WAIT);
        SaveInt("NoClickToContinue", p == WBR_ATONCE);
        Log("Setting: after the briefing = %s", p == WBR_WAIT ? "wait for a click" : p == WBR_ATONCE ? "start at once" : "original");
        return;
    case S_HELP:
        g_help = p;
        SaveInt("HelpAllies", p);
        Log("Setting: HelpAllies=%d", p);
        if (CampaignMission() && Py_Ready())
            HelpApply();
        return;
    case S_FPS:
        Wf_Set(WL_MAXFPS, k_fps[p]);
        SaveInt("MaxFps", k_fps[p]);
        Log("Setting: MaxFps=%d", k_fps[p]);
        return;
    case S_SHOWFPS:
        Wf_Set(WL_SHOWFPS, p);
        Menu_ShowFps(p);
        SaveInt("ShowFps", p);
        return;
    case S_ALTENTER:
        Wf_Set(WL_ALTENTER, p);
        SaveInt("BlockAltEnter", p);
        Log("Setting: BlockAltEnter=%d", p);
        return;
    case S_ALTTAB:
        Wf_Set(WL_ALTTAB, p);
        SaveInt("IgnoreAltTab", p);
        Log("Setting: IgnoreAltTab=%d", p);
        return;
    case S_LOG:
        SaveInt("Log", p);
        Wf_Set(WL_LOG, p);
        return;
    case S_MEM:
        Wf_Set(WL_MEMLOG, p);
        SaveInt("MemoryLog", p);
        return;
    case S_KEEP:
        Wf_Set(WL_KEEPLOGS, k_keep[p]);
        SaveInt("KeepLogs", k_keep[p]);
        return;
    }
    i = Restart(id);
    if (i < 0)
        return;
    g_rs[i].now = p;
    SaveInt(g_rs[i].key, p);
    Log("Setting: %s=%d (next start)", g_rs[i].key, p);
    if (p != g_rs[i].start && !g_rs[i].told) {
        g_rs[i].told = 1;
        Menu_SetDirty();
    }
}

static void Run(int id)
{
    char path[MAX_PATH], dir[MAX_PATH];
    DWORD kb, now = GetTickCount();
    int n;
    switch (id) {
    case S_REPORT:
        if (!WriteReport(path, sizeof(path))) {
            Menu_Toast(5000, 1, TR(L"The report could not be written.", L"Der Bericht ließ sich nicht schreiben."));
            return;
        }
        Menu_Toast(8000, 0, TR(L"Report made. It is in the folder " WF_OLDLOGS_W L".", L"Bericht erstellt. Er liegt im Ordner " WF_OLDLOGS_W L"."));
        OpenFolder(NULL, path);
        return;
    case S_FOLDER:
        _snprintf(dir, MAX_PATH, "%s" WF_OLDLOGS, Wf_LogDir());
        dir[MAX_PATH - 1] = 0;
        if (GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES)
            lstrcpynA(dir, Wf_LogDir(), MAX_PATH);
        n = lstrlenA(dir);
        if (n > 3 && dir[n - 1] == '\\')
            dir[n - 1] = 0;
        if (!OpenFolder(dir, NULL))
            Menu_Toast(5000, 1, TR(L"The folder could not be opened.", L"Der Ordner ließ sich nicht öffnen."));
        return;
    case S_DELETE:
        if (!g_armed || (LONG)(g_armed - now) < 0) {
            g_armed = now + 4000;
            if (!g_armed)
                g_armed = 1;
            return;
        }
        g_armed = 0;
        n = OldLogs(1, &kb);
        Log("Old logs deleted: %d files, %lu KB", n, kb);
        if (n)
            Menu_Toast(4000, 0, n == 1 ? TR(L"%d old log deleted.", L"%d altes Protokoll gelöscht.")
                                       : TR(L"%d old logs deleted.", L"%d alte Protokolle gelöscht."), n);
        else
            Menu_Toast(4000, 0, TR(L"There are no old logs.", L"Es gibt keine alten Protokolle."));
        g_oldCount = OldLogs(0, &g_oldKb);
        return;
    }
}

static int KindOf(int id)
{
    int i;
    for (i = 0; i < NENT; i++)
        if (k_ent[i].id == id)
            return k_ent[i].kind;
    return -1;
}

static void Act(int id, int op, int v)
{
    int kind = KindOf(id), n, exact, cur, p;
    if (kind == UR_ACTION) {
        if (op == UO_RUN)
            Run(id);
        return;
    }
    if (kind != UR_TOGGLE && kind != UR_CHOICE && kind != UR_SLIDER)
        return;
    if (!Usable(id))
        return;
    cur = Pos(id, &n, &exact);
    if (op == UO_SET)
        p = kind == UR_TOGGLE ? v != 0 : v < 0 ? 0 : v >= n ? n - 1 : v;
    else if (op != UO_STEP && op != UO_RUN)
        return;
    else if (kind == UR_TOGGLE)
        p = !cur;
    else if (op == UO_RUN)
        p = (cur + 1) % n;
    else if (kind == UR_CHOICE)
        p = (cur + (v < 0 ? n - 1 : 1)) % n;
    else {
        p = cur + (v < 0 ? (exact ? -1 : 0) : 1);
        p = p < 0 ? 0 : p >= n ? n - 1 : p;
    }
    if (p != cur || !exact)
        Apply(id, p);
}

/* Text (and highlight) of the value column */
static void Value(UiRow *r)
{
    int exact = 1, ok, skipped;
    wchar_t *o = r->value;
    const int cap = (int)(sizeof(r->value) / sizeof(r->value[0]));
    if (r->kind == UR_TOGGLE || r->kind == UR_CHOICE || r->kind == UR_SLIDER)
        r->pos = Pos(r->id, &r->n, &exact);
    if (r->kind == UR_TOGGLE) {
        lstrcpynW(o, r->pos ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"), cap);
        if (r->pos)
            r->flags |= URF_ON;
    }
    switch (r->id) {
    case S_PRESET:
        lstrcpynW(o, exact ? k_presetName[r->pos][g_de] : TR(L"mixed", L"gemischt"), cap);
        if (!exact || r->pos)
            r->flags |= URF_ON;
        break;
    case S_OBJ: case S_UNIT: case S_TREE: case S_SHADOW: case S_FAR:
        MulText(g_mul[r->id - S_OBJ], o, cap);
        if (g_mul[r->id - S_OBJ] != 100)
            r->flags |= URF_ON;
        break;
    case S_BRIEF:
        lstrcpynW(o, k_brief[r->pos][g_de], cap);
        break;
    case S_FPS:
        if (Wf_Get(WL_MAXFPS)) {
            _snwprintf(o, cap, L"%d", Wf_Get(WL_MAXFPS));
            r->flags |= URF_ON;
        } else
            lstrcpynW(o, TR(L"off", L"aus"), cap);
        break;
    case S_KEEP:
        if (Wf_Get(WL_KEEPLOGS))
            _snwprintf(o, cap, L"%d", Wf_Get(WL_KEEPLOGS));
        else
            lstrcpynW(o, TR(L"none", L"keine"), cap);
        break;
    case S_REPORT:
        lstrcpynW(o, TR(L"Make", L"Erstellen"), cap);
        break;
    case S_FOLDER:
        lstrcpynW(o, TR(L"Open", L"Öffnen"), cap);
        break;
    case S_DELETE:
        if (g_armed && (LONG)(g_armed - GetTickCount()) >= 0) {
            r->flags |= URF_ARMED;
            lstrcpynW(o, TR(L"Sure?", L"Sicher?"), cap);
        } else
            lstrcpynW(o, TR(L"Delete", L"Löschen"), cap);
        if (g_oldCount)
            _snwprintf(r->desc, sizeof(r->desc) / sizeof(r->desc[0]),
                       TR(L"Removes only the logs of WicFix. Now: %d files, %lu KB.", L"Entfernt nur die Protokolle von WicFix. Jetzt: %d Dateien, %lu KB."),
                       g_oldCount, g_oldKb);
        else
            lstrcpynW(r->desc, TR(L"Removes only the logs of WicFix. There are none now.",
                                  L"Entfernt nur die Protokolle von WicFix. Zurzeit gibt es keine."), 200);
        break;
    case S_VER:
        _snwprintf(o, cap, L"%hs", Wf_Version());
        break;
    case S_FIXES:
        Wf_Counts(&ok, &skipped);
        _snwprintf(o, cap, TR(L"%d active, %d skipped", L"%d aktiv, %d übersprungen"), ok, skipped);
        if (skipped)
            lstrcpynW(r->risk, TR(L"Skipped ones are listed in the log (wicfix.log).", L"Übersprungene stehen im Protokoll (wicfix.log)."), 120);
        break;
    case S_GAMEVER:
        lstrcpynW(o, L"1.0.1.1", cap);
        break;
    case S_GFX:
        if (g_inf.dx)
            _snwprintf(o, cap, L"DirectX %d, %d x %d", g_inf.dx, g_inf.w, g_inf.h);
        else
            lstrcpynW(o, L"-", cap);
        break;
    case S_RAM:
        if (g_inf.limitMb) {
            DWORD h = g_inf.usedMb * 100 / 1024;
            _snwprintf(o, cap, TR(L"%lu.%02lu of %lu GB", L"%lu,%02lu von %lu GB"), h / 100, h % 100, (g_inf.limitMb + 512) / 1024);
            r->bar = (float)g_inf.usedMb / (float)g_inf.limitMb;
            if (g_inf.limitMb <= 2048)
                lstrcpynW(r->risk, TR(L"Windows gives the game only 2 GB. WicFix-Setup can raise that to 4 GB.",
                                      L"Windows gibt dem Spiel nur 2 GB. WicFix-Setup kann das auf 4 GB anheben."), 120);
        } else
            lstrcpynW(o, L"-", cap);
        break;
    case S_MISSION:
        if (g_inf.map[0])
            _snwprintf(o, cap, L"%hs, %ls", g_inf.map, TeamName(g_inf.team));
        else
            lstrcpynW(o, TR(L"none", L"keine"), cap);
        break;
    }
    o[cap - 1] = 0;
    r->desc[199] = 0;
}

static int Rows(int page, UiRow *out, int max)
{
    int i, n = 0;
    for (i = 0; i < NENT && n < max; i++) {
        const Ent *e = &k_ent[i];
        UiRow *r = &out[n];
        if (e->page != page)
            continue;
        memset(r, 0, sizeof(*r));
        r->id = e->id;
        r->kind = e->kind;
        r->flags = e->flags;
        r->bar = -1.0f;
        lstrcpynW(r->label, e->label[g_de], sizeof(r->label) / sizeof(r->label[0]));
        if (e->desc[g_de])
            lstrcpynW(r->desc, e->desc[g_de], sizeof(r->desc) / sizeof(r->desc[0]));
        if (e->risk[g_de])
            lstrcpynW(r->risk, e->risk[g_de], sizeof(r->risk) / sizeof(r->risk[0]));
        if (e->id >= 0)
            Value(r);
        if (e->id >= 0 && !Usable(e->id)) {
            r->flags |= URF_NA;
            lstrcpynW(r->desc, TR(L"Not possible: the game's code is different from what WicFix expects (see wicfix.log).",
                                  L"Geht nicht: Der Spielcode ist anders, als WicFix ihn erwartet (siehe wicfix.log)."), 200);
            r->risk[0] = 0;
        }
        n++;
    }
    return n;
}

static int RowsGfx(UiRow *o, int m) { return Rows(PG_GFX, o, m); }
static int RowsEngine(UiRow *o, int m) { return Rows(PG_ENGINE, o, m); }
static int RowsLog(UiRow *o, int m) { return Rows(PG_LOG, o, m); }
static int RowsInfo(UiRow *o, int m) { return Rows(PG_INFO, o, m); }

static const UiPage k_pages[] = {
    { PG_GFX, UIS_WICFIX, IC_MONITOR, { L"Graphics", L"Grafik" }, RowsGfx, Act, NULL, NULL, NULL },
    { PG_ENGINE, UIS_WICFIX, IC_CHIP, { L"Engine", L"Engine" }, RowsEngine, Act, NULL, NULL, NULL },
    { PG_LOG, UIS_WICFIX, IC_DOC, { L"Log", L"Protokoll" }, RowsLog, Act, NULL, NULL, NULL },
    { PG_INFO, UIS_WICFIX, IC_INFO, { L"Info", L"Info" }, RowsInfo, Act, NULL, NULL, NULL },
};

/* interface (settings.h) */
static void LoadValues(void)
{
    int i;
    for (i = 0; i < GR_COUNT; i++) {
        g_mul[i] = Cfg_GetInt(k_grKey[i], 100);
        if (g_mul[i] < 100)
            g_mul[i] = 100;
        if (g_mul[i] > 400)
            g_mul[i] = 400;
    }
    g_help = Cfg_GetInt("HelpAllies", 1) != 0;
    for (i = 0; i < NRS; i++)
        g_rs[i].start = g_rs[i].now = Cfg_GetInt(g_rs[i].key, g_rs[i].def) != 0;
    g_dbgAtStart = g_rs[Restart(S_GDBG)].start;
}

void Settings_Install(void)
{
    int i;
    if (g_installed)
        return;
    g_installed = 1;
    LoadValues();
    GfxInstall();
    g_oldCount = OldLogs(0, &g_oldKb);
    for (i = 0; i < (int)(sizeof(k_pages) / sizeof(k_pages[0])); i++)
        Menu_AddPage(&k_pages[i]);
    Menu_ShowFps(Wf_Get(WL_SHOWFPS));
    Log("Settings: view distance (%%) objects %d, units %d, trees %d, shadows %d, horizon %d; help allies %s", g_mul[0], g_mul[1],
        g_mul[2], g_mul[3], g_mul[4], g_help ? "on" : "off");
}

void Settings_Frame(int inMission)
{
    DWORD now = GetTickCount();
    if (!g_installed)
        return;
    if (!g_gfxErr) {
        __try {
            GfxFrame();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_gfxErr = 1;                /* no second try */
            g_gfxOk = g_shOk = 0;
            Log("Graphics: exception %08lX, the view distances are no longer changed", GetExceptionCode());
        }
    }
    if (inMission) {
        __try {
            HelpFrame(now);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_hs.run = 0;
        }
    } else
        g_hs.game = 0;
    if (!g_inf.t || now - g_inf.t >= 1000)
        InfoUpdate(now);
}

void Settings_MissionStarted(void)
{
    g_hs.game = 0;
}
