/* Test harness for world.c outside the game */
#include "../world.c"
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    printf("\n");
}

#define IMG_BASE 0x00400000
#define IMG_SIZE 0x00B20000
#define N 513
static const char *t_exe = "E:\\GOG\\World in Conflict - Complete Edition\\wic.exe";
static int t_fail;

static void Result(const char *name, int ok, const char *fmt, ...)
{
    va_list a;
    printf("RESULT %-34s %s  ", name, ok ? "ok" : "FAILED");
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    printf("\n");
    fflush(stdout);
    if (!ok)
        t_fail++;
}

/* fake game objects */
static DWORD o_render[0x200], o_world[0x40], o_cam[0x100], o_mr[0x40], o_map[0x140], o_player[0x4500], o_holder[0x60];
static DWORD o_rts[0x110], o_script[8];
static WORD hgtA[N * N], hgtB[N * N], coarse[2][256 * 256], lvl[2][512 * 512 * 2];
static DWORD gridCols[64], gridCells[64][64 * 4], gridTmp[64];

static float F(DWORD v) { float f; memcpy(&f, &v, 4); return f; }
static DWORD D(double v) { float f = (float)v; DWORD d; memcpy(&d, &f, 4); return d; }
static double Rnd(double lo, double hi) { return lo + (hi - lo) * ((rand() * 32768.0 + rand()) / (32768.0 * 32768.0)); }

static double Hill(double x, double z)
{
    double h = 30 + 14 * sin(x / 70) * cos(z / 95) + 9 * sin(x / 23 + z / 31) + 5 * cos(z / 11) * sin(x / 13);
    h += ((int)(x * 7 + z * 13) % 5) * 0.2;
    if (x > 900 && x < 1100 && z > 400 && z < 640)      /* steep ridge */
        h += 25 - fabs(x - 1000) / 4;
    return h < 0 ? 0 : h;
}

/* the game's height tracer: levels of maxima, each half the size */
static void Tracer(DWORD *t, WORD *h, WORD *store)
{
    int w = N - 1, i, x, z, sw;
    WORD *src, *dst = store;
    float tile = 3.0f;
    memset(t, 0, 0xFC);
    t[0] = (DWORD)h;
    t[1] = (DWORD)store;
    t[2] = 4;
    for (z = 0; z < w; z++)
        for (x = 0; x < w; x++)
            dst[z * w + x] = max(max(h[z * N + x], h[z * N + x + 1]), max(h[(z + 1) * N + x], h[(z + 1) * N + x + 1]));
    for (i = 0; i < 4; i++) {
        DWORD *l = t + 3 + 7 * i;
        l[0] = (DWORD)dst;
        l[1] = l[2] = w;
        l[3] = l[4] = D(1.0 / tile);
        l[5] = l[6] = D(tile);
        src = dst;
        sw = w;
        dst += w * w;
        w /= 2;
        tile *= 2;
        if (i < 3)
            for (z = 0; z < w; z++)
                for (x = 0; x < w; x++)
                    dst[z * w + x] = max(max(src[2 * z * sw + 2 * x], src[2 * z * sw + 2 * x + 1]),
                                         max(src[(2 * z + 1) * sw + 2 * x], src[(2 * z + 1) * sw + 2 * x + 1]));
    }
    t[0xEC / 4] = t[0xF0 / 4] = N;
    t[0xF4 / 4] = t[0xF8 / 4] = D(1536);
}

