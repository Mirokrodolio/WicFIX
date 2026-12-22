/* screen to world and back */
#include <math.h>
#include <string.h>
#include "wicfix.h"
#include "world.h"

#define W_RD(a)  (*(volatile DWORD *)(DWORD)(a))
#define W_RDI(a) (*(volatile int *)(DWORD)(a))
#define W_RDF(a) (*(volatile float *)(DWORD)(a))
#define W_RDB(a) (*(volatile BYTE *)(DWORD)(a))

#define W_PLAYER     0x00E30B00   /* EXP_Player* local human */
#define W_RENDER     0x00E1E69C   /* EX3D_Render* */
#define W_MAP        0x00E186F4   /* map (terrain) object */
#define W_SCRIPTCAM  0x00E30B90   /* WICP_ScriptCamera* */
#define VT_RENDER    0x00D06EB0
#define VT_WORLD     0x00D04CC8
#define VT_RTSCAM    0x00D46208   /* EXP_WicCamera */
#define VT_SCRIPTCAM 0x00D48BFC
#define F_BRIDGE     0x009784E0
#define F_SETPOS     0x0091D7B0

#define TILE       3.0
#define PICK_FAR   3000.0    /* the game's own ray length (0xD8E8E8) */
#define WLD_PI     3.14159265358979323846

/* extra functions, not in world.h */
int World_Ready(void);
int World_OnWater(float x, float z);    /* 1 = water there (and no bridge) */

static int s_state;
static DWORD s_fnBridge = F_BRIDGE;

typedef struct {
    float vp[16], ori[16];
    float p00, p11, nearZ;
    float l, t, w, h;
} WCam;

typedef struct {
    DWORD obj;
    const WORD *hgt;
    int nx, nz;
    float water, sizeX, sizeZ;
} WMap;

/* reading the game (callers hold __try) */

static int W_Ptr(DWORD p)
{
    return p >= 0x10000 && (p & 3) == 0;
}

/* false for NaN and infinity too */
static int W_In(double v, double lo, double hi)
{
    return v >= lo && v <= hi;
}

/* the camera holder of the local player, 0 = no mission */
static DWORD W_Holder(void)
{
    DWORD p = W_RD(W_PLAYER), h;
    if (!W_Ptr(p))
        return 0;
    h = W_RD(p + 0x1103C);
    return W_Ptr(h) && W_Ptr(W_RD(h)) ? h : 0;
}

static int W_GetCam(WCam *c)
{
    DWORD r, w, cam;
    int i, v[4];
    if (!W_Holder())
        return 0;
    r = W_RD(W_RENDER);
    if (!W_Ptr(r) || W_RD(r) != VT_RENDER)
        return 0;
    w = W_RD(r + 0x198);
    if (!W_Ptr(w) || W_RD(w) != VT_WORLD)
        return 0;
    cam = W_RD(w + 0x4C);
    if (!W_Ptr(cam))
        return 0;
    for (i = 0; i < 16; i++) {
        c->vp[i] = W_RDF(cam + 0x84 + i * 4);
        c->ori[i] = W_RDF(cam + 0x104 + i * 4);
        if (!W_In(c->vp[i], -1e7, 1e7) || !W_In(c->ori[i], -1e6, 1e6))
            return 0;
    }
    c->p00 = W_RDF(cam + 0x144);
    c->p11 = W_RDF(cam + 0x158);
    c->nearZ = W_RDF(cam + 0x204);
    for (i = 0; i < 4; i++)
        v[i] = W_RDI(cam + 0x220 + i * 4);
    if (!W_In(c->p00, 1e-3, 1e3) || !W_In(c->p11, 1e-3, 1e3) || !W_In(c->nearZ, 1e-4, 1e3) ||
        v[0] < -16384 || v[0] > 16384 || v[1] < -16384 || v[1] > 16384 ||
        v[2] < 16 || v[2] > 32768 || v[3] < 16 || v[3] > 32768)
        return 0;
    c->l = (float)v[0];
    c->t = (float)v[1];
    c->w = (float)v[2];
    c->h = (float)v[3];
    return 1;
}

