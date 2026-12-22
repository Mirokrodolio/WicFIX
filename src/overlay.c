/* menu renderer, D3D9 and D3D10 */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#pragma warning(push)
#pragma warning(disable : 4201)
#include <d3d9.h>
#include <d3d10.h>
#pragma warning(pop)
#include "cheatmod.h"
#include "ui.h"
#include "art.h"

/* own additions to ui.h (for cheats.c if it wants them) */
BOOL Ov_ScreenSize(int *W, int *H);
float Ui_ScrollFrac(int y);

/* look: colours (0xAARRGGBB) and sizes of draft A - tune here */
/* gradients, top -> bottom (baked into the atlas) */
enum { G_TITLE, G_SEL, G_BTN, G_BTN_HOT, G_BAR, G_ARMED, G_GO, G_GO_HOT, G_GREY,
       G_RUST, G_RUST_HOT, G_HEAD, G_STILL, G_STILL_HOT, G_ON, G_RED, G_GREEN, G_GOLD, G_N };
static const DWORD k_grad[G_N][2] = {
    { 0x8A442A, 0x2A1C17 },   /* title bar */
    { 0x6F3822, 0x241A17 },
    { 0x5D3020, 0x221916 },   /* action button */
    { 0x8A442A, 0x33211A },
    { 0x4A281C, 0x1D1715 },   /* quick bar button */
    { 0xA8542E, 0x4A2416 },
    { 0xF09A5C, 0xB4541E },
    { 0xFFB47C, 0xCC6A30 },
    { 0x4C4642, 0x2A2523 },   /* workspace: plain button */
    { 0x5A2716, 0x0D0503 },
    { 0xA4502D, 0x38150A },
    { 0x141415, 0x0A0A0B },
    { 0x242426, 0x101011 },
    { 0x3A3A3E, 0x1A1A1C },
    { 0x823A20, 0x3C180B },
    { 0x8E2C1A, 0x6B1E11 },
    { 0x4A7616, 0x37590F },
    { 0x8C6814, 0x6B4F0D }
};
C_ASSERT((int)G_GREY == (int)WG_GREY && (int)G_GO == (int)WG_GO && (int)G_GOLD == (int)WG_GOLD);
#define C_PANEL       0xFF0A0A0A
#define C_EDGE        0xFF000000
#define C_SHADOW_A    0xAA
#define C_TITLE_TOP   0xFFC98261
#define C_TITLE_SHINE 0x14FFFFFF
#define C_TITLE_SUB   0xFFE2CFC5
#define C_CLOSE       0xFFE8D6CC
#define C_WHITE       0xFFFFFFFF
#define C_STRIP       0xFF141414   /* status strip */
#define C_RUST_LINE   0xFF5A2E1E
#define C_STAT_LABEL  0xFFA8A8A8
#define C_AMBER       0xFFFFB878
#define C_ACCENT      0xFFE07A40
#define C_SIDE        0xFF0E0E0E
#define C_SIDE_LINE   0xFF2C2C2C
#define C_SECTION     0xFFB4785E
#define C_NAV         0xFFB4B4B4
#define C_NAV_NA      0xFF5E5E5E
#define C_HOT_BG      0xFF1F1F1F
#define C_ROW_HOT     0xFF262321
#define C_BADGE       0xFFC8662E
#define C_BADGE_TEXT  0xFF140C08
#define C_GROUP       0xFFD89A7C
#define C_ROW_A       0xFF101010
#define C_ROW_B       0xFF191919
#define C_NA          0xFF6E6E6E
#define C_TAG         0xFFB9A08F   /* "ab nächstem Start" */
#define C_OFF         0xFF9A9A9A   /* AUS, arrows */
#define C_BOX         0xFF050505
#define C_SW_EDGE     0xFF4A4A4A
#define C_SW_EDGE_ON  0xFFA85A34
#define C_SW_KNOB     0xFF6A6A6A
#define C_BOX_EDGE    0xFF3A3A3A
#define C_TRACK       0xFF3A3A3A
#define C_TICK        0xFF6A6A6A
#define C_BTN_EDGE    0xFF7E4A34
#define C_BTN_NA      0xFF1E1E1E
#define C_BTN_NA_EDGE 0xFF333333
#define C_KEY_EDGE    0xFF6A6A6A
#define C_KEY_BG      0xFF141414
#define C_KEY_TEXT    0xFFD4D4D4
#define C_STAR        0xFF5A5652
#define C_STAR_HOT    0xFFB8B0A8
#define C_INFO_BG     0xFF121212
#define C_INFO_LINE   0xFF3C3C3C
#define C_INFO_TEXT   0xFFD8CCC4
#define C_RISK        0xFFFF8A5C
#define C_HELP        0xFF8A8A8A
#define C_NOTE        0xFFA8A8A8
#define C_BAR_EDGE    0xFF7D4B36
#define C_SCROLL_BG   0xFF1A1A1A
#define C_SCROLL      0xFF5E5E5E
#define C_FLOAT_BG    0xF00A0A0A
#define C_FLOAT_SOLID 0xFF0A0A0A
#define C_STATUS_BG   0xC80A0A0A
#define C_LABEL_BG    0xC0080808
#define C_COVER       0xFF060606   /* between two missions */
#define C_OUTLINE     0xF0000000

#define PANEL_W   1000.0f
#define PANEL_H   716.0f
#define PANEL_X   176.0f
#define PANEL_Y   76.0f
#define HUD_X     194.0f
#define HUD_Y     10.0f
#define H_TITLE   58.0f
#define H_STAT    38.0f
#define H_INFO    101.0f
#define H_BAR     59.0f
#define SIDE_W    222.0f
#define SIDE_DOCK 252.0f
#define ROW_H     41.0f
#define HEAD_H    40.0f
#define CTL_W     268.0f
#define SLV_W     86.0f

/* fonts: em height in draft pixels, smallest size in real pixels */
enum { F_TITLE, F_ROW, F_INFO, F_VAL, F_TXT, F_KEY, F_SMALL, F_CHIP, F_HEAD, F_BIG, F_SUB, NF };   /* the last three */
static const float k_fpx[NF] = { 29, 20, 19, 18, 17, 16, 15, 13, 40, 72, 23 };
static const int k_fmin[NF] = { 17, 13, 13, 12, 12, 12, 11, 10, 20, 34, 14 };

/* font */
#define OV_FACE_GAME      L"Eurostile for Massive"
#define OV_FACE_FALLBACK  L"Tahoma"
#define OV_WEIGHT_GAME    FW_NORMAL
#define OV_WEIGHT_FALLBACK FW_BOLD
#define OV_LOOSE_FONT     "wicfix_font.ttf"
#define OV_SDF_NAME       "wic1.sdf"          /* next to wic.exe */
#define OV_SDF_FONT_OFF   0x11B68B5Bu
#define OV_SDF_FONT_LEN   92328u

#define G_RENDERER 0x00E14FB4    /* MR_Render* */
#define G_DEVREADY 0x00E1EEEA    /* byte: device usable */
#define G_DEV10    0x00E1F00C    /* ID3D10Device* */
#define FN_ADDRESCB 0x00A7F380

/* D3DX9 (d3dx9_33.dll, image base 0x400000) ID3DXFont vtbl 0x401778 */
typedef struct XFont9 XFont9;
typedef struct {
    HRESULT(WINAPI *QueryInterface)(XFont9 *, REFIID, void **);
    ULONG(WINAPI *AddRef)(XFont9 *);
    ULONG(WINAPI *Release)(XFont9 *);
    void *GetDevice, *GetDescA, *GetDescW, *GetTextMetricsA, *GetTextMetricsW;
    HDC(WINAPI *GetDC)(XFont9 *);                                                       /* 8 */
    void *GetGlyphData, *PreloadCharacters, *PreloadGlyphs, *PreloadTextA, *PreloadTextW, *DrawTextA;
    INT(WINAPI *DrawTextW)(XFont9 *, void *sprite, LPCWSTR text, INT count, LPRECT rect, DWORD format, DWORD color); /* 15 */
} XFont9Vtbl;
struct XFont9 { const XFont9Vtbl *v; };

typedef struct XSprite9 XSprite9;
typedef struct {
    HRESULT(WINAPI *QueryInterface)(XSprite9 *, REFIID, void **);
    ULONG(WINAPI *AddRef)(XSprite9 *);
    ULONG(WINAPI *Release)(XSprite9 *);
    void *GetDevice, *GetTransform;                                                     /* 3, 4 */
    HRESULT(WINAPI *SetTransform)(XSprite9 *, const float *matrix);                     /* 5 */
    void *SetWorldViewRH, *SetWorldViewLH;                                              /* 6, 7 */
    HRESULT(WINAPI *Begin)(XSprite9 *, DWORD flags);                                    /* 8 */
    HRESULT(WINAPI *Draw)(XSprite9 *, IDirect3DTexture9 *tex, const RECT *src, const float *center,
                          const float *pos, DWORD color);                               /* 9 */
    void *Flush;                                                                        /* 10 */
    HRESULT(WINAPI *End)(XSprite9 *);                                                   /* 11 */
} XSprite9Vtbl;
struct XSprite9 { const XSprite9Vtbl *v; };
#define XSPRITE_ALPHABLEND 0x10

typedef HRESULT(WINAPI *CreateFont9_t)(IDirect3DDevice9 *, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD,
                                       LPCWSTR, XFont9 **);
typedef HRESULT(WINAPI *CreateSprite9_t)(IDirect3DDevice9 *, XSprite9 **);

/* D3DX10 (d3dx10_33.dll, image base 0x400000) ID3DX10Font vtbl 0x402140 */
typedef struct { float r, g, b, a; } XColor;
typedef struct XFont10 XFont10;
typedef struct {
    HRESULT(WINAPI *QueryInterface)(XFont10 *, REFIID, void **);
    ULONG(WINAPI *AddRef)(XFont10 *);
    ULONG(WINAPI *Release)(XFont10 *);
    void *GetDevice, *GetDescA, *GetDescW, *GetTextMetricsA, *GetTextMetricsW;
    HDC(WINAPI *GetDC)(XFont10 *);                                                      /* 8 */
    void *GetGlyphData, *PreloadCharacters, *PreloadGlyphs, *PreloadTextA, *PreloadTextW, *DrawTextA;
    INT(WINAPI *DrawTextW)(XFont10 *, void *sprite, LPCWSTR text, INT count, LPRECT rect, UINT format, XColor color); /* 15 */
} XFont10Vtbl;
struct XFont10 { const XFont10Vtbl *v; };

typedef struct {               /* D3DX10_SPRITE */
    float world[16];           /* +0x00 D3DXMATRIX */
    float u, v, du, dv;        /* +0x40 TexCoord, +0x48 TexSize */
    XColor color;              /* +0x50 ColorModulate */
    ID3D10ShaderResourceView *tex; /* +0x60 */
    UINT texIndex;             /* +0x64 */
} XSpriteItem10;
C_ASSERT(sizeof(XSpriteItem10) == 0x68);

typedef struct XSprite10 XSprite10;
typedef struct {
    HRESULT(WINAPI *QueryInterface)(XSprite10 *, REFIID, void **);
    ULONG(WINAPI *AddRef)(XSprite10 *);
    ULONG(WINAPI *Release)(XSprite10 *);
    HRESULT(WINAPI *Begin)(XSprite10 *, UINT flags);                                    /* 3 */
    void *DrawSpritesBuffered, *Flush;                                                  /* 4, 5 */
    HRESULT(WINAPI *DrawSpritesImmediate)(XSprite10 *, const XSpriteItem10 *, UINT count, UINT stride, UINT flags); /* 6 */
    HRESULT(WINAPI *End)(XSprite10 *);                                                  /* 7 */
    void *GetViewTransform;                                                             /* 8 */
    HRESULT(WINAPI *SetViewTransform)(XSprite10 *, const float *matrix);                /* 9 */
    void *GetProjectionTransform;                                                       /* 10 */
    HRESULT(WINAPI *SetProjectionTransform)(XSprite10 *, const float *matrix);          /* 11 */
} XSprite10Vtbl;
struct XSprite10 { const XSprite10Vtbl *v; };

typedef HRESULT(WINAPI *CreateFont10_t)(ID3D10Device *, INT, UINT, UINT, UINT, BOOL, UINT, UINT, UINT, UINT, LPCWSTR,
                                        XFont10 **);
typedef HRESULT(WINAPI *CreateSprite10_t)(ID3D10Device *, UINT, XSprite10 **);
typedef HRESULT(WINAPI *MaskAll_t)(D3D10_STATE_BLOCK_MASK *);
typedef HRESULT(WINAPI *CreateSB_t)(ID3D10Device *, D3D10_STATE_BLOCK_MASK *, ID3D10StateBlock **);

/* gdi32 (resolved at run time; the DLL links only kernel32 + user32) */
typedef HANDLE(WINAPI *AddFontMem_t)(PVOID, DWORD, PVOID, DWORD *);
typedef int(WINAPI *GetTextFace_t)(HDC, int, LPWSTR);
typedef HDC(WINAPI *CreateCompatibleDC_t)(HDC);
typedef BOOL(WINAPI *DeleteDC_t)(HDC);
typedef HFONT(WINAPI *CreateFontW_t)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
typedef HGDIOBJ(WINAPI *SelectObject_t)(HDC, HGDIOBJ);
typedef BOOL(WINAPI *DeleteObject_t)(HGDIOBJ);
typedef DWORD(WINAPI *GetGlyphOutlineW_t)(HDC, UINT, UINT, LPGLYPHMETRICS, DWORD, LPVOID, const MAT2 *);
typedef BOOL(WINAPI *GetTextMetricsW_t)(HDC, LPTEXTMETRICW);
typedef DWORD(WINAPI *GetKerningPairsW_t)(HDC, DWORD, LPKERNINGPAIR);

static CreateFont9_t p_CreateFont9;
static CreateSprite9_t p_CreateSprite9;
static CreateFont10_t p_CreateFont10;
static CreateSprite10_t p_CreateSprite10;
static MaskAll_t p_MaskAll;
static CreateSB_t p_CreateSB;

static XSprite9 *g_sp9;
static IDirect3DTexture9 *g_tex9;   /* the atlas */
static XFont9 *g_f9[NF];            /* text-only fallback */
static void *g_dev9;
static int g_panel9;

static XSprite10 *g_sp10;
static ID3D10Texture2D *g_tex10;
static ID3D10ShaderResourceView *g_srv10;
static XFont10 *g_f10[NF];
static ID3D10BlendState *g_bs10;
static ID3D10RasterizerState *g_rs10;
static ID3D10StateBlock *g_sb;
static void *g_dev10;
static int g_panel10;

static void *g_cbRenderer;
static int g_off9, g_off10;
static int g_frameErr;         /* exceptions in Menu_Frame */
static int g_textOnly;
static int g_scrW, g_scrH;

static float g_u = 1.0f;
static int g_bakeH;
static float g_bakeU;

/* small helpers */
static int Min(int a, int b) { return a < b ? a : b; }
static int Max(int a, int b) { return a > b ? a : b; }
static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static float MinF(float a, float b) { return a < b ? a : b; }
static float MaxF(float a, float b) { return a > b ? a : b; }
static float ClampF(float v, float lo, float hi) { return v > lo ? (v < hi ? v : hi) : lo; }   /* NAN -> lo */
static int Finite(float v) { return v > -1e7f && v < 1e7f; }
static int S(float v) { return (int)(v * g_u + 0.5f); }
static int Line(void) { return Max(1, (int)(g_u + 0.35f)); }

static void Rel(void *pp)
{
    IUnknown **p = (IUnknown **)pp;
    if (*p) {
        (*p)->lpVtbl->Release(*p);
        *p = NULL;
    }
}

static XColor ToXColor(DWORD argb)
{
    XColor c;
    c.a = ((argb >> 24) & 0xFF) / 255.0f;
    c.r = ((argb >> 16) & 0xFF) / 255.0f;
    c.g = ((argb >> 8) & 0xFF) / 255.0f;
    c.b = (argb & 0xFF) / 255.0f;
    return c;
}

static DWORD Alpha(DWORD col, float a)
{
    return (col & 0x00FFFFFF) | (DWORD)((col >> 24) * ClampF(a, 0.0f, 1.0f) + 0.5f) << 24;
}

/* game font: load from wic1.sdf (or wicfix_font.ttf) into the process */
static WCHAR g_face[LF_FACESIZE];
static UINT g_weight;
static int g_fontDone;
static BYTE g_cov[65536 / 8];
static int g_covOK;

static DWORD BE16(const BYTE *p) { return (DWORD)p[0] << 8 | p[1]; }
static DWORD BE32(const BYTE *p) { return (DWORD)p[0] << 24 | (DWORD)p[1] << 16 | (DWORD)p[2] << 8 | p[3]; }

static BOOL SfntValid(const BYTE *f, DWORD n)
{
    DWORD magic, num, i;
    if (n < 12)
        return FALSE;
    magic = BE32(f);
    if (magic != 0x00010000 && magic != 0x74727565 /* 'true' */ && magic != 0x4F54544F /* 'OTTO' */)
        return FALSE;
    num = BE16(f + 4);
    if (!num || num > 64 || 12 + 16 * num > n)
        return FALSE;
    for (i = 0; i < num; i++) {
        const BYTE *e = f + 12 + 16 * i;
        DWORD off = BE32(e + 8), len = BE32(e + 12);
        if (off > n || len > n - off)
            return FALSE;
    }
    return TRUE;
}

static const BYTE *SfntTable(const BYTE *f, DWORD n, const char *tag, DWORD *len)   /* after SfntValid */
{
    DWORD num = BE16(f + 4), i;
    for (i = 0; i < num; i++) {
        const BYTE *e = f + 12 + 16 * i;
        if (!memcmp(e, tag, 4)) {
            *len = BE32(e + 12);
            return f + BE32(e + 8);
        }
    }
    return NULL;
}

static BOOL SfntFamily(const BYTE *f, DWORD n, WCHAR *out, int cap)
{
    DWORD len = 0, cnt, so, i, best = 0;
    const BYTE *t = SfntTable(f, n, "name", &len), *r, *s;
    int score = -1, k = 0;
    if (!t || len < 6)
        return FALSE;
    cnt = BE16(t + 2);
    so = BE16(t + 4);
    if (6 + 12 * cnt > len)
        return FALSE;
    for (i = 0; i < cnt; i++) {
        DWORD pid, eid, lid;
        int sc;
        r = t + 6 + 12 * i;
        pid = BE16(r);
        eid = BE16(r + 2);
        lid = BE16(r + 4);
        if (BE16(r + 6) != 1 || so + BE16(r + 10) + BE16(r + 8) > len)
            continue;
        sc = pid == 3 && eid <= 1 ? (lid == 0x409 ? 3 : 2) : pid == 1 && eid == 0 ? 1 : -1;
        if (sc > score) {
            score = sc;
            best = i;
        }
    }
    if (score < 0)
        return FALSE;
    r = t + 6 + 12 * best;
    s = t + so + BE16(r + 10);
    len = BE16(r + 8);
    if (BE16(r) == 3)
        for (; k + 1 < cap && (DWORD)(2 * k + 1) < len; k++)
            out[k] = (WCHAR)BE16(s + 2 * k);
    else
        for (; k + 1 < cap && (DWORD)k < len; k++)
            out[k] = s[k];
    out[k] = 0;
    return k > 0;
}

