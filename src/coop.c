/*
 * Campaign co-op, host side.
 *
 * The hooks SPFLAG, SCRIPT, PLAYER and ROLE were found by Cryswar:
 * github.com/cranebeaker/coop-anything, games/world-in-conflict, MIT licence.
 */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "cheatmod.h"
#include "mapstart.h"
#include "pyrun.h"
#include "coop.h"

#define TR(en, de) (g_de ? (de) : (en))
#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (BYTE)(v))

#define VT_EXG_GAME   0x00D78F6C
#define VT_EXP_PLAYER 0x00D4397C
#define VT_EXR_PLAYER 0x00D755F4
#define VT_AI_PLAYER  0x00D66844
#define G_BOTS        0x00E30CE8
#define HM_INFO       0x4C          /* EX_MultiPlayerHostMode */
#define MI_SETTINGS   0x29B4
#define PI_SIZE       0x274         /* player record */
#define PI_TYPE       4             /* +0x23C AI file, +0x260 role */
#define PI_TEAM       0x234
#define PI_NAME       0x238
#define PI_AI         0x23C
#define PI_ROLE       0x260
#define GAME_CONN0    0x1007C
#define GP_PLAYER     0x1C          /* EXG_Player: IPlayer* */
#define GP_LOADED     0x110
#define GP_ROLE       0x111
#define GP_LEAVING    0x112
#define GP_DROPZONE   0x1D9
#define IP_SLOT       0xC           /* IPlayer */
#define IP_AP         0x10
#define IP_APBACK     0x1C

#define RET_HOST      0x00B3F325
#define G_PAUSED      0x13207D
#define IG_PAUSE      0x128
#define EXR_PAUSE     0x2F4
#define HOLD_AFTER    1500          /* ms between the partner's arrival and the start */

/* state */
enum { CS_NONE, CS_LOADING, CS_RUNNING };
static volatile BYTE s_session;
static volatile LONG s_state;        /* CS_* */
static volatile DWORD s_info;
static DWORD s_since;
static int s_same;
static int s_have, s_on, s_noStory;  /* hooks are in */
static int s_map = -1, s_free;
static int s_told;                   /* start message shown */
static volatile BYTE s_sides;
static volatile LONG s_lobbyWant;
static int s_lobby;
static int s_own;
static volatile LONG s_hold;
static volatile LONG s_alone;
static volatile BYTE s_gateHold;     /* answer of Gate */
static int s_heldPause;
static int s_brief;
static DWORD s_briefNo, s_briefTold, s_briefMine;
static DWORD s_begunAt;
static CoopRules s_rules = { 0, 1, 3, 1, 0 };
static volatile LONG s_wantTanks, s_wantPoints;

typedef struct Mate {
    DWORD gp, ip;
    DWORD since;
    DWORD readyAt;
    DWORD lastTry;
    int setUp;
    int orders;
    int tanks;
    int free;
    int told, late;
    int tries;
    wchar_t name[32];
    DWORD brief;
} Mate;
static Mate s_mate[16];

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }

/* log helpers */
static void NameOf(DWORD info, int slot, wchar_t *out, int cap)
{
    DWORD s = RD(info + slot * PI_SIZE + PI_NAME);
    int i;
    out[0] = 0;
    if (!PtrOk(s))
        return;
    for (i = 0; i < cap - 1 && ((const wchar_t *)s)[i]; i++)
        out[i] = ((const wchar_t *)s)[i];
    out[i] = 0;
}

static const char *Ansi(const wchar_t *w)
{
    static char t[40];
    int i;
    for (i = 0; i < 39 && w[i]; i++)
        t[i] = w[i] >= 0x20 && w[i] < 0x7F ? (char)w[i] : '?';
    t[i] = 0;
    return t;
}

/* the 16 player slots as the server sees them */
static void LogSlots(DWORD game, const char *when)
{
    DWORD info = RD(G_PLAYERINFO), gp, ip, vt, ai;
    int i;
    wchar_t name[32];
    char file[48];
    Log("Coop: player slots %s", when);
    for (i = 0; i < 16; i++) {
        DWORD r = info + i * PI_SIZE;
        const char *kind = "-", *c;
        gp = RD(game + GAME_CONN0 + i * 4);
        ai = RD(r + PI_AI);
        file[0] = 0;
        if (PtrOk(ai) && *(const char *)ai) {
            c = strrchr((const char *)ai, '/');
            lstrcpynA(file, c ? c + 1 : (const char *)ai, sizeof(file));
        }
        if (!PtrOk(gp) && !file[0])
            continue;
        name[0] = 0;
        ip = PtrOk(gp) ? RD(gp + GP_PLAYER) : 0;
        if (PtrOk(ip)) {
            vt = RD(ip);
            kind = vt == VT_EXP_PLAYER ? "host" : vt == VT_EXR_PLAYER ? "partner" : vt == VT_AI_PLAYER ? "commander" : "other";
            if (vt == VT_AI_PLAYER)
                NameOf(info, i, name, NEL(name));
        }
        Log("  slot %2d: %-9s type %d team %d role %08X loaded %d role set %d leaving %d points %d+%d  %s %s", i, kind,
            RDI(r + PI_TYPE), RDI(r + PI_TEAM), RD(r + PI_ROLE), PtrOk(gp) ? RDB(gp + GP_LOADED) : -1,
            PtrOk(gp) ? RDB(gp + GP_ROLE) : -1, PtrOk(gp) ? RDB(gp + GP_LEAVING) : -1, PtrOk(ip) ? RDI(ip + IP_AP) : 0,
            PtrOk(ip) ? RDI(ip + IP_APBACK) : 0, Ansi(name), file);
    }
}

/* called by the stubs */
static int CampaignMap(const char *path, int any)
{
    char f[32];
    const MapInfo *mi;
    int i, m;
    if (!path || _strnicmp(path, "maps", 4) != 0 || (path[4] != '/' && path[4] != '\\'))
        return -1;
    path += 5;
    for (i = 0; i < NEL(f) - 1 && path[i] && path[i] != '/' && path[i] != '\\'; i++)
        f[i] = path[i];
    f[i] = 0;
    m = Map_Find(f);
    mi = m >= 0 ? Map_Get(m) : NULL;
    return mi && (any || (mi->spData && _stricmp(f, "usdesert2") != 0)) ? m : -1;   /* usdesert2 = tutorial */
}

