/* guard for the game's memory pool */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "wicfix.h"
#include "heapguard.h"

#define RD(a)  (*(volatile DWORD *)(DWORD)(a))
#define RDB(a) (*(volatile BYTE *)(DWORD)(a))

#define G_HEADS   0x00E1F2E0
#define G_PAGES   0x00E20A88
#define G_FIRST   0x00E04032    /* 1 = the pool has not been used yet */
#define G_ON      0x00EA9EA3    /* 1 = the pool is used */
#define IAT_SYSINFO 0x00BEC19C
#define IAT_VALLOC  0x00BEC2F8
#define FN_MALLOC 0x00557C81
#define FN_FREE   0x00557D44
#define VA_ALLOC  0x00B2DE09
#define VA_FREE   0x009F3BC0    /* the pool's "free": esi = block */
#define TEXT_LO   0x00401000
#define TEXT_HI   0x00BEC000

#define NCLASS 114
#define NEVER  1
#define NRING  32
#define NRINGBIG 8
#define MAXASIDE 4096

typedef struct Blk { DWORD next, site, site2, first; } Blk;    /* site: 0 = in use, else free */

static Blk *s_side[0x10000];
static DWORD s_head[NCLASS], s_ring[NCLASS][NRING];
static BYTE s_pos[NCLASS];
static HANDLE s_heap;
static int s_aside;

/* what happened, for the log */
enum { EV_TWICE, EV_WRITTEN, EV_MIDDLE };
typedef struct Ev { int type; DWORD size, p, obj, now, site, site2, trace[10]; } Ev;
#define NEV 32
static Ev s_ev[NEV];
static volatile LONG s_nEv;
static LONG s_told;

static int SizeOf(int k) { return k == 0 ? 4 : k == 1 ? 8 : k < 66 ? (k - 1) * 16 : 0x400 + (k - 65) * 64; }
static int ClassOf(DWORD size) { return size <= 4 ? 0 : size <= 8 ? 1 : size <= 0x400 ? (int)(size - 1) / 16 + 2 : (int)(size - 0x401) / 64 + 66; }

