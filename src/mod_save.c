/* quicksave and autosave */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "cheatmod.h"
#include "ui.h"          /* Menu_IsOpen */

#define VT_EXP_PLAYER   0x00D4397C   /* local human EXP_Player */
#define VT_SAVEHANDLER  0x00D538F0   /* WICP_SaveGameHandler */
#define VT_UIHANDLER    0x00D40388   /* EXP_UIHandler (ctor 0x9496F0) */
#define VT_GAMEMODE     0x00D4EDE0   /* WICP_GameMode, embedded at EXP_Player+0x290 */
#define VT_IGAME        0x00D78F94   /* EXCO_IGame (EXG_Game+8) */
#define VT_SCRIPTCAM    0x00D48BFC   /* WICP_ScriptCamera */
#define G_SAVEMGR       0x00E30B40   /* WICO_SaveGameManager* */
#define G_APP           0x00E1E664   /* EX_App* */
#define G_CONFIG        0x00E1F530
#define G_MAPINFO       0x00E30B10   /* [+0x29B8] = char *current map name */
#define G_REPLAY        0x00E1F55A
#define G_SCRIPTCAM     0x00E30B90
#define FN_SAVERESET    0x00BB9C30   /* edi = h; keeps ebx/esi/edi/ebp */
#define FN_STRPRINTF    0x00401220   /* MC_String printf */
#define FMT_NAME        0x00D53850
#define FN_FINDSAVE     0x00990CB0
#define FN_REQLOAD      0x0074BD40   /* IGame vt+0x19C: mov byte [ecx+0x132096],1; ret */
#define FN_CFGFIND      0x007864E0
#define FN_CFGVALUE     0x00786130
#define STR_TUTORIAL    0x00CF4264

/* EXP_Player */
#define P_SESSION   0x440      /* -> session data (= EX_App+0x6B8) */
#define P_GAMEMODE  0x290      /* WICP_GameMode, state at +0x10 */
#define P_UI        0x11034    /* EXP_UIHandler* */
#define P_SAVE      0x11094    /* WICP_SaveGameHandler* */
#define P_PAUSED    0x1140C    /* byte: native pause */
#define P_MP        0x11418    /* byte: multiplayer */
#define P_CINEMA    0x12A25    /* byte: cinematic mode */
/* WICP_SaveGameHandler */
#define SH_SHOT     0x20
#define SH_REQ      0x21
#define SH_HUD      0x22
#define SH_NAME     0x24
/* EXP_UIHandler */
#define UI_ESCMENU  0x26
#define UI_HUDPTR   0x1B4
#define UI_POPUP    0x1D0
#define GAME_LOADREQ 0x13209E  /* EXG_Game byte */
#define S_LOADENTRY  0x848
/* WICO_SaveGameManager entry */
#define E_PATH      0x0C

#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (BYTE)(v))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))

#define ARM_TICKS      3
#define ARM_TIMEOUT_MS 2000
#define HIDE_MAX_MS    500
#define SAVE_WAIT_MS   15000
#define SAVE_GAP_MS    2000
#define SAVE_MIN_BYTES 0x10000 /* smaller = damaged */
#define FT_SLACK       20000000ULL

/* [language][slot] */
static const wchar_t *const k_saveName[2][2] = {
    { L"Quicksave 1", L"Quicksave 2" }, { L"Schnellspeicherung 1", L"Schnellspeicherung 2" } };
static const char *const k_saveLog[2] = { "Quicksave", "Schnellspeicherung" };
#define NAUTO 3
static const wchar_t *const k_autoSlot[2][NAUTO] = {
    { L"WicFix Autosave 1", L"WicFix Autosave 2", L"WicFix Autosave 3" },
    { L"WicFix Auto-Speicherung 1", L"WicFix Auto-Speicherung 2", L"WicFix Auto-Speicherung 3" } };
static const char *const k_autoLog[2] = { "WicFix Autosave", "WicFix Auto-Speicherung" };
static const int k_autoMin[] = { 0, 5, 10, 15 };
static const wchar_t *const k_autoNames[][2] = {
    { L"off", L"aus" }, { L"5 min", L"5 min" }, { L"10 min", L"10 min" }, { L"15 min", L"15 min" } };

static BOOL s_haveSave, s_haveLoad;
static int s_phase;
static int s_wait;
static int s_slot;
static const wchar_t *s_name = L"";
static const char *s_logName = "";
static BYTE s_auto;
static int s_autoSel;        /* position in k_autoMin */
static DWORD s_autoMs;       /* time played since the last automatic save, ms */
static DWORD s_autoPrev;
static float s_autoClock;
static DWORD s_autoHold;
static const char *s_autoWhy;
static int s_otherOk;
static DWORD s_p, s_h, s_hud;
static BYTE s_hudOld;
static DWORD s_t0;
static DWORD s_lastTick;
static DWORD s_lastReq;
static ULONGLONG s_reqFt;
static BYTE s_loadReq;
static int s_err;