static void MapObject(float water)
{
    int i;
    memset(o_map, 0, sizeof(o_map));
    o_map[0x10 / 4] = D(water);
    o_map[0x18 / 4] = (DWORD)hgtA;
    o_map[0x1C / 4] = (DWORD)hgtB;
    o_map[0x38 / 4] = (DWORD)coarse[0];
    o_map[0x3C / 4] = (DWORD)coarse[1];
    o_map[0x40 / 4] = 256;
    o_map[0xD8 / 4] = o_map[0xDC / 4] = N;
    o_map[0xE0 / 4] = o_map[0xE4 / 4] = D(1539);
    o_map[0xE8 / 4] = o_map[0xEC / 4] = D(1536);
    Tracer(o_map + 0xF0 / 4, hgtA, lvl[0]);
    Tracer(o_map + 0x1EC / 4, hgtB, lvl[1]);
    o_map[0x2F0 / 4] = 34; o_map[0x2F4 / 4] = 45; o_map[0x2F8 / 4] = 478; o_map[0x2FC / 4] = 481;
    for (i = 0; i < 64; i++)
        gridCols[i] = (DWORD)gridCells[i];
    memset(gridCells, 0, sizeof(gridCells));
    o_map[0x300 / 4] = (DWORD)gridCols;
    o_map[0x304 / 4] = o_map[0x308 / 4] = D(-1000);
    o_map[0x30C / 4] = o_map[0x310 / 4] = D(62.5);
    o_map[0x314 / 4] = o_map[0x318 / 4] = D(0.016);
    o_map[0x31C / 4] = 64;
    o_map[0x320 / 4] = 0; o_map[0x324 / 4] = 64; o_map[0x328 / 4] = 0x80000040; o_map[0x32C / 4] = (DWORD)gridTmp;
}

static void Camera(double x, double y, double z, double pitch, double yaw, double fovDeg, int l, int t, int w, int h)
{
    double cp = cos(pitch), sp = sin(pitch), cy = cos(yaw), sy = sin(yaw), f = 2500, n = 1.5;
    double r[3] = { cy, 0, -sy }, u[3] = { sy * sp, cp, cy * sp }, d[3] = { sy * cp, -sp, cy * cp }, p[3] = { x, y, z };
    double V[4][4] = { 0 }, P[4][4] = { 0 }, s;
    int i, j, k;
    P[0][0] = 1 / tan(fovDeg * WLD_PI / 360);
    P[1][1] = P[0][0] * w / h;
    P[2][2] = f / (f - n); P[2][3] = 1; P[3][2] = -n * f / (f - n);
    for (i = 0; i < 3; i++) {
        V[i][0] = r[i]; V[i][1] = u[i]; V[i][2] = d[i];
        V[3][0] -= p[i] * r[i]; V[3][1] -= p[i] * u[i]; V[3][2] -= p[i] * d[i];
        o_cam[0x104 / 4 + i] = D(r[i]); o_cam[0x114 / 4 + i] = D(u[i]);
        o_cam[0x124 / 4 + i] = D(d[i]); o_cam[0x134 / 4 + i] = D(p[i]);
        o_rts[0xB0 / 4 + i] = o_rts[0xC4 / 4 + i] = D(p[i]);
    }
    V[3][3] = 1;
    o_cam[0x110 / 4] = o_cam[0x120 / 4] = o_cam[0x130 / 4] = 0; o_cam[0x140 / 4] = D(1);
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            for (s = 0, k = 0; k < 4; k++)
                s += V[i][k] * P[k][j];
            o_cam[0x84 / 4 + i * 4 + j] = D(s);
            o_cam[0x144 / 4 + i * 4 + j] = D(P[i][j]);
        }
    o_cam[0x204 / 4] = D(n); o_cam[0x208 / 4] = D(f);
    o_cam[0x220 / 4] = l; o_cam[0x224 / 4] = t; o_cam[0x228 / 4] = w; o_cam[0x22C / 4] = h;
    o_rts[0xBC / 4] = o_rts[0xD0 / 4] = D(pitch); o_rts[0xC0 / 4] = o_rts[0xD4 / 4] = D(yaw);
    o_rts[0x144 / 4] = o_rts[0x148 / 4] = D(fovDeg);
}

