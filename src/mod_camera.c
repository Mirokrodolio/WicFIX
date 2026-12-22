/* camera zoom and free camera */
#include "cheatmod.h"

#define VT_WICCAMERA  0x00D46208   /* EXP_WicCamera vtable */
#define VT_SCRIPTCAM  0x00D48BFC   /* WICP_ScriptCamera vtable */
#define G_SCRIPTCAM   0x00E30B90   /* WICP_ScriptCamera* */
#define P_CAMHOLDER   0x1103C
#define CAM_FREEDOM   0x220
#define CAM_FREEBAK   0x274
#define CAM_MAXH      0x6C         /* float: CameraMaxHeight */
#define SC_GRABBED    0x8          /* byte WICP_ScriptCamera */

#define BASE_MIN      10.0f
#define BASE_MAX      1000.0f
#define HEIGHT_CAP    400.0f

static DWORD g_camObj;
static float g_camBase = 60.0f;

static DWORD r_ratioA1 = 0x0091F211, r_ratioA2 = 0x0091F3AD;
static DWORD r_ratioB1 = 0x0091C276, r_ratioB2 = 0x0091C2CE;

static const float k_factors[] = { 1.0f, 1.5f, 2.0f, 3.0f, 5.0f };
static const wchar_t *const k_names[][2] = {
    { L"normal", L"normal" }, { L"1.5x", L"1,5x" }, { L"2x", L"2x" }, { L"3x", L"3x" }, { L"5x", L"5x" } };
#define NCHOICES ((int)(sizeof(k_names) / sizeof(k_names[0])))

static int s_state;      /* 0 = not tried, 1 = hooks in, -1 = failed */
static int s_choice;
static DWORD s_cam;      /* camera seen last */
static float s_base;
static float s_wr;

/* asm stubs (ebp/esi = camera; only EFLAGS clobbered) */
static __declspec(naked) void Stub_RatioA1(void)   /* 0x91F20C movss xmm0,[ebp+0x6C] */
{
    __asm {
        cmp byte ptr [g_viewOn], 0
        je a1_orig
        cmp ebp, dword ptr [g_camObj]
        jne a1_orig
        cmp byte ptr [ebp + 0x220], 0
        jne a1_orig
        movss xmm0, dword ptr [g_camBase]
        jmp dword ptr [r_ratioA1]
    a1_orig:
        movss xmm0, dword ptr [ebp + 0x6C]
        jmp dword ptr [r_ratioA1]
    }
}

static __declspec(naked) void Stub_RatioA2(void)   /* 0x91F3A8 divss xmm0,[ebp+0x6C] */
{
    __asm {
        cmp byte ptr [g_viewOn], 0
        je a2_orig
        cmp ebp, dword ptr [g_camObj]
        jne a2_orig
        cmp byte ptr [ebp + 0x220], 0
        jne a2_orig
        divss xmm0, dword ptr [g_camBase]
        jmp dword ptr [r_ratioA2]
    a2_orig:
        divss xmm0, dword ptr [ebp + 0x6C]
        jmp dword ptr [r_ratioA2]
    }
}

static __declspec(naked) void Stub_RatioB1(void)   /* 0x91C271 movss xmm0,[esi+0x6C] */
{
    __asm {
        cmp byte ptr [g_viewOn], 0
        je b1_orig
        cmp esi, dword ptr [g_camObj]
        jne b1_orig
        cmp byte ptr [esi + 0x220], 0
        jne b1_orig
        movss xmm0, dword ptr [g_camBase]
        jmp dword ptr [r_ratioB1]
    b1_orig:
        movss xmm0, dword ptr [esi + 0x6C]
        jmp dword ptr [r_ratioB1]
    }
}

