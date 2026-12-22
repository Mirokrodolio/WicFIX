/* co-op: messages, objectives, markers and cutscenes for the partner */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrin.h>
#include "cheatmod.h"
#include "mapstart.h"
#include "coop.h"

#define TR(en, de) (g_de ? (de) : (en))
#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define WRD(a, v) (*(volatile DWORD *)(DWORD)(a) = (DWORD)(v))
#define WRB(a, v) (*(volatile BYTE *)(DWORD)(a) = (BYTE)(v))

#define VT_EXP_PLAYER 0x00D4397C
#define VT_EXR_PLAYER 0x00D755F4
#define G_UIH         0x00E30B08    /* WICP_Root: +0x1C0 next screen */
#define P_ISMP        0x11418       /* EXP_Player: 1 = multiplayer client */
#define P_PAUSED      0x1140C
#define P_AUTOMOOD    0x12A40
#define FN_AUTOMOOD   0x0093CD50
#define G_MOODS       0x00E1E6A8
#define G_MAPINFO     0x00E30B10
#define IG_ISSP       4             /* EXCO_IGame: 1 = single player rules */
#define G_ZONES       0x00E1F54C
#define G_TEAMS2      0x00E30D80
#define P_HEARD       0x11404
#define EXR_LOADZONE  0x2E4
#define EXR_ADDZONE   0x2EC         /* (path, side) */
#define EXR_DELZONE   0x2F0
#define RET_JOIN      0x00B38805

static int PtrOk(DWORD a) { return a >= 0x10000 && a < 0xFFFF0000; }

/* partner state */
static volatile BYTE s_partner;
static volatile LONG s_expect;
static DWORD s_expectAt, s_seenAt;
static char s_folder[32];
static DWORD s_role;
static wchar_t s_name[24];
static int s_named, s_side, s_sideTries, s_roleDone, s_rules, s_started, s_errs, s_have;

/* the story functions */
#define F_STATE 1
#define F_ALL 2
enum { ST_MODEL, ST_MODELDEL, ST_MSG, ST_MSGHIDE, ST_MSGPURGE, ST_FLASH, ST_WIDGET, ST_COMMAND, ST_CAMERA, ST_SPLINE, ST_OBJECTIVE,
       ST_OBJUPDATE, ST_MARK, ST_UNMARK, ST_TIMER, ST_EVENT, ST_SOUND, ST_FADE, ST_CINE, ST_CORE,
       ST_ZONE, ST_DISBAND, ST_HOLD, ST_BLACK, ST_COUNT };
static const struct { WORD off; BYTE n, flags; signed char vec; WORD str, ptr; DWORD exp, exr; const char *what; } k_st[ST_COUNT] = {
    { 0x0B0, 11, 0, -1, 0x301, 0,    0x93F6A0, 0x762980, "create model" },
    { 0x0B4,  1, 0, -1, 0,     0,    0x936270, 0x762930, "delete model" },
    { 0x268,  5, 0, -1, 0,     0x08, 0x935C60, 0x75F2D0, "message" },
    { 0x26C,  1, 0, -1, 0,     0,    0x935C30, 0x75F270, "hide message" },
    { 0x270,  0, 0, -1, 0,     0,    0x935BF0, 0x75DAA0, "no messages" },
    { 0x288,  3, 0, -1, 0x01,  0,    0x404160, 0x75F140, "flash" },
    { 0x28C,  2, 0, -1, 0x01,  0,    0x930290, 0x75F0E0, "widget" },
    { 0x290,  2, 0, -1, 0x01,  0,    0x930270, 0x75E910, "script command" },
    { 0x378,  2, 0, -1, 0,     0x03, 0x92D9F0, 0x760290, "camera" },
    { 0x37C,  6, 0, -1, 0x01,  0x30, 0x935100, 0x7601A0, "camera flight" },
    { 0x380,  7, F_STATE, 4, 0,  0x10, 0x93C6F0, 0x760000, "objective" },
    { 0x384,  7, F_STATE, 5, 0,  0x20, 0x93C630, 0x75FE60, "objective update" },
    { 0x388,  3, F_STATE, 2, 0,  0x04, 0x935080, 0x75FD60, "marker" },
    { 0x38C,  3, F_STATE, -1, 0, 0,    0x935000, 0x75FCC0, "marker off" },
    { 0x390,  3, 0, -1, 0x02,  0,    0x934EC0, 0x75F050, "timer" },
    { 0x3CC,  2, 0, -1, 0,     0,    0x93BE60, 0x75E810, "event" },
    { 0x418,  3, 0, -1, 0x06,  0,    0x93BD40, 0x404160, "model sound" },
    { 0x3C4,  1, 0, -1, 0,     0,    0x92F0E0, 0x403D70, "fade" },
    { 0x3D8,  1, 0, -1, 0,     0,    0x92EF70, 0x403D70, "cinematic" },
    { 0x3C0,  2, F_STATE | F_ALL, -1, 0, 0, 0x935640, 0x75E890, "display part" },
    { 0x428,  0, 0, -1, 0,     0,    0x92C930, 0x41AEC0, "new drop zone" },
    { 0x41C,  1, 0, -1, 0,     0,    0x92CED0, 0x403D70, "disband allowed" },
    { 0x420,  1, 0, -1, 0,     0,    0x92CEB0, 0x403D70, "hold fire allowed" },
    { 0x424,  1, 0, -1, 0,     0,    0x92CE90, 0x403D70, "last screen black" },
};
static const char *const k_key[ST_COUNT - ST_ZONE] = { "zone", "disband", "hold", "black" };
static BYTE s_set[ST_COUNT - ST_ZONE];
#define G_TIME 0x00E17CFC                    /* MI_Time: +0x20 speed */
static DWORD s_speed;
static DWORD s_org[ST_COUNT];
static DWORD s_sent[ST_COUNT], s_got[ST_COUNT];