/* entry of EX_IPlayMode::InitMission 0xB41360 */
static void __cdecl OnInitMission(DWORD ret, DWORD mode, const char *path)
{
    __try {
        int lobby, own;
        s_session = s_sides = 0;
        s_own = 0;
        s_info = 0;
        CoCheat_Off();
        for (lobby = 1; lobby < 16; lobby++)
            Cheat_MateFree(lobby, -1);
        s_hold = s_alone = 0;
        s_heldPause = 0;
        s_gateHold = 0;
        InterlockedExchange(&s_state, CS_NONE);
        Map_CoopLock(0);
        Dz_Coop(0);
        Count_Off();
        End_Begin(0);
        Brief_Reset();
        s_brief = 0;
        Map_MateOwn(-1, 0);
        if (Mate_OnInit(ret, path)) {
            s_sides = 1;
            Map_CoopLock(1);
            return;
        }
        if (ret != RET_HOST)
            return;
        lobby = InterlockedExchange(&s_lobbyWant, 0);
        own = lobby == 2 && Map_IsCustom();
        if (lobby == 2 && !own) {
            Log("Coop: '%.80s' is not the own mission of the lobby, normal multiplayer", path ? path : "");
            return;
        }
        lobby = lobby != 0;
        s_map = CampaignMap(path, own);
        if (!s_on && !lobby) {
            if (s_map >= 0)
                Log("Coop: LAN game on a campaign map, co-op is off (normal multiplayer)");
            return;
        }
        if (s_map < 0) {
            Log("Coop: '%.80s' is no campaign mission, normal multiplayer", path ? path : "");
            return;
        }
        memset(s_mate, 0, sizeof(s_mate));
        s_wantTanks = s_wantPoints = 0;
        s_told = 0;
        s_free = 15;
        s_lobby = lobby;
        s_own = own;
        s_begunAt = 0;
        if (lobby)
            s_hold = 1;
        else {
            s_rules.anywhere = 0;
            s_rules.orders = 1;
            s_rules.tanks = 3;
            s_rules.brief = 0;
            s_rules.own = 1;
        }
        Story_Begin();
        Same_Begin(!s_rules.own);
        End_Begin(1);
        s_since = GetTickCount();
        s_info = mode + HM_INFO;
        InterlockedExchange(&s_state, CS_LOADING);
        s_session = s_sides = 1;
        Map_CoopLock(1);
        Log("Coop: %s %s starts as a LAN game%s", own ? "own mission on" : "campaign mission", Map_Get(s_map)->folder, lobby ? " (lobby)" : "");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_session = s_sides = 0;
        Log("Coop: exception %08X while the mission starts, normal multiplayer", GetExceptionCode());
    }
}

static void __cdecl OnLoaded(DWORD mode)
{
    __try {
        DWORD info = mode + HM_INFO, set = RD(info + MI_SETTINGS);
        int i, ai = 0, most = 0, idle = Map_IdleAi(s_map);
        if (idle && RDI(info + idle * PI_SIZE + PI_TYPE) == 1) {
            WRD(info + idle * PI_SIZE + PI_TYPE, 0);
            WRD(info + idle * PI_SIZE + PI_TEAM, 0);
            Log("Coop: all places are taken by commanders; the one in slot %d has nothing to do in this mission and makes room", idle);
        }
        for (i = 1; i < 16; i++) {
            DWORD f = RD(info + i * PI_SIZE + PI_AI);
            if (RDI(info + i * PI_SIZE + PI_TYPE) == 1 && PtrOk(f) && *(const char *)f)
                ai++;
        }
        s_free = 15 - ai;
        if (PtrOk(set)) {
            most = RDI(set);
            if (most < 16)
                WRD(set, 16);
        }
        Log("Coop: %d mission commanders, %d free places for partners, player limit %d -> 16", ai, s_free, most);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X after loading the mission file", GetExceptionCode());
    }
}

/* EXG_Game::PlayerJoinTeam: a partner always comes to the host's side */
static int __cdecl OnJoinTeam(DWORD ip, int team)
{
    int host, slot;
    DWORD teams, b;
    __try {
        if (!PtrOk(ip) || RD(ip) != VT_EXR_PLAYER || (slot = RDB(ip + IP_SLOT)) < 1 || slot > 15)
            return team;
        b = RD(G_BOTS);
        if (PtrOk(b) && RDI(b + 0x168) == 1) {
            WRD(b + 0x168, 0);
            Log("Coop: automatic bots switched off for this mission");
        }
        host = RDI(RD(G_PLAYERINFO) + PI_TEAM);
        teams = RD(G_TEAMS);
        if (host != RDI(teams) && host != RDI(teams + 4))
            return team;
        if (team != host)
            Log("Coop: partner in slot %d asked for side %d, he gets the host's side %d", slot, team, host);
        return host;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return team;
    }
}

/* asm stubs */
static DWORD r_init = 0x00B41366, r_readPlayers = 0x00986CD0, r_loop = 0x00B3F340, r_noLoop = 0x00B3F350, r_initGame = 0x00B405D0;
static DWORD r_teams = 0x0098BD80, r_python = 0x00B41200, r_spScript = 0x00984310, r_initPlayer = 0x00B41E20;
static DWORD r_roleOk = 0x00752B92, r_roleBad = 0x007529EA, r_team = 0x00756B03, r_nameOk = 0x0074F53D, r_nameBad = 0x0074F5CD;
static DWORD r_gate = 0x0075797E, r_gateWait = 0x007587C6;
static void __cdecl Gate(DWORD game);

/* 0xB41360: sub esp,0x400; stack: ret, mode, path,  */
static __declspec(naked) void Stub_InitMission(void)
{
    __asm {
        pushad
        mov eax, dword ptr [esp + 40]
        mov ecx, dword ptr [esp + 36]
        mov edx, dword ptr [esp + 32]
        push eax
        push ecx
        push edx
        call OnInitMission
        add esp, 12
        popad
        sub esp, 0x400
        jmp dword ptr [r_init]
    }
}

/* instead of the first "call 0x98BD80" at 0xB41458 */
static __declspec(naked) void Stub_Sides(void)
{
    __asm {
        cmp byte ptr [s_sides], 0
        je go
        mov dword ptr [esp + 8], 0
    go:
        jmp dword ptr [r_teams]
    }
}