static void SfntCoverage(const BYTE *f, DWORD n)
{
    DWORD len = 0, num, i, sub = 0, sl, segs, k, c;
    const BYTE *t = SfntTable(f, n, "cmap", &len), *s, *ends, *starts, *deltas, *ros;
    if (!t || len < 4)
        return;
    num = BE16(t + 2);
    if (4 + 8 * num > len)
        return;
    for (i = 0; i < num; i++) {
        const BYTE *r = t + 4 + 8 * i;
        DWORD pid = BE16(r), eid = BE16(r + 2), off = BE32(r + 4);
        if (off > len || len - off < 16 || BE16(t + off) != 4)
            continue;
        if (pid == 3 && eid == 1) {
            sub = off;
            break;
        }
        if (pid == 0 && !sub)
            sub = off;
    }
    if (!sub)
        return;
    s = t + sub;
    sl = Min((int)BE16(s + 2), (int)(len - sub));
    segs = BE16(s + 6) / 2;
    if (16 + 8 * segs > sl)
        return;
    ends = s + 14;
    starts = ends + 2 * segs + 2;
    deltas = starts + 2 * segs;
    ros = deltas + 2 * segs;
    for (k = 0; k < segs; k++) {
        DWORD st = BE16(starts + 2 * k), en = BE16(ends + 2 * k), d = BE16(deltas + 2 * k), ro = BE16(ros + 2 * k);
        for (c = st; c <= en && c < 0xFFFF; c++) {
            DWORD g;
            if (!ro) {
                g = (c + d) & 0xFFFF;
            } else {
                DWORD at = (DWORD)(ros + 2 * k - s) + ro + 2 * (c - st);
                if (at + 2 > sl)
                    break;
                g = BE16(s + at);
                if (g)
                    g = (g + d) & 0xFFFF;
            }
            if (g)
                g_cov[c >> 3] |= (BYTE)(1 << (c & 7));
        }
    }
    g_covOK = 1;
}

static BYTE *ReadPart(const char *path, DWORD off, DWORD want, DWORD *got)   /* want 0 = whole file (<= 8 MB) */
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size, pos;
    BYTE *buf = NULL;
    DWORD rd = 0;
    *got = 0;
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    if (GetFileSizeEx(h, &size)) {
        if (!want) {
            if (size.QuadPart >= 1024 && size.QuadPart <= (8 << 20)) {
                want = (DWORD)size.QuadPart;
                off = 0;
            }
        } else if ((LONGLONG)off + want > size.QuadPart) {
            want = 0;
        }
        pos.QuadPart = off;
        if (want && SetFilePointerEx(h, pos, NULL, FILE_BEGIN))
            buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, want);
        if (buf && (!ReadFile(h, buf, want, &rd, NULL) || rd != want)) {
            HeapFree(GetProcessHeap(), 0, buf);
            buf = NULL;
        }
    }
    CloseHandle(h);
    if (buf)
        *got = want;
    return buf;
}

static BOOL TryFontMem(BYTE *buf, DWORD n, const WCHAR *mustFace, const char *what)
{
    WCHAR face[LF_FACESIZE];
    DWORD cnt = 0;
    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    AddFontMem_t add = gdi ? (AddFontMem_t)GetProcAddress(gdi, "AddFontMemResourceEx") : NULL;
    if (!SfntValid(buf, n) || !SfntFamily(buf, n, face, LF_FACESIZE)) {
        Log("Menu: font in %s invalid", what);
        return FALSE;
    }
    if (mustFace && lstrcmpW(face, mustFace)) {
        Log("Menu: font in %s is called '%ls', expected '%ls'", what, face, mustFace);
        return FALSE;
    }
    /* private to this process */
    if (!add || !add(buf, n, NULL, &cnt) || !cnt) {
        Log("Menu: AddFontMemResourceEx for %s failed", what);
        return FALSE;
    }
    lstrcpynW(g_face, face, LF_FACESIZE);
    g_weight = OV_WEIGHT_GAME;
    SfntCoverage(buf, n);
    Log("Menu: font '%ls' loaded from %s (%lu bytes, character table %s)", face, what, n, g_covOK ? "ok" : "missing");
    return TRUE;
}

static void EnsureFont(void)
{
    char path[MAX_PATH], *slash;
    BYTE *buf;
    DWORD n, len;
    BOOL ok = FALSE;
    if (g_fontDone)
        return;
    g_fontDone = 1;
    lstrcpyW(g_face, OV_FACE_FALLBACK);
    g_weight = OV_WEIGHT_FALLBACK;

    _snprintf(path, MAX_PATH, "%s%s", g_dir, OV_LOOSE_FONT);
    path[MAX_PATH - 1] = 0;
    buf = ReadPart(path, 0, 0, &n);
    if (buf) {
        ok = TryFontMem(buf, n, NULL, OV_LOOSE_FONT);
        HeapFree(GetProcessHeap(), 0, buf);
    }
    len = GetModuleFileNameA(NULL, path, MAX_PATH);
    slash = len && len < MAX_PATH - 16 ? strrchr(path, '\\') : NULL;
    if (!ok && slash) {
        lstrcpyA(slash + 1, OV_SDF_NAME);
        buf = ReadPart(path, OV_SDF_FONT_OFF, OV_SDF_FONT_LEN, &n);
        if (!buf)
            Log("Menu: %s not readable", OV_SDF_NAME);
        else if (n != OV_SDF_FONT_LEN || BE32(buf) != 0x00010000)
            Log("Menu: no TrueType font at the font position in %s", OV_SDF_NAME);
        else
            ok = TryFontMem(buf, n, OV_FACE_GAME, OV_SDF_NAME);
        if (buf)
            HeapFree(GetProcessHeap(), 0, buf);
    }
    if (!ok)
        Log("Menu: fallback font '%ls'", g_face);
}

static void LogFace(HDC dc, const char *api)
{
    WCHAR got[LF_FACESIZE];
    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    GetTextFace_t gtf = gdi ? (GetTextFace_t)GetProcAddress(gdi, "GetTextFaceW") : NULL;
    if (dc && gtf && gtf(dc, LF_FACESIZE, got) > 0)
        Log("Menu: %s font wanted '%ls', GDI uses '%ls'", api, g_face, got);
}
/* icons: SVG path data, viewBox 24 x 24, even-odd */
static const char *const k_icon[IC_COUNT] = {
    NULL,
    /* IC_STAR */ "M12 2l3 6.700 7.200.8-5.400 4.900 1.500 7.100L12 17.900l-6.300 3.600 1.500-7.100L1.800 9.500 9 8.700z",
    /* IC_CHUTE */ "M12 2.500C6.300 2.500 2.500 6 2.500 10.400h19C21.500 6 17.700 2.500 12 2.500zM3.200 11.500l6.600 6.500H11L9 11.500z"
                   "M20.800 11.500l-6.600 6.500H13l2-6.500zM9 18.600h6V22H9z",
    /* IC_TANK */ "M6 8.500h8l.6 1.300H23v1.700h-8l.6 2H4.600zM2.500 14.500h16.500l2.500 2.200-2 4.300H4.700L2 17.700z",
    /* IC_TARGET */ "M12 2a10 10 0 100 20 10 10 0 000-20zm0 2.400a7.600 7.600 0 110 15.200 7.600 7.600 0 010-15.200z"
                    "M12 7a5 5 0 100 10 5 5 0 000-10zm0 2.200a2.800 2.800 0 110 5.600 2.800 2.800 0 010-5.600z",
    /* IC_BURST */ "M12 2l2 5.500L19.500 5l-2 5.500L22.500 13l-5.200 1.200L19 20l-5-3-2 5-2-5-5 3 1.700-5.800L1.500 13l5-2.500"
                   "L4.500 5 10 7.500z",
    /* IC_EYE */ "M12 5C6.500 5 2.800 9.200 1.500 12c1.300 2.800 5 7 10.500 7s9.200-4.200 10.500-7C21.200 9.200 17.500 5 12 5z"
                 "m0 2.800a4.200 4.200 0 110 8.400 4.200 4.200 0 010-8.400zm0 2a2.200 2.200 0 100 4.400 2.200 2.200 0 000-4.400z",
    /* IC_CLOCK */ "M9.500 1.500h5v2h-5zM12 4.500a8.700 8.700 0 100 17.400 8.700 8.700 0 000-17.400z"
                   "m0 2.300a6.400 6.400 0 110 12.800 6.400 6.400 0 010-12.800zm-1 2v5.200h5v-2h-3V8.800z",
    /* IC_SHIELD */ "M12 1.600L21 4.800V11.400C21 16.900 17.400 20.700 12 22.600 6.600 20.700 3 16.900 3 11.400V4.800z"
                    "M12 4.500L5.600 6.800V11.400C5.600 15.500 8 18.200 12 19.800z",
    /* IC_PENCIL */ "M2.200 21.800l1.300-5.500L14.300 5.500l4.200 4.200L7.700 20.500zM15.700 4.100l1.700-1.700c.6-.6 1.500-.6 2.100 0"
                    "l2.100 2.100c.6.6.6 1.500 0 2.100L19.900 8.300z",
    /* IC_MONITOR */ "M1.800 3.500h20.400v13.800H1.800zM4.200 5.900v9h15.600v-9zM9.800 17.300h4.400v1.900h3.300v2.300H6.500v-2.300h3.300z",
    /* IC_CHIP */ "M7 1.500h2V5h2V1.500h2V5h2V1.500h2V5h2v2h3.500v2H19v2h3.500v2H19v2h3.500v2H19v2h-2v3.500h-2V19h-2v3.500h-2"
                  "V19H9v3.500H7V19H5v-2H1.500v-2H5v-2H1.500v-2H5V9H1.500V7H5V5h2zM8.500 8.500v7h7v-7z",
    /* IC_DOC */ "M5 2h9.500L19.500 7v15H5zm3 8v1.800h8.500V10zm0 4v1.800h8.500V14zm0 4v1.800h5.500V18z",
    /* IC_SLIDERS */ "M3 5h9V3h3v7h-3V7H3zm14 0h4v2h-4zM3 16h3v-2h3v7H6v-3H3zm8 0h10v2H11z",
    /* IC_INFO */ "M12 2a10 10 0 100 20 10 10 0 000-20zm-1.500 4h3v2.800h-3zm0 4.500h3V18h-3z",
    /* IC_CLOSE */ "M5 3l7 7 7-7 2 2-7 7 7 7-2 2-7-7-7 7-2-2 7-7-7-7z",
    /* IC_FLAG */ "M4.500 1.800H7v20.400H4.500zM8.400 3h12.400l-3.700 4.600 3.700 4.600H8.400z",
    /* IC_SPAWN */ "M9.900 1.500h4.200v5.800h3.800L12 14 6.100 7.300h3.800zM5.300 11.600C3 12.600 1.600 14.200 1.600 16 1.600 19.500 6.200 22.300 12 22.300"
                   "S22.400 19.500 22.400 16C22.400 14.200 21 12.600 18.700 11.600L17 13.500C18.700 14.200 19.700 15 19.700 16 19.700 18 16.200 19.700 12 19.700"
                   "S4.300 18 4.300 16C4.300 15 5.300 14.200 7 13.500z",
    /* IC_PIN */ "M12 1.200C7.700 1.200 4.300 4.600 4.300 8.900 4.300 14.500 12 22.800 12 22.800S19.700 14.500 19.700 8.900C19.700 4.600 16.300 1.200 12 1.200z"
                 "M12 5.800a3.100 3.100 0 110 6.200 3.100 3.100 0 010-6.200z",
    /* IC_PATH */ "M5 15.600a3.400 3.400 0 100 6.800 3.400 3.400 0 000-6.800zM19 1.600a3.400 3.400 0 100 6.800 3.400 3.400 0 000-6.800z"
                  "M9.300 17.800H15.200A2.500 2.500 0 0015.200 12.800H8.800A4.700 4.700 0 018.800 3.800H14.700V6.200H8.800A2.200 2.200 0 008.800 10.400H15.200"
                  "A4.900 4.900 0 0115.200 20.200H9.300z",
    /* IC_CURSOR */ "M5 2l14 11-6.500.800L16 21l-3 1.300-3.300-7.200L5 19z",
    /* IC_MAN */ "M12 2a4 4 0 110 8 4 4 0 010-8zM5 22v-5c0-3 3-5 7-5s7 2 7 5v5z",
    /* IC_TRUCK */ "M1 6h12.500v9H1zM15 9h4.800L23 12.800V15h-8zM6 15.800a2.700 2.700 0 110 5.400 2.700 2.700 0 010-5.400z"
                   "M18 15.800a2.700 2.700 0 110 5.400 2.700 2.700 0 010-5.400z",
    /* IC_HELI */ "M3 3.500h17v1.900h-7.500v2H14c4 0 7.500 3 7.500 6.600 0 1.300-1 2-2.200 2H11c-1.800 0-3.200-.800-4-2.400L5.900 11.500 1.500 10.500V7h1.700l1 2h6.300V5.400H3z"
                  "M9 18.500h9v1.900H9z",
    /* IC_GUN */ "M3.500 14.500L18.800 4l1.500 2.200L9.500 14.500zM2 15.800h13.500v2H2zM6 18.500a2.200 2.200 0 110 4.400 2.200 2.200 0 010-4.400z"
                 "M12 18.500a2.200 2.200 0 110 4.400 2.200 2.200 0 010-4.400z",
    /* IC_ZONE */ "M12 2a10 10 0 100 20 10 10 0 000-20zm0 3a7 7 0 110 14 7 7 0 010-14zM12 9a3 3 0 100 6 3 3 0 000-6z",
    /* IC_MSG */ "M3 4h18v12H10l-5 5v-5H3z",
    /* IC_CUP */ "M6 3h12v2h4c0 5-2 7-5 7.500-1 1.500-2 2.500-3.500 3V19H17v2H7v-2h3.500v-3.500C9 15 8 14 7 12.500 4 12 2 10 2 5h4z",
    /* IC_ATTACK */ "M13 3h8v8h-3V8.200L8.500 17.700l1.500 1.500-2 2-5-5 2-2 1.400 1.500L15.800 6H13z",
    /* IC_WAVES */ "M2 5l7 7-7 7zM10 5l7 7-7 7zM18 5h3v14h-3z",
    /* IC_PLUS */ "M10 3h4v7h7v4h-7v7h-4v-7H3v-4h7z",
    /* IC_MINUS */ "M3 10h18v4H3z",
    /* IC_PLAY */ "M5 2.500L21 12 5 21.500z",
    /* IC_UNDO */ "M9.500 3v4.500H14C18.500 7.500 21.500 10.600 21.500 14.500S18.500 21.500 14 21.500H6v-3h8c2.700 0 4.500-1.700 4.500-4S16.700 10.500 14 10.500H9.500V15L2.500 9z",
    /* IC_CHECK */ "M3.500 12.500L6 10l4 4L18.500 5 21 7.500 10 19z",
    /* IC_SKULL */ "M12 2C6.500 2 3 5.700 3 10.500c0 3 1.400 5 3.500 6.300V21h11v-4.200c2.100-1.300 3.500-3.300 3.500-6.300C21 5.700 17.500 2 12 2z"
                   "M8.300 8.500a2.200 2.200 0 110 4.400 2.200 2.200 0 010-4.400zM15.700 8.500a2.200 2.200 0 110 4.400 2.200 2.200 0 010-4.400z"
};
/* shapes that are not icons, same box */
static const char k_disc[] = "M12 0a12 12 0 100 24 12 12 0 000-24z";
static const char k_ring[] = "M12 0a12 12 0 100 24 12 12 0 000-24zm0 1.800a10.200 10.200 0 110 20.400 10.200 10.200 0 010-20.400z";
static const char k_triL[] = "M18 4v16L6 12z";
static const char k_triR[] = "M6 4v16l12-8z";

typedef struct { float x0, y0, x1, y1; } Edge;
static Edge g_ed[1400];
static int g_ned;

static void AddEdge(float x0, float y0, float x1, float y1)
{
    if (y0 == y1 || g_ned >= (int)(sizeof(g_ed) / sizeof(g_ed[0])))
        return;
    g_ed[g_ned].x0 = x0;
    g_ed[g_ned].y0 = y0;
    g_ed[g_ned].x1 = x1;
    g_ed[g_ned++].y1 = y1;
}

static const char *SkipSep(const char *p)
{
    while (*p == ' ' || *p == ',')
        p++;
    return p;
}