/* thiscall with n stack arguments, the callee cleans up */
static __declspec(naked) DWORD __cdecl CallThis(DWORD fn, DWORD self, const DWORD *a, int n)
{
    __asm {
        push ebp
        mov ebp, esp
        push esi
        mov esi, dword ptr [ebp + 16]
        mov edx, dword ptr [ebp + 20]
    more:
        dec edx
        js go
        push dword ptr [esi + edx * 4]
        jmp more
    go:
        mov ecx, dword ptr [ebp + 12]
        call dword ptr [ebp + 8]
        lea esp, [ebp - 4]
        pop esi
        pop ebp
        ret
    }
}

/* One message for the partner */
static int ToMate(DWORD ip, int st, const DWORD *a)
{
    DWORD b[11], w = 0, pk = 0;
    WORD used = 0;
    int i;
    for (i = 0; i < k_st[st].n; i++) {
        b[i] = a[i];
        if ((k_st[st].str & 1 << i) && !b[i])
            b[i] = (DWORD)"";
        if ((k_st[st].ptr & 1 << i) && !PtrOk(b[i])) {
            if (s_errs++ < 20)
                Log("Coop: '%s' without a position is not sent to the partner", k_st[st].what);
            return 0;
        }
    }
    __try {
        w = RD(ip + 0x30);
        if (PtrOk(w) && PtrOk(pk = RD(w + 8)))
            used = *(const WORD *)RD(pk + 0xC);
        CallThis(RD(RD(ip) + k_st[st].off), ip, b, k_st[st].n);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 20)
            Log("Coop: exception %08X while '%s' is sent to the partner", GetExceptionCode(), k_st[st].what);
    }
    __try {
        if (PtrOk(w) && PtrOk(RD(w + 8))) {
            WORD *now = (WORD *)RD(RD(w + 8) + 0xC);
            if (RD(w + 8) == pk)
                *now = used;
            else if (!PtrOk(pk))
                *now &= 0xC000;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Coop: exception %08X while a half message is taken back", GetExceptionCode());
    }
    return 0;
}

/* what a partner needs who comes later (or once more) */
typedef struct Rec { BYTE st; DWORD a[7]; float v[3]; } Rec;
#define NREC 160
static Rec s_rec[NREC];
static int s_nrec;

static const char *const k_state[] = { "HideAllDropZones", "ShowPlayerDropZone", "SetMoodFrame" };
#define PYT_TUPLE 0x00DBBEE8
static int IsMood(DWORD name) { return name == (DWORD)k_state[2]; }

static int StateCommand(const DWORD *a, DWORD *keep)
{
    int i;
    for (i = 0; i < NEL(k_state); i++)
        if (PtrOk(a[0]) && strcmp((const char *)a[0], k_state[i]) == 0) {
            keep[0] = (DWORD)k_state[i];
            keep[1] = 0;
            if (IsMood(keep[0])) {
                if (!PtrOk(a[1]) || RD(a[1] + 4) != PYT_TUPLE)
                    return 0;
                keep[1] = a[1];
                ++*(int *)a[1];              /* Python object */
            }
            return 1;
        }
    return 0;
}

static void Record(int st, const DWORD *a)
{
    Rec r;
    int i;
    if (Coop_Own() && (st == ST_UNMARK || st == ST_OBJUPDATE))
        for (i = 0; i < s_nrec; i++)
            if (s_rec[i].a[0] == a[0] && (st == ST_UNMARK ? s_rec[i].st == ST_MARK && s_rec[i].a[1] == a[1] : s_rec[i].st == st)) {
                memmove(s_rec + i, s_rec + i + 1, (s_nrec - 1 - i) * sizeof(s_rec[0]));
                s_nrec--;
                if (st == ST_UNMARK)
                    return;
                break;
            }
    memset(&r, 0, sizeof(r));
    r.st = (BYTE)st;
    memcpy(r.a, a, k_st[st].n * 4);
    if (k_st[st].vec >= 0 && PtrOk(a[k_st[st].vec]))
        memcpy(r.v, (const void *)a[k_st[st].vec], sizeof(r.v));
    if (st == ST_OBJECTIVE || st == ST_CORE || st == ST_COMMAND)
        for (i = 0; i < s_nrec; i++)
            if (s_rec[i].st == st && (st == ST_COMMAND ? IsMood(s_rec[i].a[0]) == IsMood(a[0]) : s_rec[i].a[0] == a[0])) {
                s_rec[i] = r;
                return;
            }
    if (s_nrec == NREC) {
        for (i = 0; i < NREC - 1 && (s_rec[i].st == ST_CORE || s_rec[i].st == ST_COMMAND); i++)
            ;
        memmove(s_rec + i, s_rec + i + 1, (NREC - 1 - i) * sizeof(s_rec[0]));
        s_nrec--;
    }
    s_rec[s_nrec++] = r;
}

static int Zones(DWORD ip)
{
    int side, i, n = 0, cnt;
    __try {
        DWORD m = RD(G_ZONES), list, z, a[2];
        for (side = 0; PtrOk(m) && side < 2; side++) {
            cnt = RDI(m + 0x24 + side * 0x10);
            list = RD(m + 0x30 + side * 0x10);
            for (i = 0; PtrOk(list) && i < cnt && i < 32; i++) {
                z = RD(list + i * 4);
                if (!PtrOk(z) || !PtrOk(RD(z + 0x20)) || !*(const char *)RD(z + 0x20))
                    continue;
                a[0] = RD(z + 0x20);
                a[1] = RD(RD(G_TEAMS2) + side * 4);
                CallThis(RD(RD(ip) + EXR_LOADZONE), ip, a, 1);
                CallThis(RD(RD(ip) + EXR_DELZONE), ip, a, 2);
                CallThis(RD(RD(ip) + EXR_ADDZONE), ip, a, 2);
                n++;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 20)
            Log("Coop: exception %08X while the drop zones are sent to the partner", GetExceptionCode());
    }
    return n;
}

void Story_Replay(DWORD ip)
{
    int i, n = 0, zones = Zones(ip);
    for (i = 0; i < s_nrec; i++) {
        Rec r = s_rec[i];
        if (k_st[r.st].vec >= 0)
            r.a[k_st[r.st].vec] = (DWORD)r.v;
        n += ToMate(ip, r.st, r.a);
    }
    for (i = ST_DISBAND; i < ST_COUNT; i++)
        if (s_set[i - ST_ZONE]) {
            char c[40];
            sprintf(c, "wf!set %s %d", k_key[i - ST_ZONE], s_set[i - ST_ZONE] - 1);
            Story_Command(ip, c);
        }
    Log("Coop: %d of %d messages about objectives and display and %d drop zones sent again to a later partner", n, s_nrec, zones);
}

/* a command for the partner's WicFix */
static void SendNow(DWORD ip);
void Story_Command(DWORD ip, const char *cmd)
{
    DWORD a[2];
    a[0] = (DWORD)cmd;
    a[1] = 0;
    ToMate(ip, ST_COMMAND, a);
}

void Story_Now(DWORD ip, const char *cmd)
{
    Story_Command(ip, cmd);
    __try {
        SendNow(ip);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 20)
            Log("Coop: exception %08X while a message is sent at once", GetExceptionCode());
    }
}

