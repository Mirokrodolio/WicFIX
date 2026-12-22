#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <locale.h>
#include "../wicfix.h"
#include "../cheatmod.h"
#include "../ui.h"
#include "../mapstart.h"
#include "../pyrun.h"
#include "../mission_int.h"
#include "../share.h"
#include "../coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))

int g_de, g_noLaa;
char g_dir[MAX_PATH], g_ini[MAX_PATH];
static char s_docs[MAX_PATH], s_out[MAX_PATH];
static int g_fail, g_pass, g_quiet;
static char g_log[4000];
void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    _vsnprintf(g_log, sizeof(g_log) - 1, fmt, a);
    va_end(a);
    if (!g_quiet)
        printf("    log: %s\n", g_log);
}
BOOL WriteMem(void *d, const void *s, SIZE_T n) { (void)d; (void)s; (void)n; return FALSE; }
BOOL PatchCode(DWORD va, const BYTE *e, SIZE_T n, const BYTE *r, SIZE_T m, const char *w) { (void)va; (void)e; (void)n; (void)r; (void)m; (void)w; return FALSE; }
BOOL PatchCall(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
BOOL PatchJmp(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
BOOL Cheat_JmpPatch(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { (void)va; (void)t; (void)e; (void)n; (void)w; return FALSE; }
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { (void)ms; (void)fmt; }

static int f_custom, f_refuse, f_started, f_left, f_any, f_pyReady = 1, f_evals;
static char f_bootAll[200000];
static char f_map[32], f_boot[200], f_poll[512], f_ovr[200], f_lastEval[300], f_cur[32];
static wchar_t f_toast[300], f_hud1[64], f_hud2[96], f_msg[300];
static float f_bar;
static int f_gtObj, f_gtOk = 1, f_gtClear, f_team;
static const UiPage *f_page;
int Map_Start(const char *folder, int diff, int team, const char *boot, const wchar_t **reason)
{
    (void)diff;
    if (f_refuse) {
        *reason = L"refused";
        return 0;
    }
    strcpy(f_map, folder);
    f_team = team;
    strncpy(f_boot, boot, sizeof(f_boot) - 1);
    strncpy(f_bootAll, boot, sizeof(f_bootAll) - 1);
    f_started++;
    return 1;
}
int Map_IsCustom(void) { return f_custom; }
int Map_Current(char *folder, int cap) { lstrcpynA(folder, f_cur, cap); return f_cur[0] != 0; }
void Map_Leave(void) { f_left++; }
int Py_Ready(void) { return f_pyReady; }
int Py_EvalStr(const char *expr, char *out, int cap)
{
    f_evals++;
    strncpy(f_lastEval, expr, sizeof(f_lastEval) - 1);
    if (strstr(expr, "error_text"))
        lstrcpynA(out, "test error", cap);
    else
        lstrcpynA(out, f_poll, cap);
    return 1;
}
void Menu_AddPage(const UiPage *p) { f_page = p; }
void Menu_Close(void) { }
static int f_open = -1, f_lobby;
static char f_clip[200];
static WmMission f_duo;
void Menu_Open(int page) { f_open = page; }
void Front_Duo(void) { f_open = PG_COOP; }
int Lobby_SetMission(const struct WmMission *m, const wchar_t **why) { (void)why; f_lobby = m != NULL; if (m) f_duo = *m; return 1; }
int Clip_Set(const char *s) { strcpy(f_clip, s); return 1; }
wchar_t *Clip_Get(void)
{
    wchar_t *w = (wchar_t *)malloc(sizeof(f_clip) * 2);
    int i;
    for (i = 0; i < (int)sizeof(f_clip); i++)
        w[i] = (BYTE)f_clip[i];
    return w;
}
void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...)
{
    va_list a;
    (void)ms; (void)warn;
    va_start(a, fmt);
    _vsnwprintf(f_toast, NEL(f_toast) - 1, fmt, a);
    va_end(a);
}
void Menu_SetHud(const wchar_t *a, const wchar_t *b, float bar) { lstrcpynW(f_hud1, a, 64); lstrcpynW(f_hud2, b, 96); f_bar = bar; }
void Cheat_Override(const char *k, int v) { sprintf(f_ovr + strlen(f_ovr), "%s=%d ", k, v); }
void Cheat_OverrideClear(void) { f_ovr[0] = 0; }
int Cheat_AnyUsed(void) { return f_any; }
int Gt_Objective(const char *n, const wchar_t *t, const wchar_t *l) { (void)n; (void)l; f_gtObj += t[0] != 0; return f_gtOk; }
int Gt_Message(const wchar_t *t, const wchar_t *s, const char *p, const char *snd, float secs, int id)
{
    (void)s; (void)p; (void)snd; (void)secs; (void)id;
    lstrcpynW(f_msg, t, NEL(f_msg));
    return f_gtOk;
}
void Gt_Clear(void) { f_gtObj = 0; f_gtClear++; }
/* a game for two: coop.c, costory.c, coend.c, cocheat.c */
static int f_own, f_owner = -1, f_ownStarted, f_coCheat = -1, f_enter, f_again;
static DWORD f_mates[2] = { 0x1111, 0x2222 };
static int f_nmates, f_ncmd;
static struct { DWORD ip; char c[200]; int now; } f_cmd[600];
int Map_HostOwn(const char *folder, int diff, int team, const char *boot, const wchar_t **reason) { f_ownStarted++; return Map_Start(folder, diff, team, boot, reason); }
int Coop_Own(void) { return f_own; }
int Coop_MateOwner(void) { return f_owner; }
int Coop_MatePlayers(DWORD *ip, int max) { int i; for (i = 0; i < f_nmates && i < max; i++) ip[i] = f_mates[i]; return i; }
int CoCheat_On(int k) { return k == f_coCheat; }
void Story_Command(DWORD ip, const char *name) { if (f_ncmd < NEL(f_cmd)) { f_cmd[f_ncmd].ip = ip; lstrcpynA(f_cmd[f_ncmd].c, name, 200); f_cmd[f_ncmd++].now = 0; } }
void Story_Now(DWORD ip, const char *name) { Story_Command(ip, name); f_cmd[f_ncmd - 1].now = 1; }
void Sp_Enter(void) { f_enter++; }
void Sp_Leave(void) { f_enter--; }
void End_Again(void) { f_again++; }

static HRESULT WINAPI MyFolder(HWND h, int id, HANDLE t, DWORD f, LPSTR out)
{
    (void)h; (void)t; (void)f;
    strcpy(out, id == CSIDL_PERSONAL ? s_docs : "");
    return S_OK;
}

static void Check(int ok, const char *fmt, ...)
{
    char t[600];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(t, sizeof(t) - 1, fmt, a);
    t[sizeof(t) - 1] = 0;
    va_end(a);
    if (ok)
        g_pass++;
    else
        g_fail++;
    if (!ok || !g_quiet)
        printf("%s %s\n", ok ? "ok  " : "FAIL", t);
}

static int Redirect(void)
{
    BYTE *b = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    DWORD old;
    for (; d->Name; d++) {
        IMAGE_THUNK_DATA *n = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk), *f = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++)
            if (!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal) && !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, "SHGetFolderPathA")) {
                VirtualProtect(&f->u1.Function, 4, PAGE_READWRITE, &old);
                f->u1.Function = (DWORD)MyFolder;
                return 1;
            }
    }
    return 0;
}