static int IsNum(char c) { return (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.'; }

static const char *Num(const char *p, float *v)
{
    float r = 0.0f, f = 0.1f;
    int neg = 0;
    p = SkipSep(p);
    if (*p == '-' || *p == '+')
        neg = *p++ == '-';
    for (; *p >= '0' && *p <= '9'; p++)
        r = r * 10.0f + (*p - '0');
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++, f *= 0.1f)
            r += (*p - '0') * f;
    *v = neg ? -r : r;
    return p;
}

static const char *Flag(const char *p, int *v)
{
    p = SkipSep(p);
    *v = *p == '1';
    return *p ? p + 1 : p;
}

static void Cubic(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3)
{
    float px = x0, py = y0;
    int i;
    for (i = 1; i <= 14; i++) {
        float t = i / 14.0f, s = 1.0f - t, a = s * s * s, b = 3 * s * s * t, c = 3 * s * t * t, d = t * t * t;
        float x = a * x0 + b * x1 + c * x2 + d * x3, y = a * y0 + b * y1 + c * y2 + d * y3;
        AddEdge(px, py, x, y);
        px = x;
        py = y;
    }
}

static void PathArc(float x0, float y0, float rx, float ry, float rot, int large, int sweep, float x1, float y1)   /* SVG F.6.5 */
{
    double ph = rot * 3.14159265358979 / 180.0, co = cos(ph), si = sin(ph);
    double dx = (x0 - x1) * 0.5, dy = (y0 - y1) * 0.5, xp = co * dx + si * dy, yp = -si * dx + co * dy;
    double a = fabs(rx), b = fabs(ry), l, k, cxp, cyp, cx, cy, t0, t1, px = x0, py = y0;
    int i, n;
    if (a < 1e-6 || b < 1e-6 || (x0 == x1 && y0 == y1)) {
        AddEdge(x0, y0, x1, y1);
        return;
    }
    l = xp * xp / (a * a) + yp * yp / (b * b);
    if (l > 1.0) {
        a *= sqrt(l);
        b *= sqrt(l);
    }
    k = (a * a * b * b - a * a * yp * yp - b * b * xp * xp) / (a * a * yp * yp + b * b * xp * xp);
    k = k > 0.0 ? sqrt(k) : 0.0;
    if (large == sweep)
        k = -k;
    cxp = k * a * yp / b;
    cyp = -k * b * xp / a;
    cx = co * cxp - si * cyp + (x0 + x1) * 0.5;
    cy = si * cxp + co * cyp + (y0 + y1) * 0.5;
    t0 = atan2((yp - cyp) / b, (xp - cxp) / a);
    t1 = atan2((-yp - cyp) / b, (-xp - cxp) / a);
    if (sweep && t1 < t0)
        t1 += 2 * 3.14159265358979;
    if (!sweep && t1 > t0)
        t1 -= 2 * 3.14159265358979;
    n = 2 + (int)(fabs(t1 - t0) * 9.0);
    for (i = 1; i <= n; i++) {
        double t = t0 + (t1 - t0) * i / n, u = a * cos(t), v = b * sin(t);
        double x = i == n ? x1 : cx + co * u - si * v, y = i == n ? y1 : cy + si * u + co * v;
        AddEdge((float)px, (float)py, (float)x, (float)y);
        px = x;
        py = y;
    }
}

/* SVG path -> g_ed */
static void PathEdges(const char *p)
{
    float x = 0, y = 0, mx = 0, my = 0, cx = 0, cy = 0, a, b, c, d, e, f;
    char cmd = 0, up, last = 0;
    g_ned = 0;
    for (p = SkipSep(p); *p; p = SkipSep(p)) {
        int rel;
        if (!IsNum(*p))
            cmd = *p++;
        else if (cmd == 'M')
            cmd = 'L';
        else if (cmd == 'm')
            cmd = 'l';
        rel = cmd >= 'a';
        up = (char)(rel ? cmd - 32 : cmd);
        switch (up) {
        case 'M':
        case 'L':
            p = Num(Num(p, &a), &b);
            if (rel) {
                a += x;
                b += y;
            }
            if (up == 'M') {
                AddEdge(x, y, mx, my);
                mx = a;
                my = b;
            } else {
                AddEdge(x, y, a, b);
            }
            x = a;
            y = b;
            break;
        case 'H':
            p = Num(p, &a);
            x = rel ? x + a : a;
            break;
        case 'V':
            p = Num(p, &b);
            b = rel ? y + b : b;
            AddEdge(x, y, x, b);
            y = b;
            break;
        case 'C':
        case 'S':
            if (up == 'C') {
                p = Num(Num(p, &a), &b);
                if (rel) {
                    a += x;
                    b += y;
                }
            } else {
                a = last == 'C' || last == 'S' ? 2 * x - cx : x;
                b = last == 'C' || last == 'S' ? 2 * y - cy : y;
            }
            p = Num(Num(Num(Num(p, &c), &d), &e), &f);
            if (rel) {
                c += x;
                d += y;
                e += x;
                f += y;
            }
            Cubic(x, y, a, b, c, d, e, f);
            cx = c;
            cy = d;
            x = e;
            y = f;
            break;
        case 'A': {
            int lg, sw;
            p = Num(Num(Num(p, &a), &b), &c);
            p = Flag(Flag(p, &lg), &sw);
            p = Num(Num(p, &e), &f);
            if (rel) {
                e += x;
                f += y;
            }
            PathArc(x, y, a, b, c, lg, sw, e, f);
            x = e;
            y = f;
            break;
        }
        case 'Z':
            AddEdge(x, y, mx, my);
            x = mx;
            y = my;
            break;
        default:
            return;
        }
        last = up;
    }
    AddEdge(x, y, mx, my);
}

/* Even-odd fill of g_ed into an alpha bitmap of w x h */
static void Raster(BYTE *dst, int pitch, int w, int h, float sx, float sy)
{
    enum { SUB = 16 };
    static float cov[300];
    float xs[64];
    int y, k, i, j, n;
    if (w > 299)
        w = 299;
    for (y = 0; y < h; y++) {
        ZeroMemory(cov, (size_t)(w + 1) * sizeof(float));
        for (k = 0; k < SUB; k++) {
            float yy = (y + (k + 0.5f) / SUB) / sy;
            for (i = n = 0; i < g_ned && n < 64; i++) {
                const Edge *e = &g_ed[i];
                if ((e->y0 <= yy) != (e->y1 <= yy)) {
                    float v = (e->x0 + (e->x1 - e->x0) * (yy - e->y0) / (e->y1 - e->y0)) * sx;
                    for (j = n++; j > 0 && xs[j - 1] > v; j--)
                        xs[j] = xs[j - 1];
                    xs[j] = v;
                }
            }
            for (i = 0; i + 1 < n; i += 2) {
                float a = ClampF(xs[i], 0.0f, (float)w), b = ClampF(xs[i + 1], 0.0f, (float)w);
                int ia = (int)a, ib = (int)b;
                if (ia == ib) {
                    cov[ia] += b - a;
                } else {
                    cov[ia] += ia + 1 - a;
                    for (j = ia + 1; j < ib; j++)
                        cov[j] += 1.0f;
                    cov[ib] += b - ib;
                }
            }
        }
        for (i = 0; i < w; i++)
            dst[y * pitch + i] = (BYTE)Clamp((int)(cov[i] * 255.0f / SUB + 0.5f), 0, 255);
    }
}

/* atlas */
typedef struct { float x, y, w, h; } Src;
typedef struct { short x, y, w, h, ox, oy, adv; } Glyph;

static const WCHAR k_extra[] = { 0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026,
                                 0x2039, 0x203A, 0x20AC, 0x2122, 0x0152, 0x0153, 0x0160, 0x0161, 0x0178, 0x017D, 0x017E };
#define NEXTRA ((int)(sizeof(k_extra) / sizeof(k_extra[0])))
#define NG     (95 + 96 + NEXTRA)

enum { Z_NAV, Z_MARK, Z_SEL, Z_BIG, NZ };
static const float k_zpx[NZ] = { 22, 19, 25, 36 };
enum { T_WHITE, T_RAMP, T_RAMP_L, T_RAMP_D, T_RAMP_U, T_SHADOW, T_TRI_L, T_TRI_R, T_STAR, T_CLOSE, T_DEL, T_DISC, T_RING, T_DISC_SEL, T_RING_SEL,
       T_LINE, T_LINE_SEL, T_LINE_BG, T_N };

static BYTE *g_al;
static int g_aw, g_ah;         /* its size */
static int g_shX, g_shY, g_shH;   /* shelf packer */
static Src g_gradSrc[G_N], g_tile[T_N], g_ico[IC_COUNT][NZ];
static Glyph g_gl[NF][NG];
static signed char g_kern[NF][NG][NG];
static BYTE g_have[NG];
static int g_fh[NF], g_asc[NF], g_cap[NF];
#define ATLAS_MAXH 4096
#define GRAD_T     64
#define SHADOW_T   48

static int Alloc(int w, int h, int *x, int *y)
{
    if (g_shX + w + 1 > g_aw) {
        g_shX = 1;
        g_shY += g_shH + 1;
        g_shH = 0;
    }
    if (w + 2 > g_aw || g_shY + h + 1 > ATLAS_MAXH)
        return 0;
    *x = g_shX;
    *y = g_shY;
    g_shX += w + 1;
    g_shH = Max(g_shH, h);
    return 1;
}

static int BakePath(const char *path, int w, int h, Src *out)
{
    int x, y;
    if (!Alloc(w, h, &x, &y))
        return 0;
    PathEdges(path);
    Raster(g_al + y * g_aw + x, g_aw, w, h, w / 24.0f, h / 24.0f);
    out->x = (float)x;
    out->y = (float)y;
    out->w = (float)w;
    out->h = (float)h;
    return 1;
}

static int BakeLine(float width, Src *out)
{
    int h = (int)width + 3, x, y, i, k;
    if (!Alloc(4, h, &x, &y))
        return 0;
    for (i = 0; i < h; i++) {
        float d = (float)fabs(i + 0.5f - h * 0.5f), a = ClampF(width * 0.5f + 0.5f - d, 0.0f, 1.0f);
        for (k = 0; k < 4; k++)
            g_al[(y + i) * g_aw + x + k] = (BYTE)(a * 255.0f + 0.5f);
    }
    out->x = x + 1.5f;
    out->y = (float)y;
    out->w = 1.0f;
    out->h = (float)h;
    return 1;
}

static int BakeTiles(void)
{
    int x, y, i, k, z, ok = 1;
    if (!Alloc(6, 6, &x, &y))
        return 0;
    for (i = 0; i < 36; i++)
        g_al[(y + i / 6) * g_aw + x + i % 6] = 255;
    g_tile[T_WHITE].x = x + 2.0f;
    g_tile[T_WHITE].y = y + 2.0f;
    g_tile[T_WHITE].w = g_tile[T_WHITE].h = 2.0f;
    for (i = 0; i < G_N; i++) {
        if (!Alloc(4, GRAD_T + 2, &x, &y))
            return 0;
        for (k = 0; k < 4 * (GRAD_T + 2); k++)
            g_al[(y + k / 4) * g_aw + x + k % 4] = 255;
        g_gradSrc[i].x = x + 1.0f;
        g_gradSrc[i].y = y + 1.0f;
        g_gradSrc[i].w = 2.0f;
        g_gradSrc[i].h = GRAD_T;
    }
    if (!Alloc(GRAD_T + 2, 4, &x, &y))
        return 0;
    for (k = 0; k < 4; k++)
        for (i = 0; i < GRAD_T + 2; i++)
            g_al[(y + k) * g_aw + x + i] = (BYTE)(Clamp(i - 1, 0, GRAD_T - 1) * 255 / (GRAD_T - 1));
    g_tile[T_RAMP].x = x + 1.0f;
    g_tile[T_RAMP].y = y + 1.0f;
    g_tile[T_RAMP].w = GRAD_T;
    g_tile[T_RAMP].h = 2.0f;
    for (z = T_RAMP_L; z <= T_RAMP_U; z++) {
        int rw = z == T_RAMP_L ? GRAD_T + 2 : 4, rh = z == T_RAMP_L ? 4 : GRAD_T + 2;
        if (!Alloc(rw, rh, &x, &y))
            return 0;
        for (k = 0; k < rh; k++)
            for (i = 0; i < rw; i++) {
                int v = Clamp((z == T_RAMP_L ? i : k) - 1, 0, GRAD_T - 1);
                g_al[(y + k) * g_aw + x + i] = (BYTE)((z == T_RAMP_D ? v : GRAD_T - 1 - v) * 255 / (GRAD_T - 1));
            }
        g_tile[z].x = x + 1.0f;
        g_tile[z].y = y + 1.0f;
        g_tile[z].w = rw - 2.0f;
        g_tile[z].h = rh - 2.0f;
    }
    if (!Alloc(2 * SHADOW_T, 2 * SHADOW_T, &x, &y))
        return 0;
    for (k = 0; k < 2 * SHADOW_T; k++)
        for (i = 0; i < 2 * SHADOW_T; i++) {
            float a = Min(i, 2 * SHADOW_T - 1 - i) / (SHADOW_T - 1.0f), b = Min(k, 2 * SHADOW_T - 1 - k) / (SHADOW_T - 1.0f);
            a = a * a * (3 - 2 * a);
            b = b * b * (3 - 2 * b);
            g_al[(y + k) * g_aw + x + i] = (BYTE)(a * b * 255.0f + 0.5f);
        }
    g_tile[T_SHADOW].x = (float)x;
    g_tile[T_SHADOW].y = (float)y;
    g_tile[T_SHADOW].w = g_tile[T_SHADOW].h = 2 * SHADOW_T;
    ok = ok && BakePath(k_triL, S(24), S(24), &g_tile[T_TRI_L]) && BakePath(k_triR, S(24), S(24), &g_tile[T_TRI_R]);
    ok = ok && BakePath(k_icon[IC_STAR], S(18), S(18), &g_tile[T_STAR]);
    ok = ok && BakePath(k_icon[IC_CLOSE], S(20), S(20), &g_tile[T_CLOSE]);
    ok = ok && BakePath(k_icon[IC_CLOSE], S(14), S(14), &g_tile[T_DEL]);
    ok = ok && BakePath(k_disc, S(32), S(32), &g_tile[T_DISC]) && BakePath(k_ring, S(32), S(32), &g_tile[T_RING]);
    ok = ok && BakePath(k_disc, S(40), S(40), &g_tile[T_DISC_SEL]) && BakePath(k_ring, S(40), S(40), &g_tile[T_RING_SEL]);
    ok = ok && BakeLine(MaxF(2.0f, 2.5f * g_u), &g_tile[T_LINE]) && BakeLine(MaxF(3.0f, 4.0f * g_u), &g_tile[T_LINE_SEL]);
    ok = ok && BakeLine(MaxF(4.0f, 6.0f * g_u), &g_tile[T_LINE_BG]);
    for (z = 0; z < NZ; z++)
        for (i = 1; i < IC_COUNT; i++)
            ok = ok && BakePath(k_icon[i], S(k_zpx[z]), S(k_zpx[z]), &g_ico[i][z]);
    return ok;
}

static void RowPixels(int y, DWORD *px)
{
    const BYTE *a = g_al + y * g_aw;
    int x, i, s;
    for (x = 0; x < g_aw; x++)
        px[x] = (DWORD)a[x] << 24 | 0x00FFFFFF;
    for (i = 0; i < G_N; i++) {
        int t = y - (int)g_gradSrc[i].y, gx = (int)g_gradSrc[i].x - 1;
        DWORD c = 0xFF000000;
        if (t < -1 || t > GRAD_T)
            continue;
        t = Clamp(t, 0, GRAD_T - 1);
        for (s = 0; s <= 16; s += 8) {
            int ca = (int)(k_grad[i][0] >> s & 0xFF), cb = (int)(k_grad[i][1] >> s & 0xFF);
            c |= (DWORD)((ca * (2 * GRAD_T - 1 - 2 * t) + cb * (2 * t + 1) + GRAD_T) / (2 * GRAD_T)) << s;
        }
        for (x = 0; x < 4; x++)
            px[gx + x] = c;
    }
}

static WCHAR Subst(WCHAR c)
{
    switch (c) {
    case 0x2190: case 0x25C0: case 0x25C4: case 0x2039: return L'<';
    case 0x2192: case 0x25B6: case 0x25BA: case 0x203A: return L'>';
    case 0x2191: case 0x25B2: return L'^';
    case 0x2193: case 0x25BC: return L'v';
    case 0x2013: case 0x2014: case 0x2022: case 0x00B7: case 0x2212: return L'-';
    case 0x2018: case 0x2019: case 0x201A: return L'\'';
    case 0x201C: case 0x201D: case 0x201E: return L'"';
    case 0x00D7: return L'x';
    default: return c <= 0x20 || c == 0x00A0 ? L' ' : L'?';
    }
}

static int Covered(WCHAR c) { return !g_covOK || (g_cov[c >> 3] & (1 << (c & 7))); }

static WCHAR GlyphChar(int i) { return (WCHAR)(i < 95 ? 0x20 + i : i < 191 ? 0xA0 + i - 95 : k_extra[i - 191]); }

static int GI(WCHAR c)
{
    int i = -1, k;
    if (c >= 0x20 && c <= 0x7E)
        return c - 0x20;
    if (c >= 0xA0 && c <= 0xFF) {
        i = 95 + c - 0xA0;
    } else if (c >= 0x100) {
        for (k = 0; k < NEXTRA && i < 0; k++)
            if (k_extra[k] == c)
                i = 191 + k;
    }
    return i >= 0 && g_have[i] ? i : Subst(c) - 0x20;
}

static BOOL BakeGlyphs(void)
{
    static const MAT2 id = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    CreateCompatibleDC_t ccdc;
    DeleteDC_t ddc;
    CreateFontW_t cf;
    SelectObject_t so;
    DeleteObject_t dob;
    GetGlyphOutlineW_t ggo;
    GetTextMetricsW_t gtm;
    GetKerningPairsW_t gkp;
    HDC dc;
    BYTE *buf;
    const DWORD cap = 64 * 1024;
    int f, i, ok = 1;
    if (!gdi)
        gdi = LoadLibraryA("gdi32.dll");
    if (!gdi)
        return FALSE;
    ccdc = (CreateCompatibleDC_t)GetProcAddress(gdi, "CreateCompatibleDC");
    ddc = (DeleteDC_t)GetProcAddress(gdi, "DeleteDC");
    cf = (CreateFontW_t)GetProcAddress(gdi, "CreateFontW");
    so = (SelectObject_t)GetProcAddress(gdi, "SelectObject");
    dob = (DeleteObject_t)GetProcAddress(gdi, "DeleteObject");
    ggo = (GetGlyphOutlineW_t)GetProcAddress(gdi, "GetGlyphOutlineW");
    gtm = (GetTextMetricsW_t)GetProcAddress(gdi, "GetTextMetricsW");
    gkp = (GetKerningPairsW_t)GetProcAddress(gdi, "GetKerningPairsW");
    if (!ccdc || !ddc || !cf || !so || !dob || !ggo || !gtm || !gkp || (dc = ccdc(NULL)) == NULL)
        return FALSE;
    buf = (BYTE *)HeapAlloc(GetProcessHeap(), 0, cap);
    for (i = 0; i < NG; i++)
        g_have[i] = (BYTE)(Covered(GlyphChar(i)) != 0);
    ZeroMemory(g_kern, sizeof(g_kern));
    for (f = 0; f < NF && buf && ok; f++) {
        HFONT font;
        HGDIOBJ old;
        TEXTMETRICW tm;
        DWORD n;
        g_fh[f] = Max(k_fmin[f], S(k_fpx[f]));
        font = cf(-g_fh[f], 0, 0, 0, (int)g_weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                  ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, g_face);
        if (!font) {
            ok = 0;
            break;
        }
        old = so(dc, font);
        g_asc[f] = gtm(dc, &tm) ? tm.tmAscent : g_fh[f];
        if (f == 0)
            LogFace(dc, "menu");
        for (i = 0; i < NG && ok; i++) {
            Glyph *g = &g_gl[f][i];
            GLYPHMETRICS gm;
            WCHAR c = GlyphChar(i);
            int x, y, r, k, pitch;
            ZeroMemory(g, sizeof(*g));
            if (!g_have[i])
                continue;
            n = ggo(dc, c, GGO_GRAY8_BITMAP, &gm, cap, buf, &id);
            if (n == GDI_ERROR) {
                n = ggo(dc, c, GGO_METRICS, &gm, 0, NULL, &id);
                if (n == GDI_ERROR) {
                    ok = i != 'H' - 0x20;
                    continue;
                }
                n = 0;
            }
            g->adv = gm.gmCellIncX;
            if (i == 'H' - 0x20)
                g_cap[f] = gm.gmptGlyphOrigin.y;
            if (!n || c == 0x20 || c == 0xA0)
                continue;
            if (g_al) {
                if (!Alloc((int)gm.gmBlackBoxX, (int)gm.gmBlackBoxY, &x, &y)) {
                    ok = 0;
                    break;
                }
                pitch = ((int)gm.gmBlackBoxX + 3) & ~3;
                for (r = 0; r < (int)gm.gmBlackBoxY; r++)
                    for (k = 0; k < (int)gm.gmBlackBoxX; k++)
                        g_al[(y + r) * g_aw + x + k] = (BYTE)Min(255, buf[r * pitch + k] * 255 / 64);
                g->x = (short)x;
                g->y = (short)y;
            }
            g->w = (short)gm.gmBlackBoxX;
            g->h = (short)gm.gmBlackBoxY;
            g->ox = (short)gm.gmptGlyphOrigin.x;
            g->oy = (short)gm.gmptGlyphOrigin.y;
        }
        n = gkp(dc, 0, NULL);
        if (n && n * sizeof(KERNINGPAIR) <= cap) {
            const KERNINGPAIR *kp = (const KERNINGPAIR *)buf;
            n = gkp(dc, n, (LPKERNINGPAIR)buf);
            for (; n; n--, kp++) {
                int a = GI(kp->wFirst), b = GI(kp->wSecond);
                if (GlyphChar(a) == kp->wFirst && GlyphChar(b) == kp->wSecond)
                    g_kern[f][a][b] = (signed char)Clamp(kp->iKernAmount, -60, 60);
            }
        }
        so(dc, old);
        dob(font);
    }
    if (buf)
        HeapFree(GetProcessHeap(), 0, buf);
    ddc(dc);
    return buf && ok;
}

static void FreeAtlas(void)
{
    if (g_al)
        VirtualFree(g_al, 0, MEM_RELEASE);
    g_al = NULL;
}

static BOOL Bake(int H)
{
    EnsureFont();
    FreeAtlas();
    g_bakeH = H;
    g_bakeU = g_u;
    g_aw = g_u <= 1.2f ? 1024 : 2048;
    g_shX = g_shY = 1;
    g_shH = 0;
    g_al = (BYTE *)VirtualAlloc(NULL, (SIZE_T)g_aw * ATLAS_MAXH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (g_al && BakeTiles() && BakeGlyphs()) {
        g_ah = Min(ATLAS_MAXH, (g_shY + g_shH + 1 + 15) & ~15);
        return TRUE;
    }
    Log("Menu: atlas %d x %d not possible, text only", g_aw, ATLAS_MAXH);
    FreeAtlas();
    return BakeGlyphs();
}

/* draw list */
#define MAX_SPR 8000
#define MAX_TX  420
#define TXT_CAP 112
typedef struct { float x, y, w, h; Src t; DWORD col; float c, s; int tex; } Spr;
typedef struct { int x, y, font; DWORD col; WCHAR s[TXT_CAP]; } OText;    /* text-only fallback */
static Spr g_spr[MAX_SPR];
static int g_nspr;
static OText g_tx[MAX_TX];
static int g_ntx;
static struct { float l, t, r, b; } g_clip;
static int g_clipped;
static int g_qtex;

static void Clip(int l, int t, int r, int b)
{
    g_clip.l = (float)l;
    g_clip.t = (float)t;
    g_clip.r = (float)r;
    g_clip.b = (float)b;
    g_clipped = 1;
}
static void NoClip(void) { g_clipped = 0; }

/* clipped here, not with a scissor rectangle */
static void Quad(float x, float y, float w, float h, const Src *t, DWORD col)
{
    Spr *q;
    Src s = *t;
    if (g_textOnly || !(col >> 24) || g_nspr >= MAX_SPR || w <= 0.0f || h <= 0.0f)
        return;
    if (g_clipped) {
        float l = MaxF(x, g_clip.l), u = MaxF(y, g_clip.t), r = MinF(x + w, g_clip.r), b = MinF(y + h, g_clip.b);
        if (l >= r || u >= b)
            return;
        if (l != x || u != y || r != x + w || b != y + h) {
            float kx = s.w / w, ky = s.h / h;
            s.x += (l - x) * kx;
            s.y += (u - y) * ky;
            s.w = (r - l) * kx;
            s.h = (b - u) * ky;
            x = l;
            y = u;
            w = r - l;
            h = b - u;
        }
    }
    q = &g_spr[g_nspr++];
    q->x = x;
    q->y = y;
    q->w = w;
    q->h = h;
    q->t = s;
    q->col = col;
    q->c = 1.0f;
    q->s = 0.0f;
    q->tex = g_qtex;
}

static void Fill(int x, int y, int w, int h, DWORD col) { Quad((float)x, (float)y, (float)w, (float)h, &g_tile[T_WHITE], col); }
static void Grad(int x, int y, int w, int h, int g, float a)
{
    Quad((float)x, (float)y, (float)w, (float)h, &g_gradSrc[g], Alpha(0xFFFFFFFF, a));
}
static void Box(int x, int y, int w, int h, int b, DWORD col)
{
    Fill(x, y, w, b, col);
    Fill(x, y + h - b, w, b, col);
    Fill(x, y + b, b, h - 2 * b, col);
    Fill(x + w - b, y + b, b, h - 2 * b, col);
}
static void Tile(const Src *t, int cx, int cy, DWORD col)
{
    Quad((float)(cx - (int)t->w / 2), (float)(cy - (int)t->h / 2), t->w, t->h, t, col);
}

/* text */
static int TextW(int f, const WCHAR *s)
{
    int w = 0, g, prev = -1;
    for (; *s; s++, prev = g) {
        g = GI(*s);
        if (prev >= 0)
            w += g_kern[f][prev][g];
        w += g_gl[f][g].adv;
    }
    return w;
}

/* one line, the capitals centred on cy; returns the x behind it */
static int Text(int f, const WCHAR *s, int x, int cy, DWORD col)
{
    int base = cy + (g_cap[f] + 1) / 2, g, prev = -1;
    if (g_textOnly) {
        if (s[0] && g_ntx < MAX_TX && (!g_clipped || (cy > g_clip.t && cy < g_clip.b))) {
            OText *o = &g_tx[g_ntx++];
            int i;
            for (i = 0; s[i] && i < TXT_CAP - 1; i++)
                o->s[i] = GlyphChar(GI(s[i]));
            o->s[i] = 0;
            o->x = x;
            o->y = base - g_asc[f];
            o->font = f;
            o->col = col == C_BADGE_TEXT ? C_AMBER : col | 0xFF000000;
        }
        return x + TextW(f, s);
    }
    for (; *s; s++, prev = g) {
        const Glyph *gl;
        g = GI(*s);
        gl = &g_gl[f][g];
        if (prev >= 0)
            x += g_kern[f][prev][g];
        if (gl->w) {
            Src t;
            t.x = gl->x;
            t.y = gl->y;
            t.w = gl->w;
            t.h = gl->h;
            Quad((float)(x + gl->ox), (float)(base - gl->oy), t.w, t.h, &t, col);
        }
        x += gl->adv;
    }
    return x;
}
/* for the module that lays out the workspace */
float Ui_TextW(int font, const wchar_t *s)
{
    if (font < 0 || font >= NF || !s || g_bakeU <= 0.0f)
        return 0.0f;
    return (float)TextW(font, s) / g_bakeU;
}

static void TextR(int f, const WCHAR *s, int xr, int cy, DWORD col) { Text(f, s, xr - TextW(f, s), cy, col); }
static void TextC(int f, const WCHAR *s, int x0, int x1, int cy, DWORD col) { Text(f, s, x0 + (x1 - x0 - TextW(f, s)) / 2, cy, col); }

/* s -> out so that it fits maxw */
static int Fit(int f, int last, const WCHAR *s, int maxw, WCHAR *out, int cap)
{
    int n, ew;
    lstrcpynW(out, s, cap - 1);
    for (; f < last && TextW(f, out) > maxw; f++)
        ;
    if (TextW(f, out) <= maxw)
        return f;
    ew = TextW(f, L"\x2026");
    for (n = lstrlenW(out); n > 0; ) {
        out[--n] = 0;
        while (n > 0 && out[n - 1] == L' ')
            out[--n] = 0;
        if (TextW(f, out) + ew <= maxw)
            break;
    }
    out[n] = 0x2026;
    out[n + 1] = 0;
    if (!n && ew > maxw)
        out[0] = 0;
    return f;
}

/* Word wrap of several coloured pieces as one paragraph. draw 0 = only count the lines */
typedef struct { const WCHAR *s; DWORD col; } Run;
static int Flow(int f, const Run *r, int nr, int x, int cy, int maxw, int lineH, int maxLines, int draw, int *wide)
{
    int line = 1, pen = 0, sp = g_gl[f][0].adv, i, w, best = 0;
    for (i = 0; i < nr; i++) {
        const WCHAR *s = r[i].s;
        while (s && *s) {
            WCHAR word[TXT_CAP];
            int n = 0, brk = 0, gap;
            while (*s == L' ' || *s == L'\n' || *s == L'\r')
                brk |= *s++ == L'\n';
            if (!*s)
                break;
            while (*s && *s != L' ' && *s != L'\n' && *s != L'\r' && n < TXT_CAP - 2)
                word[n++] = *s++;
            word[n] = 0;
            w = TextW(f, word);
            if (w > maxw) {
                WCHAR cut[TXT_CAP];
                Fit(f, f, word, maxw, cut, TXT_CAP);
                lstrcpynW(word, cut, TXT_CAP);
                w = TextW(f, word);
            }
            gap = pen ? sp : 0;
            if (brk || (pen && pen + gap + w > maxw)) {
                if (line == maxLines) {
                    if (draw)
                        Text(f, L"\x2026", x + pen + sp / 2, cy + (line - 1) * lineH, r[i].col);
                    if (wide)
                        *wide = Max(best, pen);
                    return line;
                }
                line++;
                pen = gap = 0;
            }
            if (draw)
                Text(f, word, x + pen + gap, cy + (line - 1) * lineH, r[i].col);
            pen += gap + w;
            best = Max(best, pen);
        }
    }
    if (wide)
        *wide = best;
    return line;
}

/* what is where (hit test) */
typedef struct { RECT row, star, left, right, track, btn, del; int live; } HitRow;
static struct {
    int open;
    DWORD tick;
    RECT panel, title, close, back, view, scroll;
    int thumb;
    int nNav, nBtn, nRow;
    struct { RECT r; int id; } nav[PG_COUNT + 2], btn[5];
    HitRow row[UI_MAXROWS];
} g_hit;

static int In(const RECT *r, int x, int y) { return x >= r->left && x < r->right && y >= r->top && y < r->bottom; }
static int Fresh(void) { return g_hit.open && GetTickCount() - g_hit.tick <= 1000; }

void Ui_Hit(int x, int y, UiHit *h)
{
    int i;
    h->zone = UZ_NONE;
    h->id = -1;
    h->part = UP_BODY;
    h->frac = 0.0f;
    if (!Fresh() || !In(&g_hit.panel, x, y))
        return;
    h->zone = UZ_PANEL;
    if (In(&g_hit.close, x, y)) {
        h->zone = UZ_CLOSE;
        return;
    }
    if (In(&g_hit.title, x, y)) {
        h->zone = UZ_TITLE;
        return;
    }
    for (i = 0; i < g_hit.nNav; i++)
        if (In(&g_hit.nav[i].r, x, y)) {
            h->zone = UZ_NAV;
            h->id = g_hit.nav[i].id;
            return;
        }
    for (i = 0; i < g_hit.nBtn; i++)
        if (In(&g_hit.btn[i].r, x, y)) {
            h->zone = UZ_BTN;
            h->id = g_hit.btn[i].id;
            return;
        }
    if (In(&g_hit.back, x, y)) {
        h->zone = UZ_BACK;
        return;
    }
    if (In(&g_hit.scroll, x, y)) {
        h->zone = UZ_SCROLL;
        h->frac = Ui_ScrollFrac(y);
        return;
    }
    if (!In(&g_hit.view, x, y))
        return;
    for (i = 0; i < g_hit.nRow; i++) {
        const HitRow *r = &g_hit.row[i];
        if (!r->live || !In(&r->row, x, y))
            continue;
        h->zone = UZ_ROW;
        h->id = i;
        if (In(&r->star, x, y))
            h->part = UP_STAR;
        else if (In(&r->del, x, y))
            h->part = UP_DELETE;
        else if (In(&r->left, x, y))
            h->part = UP_LEFT;
        else if (In(&r->right, x, y))
            h->part = UP_RIGHT;
        else if (In(&r->track, x, y)) {
            h->part = UP_TRACK;
            h->frac = Ui_TrackFrac(i, x);
        } else if (In(&r->btn, x, y))
            h->part = r->live;   /* UP_BUTTON or UP_KEY */
        return;
    }
}

float Ui_TrackFrac(int rowIndex, int x)
{
    const RECT *t;
    int pad = S(8);
    if (rowIndex < 0 || rowIndex >= g_hit.nRow)
        return 0.0f;
    t = &g_hit.row[rowIndex].track;
    if (t->right - t->left <= 2 * pad + 1)
        return 0.0f;
    return ClampF((x - t->left - pad) / (float)(t->right - t->left - 2 * pad - 1), 0.0f, 1.0f);
}

float Ui_ScrollFrac(int y)
{
    int h = g_hit.scroll.bottom - g_hit.scroll.top - g_hit.thumb;
    return h > 0 ? ClampF((y - g_hit.scroll.top - g_hit.thumb * 0.5f) / h, 0.0f, 1.0f) : 0.0f;
}

/* Scrolling */
static float g_scroll;
static float g_pageScroll[PG_COUNT + 2];
static int g_scPage = -1;
static DWORD g_scCrumb;
static int g_wantRow = -1;
static float g_wantFrac = -1.0f;

void Ui_EnsureVisible(int rowIndex)
{
    g_wantRow = rowIndex;
}

void Ui_ScrollTo(float frac)
{
    g_wantFrac = ClampF(frac, 0.0f, 1.0f);
}

BOOL Ov_ScreenSize(int *W, int *H)
{
    if (!g_scrW || !g_scrH)
        return FALSE;
    if (W)
        *W = g_scrW;
    if (H)
        *H = g_scrH;
    return TRUE;
}

BOOL Ov_MenuRect(RECT *panel, int *W, int *H)
{
    if (panel) {
        if (!Fresh())
            return FALSE;
        *panel = g_hit.panel;
    }
    return Ov_ScreenSize(W, H);
}

/* rows */
static float g_op = 1.0f;

static int KeyW(const WCHAR *k) { return Max(S(30), TextW(F_KEY, k) + 2 * S(8)); }
static int KeyChip(int xr, int cy, const WCHAR *k, DWORD edge, DWORD col)
{
    int w = KeyW(k), h = Max(S(26), g_fh[F_KEY] + 4), x = xr - w, y = cy - h / 2;
    Fill(x, y, w, h, C_KEY_BG);
    Box(x, y, w, h, Line(), edge);
    TextC(F_KEY, k, x, xr, cy, col);
    return x;
}

static int RowH(const UiRow *r, int w)
{
    Run run[2];
    if (r->kind == UR_HEAD)
        return S(HEAD_H);
    if (r->kind != UR_NOTE)
        return S(ROW_H);
    run[0].s = r->label;
    run[1].s = r->desc;
    run[0].col = run[1].col = C_NOTE;
    return Flow(F_TXT, run, 2, 0, 0, w - 2 * S(20), S(24), 8, 0, NULL) * S(24) + S(14);
}

static void Triangle(int left, int cx, int cy, DWORD col) { Tile(&g_tile[left ? T_TRI_L : T_TRI_R], cx, cy, col); }

static int CtlToggle(const UiRow *r, int R, int cy, int na)
{
    int on = (r->flags & URF_ON) != 0, b = Line(), w = S(50), h = S(24), x = R - w, y = cy - h / 2;
    int kw = S(18), kh = h - 2 * S(4), kx = on ? x + w - S(4) - kw : x + S(4);
    const WCHAR *t = on ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS");
    Fill(x, y, w, h, C_BOX);
    Box(x, y, w, h, b, na ? C_BTN_NA_EDGE : on ? C_SW_EDGE_ON : C_SW_EDGE);
    Fill(kx, y + S(4), kw, kh, na ? 0xFF3C3C3C : on ? C_ACCENT : C_SW_KNOB);
    TextR(F_ROW, t, x - S(12), cy, na ? C_NA : on ? C_AMBER : C_OFF);
    return x - S(12) - Max(S(44), TextW(F_ROW, TR(L"OFF", L"AUS")));
}

static int CtlChoice(const UiRow *r, int R, int cy, int na, int hot, HitRow *hr, int y, int h)
{
    int L = R - S(CTL_W), bl = L + S(24), br = R - S(24), bh = S(29), f;
    WCHAR t[72];
    DWORD ar = na || r->n == 1 ? 0xFF444444 : C_OFF;
    Triangle(1, L + S(12), cy, hot == UP_LEFT ? C_WHITE : ar);
    Triangle(0, R - S(12), cy, hot == UP_RIGHT ? C_WHITE : ar);
    Fill(bl, cy - bh / 2, br - bl, bh, C_BOX);
    Box(bl, cy - bh / 2, br - bl, bh, Line(), C_BOX_EDGE);
    f = Fit(F_VAL, F_SMALL, r->value, br - bl - 2 * S(6), t, 72);
    TextC(f, t, bl, br, cy, na ? C_NA : r->flags & URF_ON ? C_AMBER : C_WHITE);
    SetRect(&hr->left, L - S(6), y, bl, y + h);
    SetRect(&hr->right, br, y, R + S(6), y + h);
    return L;
}

static int CtlSlider(const UiRow *r, int R, int cy, int na, int hot, HitRow *hr, int y, int h)
{
    int L = R - S(CTL_W), xr = R - S(SLV_W), w = xr - L, b = Line(), th = Max(2, S(4)), ty = cy - th / 2, i, f, kx;
    int n = Max(1, r->n), p = Clamp(r->pos, 0, n - 1);
    float fr = n > 1 ? p / (float)(n - 1) : 0.0f;
    WCHAR t[72];
    Fill(L, ty, w, th, C_TRACK);
    Fill(L, ty, (int)(w * fr + 0.5f), th, na ? 0xFF555555 : C_ACCENT);
    if (n > 1 && w / (n - 1) >= 5 * b)   /* too many positions */
        for (i = 0; i < n; i++)
            Fill(L + (int)(w * (i / (float)(n - 1)) + 0.5f) - (i == n - 1 ? b : 0), cy + S(4), b, S(5), C_TICK);
    kx = L + (int)(w * fr + 0.5f);
    Fill(kx - S(10) / 2, cy - S(18) / 2, S(10), S(18), na ? 0xFF777777 : hot == UP_TRACK ? 0xFFFFE2CC : C_WHITE);
    f = Fit(F_VAL, F_CHIP, r->value, S(SLV_W) - S(10), t, 72);
    TextR(f, t, R, cy, na ? C_NA : r->flags & URF_ON ? C_AMBER : C_WHITE);
    SetRect(&hr->track, L - S(8), y, xr + S(8) + 1, y + h);   /* see Ui_TrackFrac */
    return L;
}

static int CtlButton(const UiRow *r, int R, int cy, int na, int hot, HitRow *hr)
{
    int armed = (r->flags & URF_ARMED) != 0, f, w, h = S(30), y = cy - h / 2, b = Line();
    WCHAR t[72];
    f = Fit(F_VAL, F_SMALL, r->value[0] ? r->value : TR(L"Run", L"Ausführen"), S(CTL_W) - 2 * S(12), t, 72);
    w = Max(S(150), TextW(f, t) + 2 * S(12));
    if (na)
        Fill(R - w, y, w, h, C_BTN_NA);
    else
        Grad(R - w, y, w, h, armed ? G_ARMED : hot == UP_BUTTON ? G_BTN_HOT : G_BTN, 1.0f);
    Box(R - w, y, w, h, b, na ? C_BTN_NA_EDGE : armed ? C_ACCENT : C_BTN_EDGE);
    TextC(f, t, R - w, R, cy, na ? C_NA : armed ? C_AMBER : r->flags & URF_DANGER ? C_RISK : C_WHITE);
    SetRect(&hr->btn, R - w, y, R, y + h);
    hr->live = UP_BUTTON;
    return R - w;
}

static int CtlKey(const UiRow *r, int R, int cy, int na, int hot, HitRow *hr)
{
    int cap = (r->flags & URF_CAPTURE) != 0, x, h = Max(S(26), g_fh[F_KEY] + 4);
    const WCHAR *t = cap ? TR(L"press a key …", L"Taste drücken …") : r->value[0] ? r->value : TR(L"none", L"keine");
    WCHAR v[72];
    Fit(F_KEY, F_KEY, t, S(CTL_W) - 2 * S(8), v, 72);
    x = KeyChip(R, cy, v, cap ? C_ACCENT : hot == UP_KEY ? C_WHITE : C_KEY_EDGE,
                na ? C_NA : cap ? C_ACCENT : r->flags & URF_ON ? C_AMBER : C_KEY_TEXT);
    SetRect(&hr->btn, x, cy - h / 2, R, cy + h / 2);
    hr->live = UP_KEY;
    return x;
}

static int CtlText(const UiRow *r, int R, int cy, int na, int hot, int wide, HitRow *hr)
{
    int cap = (r->flags & URF_CAPTURE) != 0, w = Clamp(wide, S(CTL_W), S(420)), h = S(29), x = R - w, y = cy - h / 2, f, tx;
    int room = w - 2 * S(9) - S(3);
    WCHAR t[72];
    Fill(x, y, w, h, C_BOX);
    Box(x, y, w, h, Line(), cap ? C_ACCENT : hot == UP_BUTTON ? C_KEY_EDGE : C_BOX_EDGE);
    if (cap) {
        const WCHAR *s = r->value;
        f = F_VAL;
        while (*s && TextW(f, s) > room)
            s++;
        lstrcpynW(t, s, 72);
    } else {
        f = Fit(F_VAL, F_SMALL, r->value, room, t, 72);
    }
    tx = Text(f, t, x + S(9), cy, na ? C_NA : C_WHITE);
    if (cap && (GetTickCount() / 500 & 1) == 0)
        Fill(tx + S(2), cy - S(10), Max(1, S(2)), S(20), C_ACCENT);
    SetRect(&hr->btn, x, y, R, y + h);
    hr->live = UP_BUTTON;
    return x;
}

static int CtlInfo(const UiRow *r, int R, int cy, int na, int wide)
{
    int bar = r->bar >= 0.0f && Finite(r->bar), bw = bar ? S(110) + S(12) : 0, f, x, h = S(8);
    WCHAR t[72];
    f = Fit(F_TXT, F_SMALL, r->value, Max(wide, S(CTL_W)) - bw, t, 72);
    x = R - TextW(f, t);
    Text(f, t, x, cy, na ? C_NA : r->flags & URF_ON ? C_AMBER : C_WHITE);
    if (bar) {
        x -= bw;
        Fill(x, cy - h / 2, S(110), h, C_TRACK);
        Fill(x, cy - h / 2, (int)(S(110) * ClampF(r->bar, 0.0f, 1.0f) + 0.5f), h, r->flags & URF_DANGER ? C_RISK : C_ACCENT);
    }
    return x;
}

static int CtlLink(const UiRow *r, int R, int cy, int na, int hot, int wide, HitRow *hr, int y, int h)
{
    int x = R - S(12), f;
    WCHAR t[72];
    Triangle(0, R - S(6), cy, na ? 0xFF444444 : hot == UP_BODY ? C_WHITE : C_OFF);
    if (r->flags & URF_DELETABLE) {
        x -= S(24);
        Tile(&g_tile[T_DEL], x, cy, na ? 0xFF444444 : hot == UP_DELETE ? C_RISK : C_OFF);
        SetRect(&hr->del, x - S(16), y, x + S(16), y + h);
        x -= S(12);
    }
    if (r->value[0]) {
        x -= S(12);
        f = Fit(F_TXT, F_SMALL, r->value, Max(wide - (R - x), S(120)), t, 72);
        x -= TextW(f, t);
        Text(f, t, x, cy, na ? C_NA : r->flags & URF_ON ? C_AMBER : C_STAT_LABEL);
    }
    return x;
}

static void DrawRow(const UiRow *r, int i, int x, int y, int w, int h, int odd, int sel, int hot, int starCol)
{
    HitRow *hr = &g_hit.row[i];
    int na = (r->flags & URF_NA) != 0, R = x + w - S(18), lx = x + S(20), cy = y + h / 2, gap = S(14);
    int cl, lim, room, need, nw = 0, tw = 0, kw = 0, f, tf = F_SMALL;
    const WCHAR *tag = r->flags & URF_RESTART ? TR(L"from next start", L"ab nächstem Start") :
                       r->flags & URF_NEXTMISSION ? TR(L"from next mission", L"ab nächster Mission") : L"";
    WCHAR t[80], key[16];

    SetRect(&hr->row, x, y, x + w, y + h);
    hr->live = 100;
    if (sel) {
        Fill(x, y, w, h, Alpha(C_ROW_A, g_op));
        Grad(x, y, w, h, G_ON, 0.62f);
    } else
        Fill(x, y, w, h, Alpha(hot >= 0 ? C_ROW_HOT : odd ? C_ROW_A : C_ROW_B, g_op));
    if (starCol) {
        if (r->flags & URF_FAVABLE) {
            Tile(&g_tile[T_STAR], x + S(23), cy, r->flags & URF_FAV ? (hot == UP_STAR ? C_AMBER : C_ACCENT) :
                                                 hot == UP_STAR ? C_WHITE : hot >= 0 || sel ? C_STAR_HOT : C_STAR);
            SetRect(&hr->star, x, y, x + S(38), y + h);
        }
        lx = x + S(42);
    }
    if (g_textOnly && sel)
        Text(F_ROW, L">", x + S(4), cy, C_ACCENT);
    lstrcpynW(key, r->key, 16);
    if (r->flags & URF_NEW)
        nw = S(10) + TextW(F_CHIP, TR(L"NEW", L"NEU")) + 2 * S(6);
    if (tag[0])
        tw = TextW(tf, tag) + gap;
    if (key[0])
        kw = KeyW(key) + gap;
    need = TextW(F_ROW, r->label) + nw;
    room = R - lx - need - tw - kw - 2 * gap;

    switch (r->kind) {
    case UR_TOGGLE: cl = CtlToggle(r, R, cy, na); break;
    case UR_CHOICE: cl = CtlChoice(r, R, cy, na, hot, hr, y, h); break;
    case UR_SLIDER: cl = CtlSlider(r, R, cy, na, hot, hr, y, h); break;
    case UR_ACTION: cl = CtlButton(r, R, cy, na, hot, hr); break;
    case UR_KEY:    cl = CtlKey(r, R, cy, na, hot, hr); break;
    case UR_TEXT:   cl = CtlText(r, R, cy, na, hot, room, hr); break;
    case UR_LINK:   cl = CtlLink(r, R, cy, na, hot, room, hr, y, h); break;
    default:        cl = CtlInfo(r, R, cy, na, room); break;
    }
    lim = Min(cl, R - S(CTL_W)) - gap;
    if (lx + need + gap > lim - tw - kw)
        lim = Min(cl - gap, lx + need + gap + tw + kw);
    if (key[0])
        lim = KeyChip(lim, cy, key, na ? C_BTN_NA_EDGE : C_KEY_EDGE, na ? C_NA : C_KEY_TEXT) - gap;
    if (tag[0]) {
        TextR(tf, tag, lim, cy, na ? C_NA : C_TAG);
        lim -= TextW(tf, tag) + gap;
    }
    f = Fit(F_ROW, F_SMALL, r->label, lim - lx - nw, t, 80);
    lx = Text(f, t, lx, cy, na ? C_NA : C_WHITE);
    if (nw) {
        int ch = Max(S(18), g_fh[F_CHIP] + 3), cw = nw - S(10);
        Fill(lx + S(10), cy - ch / 2, cw, ch, na ? C_NA : C_AMBER);
        TextC(F_CHIP, TR(L"NEW", L"NEU"), lx + S(10), lx + S(10) + cw, cy, C_BADGE_TEXT);
    }
}

/* panel */
static void Shadow(int x, int y, int w, int h)
{
    const Src *t = &g_tile[T_SHADOW];
    float e = (float)S(34), in = e, X = (float)x, Y = (float)(y + S(14)), w2 = w - 2 * in, h2 = h - 2 * in;
    float xs[4], ys[4];
    int k, i, j;
    DWORD col = (DWORD)C_SHADOW_A << 24;
    xs[0] = X - e;
    xs[1] = X + in;
    xs[2] = X + in + w2;
    xs[3] = X + w + e;
    ys[0] = Y - e;
    ys[1] = Y + in;
    ys[2] = Y + in + h2;
    ys[3] = Y + h + e;
    for (k = 0; k < 4; k++) {
        if (k == 0)
            Clip(-4000, y, x, y + h);
        else if (k == 1)
            Clip(x + w, y, 20000, y + h);
        else if (k == 2)
            Clip(-4000, -4000, 20000, y);
        else
            Clip(-4000, y + h, 20000, 20000);
        for (j = 0; j < 3; j++)
            for (i = 0; i < 3; i++) {
                Src s;
                s.x = t->x + (i == 0 ? 0 : i == 1 ? SHADOW_T - 1 : SHADOW_T);
                s.y = t->y + (j == 0 ? 0 : j == 1 ? SHADOW_T - 1 : SHADOW_T);
                s.w = i == 1 ? 2.0f : SHADOW_T;
                s.h = j == 1 ? 2.0f : SHADOW_T;
                Quad(xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j], &s, col);
            }
    }
    NoClip();
}

static void Image(const WsItem *it, int x, int y, int w, int h);

/* a part of the game's interface sheet in the panel; 0 = not there (yet) */
static int PanelSkin(const char *prefab, int *no, int x, int y, int w, int h, int style, DWORD tint)
{
    WsItem it;
    if (!*no)
        *no = Art_Skin(prefab);
    if (g_textOnly || Art_Ready(*no) < 0)
        return 0;
    ZeroMemory(&it, sizeof(it));
    it.kind = WI_SKIN;
    it.txt = *no;
    it.style = (BYTE)style;
    it.col = tint;
    Image(&it, x, y, w, h);
    return 1;
}

static void PanelEdge(int x, int y, int w, int h)
{
    static int s_box;
    if (!PanelSkin("Box", &s_box, x, y, w, h, WS_FRAMEONLY, 0xD8FFFFFF))
        Box(x, y, w, h, Line(), 0x99FFFFFF);
}

static void PanelTitle(const UiFrame *f, int x, int y, int w, int h)
{
    static int s_line;
    const UiBtn *q = f->nbtn ? &f->btn[Clamp(f->nbtn, 1, 5) - 1] : NULL;
    int cy = y + h / 2, tx, R = x + w - S(20), fs;
    WCHAR t[100], key[16];
    Fill(x, y, w, h, Alpha(C_PANEL, g_op));
    if (!PanelSkin("Line_Horizontal_2", &s_line, x + S(4), y + h - Max(2, S(2)), w - 2 * S(4), Max(2, S(2)), 0, 0xCCFFFFFF))
        Fill(x, y + h - Line(), w, Line(), C_SIDE_LINE);
    if (q && !g_textOnly) {
        DWORD col = q->flags & UNF_HOT ? C_WHITE : C_CLOSE;
        lstrcpynW(key, q->key, 16);
        if (key[0])
            R = KeyChip(R, cy, key, q->flags & UNF_HOT ? C_WHITE : C_KEY_EDGE, C_KEY_TEXT) - S(10);
        TextR(F_KEY, q->text, R, cy, col);
        R -= TextW(F_KEY, q->text);
    } else {
        Tile(&g_tile[T_CLOSE], x + w - S(30), cy, C_CLOSE);
        R = x + w - S(56);
    }
    SetRect(&g_hit.title, x, y, x + w, y + h);
    SetRect(&g_hit.close, R - S(14), y, x + w, y + h);
    R -= S(30);
    if (f->notice[0]) {
        fs = Fit(F_SMALL, F_CHIP, f->notice, (R - x) / 2, t, 100);
        TextR(fs, t, R, cy, C_AMBER);
        R -= TextW(fs, t) + S(24);
    }
    fs = Fit(F_TITLE, F_ROW, f->title, R - x - S(24), t, 72);
    tx = Text(fs, t, x + S(24), cy, C_WHITE) + S(22);
    fs = Fit(F_TXT, F_SMALL, f->sub, R - tx, t, 72);
    if (R - tx > S(60))
        Text(fs, t, tx, cy + (g_cap[F_TITLE] - g_cap[fs]) / 2, C_STAT_LABEL);
}

static void PanelStats(const UiFrame *f, int x, int y, int w, int h)
{
    int n = Clamp(f->nstat, 0, 5), i, fs = F_KEY, gap = S(30), sum, cy = y + h / 2, R = x + w - S(20), sp, tx;
    WCHAR t[100];
    Fill(x, y, w, h - Line(), Alpha(C_STRIP, g_op));
    Fill(x, y + h - Line(), w, Line(), C_RUST_LINE);
    if (f->notice[0]) {
        int nf = Fit(F_KEY, F_SMALL, f->notice, w / 2, t, 100);
        TextR(nf, t, R, cy, C_AMBER);
        R -= TextW(nf, t) + S(24);
    }
    for (;; fs++, gap = S(16)) {
        for (i = sum = 0; i < n; i++)
            sum += TextW(fs, f->stat[i].label) + TextW(fs, f->stat[i].value) + g_gl[fs][0].adv + (i ? gap : 0);
        if (sum <= R - x - S(20) || fs >= F_CHIP)
            break;
    }
    sp = g_gl[fs][0].adv;
    for (i = 0, tx = x + S(20); i < n; i++) {
        int lw = TextW(fs, f->stat[i].label);
        if (tx + lw + sp + S(20) > R)
            break;
        Text(fs, f->stat[i].label, tx, cy, C_STAT_LABEL);
        tx += lw + sp;
        Fit(fs, fs, f->stat[i].value, R - tx, t, 100);
        tx = Text(fs, t, tx, cy, C_WHITE) + gap;
    }
}

static void PanelNav(const UiFrame *f, int x, int y, int w, int h)
{
    int n = Clamp(f->nnav, 0, PG_COUNT + 2), i, heads = 0, last = -1, avail = h - 2 * S(6), secH = S(32), navH = S(44), cy, ty, b = Line();
    Fill(x, y, w - b, h, Alpha(C_SIDE, g_op));
    Fill(x + w - b, y, b, h, C_SIDE_LINE);
    for (i = 0; i < n; i++) {
        int s = f->nav[i].section;
        if (s != last && s >= 0 && s < UIS_COUNT && f->section[s])
            heads++;
        last = s;
    }
    if (n && heads * secH + n * navH > avail) {   /* the full menu */
        secH = S(26);
        navH = Min(navH, (avail - heads * secH) / n);
    }
    ty = y + S(6);
    for (i = 0, last = -1; i < n; i++) {
        const UiNav *p = &f->nav[i];
        int on = (p->flags & UNF_ACTIVE) != 0, hot = (p->flags & UNF_HOT) != 0, na = (p->flags & UNF_NA) != 0, fs, R = x + w - S(14);
        DWORD col = on || hot ? C_WHITE : C_NAV;
        WCHAR t[40], num[12];
        if (p->section != last && p->section >= 0 && p->section < UIS_COUNT && f->section[p->section]) {
            fs = Fit(F_SMALL, F_CHIP, f->section[p->section], w - S(40), t, 40);
            Text(fs, t, x + S(20), ty + secH - S(12), C_SECTION);
            ty += secH;
        }
        last = p->section;
        if (na && !on)
            col = C_NAV_NA;
        if (on) {
            Grad(x, ty, w - b, navH, G_ON, 1.0f);
            Fill(x, ty, S(4), navH, C_ACCENT);
        } else if (hot) {
            Fill(x, ty, w - b, navH, Alpha(C_HOT_BG, MaxF(g_op, 0.8f)));
        }
        cy = ty + navH / 2;
        if (p->icon > IC_NONE && p->icon < IC_COUNT)
            Tile(&g_ico[p->icon][Z_NAV], x + S(33), cy, col);
        if (p->badge > 0) {
            int bh = Min(S(22), navH - 2 * b), bw;
            _snwprintf(num, 12, L"%d", Min(p->badge, 999));
            num[11] = 0;
            bw = Max(S(22), TextW(F_SMALL, num) + 2 * S(5));
            Fill(R - bw, cy - bh / 2, bw, bh, na ? C_SW_EDGE : C_BADGE);
            TextC(F_SMALL, num, R - bw, R, cy, C_BADGE_TEXT);
            R -= bw + S(6);
        }
        fs = Fit(navH >= S(38) ? F_ROW : F_VAL, F_SMALL, p->name, R - x - S(58), t, 40);
        Text(fs, t, x + S(58), cy, col);
        SetRect(&g_hit.nav[g_hit.nNav].r, x, ty, x + w - b, ty + navH);
        g_hit.nav[g_hit.nNav++].id = p->page;
        ty += navH;
    }
}

static DWORD HashW(const WCHAR *s)
{
    DWORD h = 5381;
    while (*s)
        h = h * 33 + *s++;
    return h;
}

static void PanelRows(const UiFrame *f, int x, int y, int w, int h)
{
    static int rh[UI_MAXROWS];
    int n = Clamp(f->nrows, 0, UI_MAXROWS), i, total, maxs, sc, page = -1, starCol = 0, odd, cy, bottom = y + h, b = Line(), iw = w, ty;
    DWORD crumb = f->crumb[0] ? HashW(f->crumb) : 0;

    for (i = 0; i < f->nnav && i < PG_COUNT + 2; i++)
        if (f->nav[i].flags & UNF_ACTIVE)
            page = f->nav[i].page;
    if (page != g_scPage || crumb != g_scCrumb) {
        if (!g_scCrumb && g_scPage >= 0 && g_scPage < PG_COUNT + 2)
            g_pageScroll[g_scPage] = g_scroll;
        g_scroll = !crumb && page >= 0 && page < PG_COUNT + 2 ? g_pageScroll[page] : 0.0f;
        g_scPage = page;
        g_scCrumb = crumb;
    }

    if (f->crumb[0]) {
        WCHAR t[100];
        int ch = S(44), fs;
        Grad(x, y, w, ch, G_BAR, g_op);
        Fill(x, y + ch - b, w, b, C_RUST_LINE);
        Triangle(1, x + S(26), y + ch / 2, C_AMBER);
        fs = Fit(F_ROW, F_SMALL, f->crumb, w - S(44) - S(90), t, 100);
        Text(fs, t, x + S(44), y + ch / 2, C_WHITE);
        TextR(F_SMALL, TR(L"back", L"zurück"), x + w - S(18), y + ch / 2, C_TAG);
        SetRect(&g_hit.back, x, y, x + w, y + ch);
        y += ch;
        h -= ch;
    }

    for (i = total = 0; i < n; i++) {
        total += rh[i] = RowH(&f->rows[i], w);
        starCol |= f->rows[i].flags & URF_FAVABLE;
    }
    total += 2 * S(4);
    if (total > h) {
        iw = w - S(16);
        for (i = total = 0; i < n; i++)
            total += rh[i] = RowH(&f->rows[i], iw);
        total += 2 * S(4);
    }
    maxs = Max(0, total - h);

    sc = (int)(g_scroll * g_u + 0.5f) + Menu_TakeScrollRows() * S(ROW_H);
    if (g_wantFrac >= 0.0f)
        sc = (int)(g_wantFrac * maxs + 0.5f);
    if (g_wantRow >= 0 && g_wantRow < n) {
        int top = S(4), bot;
        for (i = 0; i < g_wantRow; i++)
            top += rh[i];
        bot = top + rh[g_wantRow];
        for (i = g_wantRow; i > 0 && (f->rows[i - 1].kind == UR_HEAD || f->rows[i - 1].kind == UR_NOTE) && bot - top + rh[i - 1] < h; i--)
            top -= rh[i - 1];
        if (i == 0)
            top = 0;
        if (g_wantRow == n - 1)
            bot = total;
        if (bot - sc > h)
            sc = bot - h;
        if (top < sc)
            sc = top;
    }
    g_wantRow = -1;
    g_wantFrac = -1.0f;
    sc = Clamp(sc, 0, maxs);
    g_scroll = sc / g_u;

    SetRect(&g_hit.view, x, y, x + iw, bottom);
    Clip(x, y, x + w, bottom);
    Fill(x, y - sc, w, S(4), Alpha(C_PANEL, g_op));
    ty = y - sc + S(4);
    g_hit.nRow = n;
    for (i = 0, odd = 1; i < n; i++, ty += rh[i - 1]) {
        const UiRow *r = &f->rows[i];
        if (r->kind != UR_HEAD && r->kind != UR_NOTE)
            odd ^= 1;
        else if (r->kind == UR_HEAD)
            odd = 1;
        if (ty + rh[i] <= y || ty >= bottom)
            continue;
        if (r->kind == UR_HEAD) {
            WCHAR t[80];
            int fs;
            Fill(x, ty, iw, rh[i] - b, Alpha(C_PANEL, g_op));
            Fill(x, ty + rh[i] - b, iw, b, C_RUST_LINE);
            if (r->value[0]) {
                fs = Fit(F_SMALL, F_CHIP, r->value, iw / 2, t, 80);
                TextR(fs, t, x + iw - S(18), ty + S(23), C_TAG);
            }
            fs = Fit(F_TXT, F_SMALL, r->label, iw - S(38) - (r->value[0] ? iw / 2 : 0), t, 80);
            Text(fs, t, x + S(20), ty + S(23), C_GROUP);
        } else if (r->kind == UR_NOTE) {
            Run run[2];
            run[0].s = r->label;
            run[1].s = r->desc;
            run[0].col = run[1].col = r->flags & URF_DANGER ? C_RISK : C_NOTE;
            Fill(x, ty, iw, rh[i], Alpha(C_PANEL, g_op));
            Flow(F_TXT, run, 2, x + S(20), ty + S(7) + S(12), iw - 2 * S(20), S(24), 8, 1, NULL);
        } else {
            DrawRow(r, i, x, ty, iw, rh[i], !odd, i == f->sel, i == f->hotRow ? Max(0, f->hotPart) : -1, starCol);
        }
    }
    if (ty < bottom)
        Fill(x, ty, iw, bottom - ty, Alpha(C_PANEL, g_op));
    if (!n) {
        cy = y + h / 2;
        TextC(F_TXT, TR(L"Nothing here yet.", L"Hier ist noch nichts."), x, x + w, cy, C_HELP);
    }
    if (maxs > 0) {
        int tr = h - 2 * S(6), tl = x + w - S(12), tp = y + S(6);
        g_hit.thumb = Clamp((int)((float)tr * h / total), S(30), tr);
        Fill(x + iw, y, w - iw, h, Alpha(C_PANEL, g_op));
        Fill(tl, tp, S(7), tr, C_SCROLL_BG);
        Fill(tl, tp + (int)((float)(tr - g_hit.thumb) * sc / maxs + 0.5f), S(7), g_hit.thumb, C_SCROLL);
        SetRect(&g_hit.scroll, x + iw, tp, x + w, tp + tr);
    }
    NoClip();
}

static void PanelInfo(const UiFrame *f, int x, int y, int w, int h)
{
    const UiRow *r = f->sel >= 0 && f->sel < f->nrows && f->sel < UI_MAXROWS ? &f->rows[f->sel] : NULL;
    int b = Line(), tx = x + S(20), iw = w - 2 * S(20), fs, end, n = 0;
    WCHAR t[176];
    Run run[3];
    Fill(x, y, w, h, Alpha(C_INFO_BG, g_op));
    Fill(x, y, w, b, C_INFO_LINE);
    fs = Fit(F_INFO, F_SMALL, r ? r->label : L"WicFix", iw, t, 80);
    end = Text(fs, t, tx, y + S(20), C_WHITE);
    if (f->help[0]) {
        fs = Fit(F_SMALL, F_CHIP, f->help, x + w - S(20) - end - S(24), t, 176);
        TextR(fs, t, x + w - S(20), y + S(20), C_HELP);
    }
    run[n].s = r ? r->desc : TR(L"Point at an entry to see what it does.", L"Zeig auf einen Eintrag, dann steht hier, was er macht.");
    run[n++].col = C_INFO_TEXT;
    if (r && (r->flags & (URF_RESTART | URF_NEXTMISSION))) {
        run[n].s = r->flags & URF_RESTART ? TR(L"Takes effect from the next start.", L"Wirkt ab nächstem Start.") :
                                            TR(L"Takes effect from the next mission.", L"Wirkt ab nächster Mission.");
        run[n++].col = C_INFO_TEXT;
    }
    if (r && r->risk[0]) {
        run[n].s = r->risk;
        run[n++].col = C_RISK;
    }
    if (Flow(F_TXT, run, n, 0, 0, iw, 0, 9, 0, NULL) <= 2)
        Flow(F_TXT, run, n, tx, y + S(48), iw, S(24), 2, 1, NULL);
    else
        Flow(F_SMALL, run, n, tx, y + S(43), iw, S(20), 3, 1, NULL);
}

static void PanelBar(const UiFrame *f, int x, int y, int w, int h)
{
    int n = Clamp(f->nbtn, 0, 5) - (f->dock ? 0 : 1), i, g = S(8), bw, bh = h - 2 * g - Line();
    Fill(x, y, w, h, Alpha(C_PANEL, g_op));
    Fill(x, y, w, Line(), C_SIDE_LINE);
    if (n < 1)
        return;
    bw = (w - g * (n + 1)) / n;
    for (i = 0; i < n; i++) {
        const UiBtn *q = &f->btn[i];
        int bx = x + g + i * (bw + g), by = y + Line() + g, cy = by + bh / 2, kw, fs, tw, tx, na = (q->flags & UNF_NA) != 0;
        int on = (q->flags & UNF_ACTIVE) != 0;
        WCHAR t[48], key[16];
        if (i == n - 1)
            bw = x + w - g - bx;
        lstrcpynW(key, q->key, 16);
        kw = key[0] ? KeyW(key) + S(10) : 0;
        if (na)
            Fill(bx, by, bw, bh, Alpha(C_BTN_NA, g_op));
        else
            Grad(bx, by, bw, bh, on ? G_ON : q->flags & UNF_HOT ? G_STILL_HOT : G_STILL, g_op);
        Box(bx, by, bw, bh, Line(), na ? C_BTN_NA_EDGE : q->flags & UNF_HOT ? C_CLOSE : C_KEY_EDGE);
        fs = Fit(F_VAL, F_CHIP, q->text, bw - kw - 2 * S(8), t, 48);
        tw = TextW(fs, t);
        tx = bx + (bw - tw - kw) / 2;
        Text(fs, t, tx, cy, na ? C_NA : C_WHITE);
        if (kw)
            KeyChip(tx + tw + kw, cy, key, na ? C_BTN_NA_EDGE : C_KEY_EDGE, na ? C_NA : C_KEY_TEXT);
        SetRect(&g_hit.btn[g_hit.nBtn].r, bx, by, bx + bw, by + bh);
        g_hit.btn[g_hit.nBtn++].id = q->id;
    }
}

static void PanelRect(const UiFrame *f, int W, int H, RECT *r)
{
    int w = Min(S(PANEL_W), W), h = Min(S(PANEL_H), H), x, y;
    float s = H / 1080.0f;
    if (f->dock) {   /* the page "settings" */
        w = Min(W - 2 * S(40), S(1500));
        SetRect(r, (W - w) / 2, S(96), (W - w) / 2 + w, H - S(32));
        return;
    }
    x = f->fx >= 0.0f ? (int)((W - w) * MinF(f->fx, 1.0f) + 0.5f) : (int)(PANEL_X * s + 0.5f);
    y = f->fy >= 0.0f ? (int)((H - h) * MinF(f->fy, 1.0f) + 0.5f) : (int)(PANEL_Y * s + 0.5f);
    x = Clamp(x, 0, W - w);
    y = Clamp(y, 0, H - h);
    SetRect(r, x, y, x + w, y + h);
}

static void Panel(const UiFrame *f, const RECT *r)
{
    int x = r->left, y = r->top, w = r->right - x, h = r->bottom - y, side = S(f->dock ? SIDE_DOCK : SIDE_W);
    int ht = f->dock ? 0 : S(H_TITLE), hs = f->dock ? S(H_STAT) : 0, hi = S(H_INFO), hb = S(H_BAR), hm = h - ht - hs - hi - hb, ym = y + ht + hs;
    Shadow(x, y, w, h);
    if (ht)
        PanelTitle(f, x, y, w, ht);
    if (hs)
        PanelStats(f, x, y + ht, w, hs);
    PanelNav(f, x, ym, side, hm);
    PanelRows(f, x + side, ym, w - side, hm);
    PanelInfo(f, x, ym + hm, w, hi);
    PanelBar(f, x, ym + hm + hi, w, hb);
    PanelEdge(x, y, w, h);
    g_hit.open = 1;
}

/* markers in the world */
static void LineQuad(float x0, float y0, float x1, float y1, const Src *t, DWORD col)
{
    float dx, dy, l, k0 = 0.0f, k1 = 1.0f, m = 64.0f, p[4], q[4];
    Spr *s;
    int i;
    if (!Finite(x0) || !Finite(y0) || !Finite(x1) || !Finite(y1) || g_textOnly || g_nspr >= MAX_SPR)
        return;
    dx = x1 - x0;
    dy = y1 - y0;
    p[0] = -dx;   /* Liang-Barsky */
    p[1] = dx;
    p[2] = -dy;
    p[3] = dy;
    q[0] = x0 + m;
    q[1] = g_scrW + m - x0;
    q[2] = y0 + m;
    q[3] = g_scrH + m - y0;
    for (i = 0; i < 4; i++) {
        if (p[i] == 0.0f) {
            if (q[i] < 0.0f)
                return;
        } else if (p[i] < 0.0f) {
            k0 = MaxF(k0, q[i] / p[i]);
        } else {
            k1 = MinF(k1, q[i] / p[i]);
        }
    }
    if (k0 >= k1)
        return;
    x1 = x0 + dx * k1;
    y1 = y0 + dy * k1;
    x0 += dx * k0;
    y0 += dy * k0;
    dx = x1 - x0;
    dy = y1 - y0;
    l = (float)sqrt(dx * dx + dy * dy);
    if (l < 0.5f)
        return;
    s = &g_spr[g_nspr++];
    s->w = l + t->h * 0.25f;
    s->h = t->h;
    s->x = (x0 + x1 - s->w) * 0.5f;
    s->y = (y0 + y1 - s->h) * 0.5f;
    s->t = *t;
    s->col = col;
    s->c = dx / l;
    s->s = dy / l;
    s->tex = 0;
}

static void MarkLabel(const WCHAR *s, const WCHAR *sub, int cx, int cy, int sel, const RECT *hide)
{
    int f = sel ? F_KEY : F_SMALL, w1 = TextW(f, s), w2 = sub[0] ? TextW(F_CHIP, sub) : 0, gap = w1 && w2 ? S(7) : 0;
    int w = w1 + gap + w2 + 2 * S(7), h = g_fh[f] + S(6), x = cx - w / 2;
    if ((!s[0] && !sub[0]) || In(hide, cx, cy))
        return;
    Fill(x, cy - h / 2, w, h, C_LABEL_BG);
    if (w1)
        Text(f, s, x + S(7), cy, sel || sub[0] ? C_WHITE : C_KEY_TEXT);
    if (w2)
        Text(F_CHIP, sub, x + S(7) + w1 + gap, cy, 0xFFB0B0B0);
}

/* the tinted area of a ring */
static void RingFill(const UiMark *m, int np, DWORD col)
{
    float y0 = 1e9f, y1 = -1e9f, y, step;
    int i;
    for (i = 0; i < np; i++) {
        if (!Finite(m->pts[i][0]) || !Finite(m->pts[i][1]))
            return;
        y0 = MinF(y0, m->pts[i][1]);
        y1 = MaxF(y1, m->pts[i][1]);
    }
    y0 = MaxF(y0, 0.0f);
    y1 = MinF(y1, (float)g_scrH);
    if (np < 3 || y0 >= y1)
        return;
    step = (float)Max(2, (int)((y1 - y0) / 150.0f));
    for (y = (float)(int)y0; y < y1; y += step) {
        float l = 1e9f, r = -1e9f, c = y + step * 0.5f;
        for (i = 0; i < np; i++) {
            const float *a = m->pts[i], *b = m->pts[(i + 1) % np];
            if ((a[1] <= c) != (b[1] <= c)) {
                float x = a[0] + (b[0] - a[0]) * (c - a[1]) / (b[1] - a[1]);
                l = MinF(l, x);
                r = MaxF(r, x);
            }
        }
        l = MaxF(l, 0.0f);
        r = MinF(r, (float)g_scrW);
        if (l < r)
            Quad(l, y, r - l, MinF(step, y1 - y), &g_tile[T_WHITE], col);
    }
}

/* bent line with an arrow head from one symbol to another */
static void Arrow(const UiMark *m, const Src *ln, DWORD col, DWORD bg)
{
    float dx = m->x2 - m->x, dy = m->y2 - m->y, d, bx, by, px, py, t0, t1, hd = (m->sel ? 24.0f : 18.0f) * g_u;
    float step = m->style & UMS_DASH ? 11.0f * g_u : 14.0f * g_u, sx, sy, ex, ey, hx, hy;
    int i, n, pass;
    Spr *q;
    if (!Finite(m->x) || !Finite(m->y) || !Finite(m->x2) || !Finite(m->y2))
        return;
    d = (float)sqrt(dx * dx + dy * dy);
    t0 = 26.0f * g_u;
    t1 = 34.0f * g_u;
    if (d < t0 + t1 + hd || d > 12000.0f)
        return;
    bx = m->x + dx * 0.5f - dy * 0.12f;
    by = m->y + dy * 0.5f + dx * 0.12f;
    sx = m->x + (bx - m->x) * 2.0f * t0 / d;
    sy = m->y + (by - m->y) * 2.0f * t0 / d;
    ex = m->x2 + (bx - m->x2) * 2.0f * t1 / d;
    ey = m->y2 + (by - m->y2) * 2.0f * t1 / d;
    n = Clamp((int)(d / step), 6, 120);
    for (pass = 0; pass < 2; pass++) {
        const Src *s = pass ? ln : &g_tile[T_LINE_BG];
        px = sx;
        py = sy;
        for (i = 1; i <= n; i++) {
            float t = (float)i / n, u = 1.0f - t, x = u * u * sx + 2 * u * t * bx + t * t * ex, y = u * u * sy + 2 * u * t * by + t * t * ey;
            if (!(m->style & UMS_DASH) || (i & 1))
                LineQuad(px, py, x, y, s, pass ? col : bg);
            px = x;
            py = y;
        }
    }
    dx = ex - bx;
    dy = ey - by;
    d = (float)sqrt(dx * dx + dy * dy);
    if (d < 1.0f || g_textOnly || g_nspr >= MAX_SPR)
        return;
    hx = ex + dx / d * hd * 0.3f;
    hy = ey + dy / d * hd * 0.3f;
    if (hx < -hd || hy < -hd || hx > g_scrW + hd || hy > g_scrH + hd)
        return;
    q = &g_spr[g_nspr++];
    q->w = q->h = hd;
    q->x = hx - hd * 0.5f;
    q->y = hy - hd * 0.5f;
    q->t = g_tile[T_TRI_R];
    q->col = col;
    q->c = dx / d;
    q->s = dy / d;
    q->tex = 0;
}

/* hide = the open panel */
static void Marks(const UiFrame *f, const RECT *hide)
{
    int n = Clamp(f->nmarks, 0, UI_MAXMARKS), i, k, pass;
    WCHAR t[32], t2[40];
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < n; i++) {
            const UiMark *m = &f->marks[i];
            DWORD col = m->col >> 24 ? m->col : m->col | 0xFF000000;
            const Src *ln = &g_tile[m->sel ? T_LINE_SEL : T_LINE];
            DWORD bg = Alpha(0x90000000, (col >> 24) / 255.0f);
            if ((m->kind == UM_ICON) != pass)
                continue;
            lstrcpynW(t, m->text, 32);
            lstrcpynW(t2, m->sub, 40);
            if (m->kind == UM_LINE && (m->style & UMS_ARROW)) {
                Arrow(m, ln, col, bg);
            } else if (m->kind == UM_LINE) {
                LineQuad(m->x, m->y, m->x2, m->y2, &g_tile[T_LINE_BG], bg);
                LineQuad(m->x, m->y, m->x2, m->y2, ln, col);
                if (Finite(m->x) && Finite(m->y) && Finite(m->x2) && Finite(m->y2))
                    MarkLabel(t, t2, (int)((m->x + m->x2) * 0.5f), (int)((m->y + m->y2) * 0.5f), m->sel, hide);
            } else if (m->kind == UM_RING) {
                int np = Clamp(m->npts, 0, 24), low = -1;
                if (m->style & UMS_FILL)
                    RingFill(m, np, Alpha(col, m->sel ? 0.22f : 0.14f));
                for (k = 0; k < np * 2; k++) {
                    const float *a = m->pts[k % np], *b = m->pts[(k + 1) % np];
                    LineQuad(a[0], a[1], b[0], b[1], k < np ? &g_tile[T_LINE_BG] : ln, k < np ? bg : col);
                    if (k < np && Finite(a[0]) && Finite(a[1]) && (low < 0 || a[1] > m->pts[low][1]))
                        low = k;
                }
                if (low >= 0)
                    MarkLabel(t, t2, (int)m->pts[low][0], (int)m->pts[low][1] + S(14), m->sel, hide);
            } else {
                int x, y, d = S(m->sel ? 40.0f : 32.0f), up = 0;
                if (!Finite(m->x) || !Finite(m->y) || m->x < -d || m->y < -d || m->x > g_scrW + d || m->y > g_scrH + d)
                    continue;
                x = (int)(m->x + 0.5f);
                y = (int)(m->y + 0.5f);
                if (In(hide, x, y))
                    continue;
                if (m->icon <= IC_NONE || m->icon >= IC_COUNT) {   /* just a dot */
                    Quad(m->x - d * 0.2f, m->y - d * 0.2f, d * 0.4f, d * 0.4f, &g_tile[T_DISC], 0xC0000000);
                    Quad(m->x - d * 0.14f, m->y - d * 0.14f, d * 0.28f, d * 0.28f, &g_tile[T_DISC], col);
                    d = S(16);
                } else {
                    if ((m->icon == IC_PIN || m->icon == IC_FLAG) && !(m->style & UMS_FLAT)) {
                        up = d / 2 + S(8);
                        LineQuad((float)x, (float)y, (float)x, (float)(y - S(10)), &g_tile[T_LINE], col);
                        Quad(x - S(3) * 1.0f, y - S(3) * 1.0f, S(6) * 1.0f, S(6) * 1.0f, &g_tile[T_DISC], col);
                    }
                    Tile(&g_tile[m->sel ? T_DISC_SEL : T_DISC], x, y - up, m->sel ? 0xE8201410 : 0xC8101010);
                    Tile(&g_tile[m->sel ? T_RING_SEL : T_RING], x, y - up, m->sel ? C_WHITE : col);
                    Tile(&g_ico[m->icon][m->sel ? Z_SEL : Z_MARK], x, y - up, col);
                }
                MarkLabel(t, t2, x, up ? y + S(16) : y + d / 2 + S(13), m->sel, hide);
            }
        }
}