void Story_Part(DWORD ip, int part, int state)
{
    DWORD a[2];
    a[0] = part;
    a[1] = state;
    ToMate(ip, ST_CORE, a);
}

void Story_Begin(void)
{
    s_nrec = 0;
    s_speed = 0;
    memset(s_set, 0, sizeof(s_set));
    memset(s_sent, 0, sizeof(s_sent));
}

/* host, every server tick */
void Story_Speed(void)
{
    DWORD mate[15], v;
    char c[40];
    float f;
    int i, n;
    __try {
        if (!PtrOk(RD(G_TIME)))
            return;
        v = RD(RD(G_TIME) + 0x20);
        memcpy(&f, &v, 4);
        if (v == s_speed || !(f >= 0.1f && f <= 1.0f) || (!s_speed && f == 1.0f))
            return;
        s_speed = v;
        sprintf(c, "wf!speed %lu", v);
        for (n = Coop_MatePlayers(mate, NEL(mate)), i = 0; i < n; i++)
            Story_Command(mate[i], c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void Speed(DWORD v)                   /* partner */
{
    float f;
    memcpy(&f, &v, 4);
    if (!(f >= 0.1f && f <= 1.0f) || !PtrOk(RD(G_TIME)))
        return;
    WRD(RD(G_TIME) + 0x20, v);
    s_speed = f != 1.0f;
}

static void Tell(const DWORD *n, const char *who)
{
    char b[400];
    int i, k = 0;
    b[0] = 0;
    for (i = 0; i < ST_COUNT; i++)
        if (n[i])
            k += _snprintf(b + k, sizeof(b) - 1 - k, "%s%s %lu", k ? ", " : "", k_st[i].what, n[i]);
    b[sizeof(b) - 1] = 0;
    Log("Coop: story messages %s: %s", who, b[0] ? b : "none");
}

void Story_End(void)
{
    Tell(s_sent, "sent to the partner");
}

/* the call comes from the mission script */
static int FromScript(DWORD ret)
{
    return (ret >= 0x0073FD90 && ret < 0x0073FDDC) || (ret >= 0x00728000 && ret < 0x00735000) || (ret >= 0x00BBE000 && ret < 0x00BBF000);
}

#define FN_SEND 0x0076C980
static int IsFilm(const DWORD *a)
{
    return PtrOk(a[0]) && (strcmp((const char *)a[0], "LoadMMovie") == 0 || strcmp((const char *)a[0], "LoadCinematicCamera") == 0);
}

static void SendNow(DWORD ip)
{
    DWORD c = RD(ip + 0x30), t0, t1;
    BYTE due, count;
    if (!PtrOk(c) || RD(c + 0x48) != ip || !PtrOk(RD(c + 8)))
        return;
    t0 = RD(c + 0x68);
    t1 = RD(c + 0x6C);
    due = RDB(c + 0x70);
    count = RDB(c + 0x8C);
    ((char(__fastcall *)(DWORD, DWORD))FN_SEND)(c, 0);
    WRD(c + 0x68, t0);
    WRD(c + 0x6C, t1);
    WRB(c + 0x70, due);
    WRB(c + 0x8C, count);
}

static void Repeat(int st, const DWORD *a)
{
    DWORD mate[15];
    char cmd[200];
    DWORD keep[2];
    int i, n;
    __try {
        cmd[0] = 0;
        if (st == ST_FADE || st == ST_CINE)
            _snprintf(cmd, sizeof(cmd) - 1, "wf!%s %lu", st == ST_FADE ? "fade" : "cine", st == ST_FADE ? a[0] : a[0] & 0xFF);
        else if (st == ST_SOUND && PtrOk(a[1]) && PtrOk(a[2]))
            _snprintf(cmd, sizeof(cmd) - 1, "wf!sound %lu %.80s %.80s", a[0], (const char *)a[1], (const char *)a[2]);
        else if (st >= ST_ZONE) {
            int v = k_st[st].n && (a[0] & 0xFF);
            _snprintf(cmd, sizeof(cmd) - 1, "wf!set %s %d", k_key[st - ST_ZONE], v);
            s_set[st - ST_ZONE] = (BYTE)(v + 1);
        }
        cmd[sizeof(cmd) - 1] = 0;
        if (k_st[st].flags & F_STATE)
            Record(st, a);
        else if (st == ST_COMMAND && StateCommand(a, keep))
            Record(st, keep);
        if (k_st[st].flags & F_ALL) {
            Same_Part(a[0], a[1]);
            return;
        }
        n = Coop_MatePlayers(mate, NEL(mate));
        for (i = 0; i < n; i++) {
            if (cmd[0])
                Story_Command(mate[i], cmd);
            else if (!ToMate(mate[i], st, a))
                continue;
            s_sent[st]++;
            if (st == ST_COMMAND && IsFilm(a))
                SendNow(mate[i]);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 20)
            Log("Coop: exception %08X while '%s' is sent to the partner", GetExceptionCode(), k_st[st].what);
    }
}

/* partner: single player for a moment */
static int s_depth;
static DWORD s_ctxP, s_ctxIg;
static BYTE s_oldMp, s_oldSp;

void Sp_Enter(void)
{
    if (s_depth++)
        return;
    s_ctxP = RD(G_PLAYER);
    s_ctxIg = RD(G_GAMEHANDLER);
    if (!PtrOk(s_ctxP) || !PtrOk(s_ctxIg) || RD(s_ctxP) != VT_EXP_PLAYER) {
        s_ctxP = 0;
        return;
    }
    s_oldMp = RDB(s_ctxP + P_ISMP);
    s_oldSp = RDB(s_ctxIg + IG_ISSP);
    WRB(s_ctxP + P_ISMP, 0);
    WRB(s_ctxIg + IG_ISSP, 1);
}

void Sp_Leave(void)
{
    if (--s_depth || !s_ctxP)
        return;
    if (RD(G_PLAYER) == s_ctxP)
        WRB(s_ctxP + P_ISMP, s_oldMp);
    if (RD(G_GAMEHANDLER) == s_ctxIg)
        WRB(s_ctxIg + IG_ISSP, s_oldSp);
    s_ctxP = 0;
}

static void Fault(const char *what, DWORD code)
{
    if (s_errs++ < 20)
        Log("Coop: exception %08X in '%s' of the story", code, what);
}

static DWORD CallSp(int st, DWORD fn, DWORD self, const DWORD *a, int n)
{
    DWORD r = 1;
    Sp_Enter();
    __try {
        r = CallThis(fn, self, a, n);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault(k_st[st].what, GetExceptionCode());
    }
    Sp_Leave();
    return r;
}

#define P_SWEEP 0x12A58
#define G_PYCLIENT 0x00E30B4C
typedef char(__stdcall *Sweep_t)(int on);
static void EndSweep(void)
{
    DWORD p = RD(G_PLAYER);
    __try {
        if (!PtrOk(p) || RD(p) != VT_EXP_PLAYER || !RDB(p + P_SWEEP) || !PtrOk(RD(G_PYCLIENT)))
            return;
        WRB(p + P_SWEEP, 0);
        if (((Sweep_t)0x00924F30)(0))
            Log("Coop: the camera flight ends");
        else {
            WRB(p + P_SWEEP, 1);
            Log("Coop: the camera flight does not end");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("camera flight", GetExceptionCode());
    }
}

static int Command(DWORD self, const char *c)
{
    DWORD a[1];
    if (strncmp(c, "wf!", 3) != 0)
        return 0;
    c += 3;
    if (*c == 'x')
        return Wm_MateCommand(c);
    if (Same_Command(c))
        return 1;
    if (strncmp(c, "cine ", 5) == 0) {
        a[0] = atoi(c + 5) != 0;
        s_got[ST_CINE]++;
        CallSp(ST_CINE, s_org[ST_CINE], self, a, 1);
    } else if (strncmp(c, "fade ", 5) == 0) {
        a[0] = strtoul(c + 5, NULL, 10);
        s_got[ST_FADE]++;
        CallSp(ST_FADE, s_org[ST_FADE], self, a, 1);
    } else if (strncmp(c, "sound ", 6) == 0) {
        char sound[84], bone[84];
        DWORD b[3];
        if (sscanf(c + 6, "%lu %83s %83s", &b[0], sound, bone) == 3) {
            b[1] = (DWORD)sound;
            b[2] = (DWORD)bone;
            s_got[ST_SOUND]++;
            CallSp(ST_SOUND, s_org[ST_SOUND], self, b, 3);
        }
    } else if (strncmp(c, "set ", 4) == 0) {
        char key[16];
        int i;
        if (sscanf(c + 4, "%15s %lu", key, &a[0]) == 2)
            for (i = ST_ZONE; i < ST_COUNT; i++)
                if (strcmp(key, k_key[i - ST_ZONE]) == 0) {
                    s_got[i]++;
                    CallSp(i, s_org[i], self, a, k_st[i].n);
                }
    } else if (strncmp(c, "speed ", 6) == 0) {
        Speed(strtoul(c + 6, NULL, 10));
    } else if (strncmp(c, "rules ", 6) == 0) {
        s_rules = atoi(c + 6);
        Dz_Coop(s_rules & CR_ANYWHERE);
        Log("Coop: rules of the host: %d", s_rules);
    } else if (strncmp(c, "film ", 5) == 0) {
        Film_Sample(c + 5);
    } else if (strncmp(c, "medals ", 7) == 0) {
        End_Medals(strtoul(c + 7, NULL, 10));
    } else if (strncmp(c, "free ", 5) == 0) {
        Cheat_MateToldFree(atoi(c + 5));
    } else if (strncmp(c, "brief ", 6) == 0) {
        Brief_Order(strtoul(c + 6, NULL, 10));
    } else if (strncmp(c, "wait ", 5) == 0) {
        Brief_Wait(atoi(c + 5));
    } else if (strcmp(c, "start") == 0) {
        s_started = 1;
        Brief_Order(0);
        Log("Coop: the host starts the mission");
        EndSweep();
    }
    return 1;
}

static DWORD Play(int st, DWORD self, const DWORD *a, DWORD ret)
{
    if (s_partner) {
        if (st == ST_COMMAND && PtrOk(a[0]) && Command(self, (const char *)a[0]))
            return 1;
        if (ret < 0x008B0000 || ret >= 0x00960000)
            s_got[st]++;
        /* "minimap on" (part 3, state 0) */
        if (st == ST_CORE && a[0] == 3 && a[1] == 0)
            CallThis(s_org[st], self, a, k_st[st].n);
        if (st != ST_CINE && st != ST_FADE && st != ST_CORE)
            return CallSp(st, s_org[st], self, a, k_st[st].n);
    } else if (Coop_Running() && self == RD(G_PLAYER) && FromScript(ret))
        Repeat(st, a);
    return CallThis(s_org[st], self, a, k_st[st].n);
}

static DWORD Story(int st, DWORD self, const DWORD *a, DWORD ret)
{
    DWORD t, r;
    if (st != ST_COMMAND || (!s_partner && !Coop_Running()) || !IsFilm(a))
        return Play(st, self, a, ret);
    t = GetTickCount();
    r = Play(st, self, a, ret);
    Log("Coop: film read in %u ms", GetTickCount() - t);
    return r;
}

#define RA ((DWORD)_ReturnAddress())
#define T0(id) static DWORD __fastcall H##id(DWORD t, DWORD e) { DWORD a[1] = { 0 }; return Story(id, t, a, RA); }
#define T1(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0) { DWORD a[1]; a[0] = a0; return Story(id, t, a, RA); }
#define T2(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1) \
    { DWORD a[2]; a[0] = a0; a[1] = a1; return Story(id, t, a, RA); }
#define T3(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1, DWORD a2) \
    { DWORD a[3]; a[0] = a0; a[1] = a1; a[2] = a2; return Story(id, t, a, RA); }
#define T5(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4) \
    { DWORD a[5]; a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4; return Story(id, t, a, RA); }
#define T6(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5) \
    { DWORD a[6]; a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4; a[5] = a5; return Story(id, t, a, RA); }
#define T7(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6) \
    { DWORD a[7]; a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4; a[5] = a5; a[6] = a6; return Story(id, t, a, RA); }
#define T11(id) static DWORD __fastcall H##id(DWORD t, DWORD e, DWORD a0, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, \
                                              DWORD a7, DWORD a8, DWORD a9, DWORD a10) \
    { DWORD a[11]; a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4; a[5] = a5; a[6] = a6; a[7] = a7; a[8] = a8; a[9] = a9; \
      a[10] = a10; return Story(id, t, a, RA); }
#pragma warning(push)
#pragma warning(disable : 4100)
T11(ST_MODEL) T1(ST_MODELDEL) T5(ST_MSG) T1(ST_MSGHIDE) T0(ST_MSGPURGE) T3(ST_FLASH) T2(ST_WIDGET) T2(ST_COMMAND) T2(ST_CAMERA)
T6(ST_SPLINE) T7(ST_OBJECTIVE) T7(ST_OBJUPDATE) T3(ST_MARK) T3(ST_UNMARK) T3(ST_TIMER) T2(ST_EVENT) T3(ST_SOUND) T1(ST_FADE)
T1(ST_CINE) T2(ST_CORE)
T0(ST_ZONE) T1(ST_DISBAND) T1(ST_HOLD) T1(ST_BLACK)
#pragma warning(pop)
typedef void(__cdecl *Fn_t)(void);
#define FN(id) (Fn_t)H##id
static const Fn_t k_new[ST_COUNT] = {
    FN(ST_MODEL), FN(ST_MODELDEL), FN(ST_MSG), FN(ST_MSGHIDE), FN(ST_MSGPURGE), FN(ST_FLASH), FN(ST_WIDGET), FN(ST_COMMAND),
    FN(ST_CAMERA), FN(ST_SPLINE), FN(ST_OBJECTIVE), FN(ST_OBJUPDATE), FN(ST_MARK), FN(ST_UNMARK), FN(ST_TIMER),
    FN(ST_EVENT), FN(ST_SOUND), FN(ST_FADE), FN(ST_CINE), FN(ST_CORE),
    FN(ST_ZONE), FN(ST_DISBAND), FN(ST_HOLD), FN(ST_BLACK) };

/* partner: light */
/* A multiplayer client dims the map with the destruction */
static void OwnLight(void)
{
    static int s_bad;
    DWORD p = RD(G_PLAYER);
    if (s_bad || !PtrOk(p) || RD(p) != VT_EXP_PLAYER || !RDB(p + P_AUTOMOOD) || !PtrOk(RD(G_MOODS)) || !PtrOk(RD(G_MAPINFO)))
        return;
    __try {
        __asm {
            xor eax, eax
            mov edx, FN_AUTOMOOD
            call edx
        }
        Log("Coop: light of the campaign like the host");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_bad = 1;
        Fault("light", GetExceptionCode());
    }
}

/* partner: drop zones */
/* A multiplayer client that joins a side */
static DWORD r_start1 = 0x0089B526, r_start2 = 0x0089B621;
static __declspec(naked) void Stub_StartZone1(void)
{
    __asm {
        mov byte ptr [edi + 0x54], 1
        cmp byte ptr [s_partner], 0
        jne none
        mov ecx, dword ptr [esi]
        jmp dword ptr [r_start1]
    none:
        xor ecx, ecx
        jmp dword ptr [r_start1]
    }
}
static __declspec(naked) void Stub_StartZone2(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne none
        mov ecx, dword ptr [esi + 0x29DC]
        jmp dword ptr [r_start2]
    none:
        xor ecx, ecx
        jmp dword ptr [r_start2]
    }
}

/* partner: scripts */
/* instead of "call 0x9255B0" at 0x944FEB: OnUpdate of the client script, every frame */
typedef int(__cdecl *PyCall_t)(DWORD py, const char *name, const char *fmt);
static int __cdecl Hook_ClientUpdate(DWORD py, const char *name, const char *fmt)
{
    int r;
    if (!s_partner)
        return ((PyCall_t)0x009255B0)(py, name, fmt);
    OwnLight();
    Sp_Enter();
    r = ((PyCall_t)0x009255B0)(py, name, fmt);
    Sp_Leave();
    return r;
}

static DWORD r_python = 0x00B41200, r_spScript = 0x00984310, r_isSp = 0x00893B26, r_ui = 0x0094DEA4;

/* instead of "call 0xB41200" at 0xB38912 */
static __declspec(naked) void Stub_ClientScript(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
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

/* wicp.IsSinglePlayer 0x893B20: mov ecx,[IGame] */
static __declspec(naked) void Stub_IsSp(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne yes
        mov ecx, dword ptr ds:[0x00E30B04]
        jmp dword ptr [r_isSp]
    yes:
        add dword ptr ds:[0x00DC1CAC], 1
        mov eax, 0x00DC1CAC
        ret
    }
}

static DWORD r_wait = 0x0094CDD8, r_noWait = 0x0094CDDC, r_role = 0x00941D45, r_roleHud = 0x00941D7A;
static DWORD r_back = 0x00950A79, r_backHud = 0x00950AC7, r_cancel = 0x00950C17, r_cancelHud = 0x00950C57;

/* 0x94CDCF: cmp byte [ecx+11418h],0 / je; ebx = display handler, its +24h = waiting screen */
static __declspec(naked) void Stub_Waiting(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne no
        cmp byte ptr [ecx + 0x11418], 0
        je no
        jmp dword ptr [r_wait]
    no:
        jmp dword ptr [r_noWait]
    }
}

/* 0x941D3F, own role is set: cmp byte [ecx+22h],0 (drop zone chosen) / jne normal display */
static __declspec(naked) void Stub_RoleSet(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne hud
        cmp byte ptr [ecx + 0x22], 0
        jne hud
        jmp dword ptr [r_role]
    hud:
        jmp dword ptr [r_roleHud]
    }
}