/* instead of "call 0x986CD0" at 0x987E13: (mission info, player list, server settings) */
static __declspec(naked) void Stub_ReadPlayers(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        push eax
        mov eax, dword ptr [esp + 8]
        cmp eax, dword ptr [s_info]
        pop eax
        jne go
        mov dword ptr [esp + 12], 0
    go:
        jmp dword ptr [r_readPlayers]
    }
}

static __declspec(naked) void Stub_KeepAi(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        jne keep
        lea eax, [ebx + 0x50]
        mov ecx, 0x10
        jmp dword ptr [r_loop]
    keep:
        pushad
        push ebx
        call OnLoaded
        add esp, 4
        popad
        jmp dword ptr [r_noLoop]
    }
}

/* instead of "call 0xB405D0" at 0xB3F38A: (single player flag of the server) */
static __declspec(naked) void Stub_SpFlag(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        mov dword ptr [esp + 4], 1
    go:
        jmp dword ptr [r_initGame]
    }
}

/* instead of "call 0xB41200" at 0xB3F39D */
static __declspec(naked) void Stub_Script(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        pushad
        mov eax, esi
        push ecx
        call dword ptr [r_spScript]
        add esp, 4
        mov dword ptr [esp + 40], eax
        popad
    go:
        jmp dword ptr [r_python]
    }
}

/* instead of "call 0xB41E20" at 0xB3F7E4 */
static __declspec(naked) void Stub_Player(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        mov eax, dword ptr ds:[0x00E9FF6C]
        mov dword ptr [esp + 4], 0
        mov dword ptr [esp + 8], 0
        mov dword ptr [esp + 12], 1
        mov dword ptr [esp + 16], 0
    go:
        jmp dword ptr [r_initPlayer]
    }
}

/* EXG_Game::PlayerSetRole 0x7529DE */
static __declspec(naked) void Stub_Role(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        jne ok
        cmp esi, dword ptr ds:[0x00E9FF6C]
        je ok
        jmp dword ptr [r_roleBad]
    ok:
        jmp dword ptr [r_roleOk]
    }
}

/* EXG_Game::PlayerJoinTeam 0x756AFD: mov eax,[ebp+0Ch] / cmp eax,-1 (flags used at 0x756B07) */
static __declspec(naked) void Stub_Team(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        pushad
        push dword ptr [ebp + 0x0C]
        push edi
        call OnJoinTeam
        add esp, 8
        mov dword ptr [ebp + 0x0C], eax
        popad
    go:
        mov eax, dword ptr [ebp + 0x0C]
        cmp eax, -1
        jmp dword ptr [r_team]
    }
}

/* EXG_Game::SetPlayerLANName 0x74F535 */
static __declspec(naked) void Stub_Name(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        jne ok
        test al, al
        jz ok
        jmp dword ptr [r_nameBad]
    ok:
        jmp dword ptr [r_nameOk]
    }
}

/* EXG_Game::Update 0x757977: cmp byte [ebp+13207Dh],0 / jne "paused"; ebp = EXG_Game */
static __declspec(naked) void Stub_Gate(void)
{
    __asm {
        cmp byte ptr [s_session], 0
        je go
        pushad
        push ebp
        call Gate
        add esp, 4
        popad
        cmp byte ptr [s_gateHold], 0
        je go
        jmp dword ptr [r_gateWait]
    go:
        cmp byte ptr [ebp + 0x13207D], 0
        jmp dword ptr [r_gate]
    }
}

/* 0x986190 = name of the unit list for multiplayer (122 types) */
static DWORD r_typesSp = 0x00986130, r_types = 0x00986197;
static __declspec(naked) void Stub_Types(void)
{
    __asm {
        cmp byte ptr [s_sides], 0
        je multi
        jmp dword ptr [r_typesSp]
    multi:
        push ecx
        mov ecx, dword ptr [esi + 0x29DC]
        jmp dword ptr [r_types]
    }
}

enum { H_INIT, H_SIDES, H_AIDATA, H_KEEPAI, H_SPFLAG, H_SCRIPT, H_PLAYER, H_ROLE, H_TEAM, H_NAME, H_GATE, H_TYPES, H_COUNT };
static const struct { DWORD va; BYTE n, b[12]; int call; const char *what; } k_hook[H_COUNT] = {
    { 0x00B41360, 6, { 0x81,0xEC,0x00,0x04,0x00,0x00 }, 0, "Coop: mission start" },
    { 0x00B41458, 5, { 0xE8,0x23,0xA9,0xE4,0xFF }, 1, "Coop: sides" },
    { 0x00987E13, 5, { 0xE8,0xB8,0xEE,0xFF,0xFF }, 1, "Coop: players of the mission file" },
    { 0x00B3F32D, 8, { 0x8D,0x43,0x50,0xB9,0x10,0x00,0x00,0x00 }, 0, "Coop: mission commanders" },
    { 0x00B3F38A, 5, { 0xE8,0x41,0x12,0x00,0x00 }, 1, "Coop: campaign rules" },
    { 0x00B3F39D, 5, { 0xE8,0x5E,0x1E,0x00,0x00 }, 1, "Coop: mission script" },
    { 0x00B3F7E4, 5, { 0xE8,0x37,0x26,0x00,0x00 }, 1, "Coop: host player" },
    { 0x007529DE, 12, { 0x3B,0x35,0x6C,0xFF,0xE9,0x00,0x0F,0x84,0xA8,0x01,0x00,0x00 }, 0, "Coop: partner role" },
    { 0x00756AFD, 6, { 0x8B,0x45,0x0C,0x83,0xF8,0xFF }, 0, "Coop: partner side" },
    { 0x0074F535, 8, { 0x84,0xC0,0x0F,0x85,0x90,0x00,0x00,0x00 }, 0, "Coop: partner name" },
    { 0x00757977, 7, { 0x80,0xBD,0x7D,0x20,0x13,0x00,0x00 }, 0, "Coop: common start" },
    { 0x00986190, 7, { 0x51,0x8B,0x8E,0xDC,0x29,0x00,0x00 }, 0, "Coop: unit list of the campaign" },
};
/* code the hooks return to or call, and table entries used below */
static const struct { DWORD va; BYTE n, b[12]; const char *what; } k_sig[] = {
    { 0x00B3F320, 5, { 0xE8,0x3B,0x20,0x00,0x00 }, "host: load mission" },
    { 0x00B3F340, 12, { 0xC7,0x00,0x00,0x00,0x00,0x00,0x05,0x74,0x02,0x00,0x00,0x83 }, "host: loop" },
    { 0x00B3F350, 9, { 0x8B,0x93,0xA8,0x32,0x00,0x00,0x8B,0x43,0x0C }, "host: after the loop" },
    { 0x00B3F386, 4, { 0x6A,0x00,0x8B,0xCB }, "host: rules argument" },
    { 0x00B3F393, 10, { 0x6A,0x00,0x6A,0x00,0xE8,0x34,0x6A,0xE4,0xFF,0x53 }, "host: script arguments" },
    { 0x00986130, 7, { 0x8B,0x8E,0xDC,0x29,0x00,0x00,0x85 }, "unit list, single player" },
    { 0x00986197, 4, { 0x85,0xC9,0x74,0x2F }, "unit list, multiplayer" },
    { 0x00984310, 9, { 0x8B,0x88,0xC0,0x29,0x00,0x00,0x85,0xC9,0x56 }, "single player script name" },
    { 0x00B41E20, 8, { 0x83,0xEC,0x14,0x80,0x7C,0x24,0x24,0x00 }, "InitPlayer" },
    { 0x00986D7F, 6, { 0x39,0x5C,0x24,0x34,0x0F,0x85 }, "players of the mission file, settings test" },
    { 0x00752B92, 11, { 0x8B,0x4C,0x24,0x10,0xC6,0x83,0x11,0x01,0x00,0x00,0x01 }, "role accepted" },
    { 0x00756B03, 6, { 0x8B,0x74,0x24,0x10,0x75,0x10 }, "side, next step" },
    { 0x0074F53D, 3, { 0x8B,0x75,0x08 }, "name accepted" },
    { 0x0075797E, 6, { 0x0F,0x85,0x42,0x0E,0x00,0x00 }, "paused server" },
    { 0x007587C6, 6, { 0x8B,0x85,0x74,0x20,0x13,0x00 }, "paused server, end of the update" },
    { 0x00D78F94 + IG_PAUSE, 4, { 0x40,0xF8,0x74,0x00 }, "pause" },
    { VT_EXR_PLAYER + EXR_PAUSE, 4, { 0x40,0x15,0x76,0x00 }, "partner: pause" },
    { VT_EXR_PLAYER + 0x34, 4, { 0xB0,0x39,0x76,0x00 }, "partner: points" },
    { VT_EXR_PLAYER + 0x38, 4, { 0x00,0x38,0x76,0x00 }, "partner: tactical aid points" },
    { VT_EXR_PLAYER + 0x80, 4, { 0x00,0xDD,0x75,0x00 }, "partner: reinforcements sound" },
    { VT_EXR_PLAYER + 0x2B8, 4, { 0x60,0x09,0x76,0x00 }, "partner: reinforcements on" },
};