/* small boxes */
/* text box with an accent line */
static int Float(const WCHAR *s, int f, int x0, int x1, int align, int y, DWORD col, DWORD accent, int icon, DWORD bg)
{
    Run r;
    int pad = S(14), lh = g_fh[f] + S(6), iw = icon ? S(30) : 0, w, n, bw, bh, x;
    r.s = s;
    r.col = col;
    n = Flow(f, &r, 1, 0, 0, x1 - x0 - 2 * pad - iw, 0, 4, 0, &w);
    bw = w + 2 * pad + iw + S(4);
    bh = n * lh + S(12);
    x = align < 0 ? x0 : x0 + (x1 - x0 - bw) / 2;
    Fill(x, y, bw, bh, bg);
    if (bg == C_FLOAT_SOLID)
        Box(x, y, bw, bh, Line(), C_BTN_EDGE);
    Fill(x, y, S(4), bh, accent);
    if (icon)
        Tile(&g_ico[icon][Z_NAV], x + S(4) + pad + S(9), y + bh / 2, accent);
    Flow(f, &r, 1, x + S(4) + pad + iw, y + S(6) + lh / 2, x1 - x0 - 2 * pad - iw, lh, 4, 1, NULL);
    return y + bh;
}

static int Hud(const UiFrame *f, int W, int y, const RECT *panel, RECT *box)
{
    int bar = f->hudBar >= 0.0f && Finite(f->hudBar), w, h, step = S(40), x, ty = y + S(8);
    WCHAR a[68], b[100];
    int fa = Fit(F_ROW, F_SMALL, f->hud1, W * 2 / 5, a, 68), fb = Fit(F_KEY, F_CHIP, f->hud2, W * 2 / 5, b, 100);
    w = Max(S(260), Max(TextW(fa, a), TextW(fb, b)) + 2 * S(20));
    w = (w + step - 1) / step * step;
    h = S(8) + (a[0] ? S(26) : 0) + (b[0] ? S(22) : 0) + (bar ? S(14) : 0) + S(5);
    x = (W - w) / 2;
    if (x < panel->right && x + w > panel->left && y < panel->bottom && y + h > panel->top) {
        if (W - panel->right >= w + 2 * S(8))
            x = panel->right + (W - panel->right - w) / 2;
        else if (panel->left >= w + 2 * S(8))
            x = (panel->left - w) / 2;
        else
            return y;
    }
    Fill(x, y, w, h, C_FLOAT_BG);
    Fill(x, y, w, Max(1, S(2)), C_ACCENT);
    if (a[0]) {
        TextC(fa, a, x, x + w, ty + S(13), C_WHITE);
        ty += S(26);
    }
    if (b[0]) {
        TextC(fb, b, x, x + w, ty + S(11), C_INFO_TEXT);
        ty += S(22);
    }
    if (bar) {
        int bx = x + S(20), bw = w - 2 * S(20);
        Fill(bx, ty + S(5), bw, S(6), C_TRACK);
        Fill(bx, ty + S(5), (int)(bw * ClampF(f->hudBar, 0.0f, 1.0f) + 0.5f), S(6), C_ACCENT);
    }
    SetRect(box, x, y, x + w, y + h);
    return y + h;
}