static DWORD s_rnd = 12345;
static int Rnd(int n) { s_rnd = s_rnd * 1103515245u + 12345u; return (int)((s_rnd >> 8) % (DWORD)n); }

static const char *Tail(const char *boot) { const char *p = strstr(boot, ").boot({"); return p ? p : ""; }

/* nothing but numbers, brackets and our own words behind the runtime */
static int Harmless(const char *boot)
{
    const char *p = Tail(boot);
    if (!*p)
        return 0;
    for (; *p; p++)
        if (!strchr("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_()[]{}.,:'-\n ", *p))
            return 0;
    return strstr(Tail(boot), "import") == NULL && strstr(Tail(boot), "__") == NULL;
}

static void Dump(const char *name, const WmMission *m)
{
    char path[MAX_PATH], *b = Wm_ToBoot(m, 1);
    FILE *f;
    sprintf(path, "%s\\boot_%s.py", s_out, name);
    f = b ? fopen(path, "wb") : NULL;
    if (f) {
        fwrite(b, 1, strlen(b), f);
        fclose(f);
    }
    Check(b && f && Harmless(b), "boot text %s (%u bytes, data part %u)", name, b ? (unsigned)strlen(b) : 0, b ? (unsigned)strlen(Tail(b)) : 0);
    free(b);
}

static void TestTables(void)
{
    int n, i, k, cnt[4] = { 0 };
    const WmUnitType *t = Wm_UnitTypes(&n);
    static WmMission m;
    wchar_t why[160];
    for (i = 0; i < n; i++) {
        for (k = 0; k < i; k++)
            if (!strcmp(t[i].key, t[k].key))
                Check(0, "type %s twice", t[i].key);
        if (t[i].team < 1 || t[i].team > 3 || t[i].cost < 300 || !t[i].name[0][0] || !t[i].name[1][0] || wcslen(t[i].name[1]) > 60 ||
            strncmp(t[i].key, t[i].team == 1 ? "US_" : t[i].team == 2 ? "NATO_" : "USSR_", 3) || Wm_UnitType(t[i].key) != &t[i])
            Check(0, "type %s", t[i].key);
        cnt[t[i].team]++;
    }
    Check(cnt[1] == 20 && cnt[2] == 20 && cnt[3] == 20, "unit types %d (%d/%d/%d)", n, cnt[1], cnt[2], cnt[3]);
    Check(!Wm_UnitType("os.system") && !Wm_UnitType(NULL) && !Wm_UnitType(""), "unknown types refused");
    for (i = k = 0; i < Map_Count(); i++) {
        const MapInfo *mi = Map_Get(i);
        const WmPlace *p = Wm_Place(mi->folder);
        if (!p) {
            Check(0, "no places for %s", mi->folder);
            continue;
        }
        Wm_Default(&m, mi->folder, WM_SURVIVAL);
        if (!Wm_Check(&m, why, 160) || m.npts != 2 + p->nspawn)
            Check(0, "default survival on %s: %ls", mi->folder, why);
        else
            k++;
        Wm_Default(&m, mi->folder, WM_STORY);
        if (!Wm_Check(&m, why, 160) || m.npts != 1)
            Check(0, "default story on %s: %ls", mi->folder, why);
    }
    Check(k == Map_Count() && k == 29, "default missions valid on %d maps", k);
}