typedef char (__fastcall *PlInt_t)(DWORD self, DWORD edx, int v);
typedef char (__fastcall *PlVoid_t)(DWORD self, DWORD edx);
typedef char (__fastcall *PlFloat_t)(DWORD self, DWORD edx, float v);
static int Cutscene(DWORD p);

static void GivePoints(DWORD ip, int n)
{
    ((PlInt_t)RD(RD(ip) + 0x34))(ip, 0, n);
}

static int TeamPoints(int team)
{
    DWORD t = RD(G_TEAMS), set = RD(RD(G_PLAYERINFO) + MI_SETTINGS);
    int i = RDI(t) == team ? 0 : RDI(t + 4) == team ? 1 : -1;
    return i < 0 || !PtrOk(set) ? 0 : RDI(set + 0x3A8 + i * 4);
}

static void Orders(int slot, Mate *m, DWORD ip)
{
    if (RDB(m->gp + GP_DROPZONE) || m->orders >= 20)
        return;
    m->orders++;
    WRB(m->gp + GP_DROPZONE, 1);
    ((PlInt_t)RD(RD(ip) + 0x2B8))(ip, 0, 1);
    ((PlVoid_t)RD(RD(ip) + 0x80))(ip, 0);
    Log("Coop: slot %d may call reinforcements now", slot);
}

static void SetUpMate(int slot, Mate *m, DWORD ip)
{
    int team = RDI(RD(G_PLAYERINFO) + slot * PI_SIZE + PI_TEAM), all = TeamPoints(team), has = RDI(ip + IP_AP) + RDI(ip + IP_APBACK);
    m->setUp = 1;
    if (!s_rules.orders)
        return;
    Orders(slot, m, ip);
    if (all > has && all < 100000)
        GivePoints(ip, all - has);
    Log("Coop: slot %d points: his side has %d, he had %d, now %d", slot, all, has, RDI(ip + IP_AP));
}

/* Every server tick */
static void LikeHost(int slot, Mate *m, DWORD ip, DWORD p)
{
    int team, all, has, free, like = !s_rules.own, want = like ? Cheat_AidPoints() : -1;
    float cur, limit;
    if (!m->told)
        return;
    if (like)
        Same_Tick(p, slot, m->gp, ip, Cutscene(p));
    free = s_rules.orders && m->setUp && (CoCheat_On(MC_FREE) || (like && Cheat_FreeOrders()));
    if (free != m->free) {
        m->free = free;
        Log("Coop: reinforcements of slot %d %s", slot, free ? "cost nothing now" : "cost points again");
        if (s_lobby)
            Story_Command(ip, free ? "wf!free 1" : "wf!free 0");
    }
    if (!Cheat_MateFree(slot, free) && free) {
        team = RDI(RD(G_PLAYERINFO) + slot * PI_SIZE + PI_TEAM);
        all = TeamPoints(team);
        has = RDI(ip + IP_AP);
        if (all > has && all < 100000)
            GivePoints(ip, all - has);
    }
    if (want < 0 && CoCheat_On(MC_POINTS))
        want = Cheat_TaValue();
    if (!like && want < 0)
        return;
    cur = RDF(ip + 0x14);
    limit = RDF(p + 0x18);
    if (want >= 0 ? cur < want - 0.01f : limit >= 0.0f && cur > limit + 0.01f)
        ((PlFloat_t)RD(RD(ip) + 0x38))(ip, 0, (want >= 0 ? (float)want : limit) - cur);
}