static void Globals(int W, int H)
{
    *(DWORD *)W_RENDER = (DWORD)o_render;
    o_render[0] = VT_RENDER; o_render[0x198 / 4] = (DWORD)o_world;
    o_world[0] = VT_WORLD; o_world[0x4C / 4] = (DWORD)o_cam;
    *(DWORD *)0x00E14724 = (DWORD)o_world;
    *(DWORD *)0x00E14FB4 = (DWORD)o_mr;
    o_mr[0x14 / 4] = W; o_mr[0x18 / 4] = H;
    *(DWORD *)W_MAP = (DWORD)o_map;
    *(DWORD *)W_PLAYER = (DWORD)o_player;
    o_player[0x1103C / 4] = (DWORD)o_holder;
    o_holder[0] = o_holder[1] = o_holder[2] = (DWORD)o_rts;
    *(DWORD *)W_SCRIPTCAM = (DWORD)o_script;
    o_script[0] = VT_SCRIPTCAM; o_script[2] = 0;
}

static void RtsCamera(void)
{
    memset(o_rts, 0, sizeof(o_rts));
    o_rts[0] = VT_RTSCAM;
    o_rts[0x68 / 4] = D(1.75); o_rts[0x6C / 4] = D(60);
    o_rts[0xF0 / 4] = D(104.3); o_rts[0xF4 / 4] = D(136.6); o_rts[0xF8 / 4] = D(1435); o_rts[0xFC / 4] = D(1443.6);
    o_rts[0x128 / 4] = D(-0.63); o_rts[0x12C / 4] = D(0.8);
}

/* the game's own functions noinline */
static float g_px, g_pz, g_res;
static const float *g_in;
static float g_out[4];
static DWORD g_fn, g_a1, g_al;

static __declspec(noinline) float Game_Terrain(const WORD *h, float x, float z)
{
    g_px = x; g_pz = z; g_a1 = (DWORD)h; g_fn = 0x0042DD10;
    __asm {
        push 513
        push g_pz
        movss xmm1, g_px
        mov edx, 513
        mov eax, g_a1
        call g_fn
        add esp, 8
        movss g_res, xmm0
    }
    return g_res;
}

static __declspec(noinline) int Game_ToScreen(const float w[3], float *nx, float *ny)
{
    g_in = w; g_a1 = (DWORD)o_world; g_fn = 0x00B0ECD0;
    g_out[0] = g_out[1] = 0;
    __asm {
        push esi
        push ebx
        push edi
        lea eax, g_out[8]
        push eax
        lea eax, g_out
        push eax
        mov ecx, g_in
        mov esi, g_a1
        call g_fn
        mov g_al, eax
        pop edi
        pop ebx
        pop esi
    }
    *nx = g_out[0];
    *ny = g_out[1];
    return (int)g_al;
}

static __declspec(noinline) int Game_Pick(float nx, float ny, float out[3])
{
    static float n[2];
    n[0] = nx; n[1] = ny;
    g_fn = 0x00926BE0; g_a1 = (DWORD)o_holder;
    g_out[0] = g_out[1] = g_out[2] = 0;
    __asm {
        push esi
        push ebx
        push edi
        lea eax, g_out
        push eax
        push g_a1
        lea eax, n
        call g_fn
        movzx eax, al
        mov g_al, eax
        pop edi
        pop ebx
        pop esi
    }
    memcpy(out, g_out, 12);
    return (int)g_al;
}

/* tests */

static double Dist(const float a[3], const float b[3])
{
    double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrt(x * x + y * y + z * z);
}

static void TestTerrain(const char *name)
{
    WMap m;
    double worst = 0, e;
    int i;
    char b[64];
    W_GetMap(&m);
    for (i = 0; i < 300000; i++) {
        float x = (float)Rnd(0, 1536), z = (float)Rnd(0, 1536);
        e = fabs(W_Terrain(&m, x, z) - Game_Terrain(hgtA, x, z));
        if (e > worst)
            worst = e;
    }
    sprintf(b, "%s: terrain height", name);
    Result(b, worst < 0.01, "300000 points, largest difference to 0x42DD10 %.5f m", worst);
}

