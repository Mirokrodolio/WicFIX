/* co-op: the partner counts as the player for the mission script */
#define _CRT_SECURE_NO_WARNINGS
#include <string.h>
#include "cheatmod.h"
#include "coop.h"

#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define G_GAME        0x00E30D70
#define G_UNITS       0x00E30D74
#define GAME_CONN0    0x1007C
#define GP_PLAYER     0x1C
#define GP_LEAVING    0x112
#define GP_DIR        0x1BC
#define GP_HASDIR     0x1DC
#define U_SQUAD       0x110
#define FN_RESUPPLY   0x00755F80
#define MT_RESUPPLY   0x00DFCE74
#define MT_DIRECTION  0x00DFD2A4
#define PY_TRUE       0x00DC1CAC

static BYTE s_count[256];
static BYTE s_seen[16];
static int s_have, s_errs, s_real;
#define MAGIC         7701

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }

/* owner for GetUnitMember / GetUnitData; eax = IPlayer; the original adds 1 */
static DWORD r_member = 0x0072F776, r_data = 0x0072FB91;
static __declspec(naked) void Stub_Member(void)
{
    __asm {
        movzx eax, byte ptr [eax + 0x0C]
        cmp byte ptr s_count[eax], 0
        je go
        xor eax, eax
    go:
        add eax, 1
        jmp dword ptr [r_member]
    }
}

static __declspec(naked) void Stub_Data(void)
{
    __asm {
        movzx eax, byte ptr [eax + 0x0C]
        cmp byte ptr s_count[eax], 0
        je go
        xor eax, eax
    go:
        add eax, 1
        jmp dword ptr [r_data]
    }
}

/* "unit not owned by a human player": cmp byte [eax+0Ch],0 / je fine; eax = IPlayer */
static DWORD r_health = 0x00732EEF, r_healthNo = 0x00732ED7, r_teleport = 0x0072E5E5, r_teleportNo = 0x0072E5CD;
static DWORD r_level = 0x007318AF, r_levelNo = 0x00731897;
#define HUMAN(name, yes, no) \
static __declspec(naked) void name(void) \
{ \
    __asm { \
        __asm cmp byte ptr [eax + 0x0C], 0 \
        __asm je fine \
        __asm push ecx \
        __asm movzx ecx, byte ptr [eax + 0x0C] \
        __asm cmp byte ptr s_count[ecx], 0 \
        __asm pop ecx \
        __asm jne fine \
        __asm jmp dword ptr [no] \
    __asm fine: \
        __asm jmp dword ptr [yes] \
    } \
}
HUMAN(Stub_Health, r_health, r_healthNo)
HUMAN(Stub_Teleport, r_teleport, r_teleportNo)
HUMAN(Stub_Level, r_level, r_levelNo)

/* a group told to leave the player's units alone */
static DWORD r_ignore = 0x0070396A;
static __declspec(naked) void Stub_Ignore(void)
{
    __asm {
        movzx ecx, byte ptr [eax + 0x0C]
        cmp byte ptr s_count[ecx], 0
        je go
        xor ecx, ecx
    go:
        cmp ecx, dword ptr [ebp + 0xD8]
        jmp dword ptr [r_ignore]
    }
}

/* OnTAExecuted(player, aid): ecx = IPlayer; the original adds 1 to edx */
static DWORD r_aid = 0x00716CB0;
static __declspec(naked) void Stub_Aid(void)
{
    __asm {
        movzx edx, byte ptr [ecx + 0x0C]
        cmp byte ptr s_count[edx], 0
        je go
        xor edx, edx
    go:
        mov esi, dword ptr [esp + 0x2C]
        jmp dword ptr [r_aid]
    }
}

/* functions without a unit: once more for every partner */
typedef DWORD (__cdecl *Native_t)(DWORD self, DWORD args);
typedef void (__stdcall *Resupply_t)(DWORD game, DWORD ip, int squad, int one);
static const Native_t k_resupply = (Native_t)0x00734170, k_direction = (Native_t)0x00728CF0;

static DWORD PartnerAt(DWORD game, int slot)
{
    DWORD gp = s_seen[slot] ? RD(game + GAME_CONN0 + slot * 4) : 0;
    return PtrOk(gp) && !RDB(gp + GP_LEAVING) && PtrOk(RD(gp + GP_PLAYER)) ? gp : 0;
}

static void Oops(const char *what, DWORD code)
{
    if (s_errs++ < 10)
        Log("Coop: exception %08X, %s for the partner", code, what);
}