static __declspec(naked) void Stub_RatioB2(void)   /* 0x91C2C9 movss xmm1,[esi+0x6C] */
{
    __asm {
        cmp byte ptr [g_viewOn], 0
        je b2_orig
        cmp esi, dword ptr [g_camObj]
        jne b2_orig
        cmp byte ptr [esi + 0x220], 0
        jne b2_orig
        movss xmm1, dword ptr [g_camBase]
        jmp dword ptr [r_ratioB2]
    b2_orig:
        movss xmm1, dword ptr [esi + 0x6C]
        jmp dword ptr [r_ratioB2]
    }
}

/* C side (main thread; game memory only under __try) */
static DWORD Cam_Get(DWORD p)
{
    DWORD h, cam;
    if (p < 0x10000)
        return 0;
    h = RD(p + P_CAMHOLDER);
    if (h < 0x10000)
        return 0;
    cam = RD(h);
    if (cam < 0x10000 || RD(cam) != VT_WICCAMERA)
        return 0;
    return cam;
}

static int ScriptCam_Held(void)
{
    DWORD sc = RD(G_SCRIPTCAM);
    if (sc < 0x10000 || RD(sc) != VT_SCRIPTCAM)
        return 0;
    return RDB(sc + SC_GRABBED) != 0;
}

static void WrF(DWORD a, float v)
{
    *(volatile float *)a = v;
}

static void Cam_Apply(DWORD p)
{
    DWORD cam;
    float cur, want, f;
    __try {
        cam = Cam_Get(p);
        if (!cam) {
            g_camObj = 0;
            return;
        }
        if (cam != s_cam) {
            g_camObj = 0;
            s_cam = cam;
            s_wr = 0.0f;
        }
        if (RDB(cam + CAM_FREEDOM)) {
            g_camObj = 0;
            return;
        }
        cur = RDF(cam + CAM_MAXH);
        if (s_wr != 0.0f && cur != s_wr)
            s_wr = 0.0f;
        if (s_wr == 0.0f) {
            if (!(cur >= BASE_MIN && cur <= BASE_MAX)) {
                g_camObj = 0;
                return;
            }
            s_base = cur;
        }
        f = k_factors[s_choice];
        want = s_base * f;
        if (want > HEIGHT_CAP)
            want = HEIGHT_CAP;
        if (want <= s_base || ScriptCam_Held()) {
            g_camObj = 0;
            if (s_wr != 0.0f) {
                WrF(cam + CAM_MAXH, s_base);
                s_wr = 0.0f;
            }
            return;
        }
        g_camBase = s_base;
        if (cur != want)
            WrF(cam + CAM_MAXH, want);
        s_wr = want;
        g_camObj = cam;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_camObj = 0;
        s_cam = 0;
        s_wr = 0.0f;
    }
}