static void TestScreen(const char *name, int W, int H)
{
    double worst = 0, e;
    int i, seen = 0, behind = 0, bad = 0;
    char b[64];
    for (i = 0; i < 200000; i++) {
        float w[3], nx, ny, x, y, depth;
        int g, o;
        w[0] = (float)Rnd(0, 1536); w[2] = (float)Rnd(0, 1536); w[1] = (float)Rnd(0, 120);
        if (i & 1) {
            w[0] = F(o_cam[0x134 / 4]) + (float)Rnd(-90, 90);
            w[2] = F(o_cam[0x13C / 4]) + (float)Rnd(-90, 90);
            w[1] = (float)Rnd(0, 50);
        }
        g = Game_ToScreen(w, &nx, &ny);
        o = World_ToScreen(w, &x, &y);
        depth = w[0] * F(o_cam[0x90 / 4]) + w[1] * F(o_cam[0xA0 / 4]) + w[2] * F(o_cam[0xB0 / 4]) + F(o_cam[0xC0 / 4]);
        if (g == -1) {
            behind++;
            if (o && depth > 3.01)
                bad++;
        } else if (g == 0 || g == -6) {                        /* on the screen */
            seen++;
            if (!o)
                bad++;
            e = max(fabs(x - nx * W), fabs(y - ny * H));
            if (e > worst)
                worst = e;
        } else if (o && x > (int)o_cam[0x220 / 4] + 0.01 && x < (int)o_cam[0x228 / 4] + (int)o_cam[0x220 / 4] - 0.01 &&
                   y > (int)o_cam[0x224 / 4] + 0.01 && y < (int)o_cam[0x22C / 4] + (int)o_cam[0x224 / 4] - 0.01) {
            bad++;
        }
    }
    sprintf(b, "%s: world -> screen", name);
    Result(b, worst < 0.05 && !bad && seen > 300, "%d on screen, largest difference to 0xB0ECD0 %.4f px; %d behind; %d disagree",
           seen, worst, behind, bad);
}

static void TestPick(const char *name, int W, int H, int bridges)
{
    WCam c;
    WMap m;
    int i, hit = 0, both = 0, onlyGame = 0, onlyOurs = 0, far1 = 0;
    double worst = 0, e, rel;
    char b[64];
    LARGE_INTEGER q0, q1, fr;
    double us = 0;
    W_GetCam(&c);
    W_GetMap(&m);
    QueryPerformanceFrequency(&fr);
    for (i = 0; i < 40000; i++) {
        float px = (float)(c.l + Rnd(0, c.w)), py = (float)(c.t + Rnd(0, c.h)), g[3], o[3] = { 0 };
        int rg, ro;
        /* 0xB105D0 adds the bar height after dividing by the projection */
        rg = Game_Pick(px / W, py / H, g);
        QueryPerformanceCounter(&q0);
        ro = W_Pick(&c, &m, px, py, o);
        QueryPerformanceCounter(&q1);
        us += (double)(q1.QuadPart - q0.QuadPart) * 1e6 / fr.QuadPart;
        if (rg && ro) {
            both++;
            e = Dist(g, o);
            {
                float a1, a2, b1, b2;
                World_ToScreen(g, &a1, &a2);
                World_ToScreen(o, &b1, &b2);
                rel = sqrt((a1 - b1) * (a1 - b1) + (a2 - b2) * (a2 - b2));
            }
            if (e > 0.25)
                far1++;
            else
                hit++;
            if (e <= 0.25 && rel > worst)
                worst = rel;
        } else if (rg)
            onlyGame++;
        else if (ro)
            onlyOurs++;
    }
    sprintf(b, "%s: screen -> ground", name);
    Result(b, both > 3000 && far1 * 100 < both && (onlyGame + onlyOurs) * 200 < both,
           "%d hits in both, %d within 0.25 m (max %.3f px), %d differ more, %d only game, %d only ours; %.1f us each%s",
           both, hit, worst, far1, onlyGame, onlyOurs, us / 40000, bridges ? " (with bridge)" : "");
}