static DWORD __cdecl Hook_Resupply(DWORD self, DWORD args)
{
    DWORD r = k_resupply(self, args), game, gp, ip, u;
    int slot, i, k, n, squad, had[80];
    __try {
        for (slot = 1; r && slot < 16; slot++) {
            game = RD(G_GAME);
            if (!(gp = PartnerAt(game, slot)))
                continue;
            ip = RD(gp + GP_PLAYER);
            for (i = n = 0; i < 512; i++) {
                u = RD(RD(G_UNITS) + 0x74 + i * 4);
                if (!u || RD(u + 0xC8) != ip || (squad = RDI(u + U_SQUAD)) <= 0)
                    continue;
                for (k = 0; k < n && had[k] != squad; k++)
                    ;
                if (k < n || n == NEL(had))
                    continue;
                had[n++] = squad;
                ((Resupply_t)FN_RESUPPLY)(game, ip, squad, 1);
            }
            Log("Coop: %d squads of slot %d filled up like the host's", n, slot);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Oops("filling up squads", GetExceptionCode());
    }
    return r;
}

static void Direction(DWORD game, int slot)
{
    DWORD host = RD(game + GAME_CONN0), gp = PartnerAt(game, slot);
    int i;
    if (!gp || !PtrOk(host) || !RDB(host + GP_HASDIR))
        return;
    for (i = 0; i < 12; i += 4)
        *(volatile DWORD *)(gp + GP_DIR + i) = RD(host + GP_DIR + i);
    *(volatile BYTE *)(gp + GP_HASDIR) = 1;
}

static DWORD __cdecl Hook_Direction(DWORD self, DWORD args)  /* berlin1, usfarmland4 */
{
    DWORD r;
    int slot;
    __try {
        /* tuple: +8 size, +0xC items; int: +8 value */
        if (PtrOk(args) && RD(args + 8) == 2 && PtrOk(RD(args + 0xC)) && PtrOk(RD(args + 0x10)) && RD(RD(args + 0xC) + 8) == MAGIC) {
            Count_Pause(RD(RD(args + 0x10) + 8) != 0);
            ++*(int *)PY_TRUE;
            return PY_TRUE;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    r = k_direction(self, args);
    __try {
        for (slot = 1; r && slot < 16; slot++)
            Direction(RD(G_GAME), slot);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Oops("direction of the reinforcements", GetExceptionCode());
    }
    return r;
}

/* for coop.c */
/* A partner is there */
void Count_Mate(int slot)
{
    if (!s_have || slot < 1 || slot > 15)
        return;
    if (!s_seen[slot])
        Log("Coop: for the mission script slot %d counts as the player", slot);
    s_seen[slot] = s_count[slot] = 1;
}

void Count_Ready(int slot)
{
    __try {
        if (s_have)
            Direction(RD(G_GAME), slot);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Oops("direction of the reinforcements", GetExceptionCode());
    }
}

void Count_Off(void)
{
    memset(s_count, 0, sizeof(s_count));
    memset(s_seen, 0, sizeof(s_seen));
    s_real = 0;
}

void Count_Pause(int on)
{
    int i;
    s_real += on ? 1 : -1;
    if (s_real < 0)
        s_real = 0;
    for (i = 1; i < 16; i++)
        s_count[i] = s_real ? 0 : s_seen[i];
}

/* three missions need more than the owner usfarmland5 */
static const char k_fixHead[] =
    "import serverimports as _wfs, wicg as _wfg\n"
    "def _wf_real(on):\n"
    "    _wfg.SetSpawnerDirection(7701, on)\n"
    "class _wf_Loss(_wfs.UnitOwnerTest):\n"
    "    def Test(self, d):\n"
    "        _wf_real(1)\n"
    "        try:\n"
    "            return _wfs.UnitOwnerTest.Test(self, d)\n"
    "        finally:\n"
    "            _wf_real(0)\n"
    /* the function changes in place */
    "def _wf_wrap(m, name, src):\n"
    "    f = getattr(m, name)\n"
    "    m.__dict__['_wf_o_' + name] = type(f)(f.func_code, f.func_globals, name, f.func_defaults)\n"
    "    m.__dict__['_wf_real'] = _wf_real\n"
    "    m.__dict__['_wf_bring'] = _wf_bring\n"
    "    d = {}\n"
    "    exec src.replace('ORG', '_wf_o_' + name) in d\n"
    "    f.func_defaults = None\n"
    "    f.func_code = d['t'].func_code\n"
    "def _wf_host(m, name):\n"
    "    _wf_wrap(m, name, 'def t(*a):\\n    _wf_real(1)\\n    try:\\n        return ORG(*a)\\n    finally:\\n        _wf_real(0)\\n')\n"
    "def _wf_owned():\n"
    "    l = []\n"
    "    for i in range(512):\n"
    "        try:\n"
    "            if _wfg.GetUnitMember(i, 'owner') == 1:\n"
    "                l.append(i)\n"
    "        except Exception:\n"
    "            pass\n"
    "    return l\n"
    "def _wf_bring(area):\n"
    "    try:\n"
    "        both = _wf_owned()\n"
    "        _wf_real(1)\n"
    "        try:\n"
    "            host = _wf_owned()\n"
    "        finally:\n"
    "            _wf_real(0)\n"
    "        p, n = _wfs.GetPosition(area), 0\n"
    "        for i in both:\n"
    "            if i not in host:\n"
    "                _wfg.PlayerStopUnit(i)\n"
    "                _wfg.TeleportPlayerUnit(i, _wfs.Position(p.myX + (n % 5 - 2) * 12, p.myY, p.myZ + (n / 5) * 12))\n"
    "                n += 1\n"
    "    except Exception:\n"
    "        pass\n";
static const struct { const char *folder, *src; } k_fix[] = {
    { "usfarmland5", "import allunits as _wfa, xreactions as _wfx\n"
                     "_wfx.UnitOwnerTest = _wf_Loss\n"
                     "_wf_host(_wfa, 'RendezvousTransportMoveInPlace')\n"
                     "_wf_host(_wfa, 'GiveSecureDropZoneReinforcements')\n" },
    { "newyork1", "import server as _wfm\n"
                  "_wfm.UnitOwnerTest = _wf_Loss\n" },
    { "seattle3", "import allunits as _wfa\n"
                  "_wf_wrap(_wfa, 'PlayerTeleport', 'def t(*a):\\n    r = ORG(*a)\\n    _wf_bring(\"areaPlayerTeleport3\")\\n    return r\\n')\n" },
};

const char *Count_Script(const char *folder)
{
    static char s[sizeof(k_fixHead) + 600];
    int i;
    for (i = 0; i < NEL(k_fix); i++)
        if (strcmp(k_fix[i].folder, folder) == 0) {
            strcpy(s, k_fixHead);
            strcat(s, k_fix[i].src);
            return s;
        }
    return NULL;
}

static const struct { DWORD va; BYTE n, b[12]; void *fn; const char *what; } k_hook[] = {
    { 0x0072F76F, 7, { 0x0F,0xB6,0x40,0x0C,0x83,0xC0,0x01 }, (void *)Stub_Member, "Coop: owner for the script" },
    { 0x0072FB8A, 7, { 0x0F,0xB6,0x40,0x0C,0x83,0xC0,0x01 }, (void *)Stub_Data, "Coop: owner for the script, all data" },
    { 0x00732ED1, 6, { 0x80,0x78,0x0C,0x00,0x74,0x18 }, (void *)Stub_Health, "Coop: script sets the health of a player's unit" },
    { 0x0072E5C7, 6, { 0x80,0x78,0x0C,0x00,0x74,0x18 }, (void *)Stub_Teleport, "Coop: script moves a player's unit" },
    { 0x00731891, 6, { 0x80,0x78,0x0C,0x00,0x74,0x18 }, (void *)Stub_Level, "Coop: script sets the rank of a player's unit" },
    { 0x00703960, 10, { 0x0F,0xB6,0x48,0x0C,0x3B,0x8D,0xD8,0x00,0x00,0x00 }, (void *)Stub_Ignore, "Coop: units that leave the player alone" },
    { 0x00716CA8, 8, { 0x0F,0xB6,0x51,0x0C,0x8B,0x74,0x24,0x2C }, (void *)Stub_Aid, "Coop: tactical aid for the script" },
};
static const struct { DWORD va; BYTE n, b[12]; const char *what; } k_sig[] = {
    { 0x0072F776, 2, { 0x50,0xE8 }, "owner, go on" },
    { 0x0072FB91, 2, { 0x50,0xE8 }, "owner in the data, go on" },
    { 0x0070396A, 6, { 0x0F,0x84,0x0A,0x01,0x00,0x00 }, "units that leave the player alone, go on" },
    { 0x00716CB0, 5, { 0xA1,0x84,0x0D,0xE3,0x00 }, "tactical aid, go on" },
    { FN_RESUPPLY, 6, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8 }, "fill up a squad" },
};
static const struct { DWORD at, was; void *fn; const char *what; } k_table[] = {
    { MT_RESUPPLY, 0x00734170, (void *)Hook_Resupply, "Coop: squads filled up by the script" },
    { MT_DIRECTION, 0x00728CF0, (void *)Hook_Direction, "Coop: direction of the reinforcements" },
};

int Count_Install(void)
{
    int i, bad = 0;
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            bad = 1;
        }
    for (i = 0; i < NEL(k_hook); i++)
        if (memcmp((const void *)k_hook[i].va, k_hook[i].b, k_hook[i].n) != 0) {
            Log("  [skipped] %s: bytes at %08lX do not match", k_hook[i].what, k_hook[i].va);
            bad = 1;
        }
    for (i = 0; i < NEL(k_table); i++)
        if (RD(k_table[i].at) != k_table[i].was) {
            Log("  [skipped] %s: function table entry does not match", k_table[i].what);
            bad = 1;
        }
    for (i = 0; !bad && i < NEL(k_hook); i++)
        if (!Cheat_JmpPatch(k_hook[i].va, k_hook[i].fn, k_hook[i].b, k_hook[i].n, k_hook[i].what))
            bad = 1;
    for (i = 0; !bad && i < NEL(k_table); i++)
        if (!PatchCode(k_table[i].at, (const BYTE *)&k_table[i].was, 4, (const BYTE *)&k_table[i].fn, 4, k_table[i].what))
            bad = 1;
    s_have = !bad;
    if (bad)
        Log("  Coop: for the mission script only the host counts");
    return s_have;
}