static int W_GetMap(WMap *m)
{
    DWORD o = W_RD(W_MAP), h;
    if (!W_Ptr(o))
        return 0;
    h = W_RD(o + 0x18);
    m->obj = o;
    m->hgt = (const WORD *)h;
    m->nx = W_RDI(o + 0xD8);
    m->nz = W_RDI(o + 0xDC);
    m->water = W_RDF(o + 0x10);
    m->sizeX = W_RDF(o + 0xE8);
    m->sizeZ = W_RDF(o + 0xEC);
    return h >= 0x10000 && m->nx >= 2 && m->nx <= 8193 && m->nz >= 2 && m->nz <= 8193 &&
           W_In(m->water, -10000.0, 10000.0) &&
           W_In(m->sizeX - (m->nx - 1) * TILE, -TILE - 0.5, TILE + 0.5) &&
           W_In(m->sizeZ - (m->nz - 1) * TILE, -TILE - 0.5, TILE + 0.5);
}

/* ground */

/* terrain height, same triangles as the game's 0x42DD10 */
static double W_Terrain(const WMap *m, double x, double z)
{
    double gx = x / TILE, gz = z / TILE, fx, fz, h00, h11, hm;
    int ix = (int)floor(gx), iz = (int)floor(gz), ix1, iz1;
    const WORD *h = m->hgt;
    fx = gx - ix;
    fz = gz - iz;
    if (ix < 0)
        ix = ix1 = 0;
    else if (ix >= m->nx - 1)
        ix = ix1 = m->nx - 1;
    else
        ix1 = ix + 1;
    if (iz < 0)
        iz = iz1 = 0;
    else if (iz >= m->nz - 1)
        iz = iz1 = m->nz - 1;
    else
        iz1 = iz + 1;
    h00 = h[iz * m->nx + ix];
    h11 = h[iz1 * m->nx + ix1];
    if (fx < fz) {
        hm = h[iz1 * m->nx + ix];
        return (h00 + (hm - h00) * fz + (h11 - hm) * fx) / 512.0;
    }
    hm = h[iz * m->nx + ix1];
    return (h00 + (hm - h00) * fx + (h11 - hm) * fz) / 512.0;
}

static __declspec(naked) int __cdecl W_BridgeCall(DWORD map, float x, float z, float *y)
{
    __asm {
        mov ecx, [esp + 4]
        movss xmm1, dword ptr [esp + 8]
        movss xmm2, dword ptr [esp + 12]
        mov eax, [esp + 16]
        push eax
        call dword ptr [s_fnBridge]
        movzx eax, al
        ret
    }
}

/* Height of a bridge deck at x,z; 0 = none */
static int W_Bridge(const WMap *m, double x, double z, double *y)
{
    DWORD o = m->obj, cols = W_RD(o + 0x300), col;
    int n = W_RDI(o + 0x31C), cx, cz;
    double gx = (x - W_RDF(o + 0x304)) * W_RDF(o + 0x314), gz = (z - W_RDF(o + 0x308)) * W_RDF(o + 0x318);
    float f = 0.0f;
    if (!W_Ptr(cols) || n < 1 || n > 4096 || !W_In(gx, 0.0, n - 0.001) || !W_In(gz, 0.0, n - 0.001))
        return 0;
    cx = (int)gx;
    cz = (int)gz;
    col = W_RD(cols + cx * 4);
    if (!W_Ptr(col) || W_RDI(col + cz * 16) <= 0)
        return 0;
    if (!W_BridgeCall(o, (float)x, (float)z, &f) || !W_In(f, -10000.0, 10000.0))
        return 0;
    *y = f;
    return 1;
}

/* what one sees from above */
static double W_Surface(const WMap *m, double x, double z)
{
    double y = W_Terrain(m, x, z), b;
    if (y < m->water)
        y = m->water;
    if (W_Bridge(m, x, z, &b) && b > y)
        y = b;
    return y;
}