static void TestRound(const char *name)
{
    int i, n = 0, good = 0, hidden = 0, bad = 0, close1 = 0;
    double worst = 0, e;
    char b[64];
    for (i = 0; i < 60000; i++) {
        float w[3], x, y, r[3], cam[3], dir[3], rx, ry;
        World_Camera(cam, dir);
        w[0] = cam[0] + (float)Rnd(-250, 250); w[2] = cam[2] + (float)Rnd(-250, 250);
        if (!World_Ground(w[0], w[2], &w[1]) || !World_ToScreen(w, &x, &y) ||
            !World_FromScreen((int)floor(x), (int)floor(y), r))
            continue;
        n++;
        e = Dist(w, r);
        World_ToScreen(r, &rx, &ry);
        if (fabs(rx - floor(x) - 0.5) > 0.05 || fabs(ry - floor(y) - 0.5) > 0.05)
            bad++;
        else if (Dist(r, cam) < Dist(w, cam) - 3.0)
            hidden++;
        else {
            good++;
            if (e < 0.5)
                close1++;
            if (e > worst)
                worst = e;
        }
    }
    sprintf(b, "%s: ground -> screen -> ground", name);
    Result(b, n > 500 && !bad && close1 * 100 > good * 75,
           "%d points: %d back (%d within 0.5 m, worst %.2f m at a grazing angle), %d hidden behind hills, %d on a wrong pixel",
           n, good, close1, worst, hidden, bad);
}

static void TestLookAt(const char *name)
{
    int i, n = 0, ok = 0, inside = 0, moved = 0, centre = 0;
    double worst = 0;
    char b[64];
    for (i = 0; i < 3000; i++) {
        float w[3];
        double px, py, pz, pi, ya, dx, dy, dz, dot, ang;
        RtsCamera();
        Camera(Rnd(150, 1400), Rnd(40, 100), Rnd(150, 1400), Rnd(-0.3, 1.1), Rnd(-3.1, 3.1), 93, 0, 0, 1920, 1080);
        o_rts[0x100 / 4] = D(Rnd(3, 60));
        o_rts[0x104 / 4] = 17;
        w[0] = (float)Rnd(102, 1434); w[2] = (float)Rnd(135, 1443);
        World_Ground(w[0], w[2], &w[1]);
        n++;
        if (!World_LookAt(w))
            continue;
        ok++;
        px = F(o_rts[0xB0 / 4]); py = F(o_rts[0xB4 / 4]); pz = F(o_rts[0xB8 / 4]);
        pi = F(o_rts[0xD0 / 4]); ya = F(o_rts[0xD4 / 4]);
        dx = w[0] - px; dy = w[1] - py; dz = w[2] - pz;
        dot = (sin(ya) * cos(pi) * dx - sin(pi) * dy + cos(ya) * cos(pi) * dz) / sqrt(dx * dx + dy * dy + dz * dz);
        ang = acos(min(1.0, dot)) * 180 / WLD_PI;
        if (ang < 25)
            inside++;
        if (ang < 2)
            centre++;
        if (ang > worst)
            worst = ang;
        if (o_rts[0x104 / 4] == 0xFFFFFFFF && o_rts[0xB0 / 4] == o_rts[0xC4 / 4] && px > 104 && px < 1435.1 && pz > 136 &&
            pz < 1443.7)
            moved++;
    }
    sprintf(b, "%s: camera to a point", name);
    Result(b, ok == n && moved == n && inside * 100 > n * 97,
           "%d of %d done by 0x91D7B0, %d within 2 degrees of the centre, %d within 25 (worst %.0f), %d inside the camera bounds",
           ok, n, centre, inside, worst, moved);
    o_script[2] = 1;
    {
        float w[3] = { 700, 30, 700 };
        Result("camera: cutscene holds it", World_LookAt(w) == 0, "refused");
    }
    o_script[2] = 0;
}