static int StatusLine(const UiFrame *f, int W, int x, int y, int xmax)
{
    WCHAR t[176];
    int fs = Fit(F_SMALL, F_CHIP, f->status, Min(xmax, W * 3 / 5) - x - 2 * S(10), t, 176), h = g_fh[F_SMALL] + S(12);
    if (!t[0])
        return y;
    Fill(x, y, TextW(fs, t) + 2 * S(10), h, C_STATUS_BG);
    Fill(x, y, TextW(fs, t) + 2 * S(10), Max(1, S(2)), C_BADGE);
    Text(fs, t, x + S(10), y + h / 2 + 1, C_WHITE);
    return y + h;
}

static void Fps(const UiFrame *f, int W)
{
    int w = TextW(F_CHIP, f->fps) + 2 * S(6), h = g_fh[F_CHIP] + S(4), x = W - S(6) - w, y = S(6);
    Fill(x, y, w, h, C_STATUS_BG);
    Text(F_CHIP, f->fps, x + S(6), y + h / 2, C_INFO_TEXT);
}

/* pictures of the game */
static void Part(const ArtRef *r, float x, float y, float w, float h, float sx, float sy, float sw, float sh, DWORD col)
{
    Src t;
    t.x = r->x + sx;
    t.y = r->y + sy;
    t.w = sw;
    t.h = sh;
    g_qtex = r->tex + 1;
    Quad(x, y, w, h, &t, col);
    g_qtex = 0;
}