static int W_InMap(const WMap *m, double x, double z)
{
    return W_In(x, 0.0, m->sizeX) && W_In(z, 0.0, m->sizeZ);
}

/* screen -> world */

typedef struct { double s0, ds, n, t; } WLine;

static void W_LineInit(WLine *a, double s0, double ds, double t0)
{
    a->s0 = s0;
    a->ds = ds;
    if (fabs(ds) < 1e-9) {
        a->n = 0.0;
        a->t = 1e30;
        return;
    }
    a->n = ds > 0.0 ? floor(s0 + ds * t0) + 1.0 : ceil(s0 + ds * t0) - 1.0;
    a->t = (a->n - s0) / ds;
}

static void W_LineNext(WLine *a)
{
    a->n += a->ds > 0.0 ? 1.0 : -1.0;
    a->t = (a->n - a->s0) / a->ds;
}

/* part of the ray over the map, along one axis */
static int W_Clip(double o, double d, double size, double *t0, double *t1)
{
    double a, b;
    if (fabs(d) < 1e-9)
        return o >= 0.0 && o <= size;
    a = -o / d;
    b = (size - o) / d;
    if (a > b) {
        double s = a;
        a = b;
        b = s;
    }
    if (a > *t0)
        *t0 = a;
    if (b < *t1)
        *t1 = b;
    return *t0 < *t1;
}

static int W_HitTerrain(const WMap *m, const double o[3], const double d[3], double t0, double tEnd, double *tHit)
{
    WLine ln[3];
    double tp = t0, fp, t, f;
    int i, guard;
    W_LineInit(&ln[0], o[0] / TILE, d[0] / TILE, t0);
    W_LineInit(&ln[1], o[2] / TILE, d[2] / TILE, t0);
    W_LineInit(&ln[2], (o[0] - o[2]) / TILE, (d[0] - d[2]) / TILE, t0);
    fp = o[1] + d[1] * t0 - W_Terrain(m, o[0] + d[0] * t0, o[2] + d[2] * t0);
    if (fp <= 0.0)
        return 0;
    for (guard = 0; guard < 40000; guard++) {
        t = tEnd;
        for (i = 0; i < 3; i++)
            if (ln[i].t < t)
                t = ln[i].t;
        f = o[1] + d[1] * t - W_Terrain(m, o[0] + d[0] * t, o[2] + d[2] * t);
        if (f <= 0.0) {
            *tHit = tp + (t - tp) * fp / (fp - f);
            return 1;
        }
        if (t >= tEnd)
            break;
        for (i = 0; i < 3; i++)
            if (ln[i].t <= t)
                W_LineNext(&ln[i]);
        tp = t;
        fp = f;
    }
    *tHit = tEnd;
    return 1;
}

/* A deck counts when the ray comes down through it */
static int W_HitBridge(const WMap *m, const double o[3], const double d[3], double t0, double *tHit)
{
    double t, tp = t0, y, b, lo, hi, mid;
    int above = 0, i;
    for (t = t0; t < *tHit; t += 0.5) {
        y = o[1] + d[1] * t;
        if (W_Bridge(m, o[0] + d[0] * t, o[2] + d[2] * t, &b)) {
            if (y > b)
                above = 1;
            else if (above || o[1] + d[1] * tp > b) {
                lo = tp;
                hi = t;
                for (i = 0; i < 12; i++) {
                    mid = (lo + hi) * 0.5;
                    if (W_Bridge(m, o[0] + d[0] * mid, o[2] + d[2] * mid, &b) && o[1] + d[1] * mid <= b)
                        hi = mid;
                    else
                        lo = mid;
                }
                *tHit = hi;
                return 1;
            }
        } else {
            above = 0;
        }
        tp = t;
    }
    return 0;
}