/* 0x950A74, back from a menu: cmp byte [esi+22h],al / jne normal display */
static __declspec(naked) void Stub_BackToGame(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne hud
        cmp byte ptr [esi + 0x22], al
        jne hud
        jmp dword ptr [r_back]
    hud:
        jmp dword ptr [r_backHud]
    }
}

/* 0x950C0E, choosing the zone is given up */
static __declspec(naked) void Stub_ZoneCancel(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        jne hud
        cmp byte ptr [edx + 0x11418], 0
        je hud
        jmp dword ptr [r_cancel]
    hud:
        jmp dword ptr [r_cancelHud]
    }
}

/* EXP_Player +1Ch "are you ready" and +20h "it starts in n seconds" */
#define EXP_READY 0x009358D0
#define EXP_COUNTDOWN 0x00935880
static DWORD __fastcall Hook_Ready(DWORD self, DWORD edx)
{
    return s_partner ? 1 : ((DWORD(__fastcall *)(DWORD, DWORD))EXP_READY)(self, edx);
}
static DWORD __fastcall Hook_Countdown(DWORD self, DWORD edx, DWORD seconds)
{
    return s_partner ? 1 : ((DWORD(__fastcall *)(DWORD, DWORD, DWORD))EXP_COUNTDOWN)(self, edx, seconds);
}
static const struct { WORD off; DWORD exp; DWORD fn; const char *what; } k_match[] = {
    { 0x1C, EXP_READY, (DWORD)Hook_Ready, "Coop partner: ready question" },
    { 0x20, EXP_COUNTDOWN, (DWORD)Hook_Countdown, "Coop partner: countdown" },
};