static void Image(const WsItem *it, int x, int y, int w, int h)
{
    ArtRef r;
    DWORD col;
    float fx = ClampF(it->fx, 0.0f, 1.0f), fy = ClampF(it->fy, 0.0f, 1.0f);
    if (g_textOnly || w <= 0 || h <= 0)
        return;
    if (!Art_Use(it->txt, &r)) {
        if (it->kind == WI_IMAGE && it->style == WP_COVER)
            Fill(x, y, w, h, Alpha(0xFF101012, (it->col >> 24) / 255.0f));
        return;
    }
    if (it->kind == WI_IMAGE && it->style == WP_COVER && r.fade < 1.0f)
        Fill(x, y, w, h, Alpha(0xFF101012, (it->col >> 24) / 255.0f));
    col = Alpha(it->col, r.fade);
    if (it->kind == WI_SKIN) {
        float bx[4], by[4], sx[4], sy[4], k = g_u;
        int i, j;
        if ((r.l + r.r) * k > w)
            k = w / (r.l + r.r);
        if ((r.t + r.b) * k > h)
            k = h / (r.t + r.b);
        bx[0] = (float)x;
        bx[1] = (float)(int)(x + r.l * k + 0.5f);
        bx[2] = (float)(int)(x + w - r.r * k + 0.5f);
        bx[3] = (float)(x + w);
        by[0] = (float)y;
        by[1] = (float)(int)(y + r.t * k + 0.5f);
        by[2] = (float)(int)(y + h - r.b * k + 0.5f);
        by[3] = (float)(y + h);
        sx[0] = sy[0] = 0.0f;
        sx[1] = r.l;
        sx[2] = r.w - r.r;
        sx[3] = r.w;
        sy[1] = r.t;
        sy[2] = r.h - r.b;
        sy[3] = r.h;
        for (j = 0; j < 3; j++)
            for (i = 0; i < 3; i++)
                if (i != 1 || j != 1 || it->style != WS_FRAMEONLY)
                    Part(&r, bx[i], by[j], bx[i + 1] - bx[i], by[j + 1] - by[j], sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j], col);
    } else if (it->style == WP_COVER) {
        float sw = r.w, sh = r.h;
        if (r.w * h > r.h * w)
            sw = r.h * w / h;
        else
            sh = r.w * h / w;
        Part(&r, (float)x, (float)y, (float)w, (float)h, (r.w - sw) * fx, (r.h - sh) * fy, sw, sh, col);
    } else if (it->style == WP_FIT) {
        float k = MinF(w / r.w, h / r.h), dw = r.w * k, dh = r.h * k;
        Part(&r, x + (float)(int)((w - dw) * 0.5f), y + (float)(int)((h - dh) * 0.5f), dw, dh, 0, 0, r.w, r.h, col);
    } else {
        Part(&r, (float)x, (float)y, (float)w, (float)h, 0, 0, r.w, r.h, col);
    }
}