static void TestFormat(void)
{
    static WmMission a, b, c;
    const wchar_t *err, *title;
    wchar_t why[160];
    char *t, *t2;
    int i, k, n, n2, len, boots = 0, loaded = 0, playable = 0, bad = 0;
    for (i = 0; Wm_Example(i, &a, &title); i++) {
        Check(Wm_Check(&a, why, 160), "%ls is playable (%ls)", title, why);
        t = Wm_ToText(&a, &n);
        Check(Wm_FromText(&b, t, n, &err) && !Wm_Lost(), "%ls: text loads (%d bytes), %d lost", title, n, Wm_Lost());
        t2 = Wm_ToText(&b, &n2);
        Check(n == n2 && !memcmp(t, t2, n) && b.ntrig == a.ntrig && b.ngroups == a.ngroups && b.npts == a.npts, "%ls: round trip", title);
        free(t);
        free(t2);
    }
    /* awkward text */
    Wm_Default(&a, "seattle2", WM_SURVIVAL);
    strcpy(a.name, "T\xC3\xA4st \\n = ; [x] 'quote\" \xE2\x82\xAC");
    strcpy(a.text, "Zeile 1\nZeile 2 \\ Ende\xFF\xC3");
    a.trig[0].id = 7;
    a.trig[0].nact = 2;
    a.trig[0].cond = WC_START;
    a.trig[0].act[0].kind = WT_MESSAGE;
    strcpy(a.trig[0].act[0].text, "  '); import os #\n\\n");
    a.trig[0].act[1].kind = 99;
    a.ntrig = 1;
    t = Wm_ToText(&a, &n);
    Check(Wm_FromText(&b, t, n, &err) && !strcmp(b.name, a.name) && !strcmp(b.text, "Zeile 1\nZeile 2 \\ Ende") && b.trig[0].nact == 1 &&
          strstr(b.trig[0].act[0].text, "'); import os #\n\\n"), "awkward texts survive, broken ones are repaired");
    t2 = Wm_ToBoot(&b, 1);
    Check(t2 && Harmless(t2) && !strstr(Tail(t2), "import"), "text of the file is not in the boot text");
    free(t2);
    free(t);
    Check(!Wm_FromText(&b, "", 0, &err) && !Wm_FromText(&b, "hello", 5, &err) && !Wm_FromText(&b, "[point]\nid=1\n[wfm]\nversion=1\n", 30, &err),
          "foreign files refused: %ls", err);
    Check(!Wm_FromText(&b, "[wfm]\nversion=2\n", 16, &err) && err, "newer version refused: %ls", err);
    t = "[wfm]\nversion=1\nmap=seattle2\npoints=99999999999\nteam=mars\nfoo=1\n[point]\nid=1\nkind=start\npos=nan inf 1e99\nradius=-5\n"
        "[point]\nid=1\nkind=zone\n[new section]\nid=5\n[group]\nid=3\nunit=9999 US_M60A3\nunit=-4 US_M60A3\nunit=2 nonsense\n";
    Check(Wm_FromText(&b, t, (int)strlen(t), &err) && b.ap == 9900 && b.team == 1 && b.npts == 1 && b.pts[0].x == 0.0f && b.pts[0].r == 5.0f &&
          b.ngroups == 1 && b.groups[0].nunits == 2 && b.groups[0].units[0].count == 24, "wild numbers are clamped, unknown keys ignored");
    Check(Wm_Lost() == 5, "left out parts are counted: %d", Wm_Lost());
    {
        static char big[200000];
        int at = sprintf(big, "[wfm]\nversion=1\nmap=SeaTTle2\n");
        for (i = 0; i < WM_MAXPTS + 5; i++)
            at += sprintf(big + at, "[point]\nid=%d\nkind=way\npos=700 0 700\nradius=20\n", i + 1);
        at += sprintf(big + at, "[trigger]\nid=1\nwhen=start 0 0\n");
        for (i = 0; i < WM_MAXACT + 3; i++)
            at += sprintf(big + at, "do=%s 0 0 0\n", i == 1 ? "dance" : "win");
        Check(Wm_FromText(&b, big, at, &err) && b.npts == WM_MAXPTS && Wm_Lost() == 5 + 3 + 1, "too much is counted, too: %d", Wm_Lost());
        Check(!strcmp(b.map, "seattle2"), "spelling of the map as in the table: %s", b.map);
    }
    Check(!Wm_Check(&b, why, 160), "... and the check finds the rest: %ls", why);
    /* checks */
    Wm_Example(0, &a, NULL);
#define CASE(change, what) do { c = a; change; Check(!Wm_Check(&c, why, 160), "check: %s -> %ls", what, why); } while (0)
    CASE(strcpy(c.map, "../x"), "map");
    CASE(c.pts[0].kind = WP_WAY, "no start");
    CASE(c.pts[1].kind = WP_START, "two starts");
    CASE(c.pts[1].x = 4000, "outside");
    CASE(c.groups[1].nunits = 0, "empty group");
    CASE(strcpy(c.groups[1].units[0].type, "US_Nuke"), "unknown unit");
    CASE(c.groups[1].spawn = 77, "spawn missing");
    CASE(c.groups[1].target = 0, "target missing");
    CASE(c.trig[1].nact = 0, "empty block");
    CASE(c.trig[1].act[0].ref = 55, "action without group");
    CASE(c.trig[5].ref = 0, "condition without zone");
    CASE(c.trig[0].act[0].text[0] = 0, "message without text");
    CASE((c.trig[1].cond = WC_WAVE_DONE), "wave in a story");
    CASE((c.trig[1].cond = WC_TRIGGER, c.trig[1].ref = 2), "block waits for itself");
    CASE((c.groups[0].units[0].count = 24, c.groups[0].units[1].count = 24, c.groups[1] = c.groups[0], c.groups[1].id = 2), "too many units");
    Wm_Default(&a, "seattle2", WM_SURVIVAL);
    CASE(c.kinds = 0, "no enemies");
    CASE(c.holdZone = 1, "zone is not a zone");
    /* broken files */
    g_quiet = 1;
    for (i = 0; i < 60000; i++) {
        if (i % 4 == 3)
            Wm_Default(&a, Map_Get(Rnd(Map_Count()))->folder, WM_SURVIVAL);
        else
            Wm_Example(i % 3, &a, NULL);
        t = Wm_ToText(&a, &n);
        len = n;
        for (k = Rnd(12) + 1; k > 0; k--) {
            int p = Rnd(n), q = Rnd(n), l = Rnd(40);
            switch (Rnd(6)) {
            case 0: t[p] = (char)Rnd(256); break;
            case 1: t[p] = "0123456789-=[]\n\\ '"[Rnd(18)]; break;
            case 2: if (p + l < n && q + l < n) memmove(t + p, t + q, l); break;
            case 3: len = Rnd(n) + 1; break;
            case 4: if (p + l < n) memset(t + p, "9 =\n-"[Rnd(5)], l); break;
            case 5: if (p + 12 < n) memcpy(t + p, i & 1 ? "2147483648 " : "-1 1e308 x", 10); break;
            }
        }
        if (Wm_FromText(&b, t, len, &err)) {
            loaded++;
            if (Wm_Check(&b, why, 160)) {
                playable++;
                if (playable % 20 == 0) {
                    t2 = Wm_ToBoot(&b, 1);
                    bad += !t2 || !Harmless(t2);
                    boots++;
                    free(t2);
                }
            }
            t2 = Wm_ToText(&b, &n2);
            bad += !Wm_FromText(&c, t2, n2, &err);
            free(t2);
        }
        free(t);
    }
    for (i = 0; i < 3000; i++) {
        for (k = 0; k < (int)sizeof(b); k++)
            ((BYTE *)&b)[k] = (BYTE)Rnd(256);
        if (i & 1)
            for (k = 0; k < (int)sizeof(b) / 4; k++)
                ((int *)&b)[k] %= 100;
        Wm_Check(&b, why, 160);
        t2 = Wm_ToText(&b, &n2);
        bad += !t2 || !Wm_FromText(&c, t2, n2, &err);
        free(t2);
        if (i % 30 == 0) {
            t2 = Wm_ToBoot(&b, 0);
            bad += !t2 || !Harmless(t2);
            free(t2);
        }
    }
    g_quiet = 0;
    Check(!bad, "60000 broken files: %d loaded, %d playable, %d boot texts looked at, 3000 random missions, %d problems", loaded, playable, boots, bad);
}