/* partner: side and branch without the two screens */
typedef void(__stdcall *Role_t)(DWORD role);
typedef char(__fastcall *Rename_t)(DWORD ig, DWORD edx, DWORD player, const wchar_t *name);

static void SendName(void)
{
    DWORD ig = RD(G_GAMEHANDLER);
    if (s_named || !s_name[0] || !PtrOk(ig) || RD(ig) != 0x00D72AF4)
        return;
    s_named = 1;
    ((Rename_t)RD(0x00D72AF4 + 0x1A0))(ig, 0, RD(G_PLAYER), s_name);
}

static void ChooseSide(int team)
{
    __asm {
        pushad
        mov esi, team
        mov eax, 0x00B76E20
        call eax
        popad
    }
}

/* 0x94DE9E, the game's main screen looks which screen comes next */
static void __cdecl OnNextScreen(DWORD ui)
{
    __try {
        DWORD st = RD(ui + 0x1C0);
        if (s_roleDone || ui != RD(G_UIH) || !PtrOk(RD(G_PLAYER)))
            return;
        if (st == 7 && s_side >= 1 && s_side <= 3 && s_sideTries < 3) {
            s_sideTries++;
            WRD(ui + 0x1C0, 0);
            if (RDI(ui + 0x2C) == s_side)
                WRD(ui + 0x2C, 0xFFFFFFFE);
            Log("Coop: side %d chosen", s_side);
            SendName();
            ChooseSide(s_side);
        } else if (st == 8) {
            DWORD role = s_rules & CR_SAME ? RD(0x00E9FF6C) : s_role;
            s_roleDone = 1;
            WRD(ui + 0x1C0, 0);
            Log("Coop: branch %08X chosen%s", role, s_rules & CR_SAME ? " (like the host)" : "");
            ((Role_t)0x0089F3D0)(role);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_roleDone = 1;
        Fault("side and branch", GetExceptionCode());
    }
}

static __declspec(naked) void Stub_NextScreen(void)
{
    __asm {
        cmp byte ptr [s_partner], 0
        je go
        pushad
        push ebp
        call OnNextScreen
        add esp, 4
        popad
    go:
        mov eax, dword ptr [ebp + 0x1C0]
        jmp dword ptr [r_ui]
    }
}

/* partner: session */
static int s_ownTeam;
void Mate_ExpectOwn(int team) { s_ownTeam = team; }
void Mate_Expect(const char *folder, int side, DWORD role, int rules, const wchar_t *name)
{
    lstrcpynW(s_name, name, NEL(s_name));
    lstrcpynA(s_folder, folder, sizeof(s_folder));
    s_side = side;
    s_ownTeam = 0;
    s_role = role;
    s_rules = rules;
    s_expectAt = GetTickCount();
    InterlockedExchange(&s_expect, 1);
}

void Mate_Cancel(void) { InterlockedExchange(&s_expect, 0); }
int Mate_Running(void) { return s_partner != 0; }
static int PlayerThere(void);
int Mate_Playing(void) { return s_partner && PlayerThere(); }

/* loading thread, from the entry of InitMission (coop.c) */
int Mate_OnInit(DWORD ret, const char *path)
{
    char want[64];
    s_partner = 0;
    if (ret != RET_JOIN || !s_have || !InterlockedExchange(&s_expect, 0))
        return 0;
    if (GetTickCount() - s_expectAt > 180000) {
        Log("Coop: joined much later than the lobby wanted, normal multiplayer");
        return 0;
    }
    _snprintf(want, sizeof(want) - 1, "maps/%s/", s_folder);
    want[sizeof(want) - 1] = 0;
    if (!path || _strnicmp(path, want, strlen(want)) != 0) {
        Log("Coop: joined '%.80s' but the lobby wants %s, normal multiplayer", path ? path : "", s_folder);
        return 0;
    }
    s_named = s_sideTries = s_roleDone = s_started = s_errs = s_depth = 0;
    memset(s_got, 0, sizeof(s_got));
    s_seenAt = GetTickCount();
    s_partner = 1;
    if (s_ownTeam)
        Map_MateOwn(Map_Find(s_folder), s_ownTeam);
    Log("Coop: loading %s as the partner%s", s_folder, s_ownTeam ? " (own mission)" : "");
    return 1;
}

static int PlayerThere(void)
{
    __try {
        DWORD p = RD(G_PLAYER);
        return PtrOk(p) && RD(p) == VT_EXP_PLAYER;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void Mate_Frame(int mainMenu)
{
    static int s_was, s_there;
    if (!s_partner) {
        s_was = s_there = 0;
        return;
    }
    if (!s_was) {
        s_was = 1;
        Map_CoopLock(1);
        Dz_Coop(s_rules & CR_ANYWHERE);
        Same_Mate(s_rules & CR_SAME);
    }
    if (PlayerThere()) {
        s_there = 1;
        Same_MateFrame();
        Film_MateFrame();
        if (End_Mate()) {
            *(volatile float *)(RD(G_PLAYER) + P_HEARD) = -1.0f;
            *(volatile float *)(RD(G_PLAYER) + P_HEARD + 4) = -1.0f;
        }
    } else if (s_there || (mainMenu && GetTickCount() - s_seenAt > 90000)) {
        Log("Coop: back from the mission of the host after %.0f s", (GetTickCount() - s_seenAt) / 1000.0);
        Tell(s_got, "received");
        Film_MateEnd();
        Wm_MateEnd();
        Map_MateOwn(-1, 0);
        s_partner = 0;
        s_was = s_there = 0;
        if (s_speed)
            Speed(0x3F800000);
        Dz_Coop(0);
        Same_Mate(0);
        Map_CoopLock(0);
    }
}

int Mate_Cover(void)
{
    return s_partner && !s_started && s_roleDone && PlayerThere() && Brief_Clear() && (Brief_Answer() || GetTickCount() - s_seenAt < 90000);
}

/* the line at the top of the partner's screen, NULL = none */
const wchar_t *Mate_Line(void)
{
    __try {
        DWORD p;
        if (!s_partner)
            return NULL;
        p = RD(G_PLAYER);
        if (!PtrOk(p) || RD(p) != VT_EXP_PLAYER)
            return NULL;
        if (End_Mate() == 2)
            return TR(L"The host starts the mission again, you follow automatically", L"Der Host startet die Mission neu, du kommst von selbst nach");
        if (End_Mate())
            return TR(L"The host chooses how it goes on. You can also go to the main menu, you stay in the lobby",
                      L"Der Host wählt, wie es weitergeht. Du kannst auch ins Hauptmenü, du bleibst in der Lobby");
        if (!s_started && (Brief_Showing() || Brief_Answer()))
            return Brief_Line(0);
        if (!s_started)
            return s_roleDone ? TR(L"You are in. The host starts the mission in a moment", L"Du bist dabei. Der Host startet gleich die Mission") : NULL;
        return RDB(p + P_PAUSED) ? TR(L"The host has paused the game", L"Der Host hat pausiert") : NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return NULL;
    }
}

/* install */
enum { H_SCRIPT, H_ISSP, H_SCREEN, H_UPDATE, H_WAITING, H_ROLESET, H_BACK, H_ZONE, H_START1, H_START2, H_COUNT };
static const struct { DWORD va; BYTE n, b[12]; int call; const char *what; } k_hook[H_COUNT] = {
    { 0x00B38912, 5, { 0xE8,0xE9,0x88,0x00,0x00 }, 1, "Coop partner: client script" },
    { 0x00893B20, 6, { 0x8B,0x0D,0x04,0x0B,0xE3,0x00 }, 0, "Coop partner: script rules" },
    { 0x0094DE9E, 6, { 0x8B,0x85,0xC0,0x01,0x00,0x00 }, 0, "Coop partner: side and branch" },
    { 0x00944FEB, 5, { 0xE8,0xC0,0x05,0xFE,0xFF }, 1, "Coop partner: script update" },
    { 0x0094CDCF, 9, { 0x80,0xB9,0x18,0x14,0x01,0x00,0x00,0x74,0x04 }, 0, "Coop partner: no waiting screen" },
    { 0x00941D3F, 6, { 0x80,0x79,0x22,0x00,0x75,0x35 }, 0, "Coop partner: display after the role" },
    { 0x00950A74, 5, { 0x38,0x46,0x22,0x75,0x4E }, 0, "Coop partner: display after a menu" },
    { 0x00950C0E, 9, { 0x80,0xBA,0x18,0x14,0x01,0x00,0x00,0x74,0x40 }, 0, "Coop partner: drop zone given up" },
    { 0x0089B520, 6, { 0xC6,0x47,0x54,0x01,0x8B,0x0E }, 0, "Coop partner: starting area, own side" },
    { 0x0089B61B, 6, { 0x8B,0x8E,0xDC,0x29,0x00,0x00 }, 0, "Coop partner: starting area, other side" },
};
static const struct { DWORD va; BYTE n, b[16]; const char *what; } k_sig[] = {
    { 0x00B38901, 9, { 0x8B,0x33,0x6A,0x01,0x6A,0x00,0x83,0xC6,0x4C }, "join: script arguments" },
    { 0x00893B26, 14, { 0x8B,0x01,0x8B,0x90,0x80,0x01,0x00,0x00,0xFF,0xD2,0x84,0xC0,0x75,0x0D }, "IsSinglePlayer" },
    { 0x0094DEA4, 8, { 0x3B,0xC3,0x0F,0x84,0xA5,0x08,0x00,0x00 }, "next screen" },
    { 0x00B76E20, 13, { 0xA1,0x0C,0x0B,0xE3,0x00,0x83,0xB8,0x84,0x01,0x00,0x00,0x00,0x57 }, "side chosen" },
    { 0x0089F3D0, 9, { 0x8B,0x0D,0x08,0x0B,0xE3,0x00,0x53,0x56,0xE8 }, "branch chosen" },
    { 0x0092EF70, 10, { 0x57,0x8B,0xF9,0x80,0xBF,0x18,0x14,0x01,0x00,0x00 }, "cinematic mode" },
    { 0x00935476, 6, { 0x88,0x9F,0x0C,0x14,0x01,0x00 }, "paused flag" },
    { 0x00B38800, 5, { 0xE8,0x5B,0x8B,0x00,0x00 }, "join: load mission" },
    { 0x00D72AF4 + 0x1A0, 4, { 0xE0,0x3F,0x77,0x00 }, "player name" },
    { 0x006B8B20, 9, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x51,0x53,0x8B }, "message writer" },
    { 0x0094CDD8, 4, { 0xC6,0x43,0x24,0x01 }, "waiting screen" },
    { 0x00941D7A, 6, { 0x8B,0x8B,0xFC,0x00,0x00,0x00 }, "display after the role" },
    { 0x00950AC7, 6, { 0x8B,0x3D,0x00,0x0B,0xE3,0x00 }, "display after a menu" },
    { 0x00950C57, 6, { 0x89,0xAF,0xC0,0x01,0x00,0x00 }, "drop zone given up" },
    { 0x00924F30, 11, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0xA1,0x4C,0x0B,0xE3,0x00 }, "camera flight" },
    { 0x0089B526, 4, { 0x3B,0xCB,0x74,0x2B }, "starting area, own side" },
    { 0x00945167, 8, { 0xF3,0x0F,0x10,0x85,0x04,0x14,0x01,0x00 }, "last message of the server" },
    { 0x0089B621, 10, { 0x81,0xC6,0xDC,0x29,0x00,0x00,0x85,0xC9,0x74,0x2B }, "starting area, other side" },
    { VT_EXR_PLAYER + EXR_LOADZONE, 4, { 0xB0,0xDB,0x75,0x00 }, "drop zone picture" },
    { VT_EXR_PLAYER + EXR_ADDZONE, 8, { 0x90,0x0F,0x76,0x00,0x30,0x0F,0x76,0x00 }, "drop zones of a side" },
    { 0x0092FD3A, 6, { 0x8A,0x9E,0x58,0x2A,0x01,0x00 }, "camera flight runs" },
    { 0x0093CD50, 16, { 0x8B,0x0D,0x00,0x0B,0xE3,0x00,0x3A,0x81,0x40,0x2A,0x01,0x00,0x74,0x66,0x84,0xC0 }, "automatic light" },
    { FN_SEND, 16, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x10,0x56,0x57,0x8B,0xF9,0x8B,0x47,0x08 }, "send to a player" },
    { 0x0073FDC3, 10, { 0x8B,0x82,0xC0,0x03,0x00,0x00,0x53,0x55,0xFF,0xD0 }, "display part for all players" },
};