/* workspace: the items in their order */
static const wchar_t *WsText(const WsFrame *w, int at) { return at >= 0 && at < WS_MAXTEXT ? w->text + at : L""; }

static void Workspace(const WsFrame *w)
{
    int i, n = Clamp(w->n, 0, WS_MAXITEMS);
    for (i = 0; i < n; i++) {
        const WsItem *it = &w->it[i];
        int x, y, x1, y1, cx, cy;
        if (!Finite(it->x) || !Finite(it->y) || !Finite(it->w) || !Finite(it->h))
            continue;
        x = S(it->x);
        y = S(it->y);
        x1 = S(it->x + it->w);
        y1 = S(it->y + it->h);
        switch (it->kind) {
        case WI_FILL:
            Fill(x, y, x1 - x, y1 - y, it->col);
            break;
        case WI_GRAD:
            if (it->style < G_N)
                Grad(x, y, x1 - x, y1 - y, it->style, (it->col >> 24) / 255.0f);
            break;
        case WI_BOX:
            Box(x, y, x1 - x, y1 - y, Line(), it->col);
            break;
        case WI_TEXT: {
            WCHAR t[TXT_CAP];
            int f = it->style < NF ? it->style : F_TXT, tw;
            int tx;
            lstrcpynW(t, WsText(w, it->txt), TXT_CAP);
            if (x1 > x) {
                if (f == F_BIG && TextW(f, t) > x1 - x + 1)
                    f = F_HEAD;
                if (f == F_HEAD && TextW(f, t) > x1 - x + 1)
                    f = F_TITLE;
                f = Fit(f, f, WsText(w, it->txt), x1 - x + 1, t, TXT_CAP);
            }
            tw = TextW(f, t);
            tx = it->align < 0 ? x : it->align ? x1 - tw : x + (x1 - x - tw) / 2;
            if (it->icon == WT_SHADOW) {
                int o = Max(1, S(k_fpx[f] / 24.0f));
                DWORD sc = Alpha(0xFF000000, (it->col >> 24) / 255.0f * 0.45f);
                Text(f, t, tx + o, y + o, sc);
                Text(f, t, tx - o, y + o, sc);
                Text(f, t, tx, y + 2 * o, sc);
            }
            Text(f, t, tx, y, it->col);
            break;
        }
        case WI_ICON:
            if (it->icon > IC_NONE && it->icon < IC_COUNT && it->style < NZ)
                Tile(&g_ico[it->icon][it->style], x, y, it->col);
            break;
        case WI_DISC:
            Tile(&g_tile[it->style ? T_DISC_SEL : T_DISC], x, y, it->col);
            break;
        case WI_RING:
            Tile(&g_tile[it->style ? T_RING_SEL : T_RING], x, y, it->col);
            break;
        case WI_IMAGE:
        case WI_SKIN:
            Image(it, x, y, x1 - x, y1 - y);
            break;
        case WI_RAMP:
            Quad((float)x, (float)y, (float)(x1 - x), (float)(y1 - y),
                 &g_tile[it->style == WR_LEFT ? T_RAMP_L : it->style == WR_DOWN ? T_RAMP_D : it->style == WR_UP ? T_RAMP_U : T_RAMP], it->col);
            break;
        case WI_CLIP:
            cx = x1 - x;
            cy = y1 - y;
            if (cx > 0 && cy > 0)
                Clip(x, y, x1, y1);
            else
                NoClip();
            break;
        default:
            break;
        }
    }
    NoClip();
}

/* the whole frame */
static float UnitFor(const UiFrame *f, int W, int H)
{
    float s = f->scale > 0.1f && f->scale < 4.0f ? f->scale : 1.0f;
    float u = H / 1080.0f * ClampF(s, 0.6f, 1.6f);
    if (f->ws.n > 0)
        return Ws_Unit(W, H);
    u = MinF(u, MinF((W - 8) / PANEL_W, (H - 8) / PANEL_H));
    return MaxF(0.4f, (int)(u * 256.0f) / 256.0f);
}

static void Layout(const UiFrame *f, int W, int H)
{
    float s = H / 1080.0f;
    int open = f->open && !f->pick[0], left = (int)(HUD_X * s + 0.5f), top = (int)(HUD_Y * s + 0.5f), y = top, mid = 0;
    DWORD tc = f->toastWarn ? C_RISK : C_WHITE, ta = f->toastWarn ? C_RISK : C_ACCENT;
    RECT hud, *p = &g_hit.panel;
    g_nspr = g_ntx = 0;
    g_clipped = 0;
    g_scrW = W;
    g_scrH = H;
    ZeroMemory(&g_hit, sizeof(g_hit));
    g_hit.tick = GetTickCount();
    SetRect(&hud, W, 0, W, 0);
    g_op = f->opacity > 0.05f ? ClampF(f->opacity, 0.4f, 1.0f) : 1.0f;
    if (open)
        PanelRect(f, W, H, p);
    else if (f->cover[0][0]) {
        WCHAR t[96];
        int font = Fit(F_TITLE, F_ROW, f->cover[0], W - W / 5, t, 96), cy = H / 2;
        Fill(0, 0, W, H, C_COVER);
        TextC(font, t, 0, W, cy - S(16), C_WHITE);
        Fill(W / 2 - S(40), cy + S(6), S(80), S(2) > 1 ? S(2) : 2, C_ACCENT);
        font = Fit(F_VAL, F_SMALL, f->cover[1], W - W / 5, t, 96);
        TextC(font, t, 0, W, cy + S(30), C_NOTE);
        return;
    }

    Marks(f, p);
    if (f->fps[0])
        Fps(f, W);
    if (f->hud1[0] || f->hud2[0])
        mid = Hud(f, W, top, p, &hud);
    if (f->ws.n > 0) {
        Workspace(&f->ws);
        if (f->toast[0] && f->ws.toastY && !open) {
            Float(f->toast, F_VAL, W / 5, W - W / 5, 0, S((float)f->ws.toastY), tc, ta, 0, C_FLOAT_BG);
            return;
        }
    }
    if (open) {
        Panel(f, p);
        if (f->toast[0]) {   /* below the panel */
            int n0 = g_nspr, t0 = g_ntx, x0 = p->left, yb;
            y = p->bottom + S(8);
            if (y > 800 * s && p->right - (int)(330 * s) > (p->right - p->left) / 2)
                x0 = Max(x0, (int)(330 * s));
            yb = Float(f->toast, F_VAL, x0, p->right, 0, y, tc, ta, 0, C_FLOAT_BG);
            if (yb > H) {
                g_nspr = n0;
                g_ntx = t0;
                if (p->top - S(8) - (yb - y) >= 0) {
                    Float(f->toast, F_VAL, p->left, p->right, 0, p->top - S(8) - (yb - y), tc, ta, 0, C_FLOAT_BG);
                } else {
                    x0 = p->left + S(SIDE_W) + S(20);
                    yb = Float(f->toast, F_VAL, x0, p->right - S(20), 0, 0, tc, ta, 0, 0);
                    g_nspr = n0;
                    g_ntx = t0;
                    Float(f->toast, F_VAL, x0, p->right - S(20), 0, p->bottom - S(H_INFO) - S(H_BAR) - S(8) - yb, tc, ta, 0,
                          C_FLOAT_SOLID);
                }
            }
        }
        return;
    }
    if (f->pick[0])
        mid = Float(f->pick, F_VAL, W / 8, W - W / 8, 0, mid ? mid + S(8) : top, C_WHITE, C_ACCENT, IC_PIN, C_FLOAT_BG);
    else if (f->status[0])
        y = StatusLine(f, W, left, top, hud.left - S(10)) + S(8);
    if (f->toast[0]) {
        if (mid)
            Float(f->toast, F_VAL, W / 5, W - W / 5, 0, mid + S(8), tc, ta, 0, C_FLOAT_BG);
        else
            Float(f->toast, F_VAL, left, left + (int)(W * 0.45f), -1, y, tc, ta, 0, C_FLOAT_BG);
    }
}

/* resources */
static IDirect3DTexture9 *g_art9[ART_MAXTEX];
static ID3D10ShaderResourceView *g_art10[ART_MAXTEX];

static void FreeArt(int all)   /* textures of pictures */
{
    int i;
    for (i = 0; i < ART_MAXTEX; i++)
        if ((g_art9[i] || g_art10[i]) ? all || Art_Idle(i) : Art_Idle(i)) {
            Rel(&g_art9[i]);
            Rel(&g_art10[i]);
            Art_Lost(i);
        }
}

static void Release9(void)
{
    int i;
    FreeArt(1);
    for (i = 0; i < NF; i++)
        Rel(&g_f9[i]);
    Rel(&g_tex9);
    Rel(&g_sp9);
    g_panel9 = 0;
    g_dev9 = NULL;
}

static void ReleasePanel10(void)
{
    FreeArt(1);
    Rel(&g_sp10);
    Rel(&g_srv10);
    Rel(&g_tex10);
    Rel(&g_bs10);
    Rel(&g_rs10);
    g_panel10 = 0;
}

static void Release10(void)
{
    int i;
    for (i = 0; i < NF; i++)
        Rel(&g_f10[i]);
    ReleasePanel10();
    Rel(&g_sb);
    g_dev10 = NULL;
}

static unsigned char __cdecl ResourceCallback(unsigned char reload, void *ctx)
{
    if (!reload) {
        Release9();
        Release10();
    }
    return 1;
}

static void RegisterCallback(void *renderer)
{
    if (!renderer || renderer == g_cbRenderer)
        return;
    ((void(__stdcall *)(void *, void *, void *))FN_ADDRESCB)(renderer, (void *)ResourceCallback, NULL);
    g_cbRenderer = renderer;
    Log("Menu: resource callback registered with renderer %p", renderer);
}

/* The frame to draw, NULL = nothing */
static const UiFrame *TakeFrame(void)
{
    const UiFrame *f = NULL;
    static DWORD swept;
    if (GetTickCount() - swept > 2000) {
        swept = GetTickCount();
        FreeArt(0);
    }
    if (g_frameErr >= 10 || ModSave_HideOverlay())
        return NULL;
    __try {
        f = Menu_Frame();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_frameErr++;
        Log("Menu: exception %08X while building the menu (%d)%s", GetExceptionCode(), g_frameErr,
            g_frameErr >= 10 ? ", display switched off" : "");
        f = NULL;
    }
    if (f && !f->open && !f->pick[0] && !f->toast[0] && !f->status[0] && !f->hud1[0] && !f->hud2[0] && f->nmarks <= 0 && !f->fps[0] &&
        !f->cover[0][0] && f->ws.n <= 0)
        f = NULL;
    if (!f)
        g_hit.open = 0;
    return f;
}

static void DrawTextsOnly(int api);

/* Direct3D 9 */
static BOOL LoadD3DX9(void)
{
    if (!p_CreateFont9) {
        HMODULE m = GetModuleHandleA("d3dx9_33.dll");
        if (!m)
            m = LoadLibraryA("d3dx9_33.dll");
        if (m) {
            p_CreateSprite9 = (CreateSprite9_t)GetProcAddress(m, "D3DXCreateSprite");
            p_CreateFont9 = (CreateFont9_t)GetProcAddress(m, "D3DXCreateFontW");
        }
    }
    return p_CreateFont9 && p_CreateSprite9;
}

static BOOL MakeFont9(IDirect3DDevice9 *dev, int f)
{
    if (SUCCEEDED(p_CreateFont9(dev, -g_fh[f], 0, g_weight, 1, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, ANTIALIASED_QUALITY,
                                DEFAULT_PITCH | FF_DONTCARE, g_face, &g_f9[f])) && g_f9[f])
        return TRUE;
    g_f9[f] = NULL;
    return FALSE;
}

static BOOL MakeAtlas9(IDirect3DDevice9 *dev)
{
    D3DLOCKED_RECT lr;
    int y;
    if (!g_al || FAILED(p_CreateSprite9(dev, &g_sp9)) || !g_sp9)
        return FALSE;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, (UINT)g_aw, (UINT)g_ah, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g_tex9,
                                              NULL)) || !g_tex9)
        return FALSE;
    if (FAILED(IDirect3DTexture9_LockRect(g_tex9, 0, &lr, NULL, 0)))
        return FALSE;
    for (y = 0; y < g_ah; y++)
        RowPixels(y, (DWORD *)((BYTE *)lr.pBits + y * lr.Pitch));
    IDirect3DTexture9_UnlockRect(g_tex9, 0);
    return TRUE;
}

static BOOL Create9(IDirect3DDevice9 *dev, UINT w, UINT h)
{
    DWORD t0 = GetTickCount();
    int f;
    if (!Bake((int)h)) {
        FreeAtlas();
        Log("Menu: no glyphs from GDI, no DX9 display");
        return FALSE;
    }
    g_dev9 = dev;
    g_panel9 = MakeAtlas9(dev);
    FreeAtlas();
    if (!g_panel9) {
        Log("Menu: DX9 panels not available (sprite %p, texture %p), text only", (void *)g_sp9, (void *)g_tex9);
        Rel(&g_tex9);
        Rel(&g_sp9);
        for (f = 0; f < NF; f++)
            if (!MakeFont9(dev, f)) {
                Log("Menu: DX9 font could not be created, no DX9 display");
                Release9();
                return FALSE;
            }
    }
    Log("Menu: DX9 display created (%ux%u, scale %.2f, texture %dx%d, %lu ms)", w, h, g_u, g_aw, g_ah, GetTickCount() - t0);
    return TRUE;
}