static void TestFiles(void)
{
    static WmMission a, b;
    static wchar_t names[64][64];
    wchar_t dir[MAX_PATH], c[64], want[MAX_PATH];
    const wchar_t *err;
    int n, i;
    Check(Wm_Dir(dir, MAX_PATH), "folder %ls", dir);
    MultiByteToWideChar(CP_ACP, 0, s_docs, -1, want, MAX_PATH);
    if (_wcsnicmp(dir, want, wcslen(want))) {
        Check(0, "folder is not the test folder: file tests skipped");
        return;
    }
    Check(GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES, "asking for the folder does not create it");
    n = Wm_List(names, 64);
    Check(n == 3 && GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES, "list without a folder: %d examples", n);
    Check(!Wm_CleanName(L" ..\\..//:*?", c) && !Wm_CleanName(L"", c), "names without a usable character refused");
    Check(Wm_CleanName(L"..\\..\\Windows\\x:y. ", c) && !wcscmp(c, L"Windowsxy"), "path in a name -> %ls", c);
    Check(Wm_CleanName(L"nul.txt", c) && c[0] == L'_' && Wm_CleanName(L"COM1", c) && c[0] == L'_' && Wm_CleanName(L"Conrad", c) && c[0] == L'C' &&
          Wm_CleanName(L"Com", c) && c[0] == L'C', "device names");
    Wm_Load(&a, names[0], &err);
    strcpy(a.name, "Br\xC3\xBC" "cke 2");
    Check(Wm_Save(&a, L"Brücke: 2?", &err), "save");
    Check(Wm_Save(&a, L"Brücke 2", &err), "save again over it");
    Check(Wm_Save(&a, L"Alpha", &err), "save a second one");
    Check(!Wm_Save(&a, L"???", &err), "save without a name: %ls", err);
    n = Wm_List(names, 64);
    Check(n == 5 && !wcscmp(names[0], L"Alpha") && !wcscmp(names[1], L"Brücke 2"), "list: %d entries, %ls, %ls", n, names[0], names[1]);
    Check(!Wm_Save(&a, names[Wm_List(names, 64) - 1], &err) && err, "no own file under the name of an example");
    Check(Wm_Load(&b, L"Brücke 2", &err) && !strcmp(b.name, a.name) && b.ntrig == a.ntrig, "load");
    Check(!Wm_Load(&b, L"gibt es nicht", &err), "load a missing one: %ls", err);
    for (i = 2; i < n; i++)
        Check(Wm_Load(&b, names[i], &err) && !Wm_Delete(names[i]), "example %ls loads and cannot be deleted", names[i]);
    Check(Wm_Delete(L"Alpha") && Wm_Delete(L"Brücke 2") && !Wm_Delete(L"Alpha") && Wm_List(names, 64) == 3, "delete");
}

static void Tick(int ms)
{
    DWORD t = GetTickCount();
    do {
        Wm_Frame();
        Sleep(5);
    } while ((int)(GetTickCount() - t) < ms);
}