static int IsRet(DWORD a)
{
    if (a < TEXT_LO + 8 || a >= TEXT_HI)
        return 0;
    return RDB(a - 5) == 0xE8 || (RDB(a - 2) == 0xFF && (RDB(a - 1) & 0x38) == 0x10) || (RDB(a - 3) == 0xFF && (RDB(a - 2) & 0x38) == 0x10) ||
           (RDB(a - 6) == 0xFF && (RDB(a - 5) & 0x38) == 0x10);
}
static void Note(int type, int k, DWORD p, const Blk *b, const DWORD *sp)
{
    LONG n = s_nEv;
    int i, m = 0;
    if (n - s_told < NEV) {
        Ev *e = &s_ev[n % NEV];
        memset(e, 0, sizeof(*e));
        e->type = type;
        e->size = SizeOf(k);
        e->p = p;
        if (b) {
            e->obj = b->first;
            e->site = b->site;
            e->site2 = IsRet(b->site2) ? b->site2 : 0;
        }
        e->now = RD(p);
        __try {
            for (i = 0; i < 400 && m < 10; i++)
                if (IsRet(sp[i]))
                    e->trace[m++] = sp[i];
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    InterlockedIncrement(&s_nEv);
}

/* once per frame, and when the game reports its own crash */
void HeapGuard_Frame(void)
{
    static LONG s_lines;
    while (s_told < s_nEv) {
        LONG n = s_told;
        const Ev e = s_ev[n % NEV];
        char t[160];
        int i, k = 0;
        InterlockedIncrement(&s_told);
        if (++s_lines > 60 && s_lines % 1000)
            continue;
        t[0] = 0;
        for (i = 0; i < 10 && e.trace[i]; i++)
            k += _snprintf(t + k, sizeof(t) - 1 - k, "%s%06lX", k ? " < " : "", e.trace[i]);
        Log("Memory guard: %s, block %08lX of %lu bytes, was %08lX, now %08lX, freed at %06lX %06lX; found at %s",
            e.type == EV_TWICE ? "freed twice, ignored" : e.type == EV_MIDDLE ? "freed in the middle of a block, ignored" : "written to after it was freed, put aside",
            e.p, e.size, e.obj, e.now, e.site, e.site2, t);
        if (s_lines == 60)
            Log("Memory guard: more of this is counted only (every 1000th is shown)");
    }
}
int HeapGuard_Count(void) { return (int)s_nEv; }

/* the pool */
static void Init(void)
{
    SYSTEM_INFO si;
    ((void(WINAPI *)(SYSTEM_INFO *))RD(IAT_SYSINFO))(&si);
    *(volatile BYTE *)G_FIRST = 0;
    *(volatile BYTE *)G_ON = si.dwAllocationGranularity == 0x10000;
}

static void SetHead(int k, DWORD p)
{
    s_head[k] = p;
    *(volatile DWORD *)(G_HEADS + k * 4) = p;
}

static DWORD NewPage(int k)
{
    int size = SizeOf(k), n = 0x10000 / size, i;
    DWORD a;
    Blk *b = (Blk *)HeapAlloc(s_heap, 0, n * sizeof(Blk));
    if (!b)
        return 0;
    a = (DWORD)((LPVOID(WINAPI *)(LPVOID, SIZE_T, DWORD, DWORD))RD(IAT_VALLOC))(NULL, 0x10000, MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
    if (!a) {
        HeapFree(s_heap, 0, b);
        return 0;
    }
    for (i = 0; i < n; i++) {
        b[i].next = i > 0 && i < n - 1 ? a + (i + 1) * size : 0;
        b[i].site = NEVER;
        b[i].site2 = b[i].first = 0;
    }
    b[0].site = 0;
    s_side[a >> 16] = b;
    *(volatile BYTE *)(G_PAGES + (a >> 16)) = (BYTE)(k + 1);
    SetHead(k, a + size);
    return a;
}

DWORD __cdecl HeapGuard_Alloc(DWORD size)
{
    int k;
    if (RDB(G_FIRST))
        Init();
    if (!RDB(G_ON) || size > 0x1000)
        return ((DWORD(__cdecl *)(DWORD))FN_MALLOC)(size);
    k = ClassOf(size);
    for (;;) {
        DWORD p = s_head[k];
        Blk *b;
        if (!p)
            return NewPage(k);
        b = &s_side[p >> 16][(p & 0xFFFF) / SizeOf(k)];
        SetHead(k, b->next);
        if (RD(p) != b->first) {
            Note(EV_WRITTEN, k, p, b, (const DWORD *)&size - 1);
            if (s_aside++ < MAXASIDE)
                continue;
        }
        b->site = 0;
        return p;
    }
}

static void __cdecl Free(DWORD p, const DWORD *sp)
{
    int k, size, i, max;
    DWORD old;
    Blk *b;
    if (RDB(G_FIRST))
        Init();
    if (!RDB(G_ON) || (k = (signed char)RDB(G_PAGES + (p >> 16)) - 1) < 0) {
        ((void(__cdecl *)(DWORD))FN_FREE)(p);
        return;
    }
    size = SizeOf(k);
    i = (p & 0xFFFF) / size;
    b = &s_side[p >> 16][i];
    if ((int)(p & 0xFFFF) != i * size || i >= 0x10000 / size) {
        Note(EV_MIDDLE, k, p, NULL, sp);
        return;
    }
    if (b->site) {
        Note(EV_TWICE, k, p, b, sp);
        return;
    }
    b->site = sp[0];
    b->site2 = 0;
    if (sp[0] == 0x00B2DDD0) {                       /* operator delete */
        b->site = sp[4];
        b->site2 = sp[7];
    } else if (sp[0] == 0x009FE8DE) {
        b->site = sp[4];
    }
    b->first = RD(p);
    max = size > 0x400 ? NRINGBIG : NRING;
    old = s_ring[k][s_pos[k]];
    s_ring[k][s_pos[k]] = p;
    s_pos[k] = (BYTE)((s_pos[k] + 1) % max);
    if (old) {
        s_side[old >> 16][(old & 0xFFFF) / size].next = s_head[k];
        SetHead(k, old);
    }
}

static __declspec(naked) void Stub_Free(void)
{
    __asm {
        mov eax, esp
        push eax
        push esi
        call Free
        add esp, 8
        ret
    }
}

/* blocks given out before we were there */
static int Adopt(void)
{
    int i, k;
    for (i = 0; i < 0x10000; i++) {
        k = (signed char)RDB(G_PAGES + i) - 1;
        if (k < 0)
            continue;
        if (k >= NCLASS || !(s_side[i] = (Blk *)HeapAlloc(s_heap, HEAP_ZERO_MEMORY, 0x10000 / SizeOf(k) * sizeof(Blk))))
            return 0;
    }
    for (k = 0; k < NCLASS; k++) {
        DWORD p = RD(G_HEADS + k * 4), n = 0;
        s_head[k] = p;
        while (p) {
            Blk *b = s_side[p >> 16] ? &s_side[p >> 16][(p & 0xFFFF) / SizeOf(k)] : NULL;
            if (!b || b->site || n++ > 0x1000000)
                return 0;
            b->site = NEVER;
            b->first = b->next = RD(p);
            p = b->next;
        }
    }
    return 1;
}

int HeapGuard_Install(void)
{
    static const BYTE eAlloc[] = { 0xE8, 0x22, 0x5E, 0xEC, 0xFF };
    static const BYTE eFree[] = { 0x83, 0xEC, 0x24, 0x80, 0x3D, 0x32, 0x40, 0xE0, 0x00, 0x00 };
    static const BYTE eClass[] = { 0x83, 0xF9, 0x04, 0x7F, 0x0D, 0xC7, 0x07 };
    static const char what[] = "crash fix: memory freed twice";
    if (memcmp((const void *)VA_ALLOC, eAlloc, sizeof(eAlloc)) != 0 || memcmp((const void *)VA_FREE, eFree, sizeof(eFree)) != 0 ||
        memcmp((const void *)0x009F3AE0, eClass, sizeof(eClass)) != 0) {
        Log("  [skipped] %s: the game's code does not match", what);
        return 0;
    }
    if (!(s_heap = HeapCreate(HEAP_NO_SERIALIZE, 0, 0)) || !Adopt()) {
        Log("  [skipped] %s: the pool is not as expected", what);
        return 0;
    }
    return PatchCall(VA_ALLOC, (void *)HeapGuard_Alloc, eAlloc, sizeof(eAlloc), "crash fix: memory pool, allocate") &&
           PatchJmp(VA_FREE, (void *)Stub_Free, eFree, sizeof(eFree), what);
}
