/* co-op: campaign films before a mission */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "cheatmod.h"
#include "mapstart.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define APP_TYPE     0x150          /* 0 = after a film to the main menu */
#define APP_GUIROOT  0x5A4
#define APP_MODE     0x10E8         /* current state object */
#define APP_NAV      0x10EC
#define APP_EVENT    (APP_NAV + 8)
#define EV_FILMDONE  1
#define VT_IDLE      0x00CFBA78
#define VT_CUTSCENE  0x00CFBB54
#define C_LIST       0x0C
#define C_COUNT      0x10
#define C_NEXT       0x14

typedef struct Film { const char *file, *subs; } Film;
#define PHONE(f, s) { "movies/phonecalls/" f ".bik", "campaign/subtitles/" s ".ice" }
#define SIDES(f)    { "movies/switch_sides_" f ".bik", "campaign/subtitles/switch_sides_" f ".ice" }
static const struct { const char *folder; Film film[3]; } k_film[] = {
    { "berlin1",     { { "movies/pre_prelude.bik", "campaign/subtitles/pre_prelude.ice" } } },
    { "seattle2",    { SIDES("ru-us_01"), { "movies/cutscene_seattle.bik", "campaign/subtitles/intro_cinematic.ice" } } },
    { "seattle3",    { PHONE("mission02_president", "phone_mission_2") } },
    { "usfarmland1", { SIDES("us-ru_02"), PHONE("ussr_mission_02_letter", "ussr_mission_02_letter") } },
    { "ustown4",     { SIDES("ru-us_03"), PHONE("mission03_bannon", "phone_mission_3") } },
    { "usfarmland3", { PHONE("mission04_mike", "phone_mission_4") } },
    { "usfarmland5", { SIDES("us-ru_04"), PHONE("ussr_mission_03_interview", "ussr_mission_03_interview") } },
    { "ustown3",     { SIDES("ru-us_05"), PHONE("mission05_anton", "phone_mission_5") } },
    { "europe4",     { PHONE("mission06_sawyer", "phone_mission_6") } },
    { "europe2",     { PHONE("mission07_sabatier", "phone_mission_7") } },
    { "norway1",     { SIDES("us-ru_06"), PHONE("ussr_mission_04_letter", "ussr_mission_04_letter") } },
    { "russia2",     { SIDES("ru-us_07"), PHONE("mission08_sawyer", "phone_mission_8") } },
    { "russia4",     { PHONE("mission09_bannon", "phone_mission_9") } },
    { "russia3",     { SIDES("us-ru_08"), PHONE("ussr_mission_05_letter", "ussr_mission_05_letter") } },
    { "newyork1",    { SIDES("ru-us_09"), PHONE("mission10_sawyer", "phone_mission_10"), { "movies/cutscene_newyork.bik", "" } } },
    { "usfarmland2", { PHONE("mission11_bannon", "phone_mission_11") } },
    { "ustown1",     { PHONE("mission12_president", "phone_mission_12") } },
    { "usfarmland4", { SIDES("us-ru_10"), PHONE("ussr_mission_06_interview", "ussr_mission_06_interview") } },
    { "seattle4",    { SIDES("ru-us_11"), PHONE("mission13_webb", "phone_mission_13") } },
    { "seattle1",    { PHONE("mission14_mike", "phone_mission_14") } },
};

enum { M_OFF, M_WANT, M_PLAY, M_BACK };
static int s_have, s_st, s_i, s_n;
static const Film *s_film;

typedef void (__fastcall *StrSet_t)(DWORD str, DWORD edx, const char *s);
typedef DWORD (__stdcall *CloseAll_t)(DWORD gui);
static const StrSet_t pStrSet = (StrSet_t)0x004017D0;
static const CloseAll_t pCloseAll = (CloseAll_t)0x009BB1E0;

/* EX_App::SetCutsceneState: edi = application, (film, subtitles), ret 8 */
static int SetFilm(DWORD app, const Film *f)
{
    const char *file = f->file, *subs = f->subs;
    int ok = 0;
    __asm {
        push edi
        push subs
        push file
        mov edi, app
        mov eax, 0x00B30410
        call eax
        movzx eax, al
        mov ok, eax
        pop edi
    }
    return ok;
}

static void SetEvent_(DWORD ev, DWORD nav)
{
    __asm {
        pushad
        mov eax, ev
        mov edx, nav
        mov ecx, 0x00B42D00
        call ecx
        popad
    }
}