/* the pictures of this frame that were loaded since the last one */
static void MakeArt9(IDirect3DDevice9 *dev)
{
    int i, l, y;
    for (i = 0; i < g_nspr; i++) {
        int t = g_spr[i].tex - 1, ok = 1;
        ArtPix p;
        const BYTE *s;
        IDirect3DTexture9 *tex = NULL;
        if (t < 0 || g_art9[t] || !Art_Pixels(t, &p))
            continue;
        if (FAILED(IDirect3DDevice9_CreateTexture(dev, (UINT)p.w, (UINT)p.h, (UINT)p.levels, 0, p.fmt == ART_DXT1 ? D3DFMT_DXT1 : D3DFMT_A8R8G8B8,
                                                  D3DPOOL_MANAGED, &tex, NULL)) || !tex) {
            Art_Made(t, 0);
            continue;
        }
        for (l = 0, s = p.px; l < p.levels && ok; l++) {
            D3DLOCKED_RECT lr;
            int w = Max(1, p.w >> l), h = Max(1, p.h >> l), row = p.fmt == ART_DXT1 ? (w + 3) / 4 * 8 : w * 4, n = p.fmt == ART_DXT1 ? (h + 3) / 4 : h;
            if (FAILED(IDirect3DTexture9_LockRect(tex, (UINT)l, &lr, NULL, 0))) {
                ok = 0;
                break;
            }
            for (y = 0; y < n; y++, s += row)
                CopyMemory((BYTE *)lr.pBits + y * lr.Pitch, s, row);
            IDirect3DTexture9_UnlockRect(tex, (UINT)l);
        }
        if (ok)
            g_art9[t] = tex;
        else
            Rel(&tex);
        Art_Made(t, ok);
    }
}

static void Sprites9(void)
{
    float m[16];
    int i;
    for (i = 0; i < g_nspr; i++) {
        const Spr *q = &g_spr[i];
        IDirect3DTexture9 *tex = q->tex ? g_art9[q->tex - 1] : g_tex9;
        RECT src;
        float sx, sy, cx = q->x + q->w * 0.5f, cy = q->y + q->h * 0.5f;
        if (!tex)
            continue;
        src.left = (LONG)(q->t.x + 0.5f);
        src.top = (LONG)(q->t.y + 0.5f);
        src.right = Max(src.left + 1, (int)(q->t.x + q->t.w + 0.5f));
        src.bottom = Max(src.top + 1, (int)(q->t.y + q->t.h + 0.5f));
        sx = q->w / (src.right - src.left);
        sy = q->h / (src.bottom - src.top);
        ZeroMemory(m, sizeof(m));
        m[0] = sx * q->c;
        m[1] = sx * q->s;
        m[4] = -sy * q->s;
        m[5] = sy * q->c;
        m[10] = m[15] = 1.0f;
        m[12] = q->s == 0.0f ? q->x : cx - (q->w * q->c - q->h * q->s) * 0.5f;
        m[13] = q->s == 0.0f ? q->y : cy - (q->w * q->s + q->h * q->c) * 0.5f;
        g_sp9->v->SetTransform(g_sp9, m);
        g_sp9->v->Draw(g_sp9, tex, &src, NULL, NULL, q->col);
    }
}

/* Device-only part */
static void Draw9(IDirect3DDevice9 *dev, IDirect3DSurface9 *bb, const D3DSURFACE_DESC *pd, const UiFrame *fr)
{
    IDirect3DSurface9 *old = NULL;
    D3DVIEWPORT9 vp;
    D3DSURFACE_DESC desc = *pd;
    int haveVp;
    volatile int begun = 0;

    g_u = UnitFor(fr, (int)desc.Width, (int)desc.Height);
    if (g_dev9 && (g_dev9 != (void *)dev || g_bakeH != (int)desc.Height || g_bakeU != g_u))
        Release9();
    if (!g_dev9 && !Create9(dev, desc.Width, desc.Height)) {
        g_off9 = 1;
        return;
    }
    g_textOnly = !g_panel9;
    Layout(fr, (int)desc.Width, (int)desc.Height);
    MakeArt9(dev);
    haveVp = SUCCEEDED(IDirect3DDevice9_GetViewport(dev, &vp));
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old);
    IDirect3DDevice9_SetRenderTarget(dev, 0, bb);
    __try {
        if (!g_panel9) {
            DrawTextsOnly(9);
        } else if (SUCCEEDED(g_sp9->v->Begin(g_sp9, XSPRITE_ALPHABLEND))) {
            begun = 1;
            Sprites9();
        }
    } __finally {
        if (begun)
            g_sp9->v->End(g_sp9);
        if (old) {
            IDirect3DDevice9_SetRenderTarget(dev, 0, old);
            IDirect3DSurface9_Release(old);
        }
        if (haveVp)
            IDirect3DDevice9_SetViewport(dev, &vp);
    }
}

static void Hook9(void *renderer, IDirect3DDevice9 *dev)
{
    IDirect3DSurface9 *bb = *(IDirect3DSurface9 **)((BYTE *)renderer + 0x29C);
    D3DSURFACE_DESC desc;
    const UiFrame *f;
    if (!bb || FAILED(IDirect3DSurface9_GetDesc(bb, &desc)) || !desc.Width || !desc.Height)
        return;
    g_scrW = (int)desc.Width;
    g_scrH = (int)desc.Height;
    f = TakeFrame();
    if (!f)
        return;
    if (!LoadD3DX9()) {
        Log("Menu: d3dx9_33.dll / D3DXCreateFontW not found, no DX9 display");
        g_off9 = 1;
        return;
    }
    RegisterCallback(renderer);
    Draw9(dev, bb, &desc, f);
}

void __stdcall Ov_Hook9(void *renderer, void *device)
{
    if (g_off9 || !renderer || !device || !*(volatile BYTE *)G_DEVREADY)
        return;
    __try {
        Hook9(renderer, (IDirect3DDevice9 *)device);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off9 = 1;
        g_hit.open = 0;
        Log("Menu: exception %08X while drawing (DX9), display switched off", GetExceptionCode());
    }
}

/* Direct3D 10 */
static BOOL LoadD3DX10(void)
{
    if (!p_CreateFont10) {
        HMODULE m = GetModuleHandleA("d3dx10_33.dll");
        HMODULE d = GetModuleHandleA("d3d10.dll");
        if (!m)
            m = LoadLibraryA("d3dx10_33.dll");
        if (!d)
            d = LoadLibraryA("d3d10.dll");
        if (m) {
            p_CreateFont10 = (CreateFont10_t)GetProcAddress(m, "D3DX10CreateFontW");
            p_CreateSprite10 = (CreateSprite10_t)GetProcAddress(m, "D3DX10CreateSprite");
        }
        if (d) {
            p_MaskAll = (MaskAll_t)GetProcAddress(d, "D3D10StateBlockMaskEnableAll");
            p_CreateSB = (CreateSB_t)GetProcAddress(d, "D3D10CreateStateBlock");
        }
    }
    return p_CreateFont10 && p_MaskAll && p_CreateSB;
}

static BOOL MakeFont10(ID3D10Device *dev, int f)
{
    if (SUCCEEDED(p_CreateFont10(dev, -g_fh[f], 0, g_weight, 1, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, ANTIALIASED_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, g_face, &g_f10[f])) && g_f10[f])
        return TRUE;
    g_f10[f] = NULL;
    return FALSE;
}

#define SPR_BATCH 1024

static BOOL MakePanel10(ID3D10Device *dev)
{
    enum { BAND = 64 };
    D3D10_TEXTURE2D_DESC td;
    D3D10_BLEND_DESC bd;
    D3D10_RASTERIZER_DESC rd;
    DWORD *px;
    int i, y, r;
    if (!g_al || !p_CreateSprite10 || FAILED(p_CreateSprite10(dev, SPR_BATCH, &g_sp10)) || !g_sp10)
        return FALSE;
    ZeroMemory(&td, sizeof(td));
    td.Width = (UINT)g_aw;
    td.Height = (UINT)g_ah;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D10_USAGE_DEFAULT;
    td.BindFlags = D3D10_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D10Device_CreateTexture2D(dev, &td, NULL, &g_tex10)) || !g_tex10 ||
        FAILED(ID3D10Device_CreateShaderResourceView(dev, (ID3D10Resource *)g_tex10, NULL, &g_srv10)) || !g_srv10)
        return FALSE;
    px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)g_aw * BAND * 4);
    if (!px)
        return FALSE;
    for (y = 0; y < g_ah; y += BAND) {
        D3D10_BOX box;
        int n = Min(BAND, g_ah - y);
        for (r = 0; r < n; r++)
            RowPixels(y + r, px + r * g_aw);
        for (i = 0; i < n * g_aw; i++)
            px[i] = (px[i] & 0xFF00FF00) | ((px[i] >> 16) & 0xFF) | ((px[i] & 0xFF) << 16);
        box.left = 0;
        box.right = (UINT)g_aw;
        box.top = (UINT)y;
        box.bottom = (UINT)(y + n);
        box.front = 0;
        box.back = 1;
        ID3D10Device_UpdateSubresource(dev, (ID3D10Resource *)g_tex10, 0, &box, px, (UINT)g_aw * 4, 0);
    }
    HeapFree(GetProcessHeap(), 0, px);
    ZeroMemory(&bd, sizeof(bd));
    bd.BlendEnable[0] = TRUE;
    bd.SrcBlend = D3D10_BLEND_SRC_ALPHA;
    bd.DestBlend = D3D10_BLEND_INV_SRC_ALPHA;
    bd.BlendOp = D3D10_BLEND_OP_ADD;
    bd.SrcBlendAlpha = D3D10_BLEND_ONE;
    bd.DestBlendAlpha = D3D10_BLEND_INV_SRC_ALPHA;
    bd.BlendOpAlpha = D3D10_BLEND_OP_ADD;
    for (i = 0; i < 8; i++)
        bd.RenderTargetWriteMask[i] = D3D10_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(ID3D10Device_CreateBlendState(dev, &bd, &g_bs10)) || !g_bs10)
        return FALSE;
    ZeroMemory(&rd, sizeof(rd));
    rd.FillMode = D3D10_FILL_SOLID;
    rd.CullMode = D3D10_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D10Device_CreateRasterizerState(dev, &rd, &g_rs10)) || !g_rs10)
        return FALSE;
    return TRUE;
}

static BOOL Create10(ID3D10Device *dev, UINT w, UINT h)
{
    D3D10_STATE_BLOCK_MASK mask;
    DWORD t0 = GetTickCount();
    int f;
    if (!Bake((int)h)) {
        FreeAtlas();
        Log("Menu: no glyphs from GDI, no DX10 display");
        return FALSE;
    }
    if (FAILED(p_MaskAll(&mask)) || FAILED(p_CreateSB(dev, &mask, &g_sb)) || !g_sb) {
        FreeAtlas();
        Log("Menu: DX10 state block could not be created, no DX10 display");
        Release10();
        return FALSE;
    }
    g_dev10 = dev;
    g_panel10 = MakePanel10(dev);
    FreeAtlas();
    if (!g_panel10) {
        Log("Menu: DX10 panels not available, text only");
        ReleasePanel10();
        for (f = 0; f < NF; f++)
            if (!MakeFont10(dev, f)) {
                Log("Menu: DX10 font could not be created, no DX10 display");
                Release10();
                return FALSE;
            }
    }
    Log("Menu: DX10 display created (%ux%u, scale %.2f, texture %dx%d, panels %d, %lu ms)", w, h, g_u, g_aw, g_ah, g_panel10,
        GetTickCount() - t0);
    return TRUE;
}

static void MakeArt10(ID3D10Device *dev)
{
    int i, l;
    for (i = 0; i < g_nspr; i++) {
        int t = g_spr[i].tex - 1;
        ArtPix p;
        const BYTE *s;
        D3D10_TEXTURE2D_DESC td;
        D3D10_SUBRESOURCE_DATA sd[16];
        ID3D10Texture2D *tex = NULL;
        if (t < 0 || g_art10[t] || !Art_Pixels(t, &p) || p.levels > 16)
            continue;
        ZeroMemory(&td, sizeof(td));
        td.Width = (UINT)p.w;
        td.Height = (UINT)p.h;
        td.MipLevels = (UINT)p.levels;
        td.ArraySize = 1;
        td.Format = p.fmt == ART_DXT1 ? DXGI_FORMAT_BC1_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D10_USAGE_IMMUTABLE;
        td.BindFlags = D3D10_BIND_SHADER_RESOURCE;
        if (p.fmt == ART_ARGB) {
            DWORD *px = (DWORD *)(UINT_PTR)p.px;
            int n = p.w * p.h;
            for (; n; n--, px++)
                *px = (*px & 0xFF00FF00) | ((*px >> 16) & 0xFF) | ((*px & 0xFF) << 16);
        }
        for (l = 0, s = p.px; l < p.levels; l++) {
            int w = Max(1, p.w >> l), h = Max(1, p.h >> l);
            sd[l].pSysMem = s;
            sd[l].SysMemPitch = (UINT)(p.fmt == ART_DXT1 ? (w + 3) / 4 * 8 : w * 4);
            sd[l].SysMemSlicePitch = 0;
            s += sd[l].SysMemPitch * (p.fmt == ART_DXT1 ? (h + 3) / 4 : h);
        }
        if (SUCCEEDED(ID3D10Device_CreateTexture2D(dev, &td, sd, &tex)) && tex &&
            FAILED(ID3D10Device_CreateShaderResourceView(dev, (ID3D10Resource *)tex, NULL, &g_art10[t])))
            g_art10[t] = NULL;
        Rel(&tex);
        Art_Made(t, g_art10[t] != NULL);
    }
}

static void Sprites10(UINT w, UINT h)
{
    static XSpriteItem10 item[SPR_BATCH];
    float view[16], proj[16];
    int i, k, n, m;
    ZeroMemory(view, sizeof(view));
    view[0] = view[5] = view[10] = view[15] = 1.0f;
    CopyMemory(proj, view, sizeof(proj));
    proj[0] = 2.0f / w;
    proj[5] = -2.0f / h;
    proj[12] = -1.0f;
    proj[13] = 1.0f;
    g_sp10->v->SetViewTransform(g_sp10, view);
    g_sp10->v->SetProjectionTransform(g_sp10, proj);
    if (FAILED(g_sp10->v->Begin(g_sp10, 0)))
        return;
    for (i = 0; i < g_nspr; i += n) {
        n = Min(SPR_BATCH, g_nspr - i);
        for (k = m = 0; k < n; k++) {
            const Spr *q = &g_spr[i + k];
            XSpriteItem10 *s = &item[m];
            float tw = (float)g_aw, th = (float)g_ah;
            ID3D10ShaderResourceView *srv = g_srv10;
            if (q->tex) {
                int aw, ah;
                srv = g_art10[q->tex - 1];
                if (!srv)
                    continue;
                Art_TexSize(q->tex - 1, &aw, &ah);
                tw = (float)aw;
                th = (float)ah;
            }
            m++;
            ZeroMemory(s->world, sizeof(s->world));
            s->world[0] = q->w * q->c;
            s->world[1] = q->w * q->s;
            s->world[4] = q->h * q->s;
            s->world[5] = -q->h * q->c;
            s->world[10] = s->world[15] = 1.0f;
            s->world[12] = q->x + q->w * 0.5f;
            s->world[13] = q->y + q->h * 0.5f;
            s->u = q->t.x / tw;
            s->v = q->t.y / th;
            s->du = q->t.w / tw;
            s->dv = q->t.h / th;
            s->color = ToXColor(q->col);
            s->tex = srv;
            s->texIndex = 0;
        }
        if (m)
            g_sp10->v->DrawSpritesImmediate(g_sp10, item, (UINT)m, sizeof(XSpriteItem10), 0);
    }
    g_sp10->v->End(g_sp10);
}

/* Device-only part (no game addresses), also used by tests/uitest.c */
static void Draw10(ID3D10Device *dev, ID3D10RenderTargetView *rtv, UINT w, UINT hgt, const UiFrame *fr)
{
    static const FLOAT zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    D3D10_VIEWPORT vp;

    g_u = UnitFor(fr, (int)w, (int)hgt);
    if (g_dev10 && (g_dev10 != (void *)dev || g_bakeH != (int)hgt || g_bakeU != g_u))
        Release10();
    if (!g_dev10 && !Create10(dev, w, hgt)) {
        g_off10 = 1;
        return;
    }
    g_textOnly = !g_panel10;
    Layout(fr, (int)w, (int)hgt);
    MakeArt10(dev);
    g_sb->lpVtbl->Capture(g_sb);
    __try {
        ID3D10Device_OMSetRenderTargets(dev, 1, &rtv, NULL);
        vp.TopLeftX = 0;
        vp.TopLeftY = 0;
        vp.Width = w;
        vp.Height = hgt;
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        ID3D10Device_RSSetViewports(dev, 1, &vp);
        if (g_panel10) {
            ID3D10Device_OMSetBlendState(dev, g_bs10, zero, 0xFFFFFFFF);
            ID3D10Device_RSSetState(dev, g_rs10);
            if (g_nspr)
                Sprites10(w, hgt);
        } else {
            DrawTextsOnly(10);
        }
    } __finally {
        g_sb->lpVtbl->Apply(g_sb);
        g_sb->lpVtbl->ReleaseAllDeviceObjects(g_sb);
    }
}

static void Hook10(void *renderer, BYTE *screen)
{
    ID3D10Device *dev = *(ID3D10Device **)G_DEV10;
    ID3D10RenderTargetView *rtv = *(ID3D10RenderTargetView **)(screen + 0x10);   /* game's back-buffer view */
    void **screens = *(void ***)((BYTE *)renderer + 0x2AC);
    UINT w = *(UINT *)(screen + 0x1C), hgt = *(UINT *)(screen + 0x20);
    const UiFrame *f;

    if (!dev || !rtv || !screens || screens[0] != (void *)screen || !w || !hgt)
        return;
    g_scrW = (int)w;
    g_scrH = (int)hgt;
    f = TakeFrame();
    if (!f)
        return;
    if (!LoadD3DX10()) {
        Log("Menu: d3dx10_33.dll / d3d10.dll functions not found, no DX10 display");
        g_off10 = 1;
        return;
    }
    RegisterCallback(renderer);
    Draw10(dev, rtv, w, hgt, f);
}

void __stdcall Ov_Hook10(void *renderer, void *screen)
{
    if (g_off10 || !renderer || !screen || !*(volatile BYTE *)G_DEVREADY)
        return;
    __try {
        Hook10(renderer, (BYTE *)screen);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off10 = 1;
        g_hit.open = 0;
        Log("Menu: exception %08X while drawing (DX10), display switched off", GetExceptionCode());
    }
}

/* fallback without sprite or atlas: D3DX fonts, readable on any background */
static void TextCall(int api, const OText *t, int dx, int dy, DWORD col)
{
    RECT r;
    SetRect(&r, t->x + dx, t->y + dy, t->x + dx + 4000, t->y + dy + 400);
    if (api == 9)
        g_f9[t->font]->v->DrawTextW(g_f9[t->font], NULL, t->s, -1, &r, DT_SINGLELINE | DT_NOCLIP, col);
    else
        g_f10[t->font]->v->DrawTextW(g_f10[t->font], NULL, t->s, -1, &r, DT_SINGLELINE | DT_NOCLIP, ToXColor(col));
}

static void DrawTextsOnly(int api)
{
    int i, o = g_fh[F_ROW] / 24 + 1;
    for (i = 0; i < g_ntx; i++) {
        const OText *t = &g_tx[i];
        TextCall(api, t, -o, 0, C_OUTLINE);
        TextCall(api, t, o, 0, C_OUTLINE);
        TextCall(api, t, 0, -o, C_OUTLINE);
        TextCall(api, t, 0, o, C_OUTLINE);
        TextCall(api, t, 0, 0, t->col);
    }
}