static void TestRun(void)
{
    static WmMission m;
    const wchar_t *err;
    char best[64];
    Wm_Default(&m, "seattle2", WM_SURVIVAL);
    strcpy(m.author, "WicFix");
    m.allUnits = m.allTa = 1;
    f_refuse = 1;
    Check(!Wm_Play(&m, &err) && !wcscmp(err, L"refused") && !Wm_Playing(), "start refused: %ls", err);
    f_refuse = 0;
    Check(Wm_Play(&m, &err) && f_started == 1 && !strcmp(f_map, "seattle2") && f_team == 1 && f_gtObj == 2, "start asked, %d own objective texts", f_gtObj);
    Tick(50);
    Check(!Wm_Playing() && !f_ovr[0] && !f_evals, "waits for the loading, nothing changed yet");
    f_custom = 1;
    strcpy(f_poll, "0");
    Tick(20);
    Check(Wm_Playing() && strstr(f_ovr, "DropZoneAnywhere=1") && strstr(f_ovr, "AllUnits=1") && strstr(f_ovr, "AllTacticalAid=1") &&
          strstr(f_ovr, "TacticalAidTabs=1"), "overrides: %s", f_ovr);
    strcpy(f_poll, "777 1 0 10 0 1 85 0 -1 -1 0 0|");
    Tick(300);
    Check(!wcscmp(f_hud2, L"Erste Welle in 1:25"), "HUD: %ls / %ls", f_hud1, f_hud2);
    strcpy(f_poll, "777 1 3 10 14 0 0 2 -1 -1 1 0|1:2:3:15;2:3:2:480");
    Tick(300);
    Check(!wcscmp(f_hud1, L"Welle 3 von 10") && !wcscmp(f_hud2, L"Noch 14 Gegner") && wcsstr(f_toast, L"480"), "HUD: %ls / %ls, toast: %ls", f_hud1, f_hud2, f_toast);
    Check(strstr(f_lastEval, "error_text(0)") != NULL, "script error fetched for the log");
    strcpy(f_poll, "777 1 3 10 7 0 0 2 -1 18 1 0|3:5:28:0");
    Tick(300);
    Check(wcsstr(f_hud2, L"18") && f_bar > 0.49f && f_bar < 0.51f && strstr(f_lastEval, "poll(777, 2)"), "HUD: %ls, bar %.2f, asks %s", f_hud2, f_bar, f_lastEval);
    f_any = 1;
    Tick(300);
    f_any = 0;
    strcpy(f_poll, "777 3 4 10 7 0 0 3 -1 -1 1 1 301 -1 4711|");
    Tick(300);
    GetPrivateProfileStringA("Survival", "BestCheats_seattle2_1", "", best, sizeof(best), g_ini);
    Check(!strcmp(best, "3,301") && !f_hud1[0], "lost with cheats: best result kept apart (%s), %ls", best, f_toast);
    GetPrivateProfileStringA("Survival", "LastGame", "", best, sizeof(best), g_ini);
    Check(!best[0], "no challenge out of a game with cheats");
    strcpy(f_poll, "888 1 1 10 5 0 0 0 -1 -1 0 0|1:2:1:1");
    Tick(600);
    Check(!wcscmp(f_hud1, L"Welle 1 von 10") && !Wm_Status()->cheats && wcsstr(f_toast, L"Welle 1 kommt"), "Restart seen: %ls, %ls", f_hud1, f_toast);
    /* preview, elite units, supply */
    strcpy(f_poll, "888 1 4 10 0 1 45 4 -1 -1 0 0 200 -1 4711|2:8:5:8389389");
    Tick(300);
    Check(wcsstr(f_toast, L"Elite") && wcsstr(f_toast, L"von Nordwesten") && wcsstr(f_toast, L"Hubschrauber"), "preview: %ls", f_toast);
    Check(!wcscmp(f_hud2, L"In 0:45: Elite, Panzer und Hubschrauber von Nordwesten") , "HUD of the pause: %ls / %ls", f_hud1, f_hud2);
    strcpy(f_poll, "888 1 5 10 20 0 0 4 -1 -1 0 0 200 80 4711|3:2:5:781;4:9:5:776");
    Tick(300);
    Check(wcsstr(f_toast, L"Nachteule, Sense und Eiserner Hammer") && !wcscmp(f_hud2, L"Noch 20 Gegner, Elite: 80 %"), "elite: %ls | %ls", f_toast, f_hud2);
    strcpy(f_poll, "888 1 5 10 20 0 0 4 -1 -1 0 0 200 30 4711|5:10:9:2");
    Tick(300);
    Check(wcsstr(f_toast, L"Sense ist zerst") && wcsstr(f_toast, L"noch 2"), "one of them is gone: %ls", f_toast);
    strcpy(f_poll, "888 1 5 10 0 1 60 5 -1 -1 0 0 260 -1 4711|6:11:1000:20");
    Tick(300);
    Check(wcsstr(f_toast, L"1000 Punkte") && wcsstr(f_toast, L"Landezone"), "supply: %ls", f_toast);
    strcpy(f_poll, "888 2 10 10 0 0 0 10 -1 -1 0 1 872 -1 4711|");
    Tick(300);
    GetPrivateProfileStringA("Survival", "Best_seattle2_1", "", best, sizeof(best), g_ini);
    Check(!strcmp(best, "10,872"), "won: %s, %ls", best, f_toast);
    GetPrivateProfileStringA("Survival", "LastGame", "", best, sizeof(best), g_ini);
    Check(!strncmp(best, "WICS1-", 6) && strlen(best) == 42, "the game as a code: %s", best);
    Wm_Stop();
    Check(f_left == 1, "leave asked");
    f_custom = 0;
    Tick(20);
    Check(!Wm_Playing() && !f_ovr[0] && !f_gtObj, "everything taken back");
    f_started = 0;
    Check(Wm_PlayAt(&m, 4000, &err) && f_started == 1 && strstr(f_bootAll, "'at': 4000"), "survival from wave 4 on");
    f_custom = 1;
    strcpy(f_poll, "555 1 20 10 0 0 0 20 -1 -1 0 0 99 -1 5|");
    Tick(300);
    strcpy(f_poll, "555 3 20 10 0 0 0 20 -1 -1 0 1 99 -1 5|");
    Tick(300);
    GetPrivateProfileStringA("Survival", "Best_seattle2_1", "", best, sizeof(best), g_ini);
    Check(!strcmp(best, "10,872"), "it does not count as a result: %s", best);
    f_custom = 0;
    Tick(20);
    Check(Wm_PlayAt(&m, 1000, &err) && !strstr(f_bootAll, "'at'"), "wave 1 is the usual start");
    Wm_Example(0, &m, NULL);
    Check(!Wm_PlayAt(&m, 363, &err) && err, "behind the end: %ls", err);
    Check(Wm_PlayAt(&m, 362, &err) && strstr(f_bootAll, "'at': 362"), "one second before the end");
    m.trig[4].cond = WC_TRIGGER;
    m.trig[4].ref = 4;
    m.trig[4].n = 20;
    Check(!Wm_PlayAt(&m, 250, &err) && wcsstr(err, L"4:10"), "end at the end of a chain: %ls", err);
    m.trig[3].cond = WC_PLAYER_IN;
    m.trig[3].ref = 2;
    Check(Wm_PlayAt(&m, 5000, &err), "an end that hangs on something else does not stop it");
    Tick(20);
    Wm_Example(0, &m, NULL);
    Check(Wm_Play(&m, &err), "example starts");
    f_custom = 1;
    strcpy(f_poll, "99 1 0 10 0 2 125 0 -1 -1 0 0|1:1:1:0");
    Tick(300);
    Check(!wcscmp(f_hud1, L"Noch 2:05") && wcsstr(f_msg, L"Brücke"), "story: HUD %ls, message: %ls", f_hud1, f_msg);
    f_gtOk = 0;
    strcpy(f_poll, "99 1 0 10 0 0 0 0 -1 -1 0 0|2:1:1:1;3:1:500:9");
    Tick(300);
    Check(wcsstr(f_toast, L"Neues Ziel") != NULL, "without own texts in the HUD: %ls", f_toast);
    f_gtOk = 1;
    f_poll[0] = 0;
    Tick(300 * 22);
    Check(wcsstr(f_toast, L"Missionsskript") != NULL, "silent script reported: %ls", f_toast);
    f_custom = 0;
    Tick(20);
    f_toast[0] = 0;
}

static UiRow s_rows[UI_MAXROWS];
static UiRow *Find(int id)
{
    int i, n = f_page->rows(s_rows, UI_MAXROWS);
    for (i = 0; i < n; i++)
        if (s_rows[i].id == id)
            return &s_rows[i];
    return NULL;
}

