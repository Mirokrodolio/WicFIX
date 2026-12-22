/* pictures from the .sdf archives of the game */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "wicfix.h"
#include "art.h"
#include "art_cuts.inc"
#define NCUT ((int)(sizeof(k_cut) / sizeof(k_cut[0])))

enum { A_IDLE, A_WANT, A_LOADED, A_MADE, A_BAD };
enum { K_PIC, K_SMALL, K_SHEET };
typedef struct {
    char path[80];              /* lower case, '/' */
    int kind;
    volatile LONG state;        /* A_* */
    DWORD used, made;           /* ticks */
    int w, h, fmt, levels;      /* of the texture */
    BYTE *px;
    int arc;
    DWORD off, csize, dsize, flags;
} Tex;
static Tex s_tex[ART_MAXTEX];
static volatile LONG s_ntex;
static HANDLE s_wake;
static int s_dead;

#define SKIN_BASE 1000
#define IDLE_MS   20000

/* paintings of the campaign, in the order of the maps' folders */
static const char *const k_mis[][2] = {
    { "berlin1", "ru_pr_1_final_picture" }, { "europe2", "pr_07_final" }, { "europe4", "pr_06_final" }, { "newyork1", "pr_10_final" },
    { "norway1", "ru_pr_4_final_picture" }, { "russia2", "pr_08_final" }, { "russia3", "ru_pr_5_final_picture" }, { "russia4", "pr_09_final" },
    { "seattle1", "pr_14_final" }, { "seattle2", "pr_01_final" }, { "seattle3", "pr_02_final" }, { "seattle4", "pr_13_final" },
    { "usfarmland1", "ru_pr_2_final_picture" }, { "usfarmland2", "pr_11_final" }, { "usfarmland3", "pr_04_final" },
    { "usfarmland4", "ru_pr_6_final_picture" }, { "usfarmland5", "ru_pr_3_final_picture" }, { "ustown1", "pr_12_final" },
    { "ustown3", "pr_05_final" }, { "ustown4", "pr_03_final" } };

/* zlib: unpack with a window, the bytes go to a sink */
typedef struct Sink { void (*put)(struct Sink *, const BYTE *, DWORD); BYTE *to; DWORD at, cap; } Sink;
#define WIN 32768
#define FASTB 10
typedef struct { WORD count[16], sym[288]; WORD fast[1 << FASTB]; } Huff;
typedef struct { const BYTE *p, *e; DWORD bits; int n, bad; BYTE *win; DWORD pos; Sink *s; } Inf;

static DWORD Bits(Inf *f, int k)
{
    DWORD v;
    while (f->n < k) {
        if (f->p < f->e)
            f->bits |= (DWORD)*f->p++ << f->n;
        else if (++f->bad > 4)
            return 0;
        f->n += 8;
    }
    v = f->bits & ((1u << k) - 1);
    f->bits >>= k;
    f->n -= k;
    return v;
}

static int MakeHuff(Huff *h, const BYTE *len, int n)
{
    WORD offs[16];
    int i, left = 1, code = 0, k;
    ZeroMemory(h, sizeof(*h));
    for (i = 0; i < n; i++)
        h->count[len[i]]++;
    h->count[0] = 0;
    for (i = 1; i < 16; i++) {
        left = (left << 1) - h->count[i];
        if (left < 0)
            return 0;
    }
    offs[1] = 0;
    for (i = 1; i < 15; i++)
        offs[i + 1] = (WORD)(offs[i] + h->count[i]);
    for (i = 0; i < n; i++)
        if (len[i])
            h->sym[offs[len[i]]++] = (WORD)i;
    for (i = 1, k = 0; i <= FASTB; i++, code <<= 1) {
        int c;
        for (c = 0; c < h->count[i]; c++, k++, code++) {
            int r = 0, b;
            for (b = 0; b < i; b++)
                r |= (code >> b & 1) << (i - 1 - b);
            for (; r < 1 << FASTB; r += 1 << i)
                h->fast[r] = (WORD)(h->sym[k] << 4 | i);
        }
    }
    return 1;
}