typedef DWORD(__fastcall *CfgFind_t)(DWORD node, DWORD edx, const char *name, int create);   /* thiscall, ret 8 */
typedef DWORD(__fastcall *CfgValue_t)(DWORD node);                                          /* thiscall */

/* calls into the game (conventions checked in the disassembly) */
static __declspec(noinline) void CallSaveReset(DWORD h)
{
    __asm {
        pushad
        mov edi, h
        mov eax, FN_SAVERESET
        call eax
        popad
    }
}

/* h+0x24 = name, exactly like 0xBB9E41..0xBB9E4F */
static __declspec(noinline) void CallSetName(DWORD dst, const wchar_t *name)
{
    __asm {
        pushad
        mov ebx, esp
        push name
        push FMT_NAME
        mov eax, dst
        mov edx, FN_STRPRINTF
        call edx
        mov esp, ebx
        popad
    }
}

static __declspec(noinline) DWORD CallFindSave(DWORD mgr, const wchar_t *name)
{
    DWORD r = 0;
    __asm {
        pushad
        mov ebx, esp
        push name
        mov eax, mgr
        mov edx, FN_FINDSAVE
        call edx
        mov esp, ebx
        mov r, eax
        popad
    }
    return r;
}

/* like 0x89BCDF..0x89BCED: ecx = IGame, call [vt+0x19C] */
static __declspec(noinline) void CallRequestLoad(DWORD igame, DWORD fn)
{
    __asm {
        pushad
        mov ebx, esp
        mov ecx, igame
        mov eax, fn
        call eax
        mov esp, ebx
        popad
    }
}

/* state checks */
static DWORD FindSave(const wchar_t *name)
{
    DWORD mgr = RD(G_SAVEMGR);
    return mgr >= 0x10000 ? CallFindSave(mgr, name) : 0;
}

/* A quicksave slot */
typedef struct {
    DWORD e, path;
    int exists, ok;
    ULONGLONG t, size;
} SaveFile;