/* a mission for two */
static int Sent(const char *begin)
{
    int i;
    for (i = 0; i < f_ncmd; i++)
        if (!strncmp(f_cmd[i].c, begin, strlen(begin)))
            return i;
    return -1;
}
static int Feed(void)
{
    int i, n = 0;
    for (i = 0; i < f_ncmd; i++) {
        Wm_MateCommand(f_cmd[i].c + 3);
        n = max(n, (int)strlen(f_cmd[i].c));
    }
    return n;
}
static void TestTwo(void)
{
    static WmMission m;
    const wchar_t *err;
    static const char k_long[] = "Halte die Br\xC3\xBC" "cke \xC3\xBC" "ber den Flu\xC3\x9F, bis die Pioniere fertig sind. Danach zieh dich zum Lager zur\xC3\xBC" "ck und warte "
                                 "dort auf die Hubschrauber aus dem S\xC3\xBC" "den, die dich abholen werden!";
    char best[64];
    wchar_t w[300];
    int i, n, k;
    f_custom = f_started = f_ncmd = 0; f_poll[0] = 0;
    Tick(20);
    Check(!Wm_Status()->playing, "nothing runs");
    Wm_Default(&m, "do_studio", WM_SURVIVAL);
    strcpy(m.author, "WicFix");
    m.waves = 5; m.difficulty = 2; m.extras = WX_PREVIEW | WX_BOSS;
    Check(Wm_HostLan(&m, &err) && f_ownStarted == 1 && strstr(f_bootAll, "'duo': 1") && !strcmp(f_map, "do_studio"), "host: survival for two, the script knows it");
    Check(Wm_Play(&m, &err) && f_ownStarted == 1 && !strstr(f_bootAll, "'duo'"), "the same for one: as before");
    Wm_HostLan(&m, &err);
    f_custom = f_own = 1; f_owner = 0; f_nmates = 0;
    strcpy(f_poll, "42 1 0 5 0 1 30 0 -1 -1 0 0 0 -1 99|");
    Tick(300);
    Check(strstr(f_lastEval, ", 0, 0)") && !f_ncmd && !Wm_Status()->duo, "nobody there yet: %s", f_lastEval);
    f_owner = 8; f_nmates = 1;
    Wm_MateBegin(f_mates[0]);
    Check(f_ncmd == 2 && !strncmp(f_cmd[0].c, "wf!xbegin 1 5 ", 14) && !strncmp(f_cmd[1].c, "wf!xhud 1 0 5 ", 14), "he comes: the mission and what the screen shows: %s | %s", f_cmd[0].c, f_cmd[1].c);
    strcpy(f_poll, "42 1 1 5 9 0 0 0 -1 -1 0 0 31 -1 99|1:2:1:7");
    Tick(300);
    Check(strstr(f_lastEval, "poll(42, 0, 8)") && Wm_Status()->duo && !strcmp(f_cmd[2].c, "wf!xmsg 2 1 7") && !strncmp(f_cmd[3].c, "wf!xhud 1 1 5 9 ", 16) && f_ncmd == 4, "a wave: message and numbers: %s | %s", f_cmd[2].c, f_cmd[3].c);
    Tick(1000); Check(f_ncmd == 4, "nothing new, nothing sent");
    strcpy(f_poll, "42 1 1 5 0 1 45 1 -1 -1 0 0 100 -1 99|1:2:1:7;2:8:2:8389389");
    Tick(300); Check(f_ncmd == 6, "the pause: preview and clock");
    f_coCheat = MC_VIEW; strcpy(f_poll, "42 1 2 5 12 0 0 1 -1 -1 0 0 130 -1 99|"); Tick(300); Check(!Wm_Status()->cheats, "a better view of the partner is no cheat that counts");
    f_coCheat = -1;
    strcpy(f_poll, "42 3 2 5 12 0 0 1 -1 -1 0 0 160 -1 99|");
    Tick(300);
    GetPrivateProfileStringA("Survival", "BestDuo_do_studio_2", "", best, sizeof(best), g_ini);
    Check(!strcmp(best, "1,160"), "lost: in the list for two: %s", best);
    n = f_ncmd; Wm_MateRestart();
    Check(f_ncmd == n + 1 && !strcmp(f_cmd[n].c, "wf!xagain") && f_cmd[n].now, "again: he is told at once");
    f_custom = f_own = 0; f_owner = -1; Tick(20);
    Check(!Wm_Playing() && !f_hud1[0], "host: over");

    printf("the same as the partner\n");
    WritePrivateProfileStringA("Survival", "BestDuo_do_studio_2", NULL, g_ini);
    Survival_Install();
    strcpy(f_cur, "do_studio"); f_toast[0] = 0; f_again = 0; n = f_ncmd; f_custom = 0; f_evals = 0;
    f_ncmd = 2; Feed(); Check(!Wm_Playing() && !wcscmp(f_hud1, L"Mach dich bereit") && !wcscmp(f_hud2, L"Erste Welle in 0:30") && f_gtObj == 12, "display: %ls / %ls, %d texts of his own language", f_hud1, f_hud2, f_gtObj);
    memmove(f_cmd, f_cmd + 2, sizeof(f_cmd[0]) * (n - 2)); f_ncmd = 2; Feed();
    Check(!wcscmp(f_hud1, L"Welle 1 von 5") && !wcscmp(f_hud2, L"Noch 9 Gegner") && wcsstr(f_toast, L"Welle 1 kommt"), "%ls / %ls, %ls", f_hud1, f_hud2, f_toast);
    memmove(f_cmd, f_cmd + 2, sizeof(f_cmd[0]) * (n - 4)); f_ncmd = 2; Feed();
    Check(wcsstr(f_hud2, L"In 0:45: ") && wcsstr(f_hud2, L"Nordwesten") && wcsstr(f_toast, L"Hubschrauber"), "%ls / %ls, %ls", f_hud1, f_hud2, f_toast);
    memmove(f_cmd, f_cmd + 2, sizeof(f_cmd[0]) * (n - 6)); f_ncmd = n - 7; Feed();
    GetPrivateProfileStringA("Survival", "BestDuo_do_studio_2", "", best, sizeof(best), g_ini);
    Check(!strcmp(best, "1,160") && !f_hud1[0] && wcsstr(f_toast, L"1 von 5 Wellen"), "lost: also in his own list: %s, %ls", best, f_toast);
    Tick(300); Check(!f_evals && !f_enter, "he never asks a script of his own");
    Wm_MateCommand("xagain"); Check(f_again == 1, "again");
    Wm_MateEnd(); Check(!f_gtObj, "over: display and texts gone");
    k = f_gtObj; f_toast[0] = 0; Wm_MateCommand("xhud 1 1 5 9 0 0 0 -1 -1 -1 1 1 0 0"); Wm_MateCommand("xmsg 2 1 7"); Check(!f_hud1[0] && !f_toast[0], "late messages show nothing any more");

    printf("own mission for two\n");
    f_ncmd = 0; f_cur[0] = 0;
    Wm_Example(0, &m, NULL);
    lstrcpynA(m.trig[0].act[0].text, k_long, sizeof(m.trig[0].act[0].text));
    m.trig[0].act[0].kind = WT_OBJECTIVE_ADD;
    k = m.trig[0].id;
    Check(Wm_HostLan(&m, &err), "starts");
    f_custom = f_own = 1; f_owner = 8; f_nmates = 1;
    Wm_MateBegin(f_mates[0]);
    n = Sent("wf!xgoal ");
    Check(n > 1 && !strncmp(f_cmd[n - 1].c, "wf!xt ", 6), "his game gets the texts of the goals first (%d commands)", f_ncmd);
    sprintf(f_poll, "43 1 0 5 0 2 125 0 -1 -1 0 0 0 -1 99|1:1:%d:0", k);
    Tick(300);
    Check(Sent("wf!xsay 1 ") > 0, "a new goal");
    f_custom = f_own = 0; f_owner = -1; Tick(20);
    strcpy(f_cur, m.map); f_toast[0] = f_msg[0] = 0; f_gtObj = 0;
    n = Feed();
    MultiByteToWideChar(CP_UTF8, 0, m.trig[0].act[0].text, -1, w, 300);
    Check(n < 170 && wcsstr(f_toast, w) && !wcscmp(f_hud1, L"Noch 2:05") && f_gtObj >= 1, "long text with umlauts in pieces (%d bytes at most): %ls", n, f_toast);
    Wm_MateCommand("xt 0 Achtung"); Wm_MateCommand("xsay 0 3"); Check(!wcscmp(f_msg, L"Achtung") && !f_enter, "a message in the game's own box: %ls", f_msg);
    Wm_MateCommand("xhud 3 0 0 0 0 0 0 -1 -1 -1 200 5 0 0"); Check(!wcscmp(f_toast, L"Mission verloren."), "lost: %ls", f_toast);
    s_rnd = 99;
    for (i = 0; i < 60000; i++) {
        static const char *const k_c[] = { "xbegin", "xhud", "xmsg", "xsay", "xt", "xgoal", "x", "xfoo" };
        char c[200];
        int q, len = sprintf(c, "%s", k_c[Rnd(NEL(k_c))]);
        for (q = Rnd(17); q > 0; q--)
            len += sprintf(c + len, " %d", Rnd(3) ? Rnd(30) - 3 : (Rnd(2) ? 1 : -1) * Rnd(2147483647));
        if (Rnd(5) == 0) c[Rnd(len) + 1] = (char)Rnd(256);
        g_quiet = 1; Wm_MateCommand(c); g_quiet = 0;
    }
    Check(!f_enter, "60000 commands of nonsense");
    Wm_MateEnd();
    f_cur[0] = 0; f_toast[0] = 0; f_msg[0] = 0;
    WritePrivateProfileStringA("Survival", NULL, NULL, g_ini);
    Survival_Install();
}