static DWORD br_obj[0x20], br_list[1];
static float br_vert[4][3] = { { -30, 0, -6 }, { 30, 0, -6 }, { 30, 0, 6 }, { -30, 0, 6 } };
static WORD br_idx[6] = { 0, 2, 1, 0, 3, 2 };
static float br_tri[2][8];

static void AddBridge(double x, double y, double z)
{
    int i, cx, cz;
    float *f = (float *)br_obj;
    memset(br_obj, 0, sizeof(br_obj));
    f[0x18 / 4] = (float)x; f[0x1C / 4] = (float)y; f[0x20 / 4] = (float)z;
    f[0x24 / 4] = 31; f[0x28 / 4] = 31 * 31;
    f[0x2C / 4] = -30; f[0x30 / 4] = -1; f[0x34 / 4] = -6; f[0x38 / 4] = 30; f[0x3C / 4] = 1; f[0x40 / 4] = 6;
    f[0x44 / 4] = f[0x54 / 4] = f[0x64 / 4] = 1;
    br_obj[0x6C / 4] = 2; br_obj[0x70 / 4] = (DWORD)br_vert; br_obj[0x74 / 4] = (DWORD)br_tri; br_obj[0x78 / 4] = (DWORD)br_idx;
    for (i = 0; i < 2; i++) {
        br_tri[i][2] = 31 * 31;
        br_tri[i][4] = -30; br_tri[i][5] = -6; br_tri[i][6] = 30; br_tri[i][7] = 6;
    }
    br_list[0] = (DWORD)br_obj;
    for (cx = (int)((x - 30 + 1000) / 62.5); cx <= (int)((x + 30 + 1000) / 62.5); cx++)
        for (cz = (int)((z - 6 + 1000) / 62.5); cz <= (int)((z + 6 + 1000) / 62.5); cz++) {
            gridCells[cx][cz * 4] = 1; gridCells[cx][cz * 4 + 1] = 1; gridCells[cx][cz * 4 + 3] = (DWORD)br_list;
        }
}

static int ReadBin(const char *dir, const char *name, void *buf, size_t n)
{
    char p[600];
    FILE *f;
    size_t got = 0;
    sprintf(p, "%s\\%s", dir, name);
    f = fopen(p, "rb");
    if (f) {
        got = fread(buf, 1, n, f);
        fclose(f);
    }
    return got == n;
}