int Story_Install(void)
{
    void *const fn[H_COUNT] = { (void *)Stub_ClientScript, (void *)Stub_IsSp, (void *)Stub_NextScreen, (void *)Hook_ClientUpdate,
                                (void *)Stub_Waiting, (void *)Stub_RoleSet, (void *)Stub_BackToGame, (void *)Stub_ZoneCancel,
                                (void *)Stub_StartZone1, (void *)Stub_StartZone2 };
    int i, bad = 0;
    for (i = 0; i < NEL(k_sig); i++)
        if (memcmp((const void *)k_sig[i].va, k_sig[i].b, k_sig[i].n) != 0) {
            Log("  [skipped] Coop: bytes of '%s' at %08lX do not match", k_sig[i].what, k_sig[i].va);
            bad = 1;
        }
    for (i = 0; i < H_COUNT; i++)
        if (memcmp((const void *)k_hook[i].va, k_hook[i].b, k_hook[i].n) != 0) {
            Log("  [skipped] %s: bytes at %08lX do not match", k_hook[i].what, k_hook[i].va);
            bad = 1;
        }
    for (i = 0; i < ST_COUNT; i++)
        if (RD(VT_EXP_PLAYER + k_st[i].off) != k_st[i].exp || RD(VT_EXR_PLAYER + k_st[i].off) != k_st[i].exr) {
            Log("  [skipped] Coop: function table entry '%s' does not match", k_st[i].what);
            bad = 1;
        }
    for (i = 0; i < NEL(k_match); i++)
        if (RD(VT_EXP_PLAYER + k_match[i].off) != k_match[i].exp) {
            Log("  [skipped] Coop: function table entry '%s' does not match", k_match[i].what);
            bad = 1;
        }
    for (i = 0; !bad && i < H_COUNT; i++)
        if (!(k_hook[i].call ? PatchCall(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)
                             : Cheat_JmpPatch(k_hook[i].va, fn[i], k_hook[i].b, k_hook[i].n, k_hook[i].what)))
            bad = 1;
    for (i = 0; !bad && i < ST_COUNT; i++) {
        DWORD to = (DWORD)k_new[i];
        s_org[i] = k_st[i].exp;
        if (!PatchCode(VT_EXP_PLAYER + k_st[i].off, (const BYTE *)&k_st[i].exp, 4, (const BYTE *)&to, 4, k_st[i].what))
            bad = 1;
    }
    for (i = 0; !bad && i < NEL(k_match); i++)
        if (!PatchCode(VT_EXP_PLAYER + k_match[i].off, (const BYTE *)&k_match[i].exp, 4, (const BYTE *)&k_match[i].fn, 4, k_match[i].what))
            bad = 1;
    s_have = !bad;
    return s_have;
}