static void Probe(const wchar_t *name, SaveFile *f)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    memset(f, 0, sizeof(*f));
    f->e = FindSave(name);
    if (!f->e)
        return;
    f->path = RD(f->e + E_PATH);
    if (f->path < 0x10000 || !GetFileAttributesExA((const char *)f->path, GetFileExInfoStandard, &fa) ||
        (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return;
    f->exists = 1;
    f->size = ((ULONGLONG)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    f->t = ((ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
    f->ok = f->size >= SAVE_MIN_BYTES;
}

static const char *PathOf(const SaveFile *f)
{
    return f->path >= 0x10000 ? (const char *)f->path : "?";
}

static int Cinematic(DWORD p)
{
    DWORD sc = RD(G_SCRIPTCAM);
    if (RDB(p + P_CINEMA))
        return 1;
    return sc >= 0x10000 && RD(sc) == VT_SCRIPTCAM && RDB(sc + 8) != 0;
}

/* 1 = tutorial map, 0 = not (or the config entry is missing) */
static int TutorialMap(void)
{
    static int s_logged;
    DWORD root = RD(G_CONFIG), node, mi;
    const char *tut, *map;
    if (root < 0x10000 || (node = RD(root + 0x1C)) < 0x10000)
        return 0;
    node = ((CfgFind_t)FN_CFGFIND)(node, 0, (const char *)STR_TUTORIAL, 1);
    tut = node ? (const char *)((CfgValue_t)FN_CFGVALUE)(node) : NULL;
    mi = RD(G_MAPINFO);
    map = mi >= 0x10000 ? (const char *)RD(mi + 0x29B8) : NULL;
    if (!tut || !map) {
        if (!s_logged++)
            Log("Cheat save: tutorial map name not found, assuming a normal mission");
        return 0;
    }
    return strcmp(tut, map) == 0;
}

static const wchar_t *Blocked(DWORD game, DWORD p, int load, const char **why)
{
    DWORD h, ui;
    if (!game || Cheat_SpGame() != game || !p || RD(p) != VT_EXP_PLAYER) {
        *why = "no single-player mission";
        return TR(L"Only possible during a single-player mission", L"Nur während einer Einzelspieler-Mission möglich");
    }
    if (RDB(G_REPLAY) || RDB(p + P_MP)) {
        *why = "replay or multiplayer";
        return TR(L"Not possible in a replay", L"In einer Wiederholung nicht möglich");
    }
    if (!load && (RD(p + P_GAMEMODE) != VT_GAMEMODE || RDI(p + P_GAMEMODE + 0x10) != 1)) {
        *why = "mission not running (game mode state)";
        return TR(L"Not possible now: the mission is over", L"Jetzt nicht möglich: die Mission ist vorbei");
    }
    h = RD(p + P_SAVE);
    ui = RD(p + P_UI);
    if (h < 0x10000 || RD(h) != VT_SAVEHANDLER || ui < 0x10000 || RD(ui) != VT_UIHANDLER || RD(ui + UI_HUDPTR) < 0x10000) {
        *why = "save handler or UI handler not found";
        return TR(L"Saving and loading are not available here", L"Speichern und Laden geht hier nicht");
    }
    if (RDB(ui + UI_ESCMENU) || RDB(ui + UI_POPUP)) {
        *why = "Esc menu or popup open";
        return TR(L"Close the game menu first", L"Erst das Spielmenü schließen");
    }
    if (Cinematic(p)) {
        *why = "cutscene";
        return TR(L"Not possible during a cutscene", L"Während einer Zwischensequenz nicht möglich");
    }
    if (s_phase == 1 || RDB(h + SH_SHOT) || RDB(h + SH_REQ)) {
        *why = "a save is running";
        return TR(L"Still saving, try again in a moment", L"Es wird noch gespeichert, gleich nochmal versuchen");
    }
    if (s_loadReq || RDB(game + GAME_LOADREQ)) {
        *why = "a load is running";
        return TR(L"A saved game is being loaded", L"Ein Spielstand wird gerade geladen");
    }
    if (!load && s_lastReq && GetTickCount() - s_lastReq < SAVE_GAP_MS) {
        *why = "the last quicksave was less than 2 s ago";
        return TR(L"Still saving, try again in a moment", L"Es wird noch gespeichert, gleich nochmal versuchen");
    }
    if (TutorialMap()) {
        *why = "tutorial map";
        return TR(L"Not possible in the tutorial", L"Im Tutorial nicht möglich");
    }
    return NULL;
}

static void UnhideHud(void)
{
    if (s_hud >= 0x10000 && RDB(s_hud) == 0 && s_hudOld)
        WRB(s_hud, s_hudOld);
}

/* The HUD byte we hid is still in use */
static int HudOurs(void)
{
    DWORD p = s_p, ui;
    if (s_hud < 0x10000)
        return 0;
    if (s_hud == RD(G_APP) + 0x6B8)
        return 1;
    if (p < 0x10000 || RD(G_PLAYER) != p || RD(p) != VT_EXP_PLAYER)
        return 0;
    ui = RD(p + P_UI);
    return ui >= 0x10000 && RD(ui) == VT_UIHANDLER && RD(ui + UI_HUDPTR) == s_hud;
}

/* The running save's handler still belongs to the current player */
static int HandlerAlive(void)
{
    DWORD p = s_p;
    return p >= 0x10000 && RD(G_PLAYER) == p && RD(p) == VT_EXP_PLAYER && s_h >= 0x10000 && RD(p + P_SAVE) == s_h &&
           RD(s_h) == VT_SAVEHANDLER;
}

static void Cancel(int unhide, const char *why)
{
    if (unhide)
        UnhideHud();
    s_phase = 0;
    Log("Cheat save: %s cancelled (%s)", s_logName, why);
    if (s_auto) {
        s_autoMs = k_autoMin[s_autoSel] * 60000;
        s_autoHold = GetTickCount() + 10000;
        return;
    }
    Cheat_Msg(4000, TR(L"Quicksave canceled", L"Schnellspeichern abgebrochen"));
}

static void Expire(const char *why)
{
    __try {
        if (HudOurs())
            UnhideHud();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    Cancel(0, why);
}

/* Phase 2, not written yet (h+0x21 or h+0x20 set) */
static void CancelPending(DWORD h, int unhide, const char *why)
{
    if (unhide)
        UnhideHud();
    CallSaveReset(h);
    Cancel(0, why);
}

/* Hands the save to the game */
static void StartRequest(DWORD h, DWORD now)
{
    FILETIME ft;
    CallSetName(h + SH_NAME, s_name);
    WRB(h + SH_HUD, s_hudOld);
    WRB(s_hud, 0);
    WRB(h + SH_SHOT, 0);
    WRB(h + SH_REQ, 1);
    GetSystemTimeAsFileTime(&ft);
    s_reqFt = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    s_lastReq = now ? now : 1;
    s_phase = 2;
    s_t0 = now;
}

static void Save_Finish(void)
{
    SaveFile f;
    const char *bad = NULL;
    s_phase = 0;
    Probe(s_name, &f);
    if (!f.e)
        bad = "not in the save list afterwards";
    else if (!f.exists)
        bad = "file missing";
    else if (!f.ok)
        bad = "file too small";
    else if (f.t + FT_SLACK < s_reqFt)
        bad = "file older than the request";
    if (!bad) {
        Log("Cheat save: written: '%s %d' (%s, %lu KB)", s_logName, s_slot + 1, PathOf(&f), (DWORD)(f.size >> 10));
        Cheat_Msg(3000, TR(L"%ls saved", L"%ls gespeichert"), s_name);
        return;
    }
    Log("Cheat save: NOT written: '%s %d' (%s: %s, %lu bytes)%s", s_logName, s_slot + 1, bad,
        PathOf(&f), (DWORD)f.size, s_otherOk ? ", the other slot is kept" : "");
    if (s_auto)
        Cheat_Msg(6000, TR(L"Automatic saving failed (see wicfix.log)", L"Automatisches Speichern fehlgeschlagen (siehe wicfix.log)"));
    else if (s_otherOk)
        Cheat_Msg(6000, TR(L"Quicksave failed (see wicfix.log), the previous quicksave is kept",
                           L"Schnellspeichern fehlgeschlagen (siehe wicfix.log), der vorige Stand bleibt"));
    else
        Cheat_Msg(6000, TR(L"Quicksave failed (see wicfix.log)", L"Schnellspeichern fehlgeschlagen (siehe wicfix.log)"));
}

/* From the keys */
static void Save_Poll(DWORD now)
{
    __try {
        if (s_phase == 1 && now - s_t0 > ARM_TIMEOUT_MS) {
            Expire("no server tick for 2 s (game paused)");
        } else if (s_phase == 2) {
            if (s_h < 0x10000 || RD(s_h) != VT_SAVEHANDLER)
                s_phase = 0;
            else if (!RDB(s_h + SH_SHOT) && !RDB(s_h + SH_REQ))
                Save_Finish();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_phase = 0;
    }
}

/* quicksave */
static void Begin(DWORD p, DWORD now)
{
    DWORD h = RD(p + P_SAVE), hud = RD(RD(p + P_UI) + UI_HUDPTR);
    CallSaveReset(h);
    s_p = p;
    s_h = h;
    s_hudOld = RDB(hud);
    s_hud = hud;
    WRB(h + SH_HUD, s_hudOld);        /* hide the HUD now, as 0xBB9E5A..0xBB9E74 */
    WRB(hud, 0);
    s_t0 = now;
    if (s_lastTick && now - s_lastTick < 500 && !RDB(p + P_PAUSED)) {
        s_phase = 1;
        s_wait = ARM_TICKS;
        Log("Cheat save: armed ('%s %d', HUD hidden, thumbnail in %d ticks)", s_logName, s_slot + 1, ARM_TICKS);
    } else {
        StartRequest(h, now);
        Log("Cheat save: started at once ('%s %d', no server tick seen)", s_logName, s_slot + 1);
        if (!s_auto)
            Cheat_Msg(3000, TR(L"Saving ...", L"Speichere ..."));
    }
}

static void BeginFault(DWORD code)
{
    if (s_err++ < 5)
        Log("Cheat save: exception %08X in '%s'", code, s_logName);
    __try {
        UnhideHud();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    s_phase = 0;
}

static void Save_Action(DWORD game, DWORD p)
{
    const char *why = "";
    const wchar_t *msg;
    DWORD now = GetTickCount();
    int lang = g_de ? 1 : 0;
    SaveFile a, b;
    Save_Poll(now);
    __try {
        msg = Blocked(game, p, 0, &why);
        if (msg) {
            Cheat_Msg(4000, msg);
            Log("Cheat save: quicksave refused (%s)", why);
            return;
        }
        s_hud = 0;                        /* nothing hidden yet */
        Probe(k_saveName[lang][0], &a);
        Probe(k_saveName[lang][1], &b);
        s_slot = !a.ok ? 0 : !b.ok ? 1 : b.t < a.t ? 1 : 0;
        s_otherOk = s_slot ? a.ok : b.ok;
        s_name = k_saveName[lang][s_slot];
        s_logName = k_saveLog[lang];
        s_auto = 0;
        Begin(p, now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        BeginFault(GetExceptionCode());
        Cheat_Msg(4000, TR(L"Quicksave failed", L"Schnellspeichern fehlgeschlagen"));
    }
}

/* automatic saving */
static void Auto_Set(int v)
{
    s_autoSel = v > 0 && v < (int)(sizeof(k_autoMin) / sizeof(k_autoMin[0])) ? v : 0;
    s_autoMs = 0;
    s_autoWhy = NULL;
}

static void Auto_Tick(DWORD game, DWORD p)
{
    const char *why = "";
    DWORD now = GetTickCount(), dt;
    float clock;
    int i, runs, lang = g_de ? 1 : 0;
    SaveFile f[NAUTO];
    if (!s_autoSel || !s_haveSave)
        return;
    __try {
        clock = RDF(G_NOW);
        dt = s_autoPrev ? now - s_autoPrev : 0;
        if (dt > 500)
            dt = 500;
        runs = s_autoPrev && clock - s_autoClock > (float)dt * 0.00002f;
        s_autoPrev = now ? now : 1;
        s_autoClock = clock;
        if (runs)
            s_autoMs += dt;
        if (!runs || s_phase || s_autoMs < (DWORD)k_autoMin[s_autoSel] * 60000 || (s_autoHold && (int)(now - s_autoHold) < 0))
            return;
        s_autoHold = now + 1000;
        if (Menu_IsOpen())
            why = "the WicFix menu is open";
        else if (Blocked(game, p, 0, &why))
            s_autoHold = now + 3000;
        else
            why = NULL;
        if (why) {
            if (why != s_autoWhy)
                Log("Cheat save: automatic save waits (%s)", why);
            s_autoWhy = why;
            return;
        }
        s_autoWhy = NULL;
        s_hud = 0;
        for (i = s_slot = 0; i < NAUTO; i++)
            Probe(k_autoSlot[lang][i], &f[i]);
        for (i = 1; i < NAUTO && f[s_slot].ok; i++)
            if (!f[i].ok || f[i].t < f[s_slot].t)
                s_slot = i;
        for (i = s_otherOk = 0; i < NAUTO; i++)
            s_otherOk |= i != s_slot && f[i].ok;
        s_name = k_autoSlot[lang][s_slot];
        s_logName = k_autoLog[lang];
        s_auto = 1;
        s_autoMs = 0;
        Begin(p, now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        BeginFault(GetExceptionCode());
        s_autoMs = 0;
    }
}

static void Save_Tick(DWORD game, DWORD p)
{
    DWORD now = GetTickCount(), h, ui;
    s_lastTick = now ? now : 1;
    if (!s_phase)
        return;
    __try {
        h = RD(p + P_SAVE);
        if (h != s_h || RD(h) != VT_SAVEHANDLER) {
            if (s_phase == 1)
                Cancel(0, "save handler changed");
            else
                s_phase = 0;
            return;
        }
        if (s_phase == 1) {
            ui = RD(p + P_UI);
            if (ui < 0x10000 || RD(ui) != VT_UIHANDLER || RD(ui + UI_HUDPTR) != s_hud) {
                Cancel(0, "UI handler changed");
                return;
            }
            if (now - s_t0 > ARM_TIMEOUT_MS) {
                Cancel(1, "game was paused");
                return;
            }
            if (RDB(ui + UI_ESCMENU) || RDB(ui + UI_POPUP) || Cinematic(p) ||
                RDI(p + P_GAMEMODE + 0x10) != 1 || RDB(game + GAME_LOADREQ)) {
                Cancel(1, "menu, cutscene, mission end or load");
                return;
            }
            if (--s_wait > 0)
                return;
            StartRequest(h, now);
            return;
        }
        /* phase 2: the game saves */
        if (RDB(h + SH_SHOT) || RDB(h + SH_REQ)) {
            if (RDI(p + P_GAMEMODE + 0x10) != 1 || Cinematic(p) || RDB(game + GAME_LOADREQ)) {
                CancelPending(h, 1, "mission end, cutscene or load before the game wrote it");
                return;
            }
            if (now - s_t0 > SAVE_WAIT_MS) {
                s_phase = 0;
                Log("Cheat save: %s did not finish within %d s", s_logName, SAVE_WAIT_MS / 1000);
            }
            return;
        }
        Save_Finish();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_err++ < 5)
            Log("Cheat save: exception %08X in tick", GetExceptionCode());
        s_phase = 0;
    }
}

/* quickload */
static void Load_Action(DWORD game, DWORD p)
{
    const char *why = "";
    const wchar_t *msg;
    DWORD session, ig, fn;
    SaveFile f, best;
    int lang, slot, bestLang = 0, bestSlot = 0, any = 0;
    Save_Poll(GetTickCount());
    __try {
        msg = Blocked(game, p, 1, &why);
        if (msg) {
            Cheat_Msg(4000, msg);
            Log("Cheat save: quickload refused (%s)", why);
            return;
        }
        memset(&best, 0, sizeof(best));
        for (lang = 0; lang < 2; lang++)
            for (slot = 0; slot < 2; slot++) {
                Probe(k_saveName[lang][slot], &f);
                any |= f.e != 0;
                if (f.ok && (!best.ok || f.t > best.t)) {
                    best = f;
                    bestLang = lang;
                    bestSlot = slot;
                }
            }
        if (!best.ok) {
            if (any) {
                Log("Cheat save: quickload - quicksave file missing or damaged");
                Cheat_Msg(5000, TR(L"The quicksave file is missing or damaged", L"Die Schnellspeicherung fehlt oder ist beschädigt"));
            } else {
                Log("Cheat save: quickload - no quicksave in the save list");
                Cheat_Msg(4000, TR(L"No quicksave yet", L"Noch kein Schnellspeicherstand"));
            }
            return;
        }
        session = RD(p + P_SESSION);
        ig = RD(G_GAMEHANDLER);
        fn = ig >= 0x10000 && RD(ig) == VT_IGAME ? RD(VT_IGAME + 0x19C) : 0;
        if (session < 0x10000 || fn != FN_REQLOAD) {
            Log("Cheat save: quickload - session data or load request not found");
            Cheat_Msg(4000, TR(L"Loading is not available here", L"Laden geht hier nicht"));
            return;
        }
        Log("Cheat save: quickload '%s %d' (newest quicksave, %s; session %s EX_App+0x6B8)", k_saveLog[bestLang],
            bestSlot + 1, PathOf(&best), session == RD(G_APP) + 0x6B8 ? "=" : "!=");
        WRD(session + S_LOADENTRY, best.e);   /* as 0x89BCD9 */
        CallRequestLoad(ig, fn);              /* as 0x89BCDF..0x89BCED */
        s_loadReq = 1;
        Cheat_Msg(4000, TR(L"Loading %ls ...", L"Lade %ls ..."), k_saveName[bestLang][bestSlot]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_err++ < 5)
            Log("Cheat save: exception %08X in quickload", GetExceptionCode());
        Cheat_Msg(4000, TR(L"Quickload failed", L"Schnellladen fehlgeschlagen"));
    }
}

static void Save_Reset(void)
{
    __try {
        if (s_phase == 1) {   /* the HUD byte lives in EX_App (+0x6B8) */
            if (HudOurs())
                UnhideHud();
            Log("Cheat save: %s cancelled (mission ended)", s_logName);
        } else if (s_phase == 2) {
            if (HandlerAlive() && (RDB(s_h + SH_SHOT) || RDB(s_h + SH_REQ))) {
                if (HudOurs())
                    UnhideHud();
                CallSaveReset(s_h);
                Log("Cheat save: %s cancelled (mission ended before the game wrote it)", s_logName);
                if (!s_auto)
                    Cheat_Msg(4000, TR(L"Quicksave canceled", L"Schnellspeichern abgebrochen"));
            } else {
                Log("Cheat save: mission ended right after '%s' (result not checked)", s_logName);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    s_phase = 0;
    s_p = s_h = s_hud = 0;
    s_lastTick = 0;
    s_loadReq = 0;
}

static void Auto_Reset(void)
{
    Save_Reset();
    s_autoMs = s_autoPrev = s_autoHold = 0;
    s_autoWhy = NULL;
}

int ModSave_HideOverlay(void)
{
    DWORD now, p;
    int paused;
    if (s_phase != 1)
        return 0;
    now = GetTickCount();
    __try {
        p = s_p;
        paused = p >= 0x10000 && RD(G_PLAYER) == p && RD(p) == VT_EXP_PLAYER && RDB(p + P_PAUSED) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        paused = 0;
    }
    if (paused || now - s_t0 > ARM_TIMEOUT_MS) {
        Expire(paused ? "game paused" : "no server tick for 2 s");
        return 0;
    }
    return now - s_t0 <= HIDE_MAX_MS;
}

/* install: the code must be exactly the analysed 1.0.1.1 code */
static BOOL CodeIs(DWORD va, const BYTE *b, SIZE_T n)
{
    return memcmp((const void *)va, b, n) == 0;
}

static BOOL CommonOk(void)
{
    static const BYTE eTut[] = { 0x8B, 0x15, 0x30, 0xF5, 0xE1, 0x00, 0x8B, 0x4A, 0x1C, 0x6A, 0x01, 0x68,   /* 0x89CA59 */
                                 0x64, 0x42, 0xCF, 0x00, 0xE8, 0x72, 0x9A, 0xEE, 0xFF };
    static const BYTE eMap[] = { 0xA1, 0x10, 0x0B, 0xE3, 0x00, 0x8B, 0x80, 0xB8, 0x29, 0x00, 0x00 };       /* 0x89CA7F */
    static const BYTE eReplay[] = { 0x80, 0x3D, 0x5A, 0xF5, 0xE1, 0x00, 0x00 };                         /* 0x89C9C0 */
    static const BYTE eMp[] = { 0xA1, 0x00, 0x0B, 0xE3, 0x00, 0x80, 0xB8, 0x18, 0x14, 0x01, 0x00, 0x00 };  /* 0x89C9C9 */
    static const BYTE eCfgVal[] = { 0x8B, 0x41, 0x14, 0x83, 0xF8, 0xFF };
    static const BYTE eRet8[] = { 0xC2, 0x08, 0x00 };
    static const BYTE eHandlers[] = { 0x8B, 0x85, 0x94, 0x10, 0x01, 0x00, 0x3B, 0xC3, 0x74, 0x05, 0xE8 };  /* 0x9451BC */
    static const BYTE eVtSave[] = { 0xC7, 0x06, 0xF0, 0x38, 0xD5, 0x00 };   /* 0xBB9D8E ctor */
    static const BYTE eVtUi[] = { 0xC7, 0x06, 0x88, 0x03, 0xD4, 0x00 };     /* 0x94970E ctor */
    static const BYTE ePath[] = { 0x8B, 0x46, 0x0C, 0x6A, 0x02, 0x50 };     /* 0x9928AA Save opens entry+0xC */
    return CodeIs(0x0089CA59, eTut, sizeof(eTut)) && CodeIs(0x0089CA7F, eMap, sizeof(eMap)) &&
           CodeIs(0x0089C9C0, eReplay, sizeof(eReplay)) && CodeIs(0x0089C9C9, eMp, sizeof(eMp)) &&
           CodeIs(FN_CFGVALUE, eCfgVal, sizeof(eCfgVal)) && CodeIs(0x007865EC, eRet8, sizeof(eRet8)) &&
           memcmp((const void *)STR_TUTORIAL, "myTutorialMap", 14) == 0 &&
           CodeIs(0x009451BC, eHandlers, sizeof(eHandlers)) &&
           CodeIs(0x00BB9D8E, eVtSave, sizeof(eVtSave)) && CodeIs(0x0094970E, eVtUi, sizeof(eVtUi)) &&
           CodeIs(0x009928AA, ePath, sizeof(ePath)) && RD(VT_GAMEMODE + 4) == 0x006B6210;
}

static int Save_Install(void)
{
    static const BYTE eReset[] = { 0x53, 0x33, 0xDB, 0x56, 0x8B, 0x77, 0x28, 0x3B, 0xF3, 0x88, 0x5F, 0x21, 0x88, 0x5F, 0x20 };
    static const BYTE eFlags[] = { 0xC6, 0x47, 0x20, 0x00, 0xC6, 0x47, 0x21, 0x01 };                 /* 0xBB9E33 */
    static const BYTE eName[] = { 0x68, 0x50, 0x38, 0xD5, 0x00, 0x8D, 0x47, 0x24, 0xE8, 0xD1, 0x73, 0x84, 0xFF };  /* 0xBB9E42 */
    static const BYTE eHud[] = { 0x8B, 0x91, 0xB4, 0x01, 0x00, 0x00, 0x8A, 0x0A, 0x88, 0x4F, 0x22 };   /* 0xBB9E5A */
    static const BYTE ePrintf[] = { 0x8B, 0x4C, 0x24, 0x04, 0x57, 0x8B, 0xF8, 0x8D, 0x44, 0x24, 0x0C, 0x50, 0x51 };
    static const BYTE eUpdate[] = { 0x83, 0xEC, 0x24, 0x53, 0x55, 0x56, 0x57, 0x8B, 0xF8, 0x33, 0xDB, 0x38, 0x5F, 0x21, 0x74, 0x20 };
    static const BYTE eFind[] = { 0x83, 0xEC, 0x08, 0x83, 0x7C, 0x24, 0x0C, 0x00, 0x53, 0x55, 0x56, 0x57, 0x8B, 0xF8 };
    static const BYTE eRet4[] = { 0xC2, 0x04, 0x00 };
    static const wchar_t fmt[] = L"%.255s";
    static int s_done;
    if (s_done++)
        return s_haveSave;
    __try {
        s_haveSave = CommonOk() && CodeIs(FN_SAVERESET, eReset, sizeof(eReset)) &&
                     CodeIs(0x00BB9E33, eFlags, sizeof(eFlags)) && CodeIs(0x00BB9E42, eName, sizeof(eName)) &&
                     CodeIs(0x00BB9E5A, eHud, sizeof(eHud)) && CodeIs(FN_STRPRINTF, ePrintf, sizeof(ePrintf)) &&
                     memcmp((const void *)FMT_NAME, fmt, sizeof(fmt)) == 0 &&
                     CodeIs(0x00BBA850, eUpdate, sizeof(eUpdate)) &&
                     CodeIs(FN_FINDSAVE, eFind, sizeof(eFind)) && CodeIs(0x00990D6A, eRet4, 3) && CodeIs(0x00990D77, eRet4, 3);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_haveSave = FALSE;
    }
    Log(s_haveSave ? "  [ok] Cheat: quicksave (in-mission save 0xBB9DC0/0xBBA850, two slots)"
                   : "  [skipped] Cheat: quicksave (code does not match)");
    return s_haveSave;
}

static int Load_Install(void)
{
    static const BYTE eFind[] = { 0x83, 0xEC, 0x08, 0x83, 0x7C, 0x24, 0x0C, 0x00, 0x53, 0x55, 0x56, 0x57, 0x8B, 0xF8 };
    static const BYTE eRet4[] = { 0xC2, 0x04, 0x00 };
    static const BYTE eLoad[] = { 0xA1, 0x00, 0x0B, 0xE3, 0x00, 0x8B, 0x90, 0x40, 0x04, 0x00, 0x00,   /* 0x89BCCE */
                                  0x89, 0x8A, 0x48, 0x08, 0x00, 0x00, 0x8B, 0x0D, 0x04, 0x0B, 0xE3, 0x00,
                                  0x8B, 0x01, 0x8B, 0x90, 0x9C, 0x01, 0x00, 0x00, 0xFF, 0xD2 };
    static const BYTE eReq[] = { 0xC6, 0x81, 0x96, 0x20, 0x13, 0x00, 0x01, 0xC3 };
    static const BYTE eTest[] = { 0x80, 0xBD, 0x9E, 0x20, 0x13, 0x00, 0x00 };   /* 0x75795B cmp byte [ebp+0x13209E],0 */
    static const BYTE eMgr[] = { 0xA1, 0x40, 0x0B, 0xE3, 0x00, 0xE8 };          /* 0xBBA46A mov eax,[0xE30B40]; call find */
    __try {
        s_haveLoad = CommonOk() && CodeIs(FN_FINDSAVE, eFind, sizeof(eFind)) &&
                     CodeIs(0x00990D6A, eRet4, 3) && CodeIs(0x00990D77, eRet4, 3) && CodeIs(0x00BBA46A, eMgr, sizeof(eMgr)) &&
                     CodeIs(0x0089BCCE, eLoad, sizeof(eLoad)) && RD(VT_IGAME + 0x19C) == FN_REQLOAD &&
                     CodeIs(FN_REQLOAD, eReq, sizeof(eReq)) && CodeIs(0x0075795B, eTest, sizeof(eTest));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_haveLoad = FALSE;
    }
    Log(s_haveLoad ? "  [ok] Cheat: quickload (in-mission load 0x89BCA0, newest of two slots)"
                   : "  [skipped] Cheat: quickload (code does not match)");
    return s_haveLoad;
}

/* items */
static const CheatItem k_items[] = {
    { NULL, { L"Quicksave", L"Schnellspeichern" }, CG_GAME, CK_ACTION, NULL, 0,
      Save_Install, NULL, Save_Tick, Save_Action, Save_Reset, CF_CLOSEMENU, "QuickSaveKey", 0x57 /* F11 */ },
    { NULL, { L"Quickload", L"Schnellladen" }, CG_GAME, CK_ACTION, NULL, 0,
      Load_Install, NULL, NULL, Load_Action, Save_Reset, CF_CONFIRM | CF_CLOSEMENU, "QuickLoadKey", 0x58 /* F12 */ },
    { "AutoSave", { L"Save automatically", L"Automatisch speichern" }, CG_GAME, CK_CHOICE,
      k_autoNames, (int)(sizeof(k_autoNames) / sizeof(k_autoNames[0])), Save_Install, Auto_Set, Auto_Tick, NULL, Auto_Reset },
};

int ModSave_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