static int Cam_Install(void)
{
    static const BYTE eA1[] = { 0xF3, 0x0F, 0x10, 0x45, 0x6C };
    static const BYTE eA2[] = { 0xF3, 0x0F, 0x5E, 0x45, 0x6C };
    static const BYTE eB1[] = { 0xF3, 0x0F, 0x10, 0x46, 0x6C };
    static const BYTE eB2[] = { 0xF3, 0x0F, 0x10, 0x4E, 0x6C };
    /* context: SP init "max = 60.0" */
    static const BYTE eInit[] = { 0xF3, 0x0F, 0x10, 0x05, 0x90, 0xDC, 0xDF, 0x00, 0xF3, 0x0F, 0x11, 0x46, 0x6C };
    static const BYTE eAfterA1[] = { 0xD9, 0x5C, 0x24, 0x10, 0x83, 0xC6, 0x0C };   /* fstp [esp+0x10]; add esi,0xC */
    static const BYTE eAfterA2[] = { 0x0F, 0x2F, 0xC4 };                         /* comiss xmm0,xmm4 */
    static const BYTE eAfterB1[] = { 0xF3, 0x0F, 0x5E, 0xC1 };                   /* divss xmm0,xmm1 */
    static const BYTE eAfterB2[] = { 0xF3, 0x0F, 0x10, 0x15, 0xE4, 0xE9, 0xD8, 0x00, 0x0F, 0x2F, 0xCA };
    int ok = 0;

    if (s_state)
        return s_state > 0;
    s_state = -1;
    __try {
        ok = memcmp((void *)0x00920342, eInit, sizeof(eInit)) == 0 &&
             memcmp((void *)0x0091F211, eAfterA1, sizeof(eAfterA1)) == 0 &&
             memcmp((void *)0x0091F3AD, eAfterA2, sizeof(eAfterA2)) == 0 &&
             memcmp((void *)0x0091C276, eAfterB1, sizeof(eAfterB1)) == 0 &&
             memcmp((void *)0x0091C2CE, eAfterB2, sizeof(eAfterB2)) == 0 &&
             RD(VT_WICCAMERA + 0x10) == 0x0091D7B0 &&      /* EXP_WicCamera slot 4 */
             RD(VT_SCRIPTCAM + 0x08) == 0x008FBAE0;        /* WICP_ScriptCamera::Update */
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: camera zoom (camera code does not match)");
        return 0;
    }
    /* All four or none */
    if (!Cheat_JmpPatch(0x0091F20C, (void *)Stub_RatioA1, eA1, sizeof(eA1), "Cheat: camera zoom (height ratio 1)") ||
        !Cheat_JmpPatch(0x0091F3A8, (void *)Stub_RatioA2, eA2, sizeof(eA2), "Cheat: camera zoom (height ratio 2)") ||
        !Cheat_JmpPatch(0x0091C271, (void *)Stub_RatioB1, eB1, sizeof(eB1), "Cheat: camera zoom (height ratio 3)") ||
        !Cheat_JmpPatch(0x0091C2C9, (void *)Stub_RatioB2, eB2, sizeof(eB2), "Cheat: camera zoom (height ratio 4)"))
        return 0;
    s_state = 1;
    return 1;
}

static void Cam_Set(int value)
{
    DWORD p;
    if (value < 0 || value >= NCHOICES)
        value = 0;
    s_choice = value;
    if (s_state != 1)
        return;
    p = Cheat_Player();
    if (p)
        Cam_Apply(p);
}

static void Cam_Tick(DWORD game, DWORD p)
{
    if (s_state == 1)
        Cam_Apply(p);
}