static int RunTests(const char *snap)
{
    float a[3], b[3], x0, z0, x1, z1, y;
    int i, x, z;
    char nm[32];

    Result("install (real bytes of wic.exe)", World_Install() == 1, "");
    a[0] = a[1] = a[2] = 100;
    Result("main menu / nothing loaded", !World_ToScreen(a, &x0, &z0) && !World_FromScreen(10, 10, b) &&
           !World_Ground(100, 100, &y) && !World_MapRect(&x0, &z0, &x1, &z1) && !World_Camera(a, b) && !World_LookAt(a) &&
           !World_Ready(), "all functions say no");

    for (z = 0; z < N; z++)
        for (x = 0; x < N; x++)
            hgtA[z * N + x] = hgtB[z * N + x] = (WORD)(Hill(x * 3.0, z * 3.0) * 512);
    for (z = 0; z < 256; z++)
        for (x = 0; x < 256; x++)
            coarse[0][z * 256 + x] = coarse[1][z * 256 + x] = hgtA[2 * z * N + 2 * x];
    MapObject(18.0f);
    RtsCamera();
    Globals(1920, 1080);
    Camera(768, 75, 700, 0.75, -0.85, 93, 0, 0, 1920, 1080);

    Result("ready", World_Ready() == 1, "");
    World_MapRect(&x0, &z0, &x1, &z1);
    Result("map rectangle", x0 == 102 && z0 == 135 && x1 == 1434 && z1 == 1443, "%.0f %.0f .. %.0f %.0f", x0, z0, x1, z1);
    TestTerrain("made-up map");
    for (i = 0; i < 5; i++) {
        static const double cam[5][7] = { { 768, 75, 700, 0.75, -0.85, 93, 0 }, { 300, 55, 900, 0.3, 2.4, 89, 0 },
            { 1000, 95, 350, 1.1, 0.1, 95, 0 }, { 1400, 60, 1400, 0.05, -2.3, 60, 0 }, { 600, 90, 600, 0.6, 1.0, 70, 0 } };
        sprintf(nm, "camera %d", i + 1);
        Camera(cam[i][0], cam[i][1], cam[i][2], cam[i][3], cam[i][4], cam[i][5], 0, 0, 1920, 1080);
        TestScreen(nm, 1920, 1080);
        TestPick(nm, 1920, 1080, 0);
        TestRound(nm);
    }
    Camera(768, 75, 700, 0.75, -0.85, 93, 0, 140, 1920, 800);      /* letterbox bars */
    TestScreen("letterbox", 1920, 1080);
    TestRound("letterbox");
    Result("letterbox: click on the bar", !World_FromScreen(900, 60, b), "no point");
    Camera(768, 75, 700, -0.8, -0.85, 60, 0, 0, 1920, 1080);
    Result("sky", !World_FromScreen(960, 200, b), "no point");

    {
        WMap m;
        double h, top;
        int onDeck = 0, n = 0;
        W_GetMap(&m);
        top = W_Terrain(&m, 500, 480) + 30;
        AddBridge(500, top, 480);
        Result("bridge height (0x9784E0)", W_Bridge(&m, 510, 482, &h) && fabs(h - top) < 0.01 && !W_Bridge(&m, 510, 490, &h) &&
               World_Ground(510, 482, &y) && fabs(y - top) < 0.01 && World_Ground(510, 490, &y) && y < top - 3, "deck %.1f m", top);
        Camera(500, top + 45, 420, 0.65, 0.0, 70, 0, 0, 1920, 1080);
        TestPick("bridge", 1920, 1080, 1);
        for (i = 0; i < 4000; i++) {
            a[0] = (float)Rnd(472, 528); a[1] = (float)top; a[2] = (float)Rnd(475, 485);
            if (World_ToScreen(a, &x0, &y) && x0 > 0 && x0 < 1920 && y > 0 && y < 1080 && World_FromScreen((int)x0, (int)y, b)) {
                n++;
                if (Dist(a, b) < 0.5)
                    onDeck++;
            }
        }
        Result("point on the bridge", n > 500 && onDeck == n, "%d of %d", onDeck, n);
        memset(gridCells, 0, sizeof(gridCells));
    }
    TestLookAt("made-up map");

    Camera(768, 75, 700, 0.75, -0.85, 93, 0, 0, 1920, 1080);
    o_map[0x18 / 4] = 0x90000004;
    x = World_FromScreen(900, 900, b);
    z = World_Ground(700, 700, &y);
    o_map[0x18 / 4] = (DWORD)hgtA;
    Result("freed height field", !x && !z && b[0] == 0, "no crash");
    o_cam[0x84 / 4] = 0x7FC00000;
    Result("camera matrix is NaN", !World_ToScreen(a, &x0, &y), "refused");
    Camera(768, 75, 700, 0.75, -0.85, 93, 0, 0, 1920, 1080);
    *(DWORD *)W_RENDER = 0xDEADBEE0;
    Result("freed renderer", !World_ToScreen(a, &x0, &y) && !World_Camera(a, b), "no crash");
    *(DWORD *)W_RENDER = (DWORD)o_render;
    Result("point far away / NaN", !World_Ground(-5, 100, &y) && !World_Ground(F(0x7FC00000), 3, &y), "refused");

    if (snap && ReadBin(snap, "heights.bin", hgtA, sizeof(hgtA)) && ReadBin(snap, "heightsB.bin", hgtB, sizeof(hgtB)) &&
        ReadBin(snap, "coarse38.bin", coarse[0], sizeof(coarse[0])) && ReadBin(snap, "coarse3c.bin", coarse[1], sizeof(coarse[1]))) {
        static DWORD mo[0x100];
        ReadBin(snap, "mapobj.bin", mo, 0x400);
        MapObject(F(mo[0x10 / 4]));
        ReadBin(snap, "camera.bin", o_cam, 0x240);
        ReadBin(snap, "rtscam.bin", o_rts, 0x400);
        o_mr[0x14 / 4] = o_cam[0x228 / 4];
        o_mr[0x18 / 4] = o_cam[0x22C / 4];
        World_Camera(a, b);
        printf("real map: camera %.1f %.1f %.1f, looking %.3f %.3f %.3f, screen %ux%u\n", a[0], a[1], a[2], b[0], b[1], b[2],
               o_mr[0x14 / 4], o_mr[0x18 / 4]);
        TestTerrain("real map");
        TestScreen("real map", o_mr[0x14 / 4], o_mr[0x18 / 4]);
        TestPick("real map", o_mr[0x14 / 4], o_mr[0x18 / 4], 0);
        TestRound("real map");
        TestLookAt("real map");
    } else
        printf("no snapshot of a real map given\n");
    printf(t_fail ? "%d FAILED\n" : "ALL PASSED\n", t_fail);
    return t_fail != 0;
}