static int W_Pick(const WCam *c, const WMap *m, double px, double py, float out[3])
{
    double a = (2.0 * (px - c->l) / c->w - 1.0) / c->p00;
    double b = (1.0 - 2.0 * (py - c->t) / c->h) / c->p11;
    double o[3], d[3], len, t0 = 0.0, t1 = PICK_FAR, tw, t;
    int i, hit;
    for (i = 0; i < 3; i++) {
        o[i] = c->ori[12 + i];
        d[i] = c->ori[i] * a + c->ori[4 + i] * b + c->ori[8 + i];
    }
    len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!W_In(len, 1e-6, 1e6))
        return 0;
    for (i = 0; i < 3; i++)
        d[i] /= len;
    if (!W_Clip(o[0], d[0], m->sizeX, &t0, &t1) || !W_Clip(o[2], d[2], m->sizeZ, &t0, &t1))
        return 0;
    hit = 0;
    if (d[1] < -1e-9 && o[1] > m->water) {      /* water: the plane */
        tw = (m->water - o[1]) / d[1];
        if (tw >= t0 && tw <= t1) {
            t1 = tw;
            hit = 1;
        }
    }
    if (!W_HitTerrain(m, o, d, t0, t1, &t))
        return 0;
    if (t < t1)
        hit = 1;
    if (W_HitBridge(m, o, d, t0, &t))
        hit = 1;
    if (!hit)
        return 0;
    for (i = 0; i < 3; i++)
        out[i] = (float)(o[i] + d[i] * t);
    return W_InMap(m, out[0], out[2]);
}

/* world.h */

int World_Install(void)
{
    static const struct { DWORD va; BYTE n, b[16]; } k[] = {
        /* the game's world -> screen */
        { 0x00B0ED2B, 5, { 0x05, 0x84, 0x00, 0x00, 0x00 } },
        { 0x00B0ED43, 8, { 0xF3, 0x0F, 0x10, 0x80, 0x04, 0x02, 0x00, 0x00 } },
        { 0x00B0EDFE, 8, { 0xF3, 0x0F, 0x2A, 0xB8, 0x24, 0x02, 0x00, 0x00 } },
        /* the game's cursor ray */
        { 0x00B1061E, 3, { 0x8B, 0x42, 0x4C } },
        { 0x00B1062F, 6, { 0xD8, 0xB0, 0x44, 0x01, 0x00, 0x00 } },
        { 0x00B106BA, 5, { 0x05, 0x04, 0x01, 0x00, 0x00 } },
        /* cursor -> ground: render +0x198, map size +0xE8/+0xEC */
        { 0x00926BFF, 11, { 0xA1, 0x9C, 0xE6, 0xE1, 0x00, 0x8B, 0x90, 0x98, 0x01, 0x00, 0x00 } },
        { 0x00926CA4, 11, { 0xA1, 0xF4, 0x86, 0xE1, 0x00, 0x8B, 0x90, 0xE8, 0x00, 0x00, 0x00 } },
        { 0x0042DD10, 9, { 0x51, 0xF3, 0x0F, 0x10, 0x05, 0x7C, 0xEA, 0xD8, 0x00 } },
        { 0x0042DD8F, 4, { 0x3B, 0xD5, 0x7D, 0x35 } },
        { 0x009785FB, 6, { 0x8B, 0x8E, 0xDC, 0x00, 0x00, 0x00 } },
        { 0x009092AF, 8, { 0xF3, 0x0F, 0x2A, 0x81, 0xF0, 0x02, 0x00, 0x00 } },
        /* the two functions we call */
        { F_BRIDGE, 15, { 0x83, 0xEC, 0x18, 0x53, 0x0F, 0x28, 0xC1, 0xF3, 0x0F, 0x5C, 0x81, 0x04, 0x03, 0x00, 0x00 } },
        { 0x009785BD, 3, { 0xC2, 0x04, 0x00 } },
        { F_SETPOS, 13, { 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x1D, 0xF4, 0x86, 0xE1, 0x00, 0x56, 0x8B, 0xF1 } },
        { 0x0091D941, 3, { 0xC2, 0x10, 0x00 } },
        { 0x008B1AB7, 12, { 0x8B, 0x52, 0x10, 0x6A, 0x01, 0x8D, 0x44, 0x24, 0x28, 0x50, 0xFF, 0xD2 } },
    };
    int i, bad = -1;
    if (s_state)
        return s_state > 0;
    s_state = -1;
    __try {
        for (i = 0; i < (int)(sizeof(k) / sizeof(k[0])) && bad < 0; i++)
            if (memcmp((const void *)k[i].va, k[i].b, k[i].n) != 0)
                bad = i;
        if (bad < 0 && (W_RD(VT_RTSCAM + 0x10) != F_SETPOS || W_RD(VT_SCRIPTCAM + 0x08) != 0x008FBAE0 ||
                        W_RDF(0x00CF6A98) != (float)TILE))
            bad = 99;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        bad = 98;
    }
    if (bad >= 0) {
        Log("  [skipped] World: screen <-> map (camera or map code does not match, check %d)", bad);
        return 0;
    }
    s_state = 1;
    Log("  [ok] World: screen <-> map (camera and terrain data, no patch)");
    return 1;
}