static const struct { DWORD role; const char *kit[3], *what; } k_kit[] = {
    { 0x10E00313, { "'US_M60A3'", "'NATO_Chieftain_MkV'", "'USSR_T62'" }, "tanks" },
    { 0x0E0002CB, { "'*','*','US_Bradley_APC'", "'*','*','NATO_Warrior_APC'", "'*','*','USSR_Bmp_3'" }, "infantry" },
    { 0x1ABF03DF, { "'US_M88A1_Arv','US_M163','US_M125_Mortar'", "'NATO_Chieftain_AAVR_CHAARV','NATO_Gepard_AA','NATO_Mortar_Weasel'",
                    "'USSR_VT55','USSR_ZSU_Shilka','USSR_2S9_Anona'" }, "support" },
    { 0x0AE8026E, { "'US_AH1_Super_Cobra','US_OH_6A_Cayuse'", "'NATO_Gazelle_341','NATO_PAH_1_Bo105'", "'USSR_Mi28_Havoc','USSR_Ka-25_Hormone'" },
      "helicopters" } };

static const char k_tanks[] =
    "def _wfcoop(pid, team, n, x0, z0, x1, z1, kit, look):\n"
    "    import math, base, wicg\n"
    "    import serverimports as si\n"
    "    men = []\n"
    "    busy = []\n"
    "    for i in range(512):\n"
    "        try:\n"
    "            p = wicg.GetUnitMember(i, 'position')\n"
    "            o = wicg.GetUnitMember(i, 'owner')\n"
    "        except:\n"
    "            continue\n"
    "        p = (float(p.myX), float(p.myZ))\n"
    "        busy.append(p)\n"
    "        if o != 1:\n"
    "            continue\n"
    "        try:\n"
    "            if si.common.IsAir(i):\n"
    "                continue\n"
    "        except:\n"
    "            pass\n"
    "        men.append(p)\n"
    "    if not men:\n"
    "        return 0\n"
    "    best = (-1, None)\n"
    "    for a in men:\n"
    "        k = 0\n"
    "        for b in men:\n"
    "            if abs(a[0] - b[0]) < 60 and abs(a[1] - b[1]) < 60:\n"
    "                k += 1\n"
    "        if k > best[0]:\n"
    "            best = (k, a)\n"
    "    c = best[1]\n"
    "    y0 = float(base.GetY(c[0], c[1]))\n"
    "    if look:\n"
    "        back = -90.0\n"
    "        if c[1] - 100 < z0:\n"
    "            back = 90.0\n"
    "        try:\n"
    "            wicg.SetCamera(pid, si.Position(c[0], y0 + 60.0, c[1] + back), si.Position(c[0], y0, c[1]))\n"
    "        except:\n"
    "            pass\n"
    "    who = {1: ('F1_Marine', 'US_AA_Infantry', 'US_Machine_Gunner', 'US_AntiTank', 'US_Medic', 'F1_Marine'),\n"
    "           2: ('NATO_Marine', 'NATO_AA_Infantry', 'NATO_Machine_Gunner', 'NATO_AntiTank', 'NATO_Medic', 'NATO_Marine'),\n"
    "           3: ('USSR_Marine', 'USSR_AA_Infantry', 'USSR_Machine_Gunner', 'USSR_AntiTank', 'USSR_Medic', 'USSR_Marine')}[team]\n"
    "    done = 0\n"
    "    for ring in range(2, 10):\n"
    "        for i in range(6 * ring):\n"
    "            a = 2.0 * math.pi * i / (6 * ring)\n"
    "            x = c[0] + math.cos(a) * ring * 13.0\n"
    "            z = c[1] + math.sin(a) * ring * 13.0\n"
    "            if not (x0 + 10 < x < x1 - 10 and z0 + 10 < z < z1 - 10):\n"
    "                continue\n"
    "            y = float(base.GetY(x, z))\n"
    "            if abs(y - y0) > 1.5 * ring:\n"
    "                continue\n"
    "            near = 0\n"
    "            for b in busy:\n"
    "                if abs(b[0] - x) < 9 and abs(b[1] - z) < 9:\n"
    "                    near = 1\n"
    "                    break\n"
    "            if near:\n"
    "                continue\n"
    "            what = kit[done % len(kit)]\n"
    "            u = -1\n"
    "            if what == '*':\n"
    "                squad = wicg.GetAndIncNextFreeSquadId()\n"
    "                for k in range(6):\n"
    "                    mx = x + (k % 3) * 2.0 - 2.0\n"
    "                    mz = z + (k // 3) * 2.0 - 1.0\n"
    "                    v = wicg.CreateUnit(base.StringToInt(who[k]), si.Position(mx, float(base.GetY(mx, mz)), mz), 0.0, pid, team, squad, 0)\n"
    "                    if v is not None and v >= 0:\n"
    "                        u = v\n"
    "            else:\n"
    "                u = wicg.CreateUnit(base.StringToInt(what), si.Position(x, y, z), 0.0, pid, team)\n"
    "            if u is None or u < 0:\n"
    "                continue\n"
    "            busy.append((x, z))\n"
    "            done += 1\n"
    "            if done >= n:\n"
    "                return done\n"
    "    if done:\n"
    "        return done\n"
    "    return -1\n";

static int GiveTanks(int slot, int n, int look)
{
    static char src[sizeof(k_tanks) + 300];
    char err[256];
    float ar[4] = { 0.0f, 0.0f, 1536.0f, 1536.0f };
    int team = RDI(RD(G_PLAYERINFO) + slot * PI_SIZE + PI_TEAM), r, k;
    DWORD role = RD(RD(G_PLAYERINFO) + slot * PI_SIZE + PI_ROLE);
    for (k = NEL(k_kit) - 1; k > 0 && (!s_rules.own || k_kit[k].role != role); k--)
        ;
    if (team < 1 || team > 3) {
        Log("Coop: slot %d has no side (%d), no units", slot, team);
        return -2;
    }
    Map_Area(s_map, ar);
    _snprintf(src, sizeof(src) - 1, "%s_wfcoop_r = _wfcoop(%d, %d, %d, %d, %d, %d, %d, [%s], %d)\n", k_tanks, slot + 1, team, n, (int)ar[0],
              (int)ar[1], (int)ar[2], (int)ar[3], k_kit[k].kit[team - 1], look != 0);
    err[0] = 0;
    Count_Pause(1);
    r = Py_Exec(src, "units for the partner", err, sizeof(err));
    Count_Pause(0);
    if (!r) {
        Log("Coop: units for slot %d failed: %.200s", slot, err);
        return -2;
    }
    r = Py_EvalInt("_wfcoop_r", -2);
    if (r > 0)
        Log("Coop: slot %d got %d units (%s)", slot, r, k_kit[k].what);
    return r;
}