static void TestChallenge(void)
{
    static WmMission a, b;
    WmStatus st;
    char code[100], v[64];
    BYTE raw[23];
    wchar_t w[100];
    int i, k, n;
    memset(&st, 0, sizeof(st));
    Survival_Mission(&a);
    a.waves = 10;
    a.seed = 0;
    st.done = 7;
    st.secs = 641;
    st.seed = 123456789;
    f_toast[0] = 0;
    Survival_Result(&a, &st, 0);
    f_page->act(26, UO_RUN, 0);
    Check(!strncmp(f_clip, "WICS1-", 6), "code of the last game: %s", f_clip);
    strcpy(code, f_clip);
    sprintf(f_clip, "Schaffst du das? %s Gruss", code);
    f_page->act(27, UO_RUN, 0);
    Check(Survival_Challenge(&b) && b.seed == 123456789 && Find(28) && wcsstr(Find(28)->value, L"10:41"), "the friend has to beat %ls", Find(28) ? Find(28)->value : L"-");
    b.seed = 0;
    a.extras = b.extras;
    Check(!memcmp(&a, &b, sizeof(a)), "the same game in every setting");
    st.secs = 700;
    a.seed = st.seed;
    Survival_Result(&a, &st, 0);
    Check(wcsstr(f_toast, L"Zu schlagen") && Find(25) && wcsstr(Find(25)->desc, L"Noch nicht"), "too slow: %ls", f_toast);
    st.secs = 640;
    Survival_Result(&a, &st, 0);
    Check(wcsstr(f_toast, L"gewonnen") && wcsstr(Find(25)->desc, L"gewonnen"), "one second faster: %ls", f_toast);
    st.secs = 100;
    st.seed++;
    f_toast[0] = 0;
    Survival_Result(&a, &st, 0);
    Check(!wcsstr(f_toast, L"Herausforderung"), "another seed is another game");
    Survival_Install();
    Check(Find(28) && Find(25) && wcsstr(Find(25)->value, L"10:40"), "still there after a restart of the program");
    f_started = f_open = 0;
    f_custom = 0;
    f_cur[0] = 0;
    Sleep(520);
    Survival_Frame();
    f_page->act(29, UO_RUN, 0);
    if (!f_started)
        f_page->act(29, UO_RUN, 0);
    Check(f_started == 1 && strstr(f_bootAll, "'seed': 123456789"), "it starts with the seed of the code");
    st.duo = 1;
    Survival_Result(&a, &st, 0);
    f_page->act(26, UO_RUN, 0);
    f_page->act(27, UO_RUN, 0);
    f_lobby = 0;
    f_page->act(29, UO_RUN, 0);
    Check(f_lobby && f_open == PG_COOP && f_duo.seed == st.seed, "one for two goes to the lobby");
    GetPrivateProfileStringA("Survival", "Challenge", "", v, sizeof(v), g_ini);
    Check(!strcmp(v, f_clip), "kept in the ini");
    for (i = k = 0; i < 40; i++) {
        strcpy(v, code);
        v[6 + Rnd(36)] ^= 1;
        MultiByteToWideChar(CP_ACP, 0, v, -1, w, 100);
        k += strcmp(v, code) && Share_Unpack("WICS1-", w, raw, 23) == SH_OK;
    }
    Check(!k && Share_Unpack("WICS1-", L"WICS2-AAAA", raw, 23) == SH_NEWER && Share_Unpack("WICS1-", L"WIC1-AAAA", raw, 23) == SH_NOCODE &&
          Share_Unpack("WICS1-", L"WICS1-AAAA", raw, 23) == SH_BROKEN, "damaged and foreign codes are refused");
    n = 0;
    for (i = 0; i < 200000; i++) {
        const wchar_t *err;
        DWORD key = 0x811C9DC5;
        const char *f = Map_Get(Rnd(Map_Count()))->folder;
        for (k = 0; k < 23; k++)
            raw[k] = (BYTE)Rnd(Rnd(2) ? 256 : 6);
        for (; *f; f++)
            key = (key ^ (BYTE)*f) * 0x01000193;
        memcpy(raw, &key, 4);
        if (Rnd(4))
            raw[5] = raw[19] = raw[17] = raw[9] = 0;
        Share_Pack("WICS1-", raw, 23, f_clip, sizeof(f_clip));
        f_page->act(30, UO_RUN, 0);
        if (i > 3000)
            break;
        f_page->act(27, UO_RUN, 0);
        if (Survival_Challenge(&b)) {
            n++;
            if (!Wm_Check(&b, w, 100))
                Check(0, "a code that cannot be played: %ls", w);
        }
        (void)err;
    }
    Check(n > 20, "3000 made-up codes, %d of them make a game that can be played", n);
    f_page->act(30, UO_RUN, 0);
    Check(!Survival_Challenge(&b) && !Find(28), "forgotten");
}