/* loading the exe file / second process */

static int MapExe(const char *path)
{
    FILE *f = fopen(path, "rb");
    BYTE *d;
    long n;
    IMAGE_NT_HEADERS32 *nt;
    IMAGE_SECTION_HEADER *s;
    int i;
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = malloc(n);
    if (fread(d, 1, n, f) != (size_t)n)
        return 0;
    fclose(f);
    nt = (IMAGE_NT_HEADERS32 *)(d + ((IMAGE_DOS_HEADER *)d)->e_lfanew);
    s = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (s[i].VirtualAddress + s[i].SizeOfRawData <= IMG_SIZE)
            memcpy((void *)(IMG_BASE + s[i].VirtualAddress), d + s[i].PointerToRawData, s[i].SizeOfRawData);
    free(d);
    return 1;
}

int main(int argc, char **argv)
{
    char self[MAX_PATH], cmd[2048];
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD code = 99;
    int tries;
    if (argc > 1 && !strcmp(argv[1], "-child")) {
        if (!MapExe(argv[2])) {
            printf("SKIPPED: cannot read %s\n", argv[2]);
            return 2;
        }
        return RunTests(argc > 3 ? argv[3] : NULL);
    }
    GetModuleFileNameA(NULL, self, MAX_PATH);
    sprintf(cmd, "\"%s\" -child \"%s\"", self, argc > 1 ? argv[1] : t_exe);
    if (argc > 2)
        sprintf(cmd + strlen(cmd), " \"%s\"", argv[2]);
    for (tries = 0; tries < 20; tries++) {
        if (!CreateProcessA(self, cmd, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi))
            return 3;
        if (VirtualAllocEx(pi.hProcess, (void *)IMG_BASE, IMG_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) {
            ResumeThread(pi.hThread);
            WaitForSingleObject(pi.hProcess, INFINITE);
            GetExitCodeProcess(pi.hProcess, &code);
            return (int)code;
        }
        TerminateProcess(pi.hProcess, 0);
    }
    printf("SKIPPED: the address range of wic.exe is not free in this process\n");
    return 2;
}