static void MateLeft(int i)
{
    if (s_mate[i].name[0])
        Cheat_Msg(8000, TR(L"%s has left the co-op mission", L"%s hat die Koop-Mission verlassen"), s_mate[i].name);
    else
        Cheat_Msg(8000, TR(L"Your partner has left the co-op mission", L"Dein Mitspieler hat die Koop-Mission verlassen"));
    memset(&s_mate[i], 0, sizeof(s_mate[i]));
}

static int Cutscene(DWORD p)
{
    DWORD sc = RD(0x00E30B90);
    return RDB(p + 0x12A25) != 0 || (PtrOk(sc) && RD(sc) == 0x00D48BFC && RDB(sc + 8) != 0);
}

/* Who is connecting, there or gone? Also while the server is paused */
static void See(DWORD game, DWORD now)
{
    int i;
    for (i = 1; i < 16; i++) {
        Mate *m = &s_mate[i];
        DWORD gp = RD(game + GAME_CONN0 + i * 4), ip = PtrOk(gp) ? RD(gp + GP_PLAYER) : 0;
        if (!PtrOk(ip) || RD(ip) != VT_EXR_PLAYER || RDB(gp + GP_LEAVING)) {
            if (m->gp) {
                Log("Coop: partner in slot %d has left", i);
                MateLeft(i);
                LogSlots(game, "after he left");
            }
            continue;
        }
        if (m->gp != gp || m->ip != ip || (m->readyAt && !RDB(gp + GP_LOADED))) {
            if (m->gp)
                Log("Coop: another player in slot %d", i);
            memset(m, 0, sizeof(*m));
            m->gp = gp;
            m->ip = ip;
            m->since = now;
            Same_NewMate(i);
            Count_Mate(i);
            Log("Coop: partner connects, slot %d", i);
        }
        if (!m->readyAt) {
            if (!RDB(gp + GP_LOADED) || !RDB(gp + GP_ROLE))
                continue;
            m->readyAt = now | 1;
            Count_Ready(i);
            NameOf(RD(G_PLAYERINFO), i, m->name, NEL(m->name));
            Log("Coop: the partner is in the mission, slot %d, %.0f s after connecting", i, (now - m->since) / 1000.0);
            LogSlots(game, "after he joined");
            Cheat_Msg(8000, TR(L"%s is in the co-op mission", L"%s ist in der Koop-Mission"),
                      m->name[0] ? m->name : TR(L"Your partner", L"Dein Mitspieler"));
        }
    }
}

/* the partner's WicFix learns the rules and that it goes on */
static void Welcome(int slot, Mate *m, int late)
{
    DWORD ip = RD(m->gp + GP_PLAYER);
    char cmd[32];
    m->told = 1;
    m->late = late;
    if (!s_lobby)
        return;
    _snprintf(cmd, sizeof(cmd), "wf!rules %d", (s_rules.anywhere ? CR_ANYWHERE : 0) | (s_rules.own ? 0 : CR_SAME));
    Story_Command(ip, cmd);
    if (s_own)
        Wm_MateBegin(ip);
    Story_Command(ip, "wf!start");
    if (late)
        Story_Replay(ip);
    if (RDB(RD(G_GAME) + G_PAUSED))
        ((PlInt_t)RD(RD(ip) + EXR_PAUSE))(ip, 0, 1);
    Log("Coop: slot %d knows the rules (drop anywhere %d, %s)%s", slot, s_rules.anywhere, s_rules.own ? "own branch" : "like the host", late ? " and the objectives so far" : "");
}

/* the partners who get the story, as IPlayer* */
int Coop_MatePlayers(DWORD *ip, int max)
{
    int i, n = 0;
    for (i = 1; s_session && s_lobby && i < 16 && n < max; i++) {
        DWORD gp = s_mate[i].gp;
        if (!gp || !s_mate[i].told || RD(RD(G_GAME) + GAME_CONN0 + i * 4) != gp || RDB(gp + GP_LEAVING))
            continue;
        ip[n] = RD(gp + GP_PLAYER);
        if (PtrOk(ip[n]) && RD(ip[n]) == VT_EXR_PLAYER)
            n++;
    }
    return n;
}

/* common start */
typedef char (__fastcall *IgPause_t)(DWORD self, DWORD edx, DWORD player, int on);
static void Pause(DWORD game, int on)
{
    ((IgPause_t)RD(RD(game + 8) + IG_PAUSE))(game + 8, 0, RD(G_PLAYER), on);
}

static int EscOpen(void)
{
    DWORD h = RD(RD(G_PLAYER) + 0x11034);
    return PtrOk(h) && RDB(h + 0x26);
}

static void WhilePaused(DWORD game)
{
    static DWORD s_last;
    DWORD now = GetTickCount();
    int i;
    if (now - s_last < 250)
        return;
    s_last = now;
    See(game, now);
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp && s_mate[i].readyAt && !s_mate[i].told && (LONG)(now - s_mate[i].readyAt) >= 3000)
            Welcome(i, &s_mate[i], 1);
}

static void TellReady(const char *cmd)
{
    int i;
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp && s_mate[i].readyAt && PtrOk(RD(s_mate[i].gp + GP_PLAYER)))
            Story_Now(RD(s_mate[i].gp + GP_PLAYER), cmd);
}

/* Everybody is there: the briefing opens at both */
static int Briefing(DWORD game, DWORD now, DWORD ready)
{
    char c[32];
    int his, i;
    if (!s_brief) {
        s_brief = 2;
        if (!s_rules.brief || !s_lobby || s_alone)
            return 0;
        if (s_heldPause && RDB(game + G_PAUSED))
            Pause(game, 0);
        s_heldPause = 0;
        if (!Brief_Open())
            return 0;
        s_briefNo = 1 + now % 60000;
        s_briefTold = now;
        s_briefMine = 0;
        s_brief = 1;
    }
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp && s_mate[i].readyAt && s_mate[i].brief != s_briefNo && PtrOk(RD(s_mate[i].gp + GP_PLAYER))) {
            s_mate[i].brief = s_briefNo;
            sprintf(c, "wf!brief %lu", s_briefNo);
            Story_Now(RD(s_mate[i].gp + GP_PLAYER), c);
        }
    if (!Brief_Showing() && !s_briefMine)
        s_briefMine = now | 1;
    his = !ready ? 1 : Lobby_MateBriefed(s_briefNo);
    if (his < 0)
        his = s_briefMine && (LONG)(now - s_briefMine) > 10000;
    Brief_HisDone(his);
    if (now - s_briefTold >= 1000) {
        s_briefTold = now;
        TellReady(s_briefMine ? "wf!wait 1" : "wf!wait 0");
    }
    if (!s_alone && (!s_briefMine || !his))
        return 1;
    Brief_Close();
    s_brief = 2;
    Log("Coop: briefing over for both");
    return 0;
}