static void TestPage(int dump)
{
    static const wchar_t *const k_kind[] = { L"HEAD", L"TOGGLE", L"CHOICE", L"SLIDER", L"ACTION", L"KEY", L"INFO", L"LINK", L"TEXT", L"NOTE" };
    char v[32];
    int i, k, n;
    UiRow *r;
    Survival_Install();
    n = f_page->rows(s_rows, UI_MAXROWS);
    for (i = 0; i < n; i++) {
        if (dump)
            printf("  %-7ls %2d %-44ls %-28ls | %ls\n", k_kind[s_rows[i].kind], s_rows[i].id, s_rows[i].label, s_rows[i].value, s_rows[i].desc);
        if (wcslen(s_rows[i].label) >= 71 && s_rows[i].kind != UR_NOTE)
            Check(0, "label cut: %ls", s_rows[i].label);
        if (wcslen(s_rows[i].desc) >= 199)
            Check(0, "text cut: %ls", s_rows[i].desc);
    }
    Check(n == f_page->rows(s_rows, UI_MAXROWS) && n > 25 && f_page->rows(s_rows, 5) == 5, "%d rows, a short buffer is respected", n);
    r = Find(5);
    f_page->act(5, UO_STEP, 1);
    GetPrivateProfileStringA("Survival", "Strength", "", v, sizeof(v), g_ini);
    r = Find(5);
    Check(r && r->pos >= 1 && v[0], "preset -> %ls, Strength=%s in the ini", r->value, v);
    for (i = 0; i < 3; i++) {
        f_page->act(5, UO_SET, i + 1);
        r = Find(5);
        Check(r->pos == i + 1, "preset %ls is recognised", r->value);
    }
    f_page->act(6, UO_SET, 4);
    Check(Find(5)->pos == 0 && !wcscmp(Find(6)->value, L"unbegrenzt"), "own choice after a change: %ls", Find(6)->value);
    for (i = 0; i < 20000; i++) {
        int id = Rnd(30), op = Rnd(6);
        if (id != 18 && id != 19)
            f_page->act(id, op, Rnd(9) - 3 + (Rnd(20) == 0 ? 100000 : 0));
        n = f_page->rows(s_rows, UI_MAXROWS);
        for (k = 0; k < n; k++)
            if ((s_rows[k].kind == UR_CHOICE || s_rows[k].kind == UR_SLIDER) && (s_rows[k].pos < 0 || s_rows[k].pos >= s_rows[k].n)) {
                Check(0, "row %d: position %d of %d", s_rows[k].id, s_rows[k].pos, s_rows[k].n);
                i = 20000;
            }
    }
    Check(1, "20000 random operations");
    f_page->act(30, UO_RUN, 0);
    TestChallenge();
    if (!(Find(10)->flags & URF_ON))
        f_page->act(10, UO_SET, 1);
    n = f_started;
    strcpy(f_cur, "russia2");
    f_custom = 0;
    Sleep(520);
    Survival_Frame();
    r = Find(18);
    Check(r && r->risk[0], "warning: %ls", r ? r->risk : L"?");
    f_page->act(18, UO_RUN, 0);
    Check(f_started == n && (Find(18)->flags & URF_ARMED), "first press only asks: %ls", Find(18)->value);
    f_page->act(18, UO_RUN, 0);
    Check(f_started == n + 1, "second press starts %s", f_map);
    f_cur[0] = 0;
}

int main(int argc, char **argv)
{
    static WmMission m;
    static const struct { const char *name, *map; int ussr, waves, strength, growth, pause, kinds, hold, diff; } k_s[] = {
        { "surv_easy", "usfarmland2", 0, 3, 1, 10, 20, 31, 0, 0 }, { "surv_hold", "seattle3", 0, 5, 3, 20, 20, 31, 1, 1 },
        { "surv_endless", "europe3", 0, 0, 5, 50, 5, 31, 0, 2 }, { "surv_ussr", "norway1", 1, 2, 2, 15, 10, 31, 1, 1 },
        { "surv_air", "usdesert1", 0, 2, 2, 15, 10, 8, 0, 1 }, { "surv_art", "usdesert1", 0, 2, 2, 15, 10, 16, 0, 1 },
    };
    int i;
    char path[MAX_PATH];
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    setlocale(LC_CTYPE, ".UTF-8");
    if (argc < 2 || !GetFullPathNameA(argv[1], MAX_PATH, s_out, NULL))
        return printf("missiontest.exe <out folder>\n"), 2;
    if (argc > 5)
        SHGetFolderPathA(NULL, 0, NULL, 0, path);
    sprintf(s_docs, "%s\\docs", s_out);
    CreateDirectoryA(s_docs, NULL);
    sprintf(path, "%s\\World in Conflict\\WicFix\\Missions", s_docs);
    RemoveDirectoryA(path);
    sprintf(path, "%s\\World in Conflict\\WicFix", s_docs);
    RemoveDirectoryA(path);
    sprintf(path, "%s\\World in Conflict", s_docs);
    RemoveDirectoryA(path);
    sprintf(g_ini, "%s\\test.ini", s_out);
    DeleteFileA(g_ini);
    Check(Redirect(), "Documents folder redirected to %s", s_docs);
    if (g_fail)
        return 1;
    g_de = 0;
    Survival_Install();
    TestTables();
    g_de = 1;
    TestTables();
    TestFormat();
    TestFiles();
    Survival_Install();
    TestRun();
    TestTwo();
    TestPage(1);
    for (i = 0; i < NEL(k_s); i++) {
        Wm_Default(&m, k_s[i].map, WM_SURVIVAL);
        if (k_s[i].ussr)
            m.team = 3;
        m.waves = k_s[i].waves;
        m.strength = k_s[i].strength;
        m.growth = k_s[i].growth;
        m.pause = k_s[i].pause;
        m.kinds = k_s[i].kinds;
        m.difficulty = k_s[i].diff;
        if (!k_s[i].hold)
            m.holdZone = 0;
        m.ngroups = 1;
        m.groups[0].id = 1;
        m.groups[0].spawn = 1;
        m.groups[0].atStart = 1;
        m.groups[0].nunits = 2;
        strcpy(m.groups[0].units[0].type, k_s[i].ussr ? "USSR_Squad_Infantry" : "US_Squad_Infantry");
        m.groups[0].units[0].count = 2;
        strcpy(m.groups[0].units[1].type, k_s[i].ussr ? "USSR_T62" : "US_M60A3");
        m.groups[0].units[1].count = 2;
        Dump(k_s[i].name, &m);
    }
    for (i = 0; Wm_Example(i, &m, NULL); i++) {
        sprintf(path, "ex%d", i + 1);
        Dump(path, &m);
    }
    printf("%d ok, %d FAILED\n", g_pass, g_fail);
    return g_fail != 0;
}