/* Mission over/left */
static void Cam_Reset(void)
{
    DWORD cam = s_cam;
    g_camObj = 0;
    __try {
        if (cam >= 0x10000 && s_wr != 0.0f && RD(cam) == VT_WICCAMERA) {
            if (RDF(cam + CAM_MAXH) == s_wr)
                WrF(cam + CAM_MAXH, s_base);
            if (RDB(cam + CAM_FREEDOM) && RDF(cam + CAM_FREEBAK) == s_wr)
                WrF(cam + CAM_FREEBAK, s_base);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    s_cam = 0;
    s_wr = 0.0f;
}

/* free camera (photo mode) The EXP_WicCamera fields of the developer command CameraFreedom */
#define FC_N      8
#define FC_PITCH  1.55f
#define FC_EDGE   500.0f

static const DWORD k_fcOff[FC_N] = { 0x84, 0x8C, 0x88, 0x90, 0xF0, 0xF4, 0xF8, 0xFC };
static const DWORD k_fcBak[FC_N] = { 0x250, 0x254, 0x248, 0x24C, 0, 0, 0, 0 };   /* game-end freedom copies */

static int s_fcState;
static int s_fcOn;
static DWORD s_fcCam;          /* camera seen last */
static int s_fcHave;
static float s_fcOrig[FC_N];
static float s_fcWr[FC_N];

static int Fc_Plausible(int i, float v)
{
    if (i < 4)
        return v >= -4.0f && v <= 4.0f;
    return v >= -100000.0f && v <= 100000.0f;
}

static float Fc_Want(int i, float orig)
{
    switch (i) {
    case 0: case 1:
        return orig < -FC_PITCH ? orig : -FC_PITCH;
    case 2: case 3:
        return orig > FC_PITCH ? orig : FC_PITCH;
    case 4: case 5:
        return orig - FC_EDGE;
    default:
        return orig + FC_EDGE;
    }
}

/* originals back where our value still is */
static void Fc_PutBack(DWORD cam)
{
    int i, freedom = RDB(cam + CAM_FREEDOM) != 0;
    for (i = 0; i < FC_N; i++) {
        DWORD a = cam + (freedom && k_fcBak[i] ? k_fcBak[i] : k_fcOff[i]);
        if (RDF(a) == s_fcWr[i])
            WrF(a, s_fcOrig[i]);
    }
    s_fcHave = 0;
}

static void Fc_Apply(DWORD cam)
{
    int i;
    float cur;
    if (cam != s_fcCam) {
        s_fcCam = cam;
        s_fcHave = 0;
    }
    if (RDB(cam + CAM_FREEDOM))   /* game-end freedom camera */
        return;
    if (!s_fcOn || ScriptCam_Held()) {
        if (s_fcHave)
            Fc_PutBack(cam);
        return;
    }
    for (i = 0; i < FC_N; i++) {
        cur = RDF(cam + k_fcOff[i]);
        if (s_fcHave && cur == s_fcWr[i])
            continue;
        s_fcOrig[i] = cur;
        s_fcWr[i] = Fc_Plausible(i, cur) ? Fc_Want(i, cur) : cur;
        if (s_fcWr[i] != cur && Fc_Plausible(i, cur))
            WrF(cam + k_fcOff[i], s_fcWr[i]);
    }
    s_fcHave = 1;
}

static void Fc_Run(DWORD p)
{
    DWORD cam;
    __try {
        cam = Cam_Get(p);
        if (cam)
            Fc_Apply(cam);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_fcCam = 0;
        s_fcHave = 0;
    }
}

static int Fc_Install(void)
{
    static const BYTE eInit[4][8] = {
        { 0xF3, 0x0F, 0x11, 0x86, 0x88, 0x00, 0x00, 0x00 },    /* 0x92009F movss [esi+0x88],xmm0 */
        { 0xF3, 0x0F, 0x11, 0x86, 0x84, 0x00, 0x00, 0x00 },    /* 0x9200CD */
        { 0xF3, 0x0F, 0x11, 0x86, 0x90, 0x00, 0x00, 0x00 },    /* 0x9200FB */
        { 0xF3, 0x0F, 0x11, 0x86, 0x8C, 0x00, 0x00, 0x00 } };  /* 0x920129 */
    static const DWORD k_initVa[4] = { 0x0092009F, 0x009200CD, 0x009200FB, 0x00920129 };
    static const BYTE eBounds[] = { 0x89, 0x96, 0xF0, 0x00, 0x00, 0x00, 0x8B, 0x43, 0x04, 0x89, 0x86, 0xF4, 0x00, 0x00, 0x00,
                                    0x8B, 0x0F, 0x89, 0x8E, 0xF8, 0x00, 0x00, 0x00, 0x8B, 0x57, 0x04, 0x89, 0x96, 0xFC, 0x00, 0x00, 0x00 };
    /* pitch clamp reads */
    static const BYTE eClamp[] = { 0xF3, 0x0F, 0x10, 0x8D, 0x84, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x10, 0x85, 0x8C, 0x00, 0x00, 0x00,
                                   0xF3, 0x0F, 0x10, 0x9D, 0x88, 0x00, 0x00, 0x00 };
    static const BYTE eClamp2[] = { 0xF3, 0x0F, 0x10, 0x8D, 0x90, 0x00, 0x00, 0x00 };
    /* game-end freedom */
    static const BYTE eBak1[] = { 0xD9, 0x86, 0x88, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x11, 0x86, 0x88, 0x00, 0x00, 0x00,
                                  0xD9, 0x9E, 0x48, 0x02, 0x00, 0x00 };
    static const BYTE eBak2[] = { 0xD9, 0x86, 0x90, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x11, 0x86, 0x90, 0x00, 0x00, 0x00,
                                  0xD9, 0x9E, 0x4C, 0x02, 0x00, 0x00 };
    /* +0x84 -> +0x250, +0x8C -> +0x254 */
    static const BYTE eBak3[] = { 0xD9, 0x86, 0x84, 0x00, 0x00, 0x00, 0xF3, 0x0F, 0x11, 0x86, 0x84, 0x00, 0x00, 0x00,
                                  0xD9, 0x9E, 0x50, 0x02, 0x00, 0x00, 0xD9, 0x86, 0x8C, 0x00, 0x00, 0x00,
                                  0xF3, 0x0F, 0x11, 0x86, 0x8C, 0x00, 0x00, 0x00, 0xD9, 0x9E, 0x54, 0x02, 0x00, 0x00 };
    int ok = 0, i;

    if (s_fcState)
        return s_fcState > 0;
    s_fcState = -1;
    __try {
        ok = memcmp((void *)0x009209B7, eBounds, sizeof(eBounds)) == 0 &&
             memcmp((void *)0x0091F3C4, eClamp, sizeof(eClamp)) == 0 &&
             memcmp((void *)0x0091F3EF, eClamp2, sizeof(eClamp2)) == 0 &&
             memcmp((void *)0x0091B5DE, eBak1, sizeof(eBak1)) == 0 &&
             memcmp((void *)0x0091B5F2, eBak2, sizeof(eBak2)) == 0 &&
             memcmp((void *)0x0091B60E, eBak3, sizeof(eBak3)) == 0 &&
             RD(VT_WICCAMERA + 0x10) == 0x0091D7B0 &&      /* EXP_WicCamera slot 4 */
             RD(VT_SCRIPTCAM + 0x08) == 0x008FBAE0;        /* WICP_ScriptCamera::Update */
        for (i = 0; ok && i < 4; i++)
            ok = memcmp((void *)k_initVa[i], eInit[i], 8) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok) {
        Log("  [skipped] Cheat: free camera (camera code does not match)");
        return 0;
    }
    Log("  [ok] Cheat: free camera (pitch limits and map bounds, no patch)");
    s_fcState = 1;
    return 1;
}

static void Fc_Set(int value)
{
    DWORD p;
    s_fcOn = value != 0;
    if (s_fcState != 1)
        return;
    p = Cheat_Player();
    if (p)
        Fc_Run(p);
}

static void Fc_Tick(DWORD game, DWORD p)
{
    if (s_fcState == 1)
        Fc_Run(p);
}

/* Mission over/left */
static void Fc_Reset(void)
{
    DWORD cam = s_fcCam;
    __try {
        if (cam >= 0x10000 && s_fcHave && RD(cam) == VT_WICCAMERA && Cam_Get(RD(G_PLAYER)) == cam)
            Fc_PutBack(cam);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    s_fcCam = 0;
    s_fcHave = 0;
}

static const CheatItem k_items[] = {
    { "CameraZoom", { L"Camera zoom (further out)", L"Kamera-Zoom (weiter raus)" }, CG_GAME, CK_CHOICE, k_names, NCHOICES,
      Cam_Install, Cam_Set, Cam_Tick, NULL, Cam_Reset, CF_MPOK },
    { "FreeCamera", { L"Free camera (photo mode)", L"Freie Kamera (Fotomodus)" }, CG_GAME, CK_TOGGLE, NULL, 0,
      Fc_Install, Fc_Set, Fc_Tick, NULL, Fc_Reset, CF_MPOK, NULL, 0, { L"Free camera", L"Freie Kamera" } },
};

int ModCamera_Items(const CheatItem **items)
{
    *items = k_items;
    return (int)(sizeof(k_items) / sizeof(k_items[0]));
}