int Coop_Cover(void)
{
    return s_session && s_lobby && s_hold && s_rules.brief && s_brief < 2 && !s_alone && s_state == CS_RUNNING && Brief_Clear();
}

/* Every server update of the co-op mission */
static void __cdecl Gate(DWORD game)
{
    DWORD now = GetTickCount(), ready = 0;
    int i;
    s_gateHold = 0;
    if (!s_hold) {
        __try {
            if (s_have && RDB(game + G_PAUSED))
                WhilePaused(game);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            static int s_err;
            if (s_err++ < 5)
                Log("Coop: exception %08X during the pause", GetExceptionCode());
        }
        return;
    }
    __try {
        See(game, now);
        if (s_own && !Map_BootDone()) {
            s_gateHold = 1;
            return;
        }
        for (i = 1; i < 16; i++)
            if (s_mate[i].gp && s_mate[i].readyAt)
                ready = s_mate[i].readyAt;
        if ((s_brief == 1 || (s_brief == 0 && ready && (LONG)(now - ready) >= HOLD_AFTER)) && Briefing(game, now, ready)) {
            s_gateHold = 1;
            return;
        }
        if (!s_alone && (!ready || (LONG)(now - ready) < HOLD_AFTER)) {
            s_gateHold = 1;
            if (!RDB(game + G_PAUSED)) {
                Pause(game, 1);
                if (!s_heldPause)
                    Log("Coop: mission loaded in %.0f s, waiting for the partner (server paused: %d)", (now - s_since) / 1000.0,
                        RDB(game + G_PAUSED));
                s_heldPause = 1;
            }
            return;
        }
        Log("Coop: the mission starts %s, %.0f s after loading began", s_alone ? "without a partner" : "for both",
            (now - s_since) / 1000.0);
        s_hold = 0;
        s_begunAt = now | 1;
        for (i = 1; i < 16; i++)
            if (s_mate[i].gp && s_mate[i].readyAt)
                Welcome(i, &s_mate[i], 0);
        if (s_heldPause && RDB(game + G_PAUSED) && !EscOpen())
            Pause(game, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X while waiting for the partner, the mission starts", GetExceptionCode());
        s_hold = 0;
        s_gateHold = 0;
    }
}

void Coop_Tick(DWORD game, DWORD p)
{
    static DWORD s_last;
    DWORD now = GetTickCount(), gp, ip;
    int i, r, tanks, points, who = 0;
    if (s_session && s_have) {
        Story_Speed();
        Film_Tick();
    }
    if (!s_session || !s_have || now - s_last < 250)
        return;
    s_last = now;
    if (!s_told) {
        const char *fix = s_own ? NULL : Count_Script(Map_Get(s_map)->folder);
        char err[300];
        s_told = 1;
        LogSlots(game, "at the start of the mission");
        err[0] = 0;
        if (fix)
            Log("Coop: script of this mission made ready for two players: %s", Py_Exec(fix, "mission for two", err, sizeof(err)) ? "yes" : err);
        if (s_free < 1)
            Cheat_Msg(12000, TR(L"Co-op: this mission has no free slot for a partner",
                                L"Koop: In dieser Mission ist kein Platz für einen Mitspieler frei"));
        else if (!Coop_Mates())
            Cheat_Msg(12000, TR(L"Co-op mission: your partner can join now", L"Koop-Mission: Dein Mitspieler kann jetzt beitreten"));
        Dz_Coop(s_rules.anywhere);
    }
    tanks = InterlockedExchange(&s_wantTanks, 0);
    points = InterlockedExchange(&s_wantPoints, 0);
    See(game, now);
    for (i = 1; i < 16; i++) {
        Mate *m = &s_mate[i];
        gp = m->gp;
        if (!gp)
            Cheat_MateFree(i, -1);
        if (!gp || !m->readyAt || (LONG)(now - m->readyAt) < 3000)
            continue;
        ip = RD(gp + GP_PLAYER);
        if (!m->told)
            Welcome(i, m, 1);
        if (!m->setUp)
            SetUpMate(i, m, ip);
        else {
            if (s_rules.orders)
                Orders(i, m, ip);
            if (points) {
                GivePoints(ip, points);
                Log("Coop: slot %d got %d points, now %d", i, points, RDI(ip + IP_AP));
            }
        }
        if (!who && m->told) {
            who = 1;
            CoCheat_Tick(game, p, gp, ip);
        }
        LikeHost(i, m, ip, p);
        if (Cutscene(p)) {
            if (tanks)
                InterlockedExchange(&s_wantTanks, tanks);
            continue;
        }
        if (tanks || (s_rules.tanks > 0 && !m->tanks && m->tries < 200 && (!m->tries || now - m->lastTry >= 3000))) {
            m->lastTry = now;
            m->tries++;
            r = GiveTanks(i, tanks ? tanks : s_rules.tanks, m->late && !m->tanks);
            if (r > 0) {
                m->tanks = 1;
                Cheat_Msg(8000, TR(L"%s got %d units near yours", L"%s hat %d Einheiten bei deinen bekommen"),
                          m->name[0] ? m->name : TR(L"Your partner", L"Dein Mitspieler"), r);
            } else if (tanks)
                Cheat_Msg(6000, r == 0 ? TR(L"You need ground units of your own first", L"Du brauchst zuerst eigene Einheiten am Boden")
                                       : TR(L"No units possible here (details in wicfix.log)",
                                            L"Hier sind keine Einheiten möglich (Details in wicfix.log)"));
            if (r == -2)
                m->tries += 50;
        }
    }
    if (!who)
        CoCheat_Tick(game, p, 0, 0);
}

/* every frame */
int Coop_Running(void) { return s_session != 0; }
int Coop_Own(void) { return s_session && s_own; }

/* already while the mission waits for the start */
int Coop_MateOwner(void)
{
    int i;
    if (!s_session || !s_own)
        return -1;
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp && s_mate[i].readyAt)
            return i + 1;
    return 0;
}

int Coop_Mates(void)
{
    int i, n = 0;
    for (i = 1; s_session && i < 16; i++)
        n += s_mate[i].gp != 0;
    return n;
}