static int __stdcall Next(DWORD state)
{
    if (s_st != M_PLAY)
        return 1;
    __try {
        if (s_i + 1 < s_n && RD(state) == VT_CUTSCENE && RD(state + C_COUNT) == 1) {
            DWORD e = RD(state + C_LIST);
            s_i++;
            pStrSet(e, 0, s_film[s_i].file);
            pStrSet(e + 4, 0, s_film[s_i].subs);
            WRD(state + C_NEXT, 0);
            Log("Coop: film %d of %d: %s", s_i + 1, s_n, s_film[s_i].file);
            return 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08lX between two films", GetExceptionCode());
    }
    s_st = M_BACK;
    return 1;
}

static int __stdcall Broken(DWORD state)
{
    if (s_st != M_PLAY)
        return 2;
    Log("Coop: film %s cannot be played, left out", s_film[s_i].file);
    WRD(state + C_NEXT, RD(state + C_COUNT));
    return 0;
}

static __declspec(naked) void Stub_Next(void)
{
    __asm {
        push edi
        call Next
        pop edi
        pop esi
        mov esp, ebp
        pop ebp
        ret 4
    }
}
static __declspec(naked) void Stub_Broken(void)
{
    __asm {
        push edi
        call Broken
        pop edi
        pop esi
        mov esp, ebp
        pop ebp
        ret 4
    }
}

/* main loop, right before the game handles its events */
static void Pump(DWORD app)
{
    DWORD m;
    if (s_st == M_OFF)
        return;
    __try {
        m = RD(app + APP_MODE);
        if (s_st == M_WANT) {
            if (RD(app + APP_EVENT) != 0 || (m && RD(m) != VT_IDLE)) {
                Log("Coop: no film, the game does something else now");
                s_st = M_OFF;
                return;
            }
            Log("Coop: film 1 of %d: %s", s_n, s_film[0].file);
            WRD(app + APP_TYPE, 0);
            pCloseAll(app + APP_GUIROOT);
            s_st = M_PLAY;
            if (!SetFilm(app, &s_film[0])) {
                Log("Coop: the game has refused the film");
                s_st = M_BACK;
                SetEvent_(EV_FILMDONE, app + APP_NAV);
            }
        } else if (RD(app + APP_EVENT) == 0 && m && RD(m) == VT_IDLE) {
            Log("Coop: films over, main menu");
            s_st = M_OFF;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08lX at the start of a film", GetExceptionCode());
        s_st = M_OFF;
    }
}

static int Find(const char *folder)
{
    int i;
    for (i = 0; i < NEL(k_film); i++)
        if (_stricmp(k_film[i].folder, folder) == 0)
            return i;
    return -1;
}

int Movie_Count(const char *folder)
{
    int i = s_have ? Find(folder) : -1, n = 0;
    while (i >= 0 && n < NEL(k_film[0].film) && k_film[i].film[n].file)
        n++;
    return n;
}

int Movie_Play(const char *folder)
{
    int n = Movie_Count(folder);
    if (!n || s_st != M_OFF || !Map_InMenu())
        return 0;
    s_film = k_film[Find(folder)].film;
    s_n = n;
    s_i = 0;
    s_st = M_WANT;
    return 1;
}

int Movie_Running(void) { return s_st != M_OFF; }

int Movie_Install(void)
{
    static const struct { DWORD va; BYTE n, b[24]; const char *what; } k_sig[] = {
        { 0x00B30410, 8, { 0x8B,0x87,0x94,0x05,0x00,0x00,0x83,0xEC }, "SetCutsceneState" },
        { 0x00B304B7, 24, { 0x51,0x8D,0x97,0xE0,0x09,0x00,0x00,0x52,0x8D,0x87,0xA4,0x05,0x00,0x00,0x50,0xE8,0xB5,0xDF,0x06,0x00,0x83,0xC4,0x10,0x3B }, "new film state" },
        { 0x00B9E480, 16, { 0x56,0x57,0x6A,0x1C,0xE8,0x57,0xF9,0xF8,0xFF,0x8B,0xF8,0x33,0xF6,0x83,0xC4,0x04 }, "film state" },
        { 0x00B9E6D0, 24, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x10,0x56,0x57,0x8B,0xF9,0x8B,0x4F,0x18,0x85,0xC9,0x0F,0x84,0x80,0x00,0x00,0x00 }, "film state, Update" },
        { 0x00B9E768, 16, { 0x8B,0x4F,0x14,0x3B,0x4F,0x10,0x0F,0x83,0x81,0x00,0x00,0x00,0x8B,0x4F,0x18,0x85 }, "film state, next film" },
        { 0x009BB1E0, 16, { 0x53,0x8B,0x5C,0x24,0x08,0x56,0x57,0x8B,0x7B,0x04,0x83,0xEF,0x01,0xC7,0x83,0xA4 }, "close all screens" },
        { 0x00B34CAA, 24, { 0x8D,0x97,0xEC,0x10,0x00,0x00,0x33,0xC0,0xE8,0x49,0xE0,0x00,0x00,0x8D,0x87,0xA4,0x05,0x00,0x00,0x50,0xE8,0x1D,0x65,0xE8 }, "the game's own way to a film (model)" },
        { 0x00B347D1, 18, { 0x8B,0x87,0x50,0x01,0x00,0x00,0x83,0xE8,0x00,0x0F,0x84,0x3A,0x04,0x00,0x00,0x83,0xE8,0x01 }, "after a film" },
        { 0x00B34C1A, 16, { 0x8B,0x8F,0x90,0x05,0x00,0x00,0x6A,0x01,0x68,0x5C,0x2D,0xCF,0x00,0x51,0xB8,0x01 }, "... to the main menu" },
        { 0x004017D0, 12, { 0x51,0x53,0x8B,0x5C,0x24,0x0C,0x57,0x8B,0xF9,0x39,0x1F,0x89 }, "MC_String =" },
        { 0x00B42D00, 12, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x8B,0x4A,0x08,0x83,0xEC,0x10 }, "SetEvent" },
        { VT_CUTSCENE + 4, 4, { 0xD0,0xE6,0xB9,0x00 }, "film state vt+4" },
    };
    static const BYTE eNext[6] = { 0x5F, 0xB8, 0x01, 0x00, 0x00, 0x00 }, eBroken[5] = { 0xB8, 0x02, 0x00, 0x00, 0x00 };
    int i;
    s_have = 1;
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: films before a mission: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            s_have = 0;
        }
    /* the second one first */
    if (s_have)
        s_have = Cheat_JmpPatch(0x00B9E7DA, (void *)Stub_Broken, eBroken, 5, "Coop: a film that cannot be played")
              && Cheat_JmpPatch(0x00B9E7F5, (void *)Stub_Next, eNext, 6, "Coop: films before a mission");
    if (s_have)
        g_mapPump = Pump;
    return s_have;
}