int World_Ready(void)
{
    WCam c;
    WMap m;
    int ok = 0;
    if (s_state != 1)
        return 0;
    __try {
        ok = W_GetCam(&c) && W_GetMap(&m);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    return ok;
}

int World_ToScreen(const float w[3], float *x, float *y)
{
    WCam c;
    float cx, cy, cw;
    int ok = 0;
    *x = *y = 0.0f;
    if (s_state != 1 || !W_In(w[0], -1e6, 1e6) || !W_In(w[1], -1e6, 1e6) || !W_In(w[2], -1e6, 1e6))
        return 0;
    __try {
        ok = W_GetCam(&c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok)
        return 0;
    cw = w[0] * c.vp[3] + w[1] * c.vp[7] + w[2] * c.vp[11] + c.vp[15];
    if (!(cw > c.nearZ))
        return 0;
    cx = w[0] * c.vp[0] + w[1] * c.vp[4] + w[2] * c.vp[8] + c.vp[12];
    cy = w[0] * c.vp[1] + w[1] * c.vp[5] + w[2] * c.vp[9] + c.vp[13];
    *x = c.l + c.w * 0.5f * (1.0f + cx / cw);
    *y = c.t + c.h * 0.5f * (1.0f - cy / cw);
    return 1;
}

int World_FromScreen(int x, int y, float w[3])
{
    WCam c;
    WMap m;
    int ok = 0;
    w[0] = w[1] = w[2] = 0.0f;
    if (s_state != 1)
        return 0;
    __try {
        ok = W_GetCam(&c) && W_GetMap(&m) &&
             x >= c.l && y >= c.t && x < c.l + c.w && y < c.t + c.h &&
             W_Pick(&c, &m, x + 0.5, y + 0.5, w);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (!ok)
        w[0] = w[1] = w[2] = 0.0f;
    return ok;
}

/* Terrain, or the water surface / bridge deck above it */
int World_Ground(float x, float z, float *y)
{
    WMap m;
    int ok = 0;
    *y = 0.0f;
    if (s_state != 1)
        return 0;
    __try {
        if (W_GetMap(&m) && W_InMap(&m, x, z)) {
            *y = (float)W_Surface(&m, x, z);
            ok = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    return ok;
}

int World_OnWater(float x, float z)
{
    WMap m;
    double b;
    int wet = 0;
    if (s_state != 1)
        return 0;
    __try {
        if (W_GetMap(&m) && W_InMap(&m, x, z))
            wet = W_Terrain(&m, x, z) < m.water && !(W_Bridge(&m, x, z, &b) && b > m.water);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wet = 0;
    }
    return wet;
}

int World_MapRect(float *x0, float *z0, float *x1, float *z1)
{
    WMap m;
    float r[4] = { 0 };
    int i, ok = 0;
    if (s_state == 1) {
        __try {
            if (W_GetMap(&m)) {
                for (i = 0; i < 4; i++)
                    r[i] = (float)(W_RDI(m.obj + 0x2F0 + i * 4) * TILE);
                ok = W_InMap(&m, r[0], r[1]) && W_InMap(&m, r[2], r[3]) && r[0] < r[2] && r[1] < r[3];
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = 0;
        }
    }
    *x0 = ok ? r[0] : 0.0f;
    *z0 = ok ? r[1] : 0.0f;
    *x1 = ok ? r[2] : 0.0f;
    *z1 = ok ? r[3] : 0.0f;
    return ok;
}

/* the camera that draws the picture (in a cutscene the cutscene's) */
int World_Camera(float pos[3], float dir[3])
{
    WCam c;
    int i, ok = 0;
    if (s_state == 1) {
        __try {
            ok = W_GetCam(&c);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = 0;
        }
    }
    for (i = 0; i < 3; i++) {
        pos[i] = ok ? c.ori[12 + i] : 0.0f;
        dir[i] = ok ? c.ori[8 + i] : 0.0f;
    }
    return ok;
}

typedef void (__fastcall *SetPosFn)(DWORD cam, DWORD edx, const float *pos, int keepHeight, int smooth, int noClamp);

static double W_Clamp(double v, double lo, double hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int W_LookAt(const float w[3])
{
    WMap m;
    DWORD h = W_Holder(), cam, sc;
    float pos[3];
    double yaw, pitch, up, down, dist, old, dx, dy, dz, flat;
    int i;
    if (!h || !W_GetMap(&m) || !W_InMap(&m, w[0], w[2]))
        return 0;
    cam = W_RD(h);
    if (W_RD(cam) != VT_RTSCAM || W_RD(VT_RTSCAM + 0x10) != F_SETPOS)
        return 0;
    sc = W_RD(W_SCRIPTCAM);
    if (W_Ptr(sc) && W_RD(sc) == VT_SCRIPTCAM && W_RDB(sc + 8))
        return 0;
    pitch = W_RDF(cam + 0xD0);
    yaw = W_RDF(cam + 0xD4);
    up = W_RDF(cam + 0x128);
    down = W_RDF(cam + 0x12C);
    if (!W_In(pitch, -4.0, 4.0) || !W_In(yaw, -100.0, 100.0) || !W_In(up, -4.0, 4.0) || !W_In(down, up, 4.0))
        return 0;
    for (i = 0; i < 4; i++)
        if (!W_In(W_RDF(cam + 0xF0 + i * 4), -5000.0, 50000.0))
            return 0;
    pitch = W_Clamp(pitch, 0.45, 1.3);
    if (pitch > down && down > 0.1)
        pitch = down;
    old = -1.0;
    for (i = 0; i < 5; i++) {
        dist = W_Clamp((W_RDF(cam + 0xB4) - w[1]) / tan(pitch), 1.0, 400.0);
        if (fabs(dist - old) < 0.5)
            break;
        if (i > 2)
            dist = (dist + old) * 0.5;
        old = dist;
        pos[0] = (float)W_Clamp(w[0] - sin(yaw) * dist, W_RDF(cam + 0xF0), W_RDF(cam + 0xF8));
        pos[1] = W_RDF(cam + 0xB4);
        pos[2] = (float)W_Clamp(w[2] - cos(yaw) * dist, W_RDF(cam + 0xF4), W_RDF(cam + 0xFC));
        ((SetPosFn)F_SETPOS)(cam, 0, pos, 1, 0, 0);
    }
    dx = w[0] - W_RDF(cam + 0xC4);
    dy = w[1] - W_RDF(cam + 0xC8);
    dz = w[2] - W_RDF(cam + 0xCC);
    flat = sqrt(dx * dx + dz * dz);
    if (flat > 1.0 && W_In(flat, 0.0, 1e5) && W_In(dy, -1e5, 1e5)) {
        *(volatile float *)(cam + 0xD0) = (float)W_Clamp(atan2(-dy, flat), up, down);
        *(volatile float *)(cam + 0xD4) = (float)atan2(dx, dz);
    }
    return 1;
}

int World_LookAt(const float w[3])
{
    int ok = 0;
    if (s_state != 1)
        return 0;
    __try {
        ok = W_LookAt(w);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    return ok;
}