static int GameThere(void)
{
    __try {
        DWORD g = RD(G_GAME);
        return PtrOk(g) && RD(g) == VT_EXG_GAME;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void Coop_Frame(int mainMenu)
{
    static int s_locked;
    LONG st = s_state;
    Lobby_Frame(mainMenu);
    Mate_Frame(mainMenu);
    Brief_Frame(Mate_Running());
    End_Frame(mainMenu);
    if (st == CS_LOADING) {
        if (GameThere())
            InterlockedCompareExchange(&s_state, CS_RUNNING, CS_LOADING);
        else if (mainMenu && GetTickCount() - s_since > 90000) {
            Log("Coop: the mission did not start");
            s_session = s_sides = 0;
            s_hold = 0;
            InterlockedExchange(&s_state, CS_NONE);
        }
    } else if (st == CS_RUNNING && !GameThere()) {
        CoCheat_Off();
        Log("Coop: mission over after %.0f s", (GetTickCount() - s_since) / 1000.0);
        if (s_lobby)
            Story_End();
        s_session = s_sides = 0;
        s_hold = 0;
        Dz_Coop(0);
        Count_Off();
        memset(s_mate, 0, sizeof(s_mate));
        InterlockedExchange(&s_state, CS_NONE);
    }
    if (s_locked != s_session) {
        s_locked = s_session;
        Map_CoopLock(s_locked);
    }
}

/* for the lobby and the page (colobby.c) */
void Coop_Info(CoopInfo *ci)
{
    int i;
    memset(ci, 0, sizeof(*ci));
    ci->have = s_have;
    ci->on = s_on;
    ci->same = s_same;
    ci->map = -1;
    if (!s_session)
        return;
    ci->running = s_state == CS_RUNNING;
    ci->loading = s_state == CS_LOADING;
    ci->lobby = s_lobby;
    ci->hold = s_hold != 0;
    ci->waiting = s_hold && s_gateHold;
    ci->map = s_map;
    ci->free = s_free;
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp) {
            ci->mates++;
            ci->ready |= s_mate[i].readyAt != 0;
            ci->setUp |= s_mate[i].setUp != 0;
            lstrcpynW(ci->name, s_mate[i].name, NEL(ci->name));
        }
}

void Coop_SetHost(int on)
{
    s_on = on != 0;
    WritePrivateProfileStringA("Coop", "CampaignHost", s_on ? "1" : "0", g_ini);
    Log("Coop: campaign for two without lobby %s in the menu", s_on ? "switched on" : "switched off");
}

void Coop_Give(int tanks, int points)
{
    if (tanks && Coop_Mates())
        InterlockedExchange(&s_wantTanks, tanks);
    if (points && Coop_Mates())
        InterlockedExchange(&s_wantPoints, points);
}

void Coop_LobbySession(const CoopRules *r)
{
    s_rules = *r;
    if (!s_same)
        s_rules.own = 1;
    InterlockedExchange(&s_lobbyWant, 1);
}
void Coop_OwnSession(const CoopRules *r)
{
    Coop_LobbySession(r);
    s_rules.anywhere = 1;
    s_rules.tanks = 0;
    s_rules.brief = 0;
    InterlockedExchange(&s_lobbyWant, 2);
}
void Coop_LobbyCancel(void) { InterlockedExchange(&s_lobbyWant, 0); }
void Coop_StartAlone(void) { s_alone = 1; }

/* the line at the top of the host's screen, NULL = none */
const wchar_t *Coop_Line(void)
{
    static wchar_t t[160];
    const Mate *m = NULL;
    int i;
    if (!s_session || !s_hold)
        return NULL;
    for (i = 1; i < 16; i++)
        if (s_mate[i].gp)
            m = &s_mate[i];
    if (s_brief == 1)
        return Brief_Line(1);
    if (Brief_Showing())
        return NULL;
    _snwprintf(t, NEL(t) - 1, L"%s", !m ? TR(L"Waiting for your partner. To start alone: menu, Co-op, Start without a partner",
                                             L"Warte auf deinen Mitspieler. Allein starten: Menü, Koop, Ohne Mitspieler starten")
                                     : m->readyAt ? TR(L"Your partner is there, the mission starts", L"Dein Mitspieler ist da, die Mission beginnt")
                                     : TR(L"Your partner is loading the mission", L"Dein Mitspieler lädt die Mission"));
    t[NEL(t) - 1] = 0;
    return t;
}

int Coop_Install(int tickOk)
{
    void *const fn[H_COUNT] = { (void *)Stub_InitMission, (void *)Stub_Sides, (void *)Stub_ReadPlayers, (void *)Stub_KeepAi,
                                (void *)Stub_SpFlag, (void *)Stub_Script, (void *)Stub_Player, (void *)Stub_Role, (void *)Stub_Team, (void *)Stub_Name,
                                (void *)Stub_Gate, (void *)Stub_Types };
    int i, bad = 0;
    s_on = GetPrivateProfileIntA("Coop", "CampaignHost", 0, g_ini) != 0;
    Dz_CoopInstall();
    if (!tickOk) {
        Log("  [skipped] Coop: needs the server tick of the cheat part");
        bad = 1;
    }
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            bad = 1;
        }
    for (i = 0; i < H_COUNT; i++)
        if (!fn[i] || memcmp((const void *)k_hook[i].va, k_hook[i].b, k_hook[i].n) != 0) {
            Log("  [skipped] %s: bytes at %08lX do not match", k_hook[i].what, k_hook[i].va);
            bad = 1;
        }
    for (i = 0; !bad && i < H_COUNT; i++)
        if (!(k_hook[i].call ? PatchCall(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)
                             : Cheat_JmpPatch(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)))
            bad = 1;
    s_have = !bad;
    if (bad)
        s_on = 0;
    if (s_have && !Story_Install()) {        /* the mission runs */
        Log("  Coop: the story cannot be shown to the partner, no lobby");
        s_noStory = 1;
    }
    Log("  Coop: campaign for two is %s", !s_have ? "not available" : s_on ? "ready, also without lobby ([Coop] CampaignHost=1)" : "ready");
    s_same = s_have && !s_noStory && Same_Install();
    if (s_have)
        Count_Install();
    if (s_have && !s_noStory) {
        End_Install();
        Film_Install();
        Brief_Install();
        Movie_Install();
    }
    Lobby_Install(s_have && !s_noStory);
    return s_have;
}