static int Sym(Inf *f, const Huff *h)
{
    int code = 0, first = 0, index = 0, l;
    WORD q;
    while (f->n < 15 && f->p < f->e) {
        f->bits |= (DWORD)*f->p++ << f->n;
        f->n += 8;
    }
    q = h->fast[f->bits & ((1 << FASTB) - 1)];
    if (q && (q & 15) <= f->n) {
        f->bits >>= q & 15;
        f->n -= q & 15;
        return q >> 4;
    }
    for (l = 1; l < 16; l++) {
        code |= (int)Bits(f, 1);
        if (code - h->count[l] < first)
            return h->sym[index + code - first];
        index += h->count[l];
        first = (first + h->count[l]) << 1;
        code <<= 1;
        if (f->bad > 4)
            break;
    }
    f->bad = 99;
    return 256;
}

static void Out(Inf *f, BYTE c)
{
    f->win[f->pos++ & (WIN - 1)] = c;
    if (!(f->pos & (WIN - 1)))
        f->s->put(f->s, f->win, WIN);
}

/* one zlib stream; returns the bytes read, 0 = damaged */
static DWORD Inflate(const BYTE *src, DWORD n, Sink *s, BYTE *win)
{
    static const WORD lb[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const BYTE lx[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const WORD db[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
                               8193, 12289, 16385, 24577 };
    static const BYTE dx[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    static const BYTE ord[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    static Huff hl, hd;
    Inf f;
    int last, i;
    if (n < 6 || (src[0] & 15) != 8 || (src[0] << 8 | src[1]) % 31 || src[1] & 0x20)
        return 0;
    ZeroMemory(&f, sizeof(f));
    f.p = src + 2;
    f.e = src + n;
    f.win = win;
    f.s = s;
    do {
        int type;
        last = (int)Bits(&f, 1);
        type = (int)Bits(&f, 2);
        if (type == 0) {
            DWORD len;
            Bits(&f, f.n & 7);
            len = Bits(&f, 16);
            if ((Bits(&f, 16) ^ 0xFFFF) != len || f.bad)
                return 0;
            for (; len; len--)
                Out(&f, (BYTE)Bits(&f, 8));
        } else if (type == 3) {
            return 0;
        } else {
            BYTE len[320];
            ZeroMemory(len, sizeof(len));
            if (type == 1) {
                for (i = 0; i < 288; i++)
                    len[i] = (BYTE)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
                MakeHuff(&hl, len, 288);
                for (i = 0; i < 30; i++)
                    len[i] = 5;
                MakeHuff(&hd, len, 30);
            } else {
                int nl = (int)Bits(&f, 5) + 257, nd = (int)Bits(&f, 5) + 1, nc = (int)Bits(&f, 4) + 4;
                if (nl > 286 || nd > 30)
                    return 0;
                for (i = 0; i < nc; i++)
                    len[ord[i]] = (BYTE)Bits(&f, 3);
                if (!MakeHuff(&hl, len, 19))
                    return 0;
                ZeroMemory(len, sizeof(len));
                for (i = 0; i < nl + nd; ) {
                    int c = Sym(&f, &hl), rep, v = 0;
                    if (f.bad)
                        return 0;
                    if (c < 16) {
                        len[i++] = (BYTE)c;
                        continue;
                    }
                    if (c == 16) {
                        if (!i)
                            return 0;
                        v = len[i - 1];
                        rep = 3 + (int)Bits(&f, 2);
                    } else {
                        rep = c == 17 ? 3 + (int)Bits(&f, 3) : 11 + (int)Bits(&f, 7);
                    }
                    if (i + rep > nl + nd)
                        return 0;
                    while (rep--)
                        len[i++] = (BYTE)v;
                }
                {
                    BYTE dl[32];
                    ZeroMemory(dl, sizeof(dl));
                    CopyMemory(dl, len + nl, nd);
                    if (!MakeHuff(&hd, dl, nd) || !MakeHuff(&hl, len, nl))
                        return 0;
                }
            }
            for (;;) {
                int c = Sym(&f, &hl);
                if (c < 256) {
                    Out(&f, (BYTE)c);
                } else if (c == 256) {
                    break;
                } else {
                    DWORD l, d;
                    c -= 257;
                    if (c >= 29)
                        return 0;
                    l = lb[c] + Bits(&f, lx[c]);
                    c = Sym(&f, &hd);
                    if (c >= 30)
                        return 0;
                    d = db[c] + Bits(&f, dx[c]);
                    if (d > f.pos)
                        return 0;
                    while (l--)
                        Out(&f, f.win[(f.pos - d) & (WIN - 1)]);
                }
                if (f.bad > 4)
                    return 0;
            }
        }
        if (f.bad > 4)
            return 0;
    } while (!last);
    if (f.pos & (WIN - 1))
        s->put(s, f.win, f.pos & (WIN - 1));
    f.p -= f.n / 8;
    return (DWORD)(f.p - src) + 4 <= n ? (DWORD)(f.p - src) + 4 : 0;   /* + checksum */
}

static void PutMem(Sink *s, const BYTE *b, DWORD n)
{
    if (s->at < s->cap)
        CopyMemory(s->to + s->at, b, n < s->cap - s->at ? n : s->cap - s->at);
    s->at += n;
}

#define SHEET_W 2048
static void PutSheet(Sink *s, const BYTE *b, DWORD n)
{
    static BYTE row[SHEET_W * 4];
    while (n) {
        DWORD x = s->at % sizeof(row), k = sizeof(row) - x;
        if (k > n)
            k = n;
        CopyMemory(row + x, b, k);
        s->at += k;
        b += k;
        n -= k;
        if (x + k == sizeof(row)) {
            int y = (int)(s->at / sizeof(row)) - 1, i;
            for (i = 0; i < NCUT; i++)
                if (y >= k_cut[i].y && y < k_cut[i].y + k_cut[i].h)
                    CopyMemory(s->to + ((k_cut[i].dy + y - k_cut[i].y) * CUT_W + k_cut[i].dx) * 4, row + k_cut[i].x * 4, k_cut[i].w * 4);
        }
    }
}

/* archives */
static const BYTE k_arc[] = { 65, 60, 47, 45, 40, 35, 30, 25, 21, 20, 5, 4, 3, 2, 1 };
#define NARC ((int)sizeof(k_arc))

static HANDLE OpenArc(int i)
{
    char p[MAX_PATH + 16], *s;
    DWORD n = GetModuleFileNameA(NULL, p, MAX_PATH);
    if (!n || n >= MAX_PATH || (s = strrchr(p, '\\')) == NULL)
        return INVALID_HANDLE_VALUE;
    wsprintfA(s + 1, "wic%d.sdf", k_arc[i]);
    return CreateFileA(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

static BYTE *ReadAt(HANDLE f, DWORD off, DWORD n)
{
    LARGE_INTEGER o;
    DWORD got = 0;
    BYTE *b;
    o.QuadPart = off;
    if (!n || n > 64u << 20 || !SetFilePointerEx(f, o, NULL, FILE_BEGIN))
        return NULL;
    b = (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (b && (!ReadFile(f, b, n, &got, NULL) || got != n)) {
        VirtualFree(b, 0, MEM_RELEASE);
        b = NULL;
    }
    return b;
}
static void Drop(BYTE **b)
{
    if (*b)
        VirtualFree(*b, 0, MEM_RELEASE);
    *b = NULL;
}

static int SameN(const char *a, const char *b, int n)
{
    for (; n; n--, a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a == '\\' ? '/' : *a, y = *b;
        if (x != y || !x)
            return 0;
    }
    return 1;
}

static void Search(int arc, int ntex)
{
    HANDLE f = OpenArc(arc);
    BYTE *raw = NULL, *ix = NULL, *win = NULL;
    DWORD hd[2], got, size, isz, icz, nF, nD, i, p;
    if (f == INVALID_HANDLE_VALUE)
        return;
    if (!ReadFile(f, hd, 8, &got, NULL) || got != 8 || hd[0] != 0x0A535952)   /* "RYS\n" */
        goto done;
    size = hd[1];
    raw = ReadAt(f, size, 8);
    if (!raw)
        goto done;
    isz = ((DWORD *)raw)[0];
    icz = ((DWORD *)raw)[1];
    Drop(&raw);
    if (isz < 8 || isz > 64u << 20)
        goto done;
    raw = ReadAt(f, size + 8, icz & 0x3FFFFFFF);
    if (!raw)
        goto done;
    if (icz & 0x40000000) {
        Sink s = { PutMem };
        win = (BYTE *)VirtualAlloc(NULL, WIN, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        ix = (BYTE *)VirtualAlloc(NULL, isz + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        s.to = ix;
        s.cap = isz;
        if (!win || !ix || !Inflate(raw, icz & 0x3FFFFFFF, &s, win) || s.at != isz)
            goto done;
    } else {
        ix = raw;
        raw = NULL;
        isz = icz & 0x3FFFFFFF;
    }
#define U(o) ((o) <= isz - 4 ? *(DWORD UNALIGNED *)(ix + (o)) : 0)
    nF = U(0);
    if (nF > isz / 8)
        goto done;
    p = 4 + nF * 8;
    nD = U(p);
    if (nD > isz / 8)
        goto done;
    for (i = 0, p += 4; i < nD; i++, p += 8) {
        DWORD r = U(p + 4), nsub = U(r), nfl, fl;
        const char *dir;
        int t;
        if (r > isz - 8 || nsub > isz / 4 || (fl = r + 4 + 4 * nsub) > isz - 8)
            continue;
        nfl = U(fl);
        if (nfl > isz / 4 || fl + 4 + 4 * nfl >= isz)
            continue;
        dir = (const char *)ix + fl + 4 + 4 * nfl;
        for (t = 0; t < ntex; t++) {
            Tex *x = &s_tex[t];
            const char *base = strrchr(x->path, '/');
            int dl = (int)(base - x->path), nl = lstrlenA(base + 1) + 1;
            DWORD k;
            if (x->arc != -1 || (DWORD)(dir - (const char *)ix) + dl + 1 > isz || !SameN(dir, x->path, dl) || dir[dl])
                continue;
            for (k = 0; k < nfl; k++) {
                DWORD o = U(fl + 4 + 4 * k);
                if (o > isz - 24 || o + 20 + nl > isz || !SameN((const char *)ix + o + 20, base + 1, nl - 1) || ix[o + 20 + nl - 1])
                    continue;
                x->dsize = U(o + 4);
                x->csize = U(o + 8) & 0x3FFFFFFF;
                x->flags = U(o + 8) >> 30;
                x->off = U(o + 12);
                x->arc = arc;
                break;
            }
        }
    }
#undef U
done:
    CloseHandle(f);
    Drop(&raw);
    Drop(&ix);
    Drop(&win);
}

/* DXT1 */
static void Block(const BYTE *b, BYTE c[4][3], DWORD *idx)
{
    int i, k;
    for (i = 0; i < 2; i++) {
        WORD v = *(WORD UNALIGNED *)(b + 2 * i);
        c[i][0] = (BYTE)((v >> 11) * 255 / 31);
        c[i][1] = (BYTE)((v >> 5 & 63) * 255 / 63);
        c[i][2] = (BYTE)((v & 31) * 255 / 31);
    }
    for (k = 0; k < 3; k++) {
        if (*(WORD UNALIGNED *)b > *(WORD UNALIGNED *)(b + 2)) {
            c[2][k] = (BYTE)((2 * c[0][k] + c[1][k]) / 3);
            c[3][k] = (BYTE)((c[0][k] + 2 * c[1][k]) / 3);
        } else {
            c[2][k] = (BYTE)((c[0][k] + c[1][k]) / 2);
            c[3][k] = 0;
        }
    }
    *idx = *(DWORD UNALIGNED *)(b + 4);
}

/* a DXT1 picture at half its size, 4 bytes per pixel */
static void Half(const BYTE *src, int w, int h, BYTE *out)
{
    int bx, by, x, y, k;
    for (by = 0; by < h / 4; by++)
        for (bx = 0; bx < w / 4; bx++, src += 8) {
            BYTE c[4][3];
            DWORD idx;
            Block(src, c, &idx);
            for (y = 0; y < 2; y++)
                for (x = 0; x < 2; x++) {
                    BYTE *o = out + ((by * 2 + y) * (w / 2) + bx * 2 + x) * 4;
                    int s = (y * 2 * 4 + x * 2) * 2;
                    for (k = 0; k < 3; k++)
                        o[k] = (BYTE)((c[idx >> s & 3][k] + c[idx >> (s + 2) & 3][k] + c[idx >> (s + 8) & 3][k] + c[idx >> (s + 10) & 3][k] + 2) / 4);
                }
        }
}

static void Shrink(BYTE *p, int w, int h)   /* in place */
{
    int x, y, k;
    for (y = 0; y < h / 2; y++)
        for (x = 0; x < w / 2; x++)
            for (k = 0; k < 3; k++) {
                const BYTE *a = p + (2 * y * w + 2 * x) * 4 + k, *b = a + w * 4;
                p[(y * (w / 2) + x) * 4 + k] = (BYTE)((a[0] + a[4] + b[0] + b[4] + 2) / 4);
            }
}

static BYTE *Pack(const BYTE *p, int w, int h, BYTE *out)
{
    int bx, by, i, k;
    for (by = 0; by < h; by += 4)
        for (bx = 0; bx < w; bx += 4, out += 8) {
            BYTE q[16][3];
            int lo[3] = { 255, 255, 255 }, hi[3] = { 0, 0, 0 }, mid[3], cov1 = 0, cov2 = 0, d[3], best0 = 0, best1 = 0, v0 = 0x7FFFFFFF, v1 = -0x7FFFFFFF;
            WORD e0, e1;
            BYTE c[4][3];
            DWORD idx = 0;
            for (i = 0; i < 16; i++) {
                int x = bx + i % 4, y = by + i / 4;
                const BYTE *s = p + ((y < h ? y : h - 1) * w + (x < w ? x : w - 1)) * 4;
                for (k = 0; k < 3; k++) {
                    q[i][k] = s[k];
                    lo[k] = min(lo[k], s[k]);
                    hi[k] = max(hi[k], s[k]);
                }
            }
            for (k = 0; k < 3; k++)
                mid[k] = (lo[k] + hi[k]) / 2;
            for (i = 0; i < 16; i++) {
                cov1 += (q[i][0] - mid[0]) * (q[i][1] - mid[1]);
                cov2 += (q[i][2] - mid[2]) * (q[i][1] - mid[1]);
            }
            d[0] = cov1 < 0 ? lo[0] - hi[0] : hi[0] - lo[0];
            d[1] = hi[1] - lo[1];
            d[2] = cov2 < 0 ? lo[2] - hi[2] : hi[2] - lo[2];
            for (i = 0; i < 16; i++) {
                int v = q[i][0] * d[0] + q[i][1] * d[1] + q[i][2] * d[2];
                if (v < v0) { v0 = v; best0 = i; }
                if (v > v1) { v1 = v; best1 = i; }
            }
#define P565(c) (WORD)((((c)[0] * 31 + 127) / 255) << 11 | (((c)[1] * 63 + 127) / 255) << 5 | (((c)[2] * 31 + 127) / 255))
            e0 = P565(q[best1]);
            e1 = P565(q[best0]);
            if (e0 < e1) {
                WORD t = e0;
                e0 = e1;
                e1 = t;
            }
            *(WORD UNALIGNED *)out = e0;
            *(WORD UNALIGNED *)(out + 2) = e1;
            if (e0 != e1) {
                DWORD dummy;
                *(DWORD UNALIGNED *)(out + 4) = 0;
                Block(out, c, &dummy);
                for (i = 0; i < 16; i++) {
                    int b = 0, bd = 0x7FFFFFFF, j;
                    for (j = 0; j < 4; j++) {
                        int r = q[i][0] - c[j][0], g = q[i][1] - c[j][1], l = q[i][2] - c[j][2], e = r * r + 2 * g * g + l * l;
                        if (e < bd) { bd = e; b = j; }
                    }
                    idx |= (DWORD)b << (2 * i);
                }
            }
            *(DWORD UNALIGNED *)(out + 4) = idx;
        }
    return out;
}

static DWORD Dxt1(int w, int h) { return (DWORD)(max(1, (w + 3) / 4) * max(1, (h + 3) / 4) * 8); }

/* the worker */
static BYTE *PageAlloc(DWORD n) { return (BYTE *)VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }

static int Unpack(const Tex *t, const BYTE *raw, Sink *s, BYTE *win)
{
    DWORD at = 0;
    if (!(t->flags & 1)) {
        s->put(s, raw, t->csize);
        return 1;
    }
    while (at + 6 < t->csize) {
        DWORD k = Inflate(raw + at, t->csize - at, s, win);
        if (!k)
            return 0;
        at += k;
    }
    return 1;
}

static int Tga(Tex *t, const BYTE *b, DWORD n)
{
    int w, h, bpp, x, y;
    const BYTE *p;
    if (n < 18 || b[2] != 2)
        return 0;
    w = *(WORD UNALIGNED *)(b + 12);
    h = *(WORD UNALIGNED *)(b + 14);
    bpp = b[16] / 8;
    p = b + 18 + b[0];
    if (w < 1 || h < 1 || w > 2048 || h > 2048 || (bpp != 3 && bpp != 4) || 18u + b[0] + (DWORD)(w * h * bpp) > n)
        return 0;
    t->px = PageAlloc((DWORD)(w * h * 4));
    if (!t->px)
        return 0;
    for (y = 0; y < h; y++) {
        const BYTE *s = p + (b[17] & 0x20 ? y : h - 1 - y) * w * bpp;
        BYTE *o = t->px + y * w * 4;
        for (x = 0; x < w; x++, s += bpp, o += 4) {
            o[0] = s[0];
            o[1] = s[1];
            o[2] = s[2];
            o[3] = bpp == 4 ? s[3] : 255;
        }
    }
    t->w = w;
    t->h = h;
    t->fmt = ART_ARGB;
    t->levels = 1;
    return 1;
}

static int Dds(Tex *t, const BYTE *b, DWORD n)   /* without its header */
{
    int w, h, lv;
    DWORD full;
    if (n >= Dxt1(2048, 1024))
        w = 2048, h = 1024;
    else if (n >= Dxt1(1024, 512))
        w = 1024, h = 512;
    else if (n >= Dxt1(256, 256))
        w = h = 256;
    else
        return 0;
    full = Dxt1(w, h);
    if (n != full && n < full * 5 / 4)
        return 0;
    t->fmt = ART_DXT1;
    if (n > full) {
        DWORD at = 0;
        for (lv = 0; w >> lv >= 4 && h >> lv >= 4; lv++)
            at += Dxt1(w >> lv, h >> lv);
        t->px = PageAlloc(at);
        if (!t->px)
            return 0;
        CopyMemory(t->px, b, at);
        t->w = w;
        t->h = h;
        t->levels = lv;
        return 1;
    }
    {
        BYTE *half = PageAlloc((DWORD)(w / 2 * (h / 2) * 4)), *o;
        int skip = t->kind == K_SMALL && w >= 1024 ? (w == 2048 ? 2 : 1) : 0;
        int cw = w / 2, ch = h / 2;
        if (!half)
            return 0;
        t->px = o = PageAlloc(full * 4 / 3 + 64);
        if (!o) {
            Drop(&half);
            return 0;
        }
        Half(b, w, h, half);
        t->w = w >> skip;
        t->h = h >> skip;
        t->levels = 0;
        if (!skip) {
            CopyMemory(o, b, full);
            o += full;
            t->levels = 1;
        }
        for (lv = 1; cw >= 4 && ch >= 4; lv++) {
            if (lv >= skip) {
                o = Pack(half, cw, ch, o);
                t->levels++;
            }
            Shrink(half, cw, ch);
            cw /= 2;
            ch /= 2;
        }
        Drop(&half);
        return 1;
    }
}

static int LoadTex(Tex *t, BYTE *win)
{
    HANDLE f;
    BYTE *raw, *b = NULL;
    Sink s = { PutMem };
    int ok = 0;
    if (t->arc < 0)
        return 0;
    f = OpenArc(t->arc);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    raw = ReadAt(f, t->off, t->csize);
    CloseHandle(f);
    if (!raw)
        return 0;
    if (t->kind == K_SHEET) {
        s.put = PutSheet;
        s.to = t->px = PageAlloc(CUT_W * CUT_H * 4);
        ok = t->px && t->dsize == SHEET_W * SHEET_W * 4 + 128 && Unpack(t, raw, &s, win) && s.at == t->dsize - 128;
        t->w = CUT_W;
        t->h = CUT_H;
        t->fmt = ART_ARGB;
        t->levels = 1;
    } else if (t->dsize && t->dsize <= 8u << 20) {
        s.cap = t->dsize;
        s.to = b = PageAlloc(t->dsize);
        ok = b && Unpack(t, raw, &s, win) && s.at <= t->dsize && (t->flags == 3 ? Dds(t, b, s.at) : Tga(t, b, s.at));
    }
    Drop(&raw);
    Drop(&b);
    if (!ok)
        Drop(&t->px);
    return ok;
}

#pragma warning(suppress : 4716)
static DWORD WINAPI Worker(LPVOID arg)
{
    BYTE *win = PageAlloc(WIN);
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        int i, n = (int)s_ntex, open = 0;
        WaitForSingleObject(s_wake, INFINITE);
        n = (int)s_ntex;
        for (i = 0; i < n; i++)
            open += s_tex[i].arc == -1;
        if (open) {
            __try {
                for (i = 0; i < NARC && open; i++) {
                    int k;
                    Search(i, n);
                    for (k = open = 0; k < n; k++)
                        open += s_tex[k].arc == -1;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                Log("Pictures: exception %08X in the index of wic%d.sdf", GetExceptionCode(), k_arc[min(i, NARC - 1)]);
            }
            for (i = 0; i < n; i++)
                if (s_tex[i].arc == -1)
                    s_tex[i].arc = -2;
        }
        for (;;) {
            Tex *t = NULL;
            int ok = 0;
            for (i = 0, n = (int)s_ntex; i < n; i++)
                if (s_tex[i].state == A_WANT && s_tex[i].arc != -1 && (!t || (LONG)(s_tex[i].used - t->used) > 0))
                    t = &s_tex[i];
            if (!t)
                break;
            __try {
                ok = win && LoadTex(t, win);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                Log("Pictures: exception %08X in %s", GetExceptionCode(), t->path);
                ok = 0;
            }
            if (!ok)
                Log("Pictures: %s %s", t->path, t->arc < 0 ? "is in no archive" : "cannot be read");
            InterlockedExchange(&t->state, ok ? A_LOADED : A_BAD);
        }
    }
}

/* main thread */
static int Start(void)
{
    if (!s_wake && !s_dead) {
        DWORD id;
        HANDLE t;
        s_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
        t = s_wake ? CreateThread(NULL, 0, Worker, NULL, 0, &id) : NULL;
        s_dead = t == NULL;
        if (t)
            CloseHandle(t);
    }
    return !s_dead;
}

static int Find(const char *path, int kind)
{
    char p[80];
    int i, n = (int)s_ntex;
    if (!path || lstrlenA(path) >= (int)sizeof(p) || !strchr(path, '/'))
        return 0;
    for (i = 0; path[i]; i++)
        p[i] = path[i] >= 'A' && path[i] <= 'Z' ? (char)(path[i] + 32) : path[i] == '\\' ? '/' : path[i];
    p[i] = 0;
    for (i = 0; i < n; i++)
        if (s_tex[i].kind == kind && !lstrcmpA(s_tex[i].path, p))
            return i + 1;
    if (n >= ART_MAXTEX)
        return 0;
    lstrcpyA(s_tex[n].path, p);
    s_tex[n].kind = kind;
    s_tex[n].arc = -1;
    if (kind == K_SHEET)
        s_tex[n].w = CUT_W, s_tex[n].h = CUT_H;
    else if (strstr(p, "/overviewmap."))
        s_tex[n].w = s_tex[n].h = 256;
    else
        s_tex[n].w = kind == K_SMALL ? 512 : 2048, s_tex[n].h = kind == K_SMALL ? 256 : 1024;
    InterlockedIncrement(&s_ntex);
    return n + 1;
}

int Art_Picture(const char *path) { return Find(path, K_PIC); }

static int Mission(const char *folder, int kind)
{
    char p[80];
    int i;
    for (i = 0; folder && i < (int)(sizeof(k_mis) / sizeof(k_mis[0])); i++)
        if (!lstrcmpiA(folder, k_mis[i][0])) {
            wsprintfA(p, "maps/%s/prelude/%s.dds", k_mis[i][0], k_mis[i][1]);
            return Find(p, kind);
        }
    return 0;
}
int Art_Mission(const char *folder) { return Mission(folder, K_PIC); }
int Art_MissionSmall(const char *folder) { return Mission(folder, K_SMALL); }

int Art_Overview(const char *folder)
{
    char p[80];
    if (!folder || !folder[0] || lstrlenA(folder) > 40)
        return 0;
    wsprintfA(p, "maps/%s/overviewmap.dds", folder);
    return Find(p, K_PIC);
}

int Art_Skin(const char *prefab)
{
    int lo = 0, hi = NCUT - 1;
    while (prefab && lo <= hi) {
        int m = (lo + hi) / 2, c = lstrcmpiA(prefab, k_cut[m].name);
        if (!c)
            return SKIN_BASE + m;
        if (c < 0)
            hi = m - 1;
        else
            lo = m + 1;
    }
    for (lo = 0; prefab && lo < NCUT; lo++)
        if (!lstrcmpiA(prefab, k_cut[lo].name))
            return SKIN_BASE + lo;
    return 0;
}

static Tex *Of(int no, int *tex)
{
    if (no >= SKIN_BASE && no < SKIN_BASE + NCUT)
        no = Find("ui/skins/ui_01.dds", K_SHEET);
    if (no < 1 || no > (int)s_ntex)
        return NULL;
    *tex = no - 1;
    return &s_tex[no - 1];
}

int Art_Ready(int no)
{
    int i;
    Tex *t = Of(no, &i);
    if (!t || s_dead)
        return -1;
    return t->state == A_BAD ? -1 : t->state == A_MADE || t->state == A_LOADED;
}

void Art_Size(int no, int *w, int *h)
{
    int i;
    Tex *t;
    *w = *h = 0;
    if (no >= SKIN_BASE && no < SKIN_BASE + NCUT) {
        *w = k_cut[no - SKIN_BASE].w;
        *h = k_cut[no - SKIN_BASE].h;
    } else if ((t = Of(no, &i)) != NULL) {
        *w = t->w;
        *h = t->h;
    }
}

int Art_Use(int no, ArtRef *r)
{
    DWORD now = GetTickCount(), age;
    int i;
    Tex *t = Of(no, &i);
    if (!t || !Start())
        return 0;
    t->used = now;
    if (t->state == A_IDLE) {
        InterlockedExchange(&t->state, A_WANT);
        SetEvent(s_wake);
        return 0;
    }
    if (t->state != A_MADE && t->state != A_LOADED)
        return 0;
    if (!t->made)
        t->made = now ? now : 1;
    age = now - t->made;
    r->tex = i;
    r->fade = age >= 220 ? 1.0f : age / 220.0f;
    r->x = r->y = r->l = r->t = r->r = r->b = 0.0f;
    r->w = (float)t->w;
    r->h = (float)t->h;
    if (no >= SKIN_BASE) {
        int c = no - SKIN_BASE;
        r->x = k_cut[c].dx;
        r->y = k_cut[c].dy;
        r->w = k_cut[c].w;
        r->h = k_cut[c].h;
        r->l = k_cut[c].l;
        r->t = k_cut[c].t;
        r->r = k_cut[c].r;
        r->b = k_cut[c].b;
    }
    return 1;
}

void Art_TexSize(int tex, int *w, int *h)
{
    *w = max(1, s_tex[tex].w);
    *h = max(1, s_tex[tex].h);
}

int Art_Pixels(int tex, ArtPix *p)
{
    Tex *t = &s_tex[tex];
    if (tex < 0 || tex >= (int)s_ntex || t->state != A_LOADED || !t->px)
        return 0;
    p->w = t->w;
    p->h = t->h;
    p->fmt = t->fmt;
    p->levels = t->levels;
    p->px = t->px;
    return 1;
}

void Art_Made(int tex, int ok)
{
    if (tex < 0 || tex >= (int)s_ntex || s_tex[tex].state != A_LOADED)
        return;
    Drop(&s_tex[tex].px);
    s_tex[tex].state = ok ? A_MADE : A_BAD;
    if (!ok)
        Log("Pictures: no texture for %s", s_tex[tex].path);
}

int Art_Idle(int tex)
{
    Tex *t = &s_tex[tex];
    if (tex < 0 || tex >= (int)s_ntex || GetTickCount() - t->used <= IDLE_MS)
        return 0;
    if (t->state == A_LOADED) {
        Drop(&t->px);
        t->made = 0;
        t->state = A_IDLE;
    }
    return t->state == A_MADE;
}

void Art_Lost(int tex)
{
    if (tex >= 0 && tex < (int)s_ntex && s_tex[tex].state == A_MADE) {
        s_tex[tex].made = 0;
        s_tex[tex].state = A_IDLE;
    }
}
