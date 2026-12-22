/* Test of heapguard.c outside the game. heaptest.exe <wic.exe> <wic.exe> is only read */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include <stdlib.h>
#include "../heapguard.c"

static int g_pass, g_fail;
static char g_log[20000];
int g_de = 1, g_noLaa;
void Log(const char *fmt, ...)
{
    char l[600];
    va_list a;
    va_start(a, fmt);
    _vsnprintf(l, sizeof(l) - 2, fmt, a);
    l[sizeof(l) - 2] = 0;
    va_end(a);
    if (strlen(g_log) + strlen(l) + 2 < sizeof(g_log)) { strcat(g_log, l); strcat(g_log, "\n"); }
}
static BYTE t_was[2][5];
BOOL PatchCode(DWORD va, const BYTE *e, SIZE_T n, const BYTE *r, SIZE_T m, const char *w)
{
    (void)w;
    if (memcmp((void *)va, e, n)) return FALSE;
    memcpy(t_was[va == VA_FREE], (void *)va, 5);
    memcpy((void *)va, r, m);
    return TRUE;
}
BOOL PatchJmp(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { BYTE j[5]; j[0] = 0xE9; *(DWORD *)(j + 1) = (DWORD)t - va - 5; return PatchCode(va, e, n, j, 5, w); }
BOOL PatchCall(DWORD va, void *t, const BYTE *e, SIZE_T n, const char *w) { BYTE j[5]; j[0] = 0xE8; *(DWORD *)(j + 1) = (DWORD)t - va - 5; return PatchCode(va, e, n, j, 5, w); }
static void Check(int ok, const char *what) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what); if (ok) g_pass++; else g_fail++; }

static BYTE g_space[0xC20000];
static int LoadImageFile(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n, size, old, lo = (DWORD)g_space, hi = lo + sizeof(g_space);
    BYTE *b;
    IMAGE_NT_HEADERS *nt;
    IMAGE_SECTION_HEADER *s;
    int i;
    if (f == INVALID_HANDLE_VALUE) { printf("cannot open %s\n", path); return 0; }
    size = GetFileSize(f, NULL);
    b = (BYTE *)VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE);
    if (!b || !ReadFile(f, b, size, &n, NULL) || n != size) return 0;
    CloseHandle(f);
    nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (nt->OptionalHeader.ImageBase != 0x400000 || lo > 0x401000) return 0;
    VirtualProtect(g_space, sizeof(g_space), PAGE_EXECUTE_READWRITE, &old);
    s = IMAGE_FIRST_SECTION(nt);
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        DWORD va = 0x400000 + s[i].VirtualAddress, len = min(s[i].SizeOfRawData, s[i].Misc.VirtualSize);
        if (va >= lo && va + len <= hi) memcpy((void *)va, b + s[i].PointerToRawData, len);
    }
    VirtualFree(b, 0, MEM_RELEASE);
    return 1;
}
static void Jmp(DWORD va, void *t) { *(BYTE *)va = 0xE9; *(DWORD *)(va + 1) = (DWORD)t - va - 5; }
static int s_big;
static void *__cdecl T_Malloc(DWORD n) { InterlockedIncrement((LONG *)&s_big); return malloc(n); }
static void __cdecl T_Free(void *p) { InterlockedDecrement((LONG *)&s_big); free(p); }
static int __cdecl T_AtExit(void *f) { (void)f; return 0; }
static void Runtime(void)
{
    *(DWORD *)0xBEC324 = (DWORD)TryEnterCriticalSection; *(DWORD *)0xBEC320 = (DWORD)EnterCriticalSection;
    *(DWORD *)0xBEC31C = (DWORD)LeaveCriticalSection; *(DWORD *)0xBEC32C = (DWORD)InitializeCriticalSection;
    *(DWORD *)IAT_SYSINFO = (DWORD)GetSystemInfo; *(DWORD *)IAT_VALLOC = (DWORD)VirtualAlloc;
    Jmp(FN_MALLOC, T_Malloc); Jmp(FN_FREE, T_Free); Jmp(0x551663, T_AtExit);
}
static void Fresh(int guard)
{
    if (t_was[0][0]) { memcpy((void *)VA_ALLOC, t_was[0], 5); memcpy((void *)VA_FREE, t_was[1], 5); }
    memset((void *)G_HEADS, 0, NCLASS * 4); memset((void *)G_PAGES, 0, 0x10000);
    *(BYTE *)G_FIRST = 1; *(BYTE *)G_ON = 0; *(BYTE *)0xE1F2A7 = 0;
    memset(s_side, 0, sizeof(s_side)); memset(s_head, 0, sizeof(s_head)); memset(s_ring, 0, sizeof(s_ring)); memset(s_pos, 0, sizeof(s_pos));
    s_aside = 0; s_nEv = s_told = 0; g_log[0] = 0;
    if (guard && !HeapGuard_Install()) { printf("not installed\n%s", g_log); exit(1); }
}
#define New(n)  (((DWORD(__cdecl *)(DWORD))0xB2DDE0)(n))
#define Del(p)  (((void(__cdecl *)(DWORD))0xB2DDA0)(p))
#define DelA(p) (((void(__cdecl *)(DWORD))0x9FE8F0)(p))
#define VT 0x00D86498
static DWORD Obj(void) { DWORD p = New(0xEC); *(DWORD *)p = VT; return p; }
static int Good(DWORD p) { return p && *(BYTE *)(G_PAGES + (p >> 16)) == ClassOf(0xEC) + 1 && (p & 0xFFFF) % 240 == 0; }

static int Twice(void)
{
    DWORD a = Obj(), b = Obj(), n[8];
    int i, j, bad = 0;
    Del(b); Del(b); (void)a;
    for (i = 0; i < 8; i++) {
        n[i] = New(0xEC);
        if (!Good(n[i])) return 100 + (n[i] == VT);
        *(DWORD *)n[i] = VT;
        for (j = 0; j < i; j++) bad += n[j] == n[i];
    }
    return bad;
}
static int TwiceApart(void)
{
    DWORD a = Obj(), b = Obj(), n[8];
    int i, j, bad = 0;
    Del(b); Del(a); DelA(b);
    for (i = 0; i < 8; i++) {
        n[i] = New(0xEC);
        if (!Good(n[i])) return 100 + (n[i] == VT);
        *(DWORD *)n[i] = VT;
        for (j = 0; j < i; j++) bad += n[j] == n[i];
    }
    return bad;
}
static int Late(void)
{
    DWORD live = Obj(), b = Obj(), n;
    int i;
    Del(b); *(DWORD *)b = live;
    for (i = 0; i < 400; i++) {
        n = New(0xEC);
        if (!Good(n)) return 100 + (n == VT);
        if (n == live) return 1;
        *(DWORD *)n = VT;
        if (i > 20) Del(n);
    }
    return 0;
}

#define NS 6000
typedef struct Slot { DWORD p, n; BYTE c; } Slot;
static int Storm(unsigned seed, int rounds, Slot *s)   /* random sizes */
{
    unsigned x = seed;
    int i, bad = 0;
    for (i = 0; i < rounds; i++) {
        Slot *q;
        x = x * 1103515245 + 12345; q = &s[(x >> 8) % NS];
        if (q->p) {
            BYTE *b = (BYTE *)q->p;
            bad += b[0] != q->c || b[q->n - 1] != q->c || b[q->n / 2] != q->c;
            if (x & 0x40000000) Del(q->p); else DelA(q->p);
            q->p = 0;
        } else {
            x = x * 1103515245 + 12345;
            q->n = (x >> 28) < 12 ? 1 + (x >> 8) % 300 : 1 + (x >> 8) % 6000;
            q->c = (BYTE)x;
            q->p = New(q->n);
            if (!q->p) return 9999;
            memset((void *)q->p, q->c, q->n);
        }
    }
    return bad;
}
static void Clear(Slot *s) { int i; for (i = 0; i < NS; i++) { if (s[i].p) Del(s[i].p); s[i].p = 0; } }
static Slot t_slot[5][NS];
static int t_bad[4];
static DWORD WINAPI Worker(LPVOID i) { t_bad[(int)i] = Storm(77 + (int)i, 700000, t_slot[1 + (int)i]); return 0; }
static double Ms(void) { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return a.QuadPart * 1000.0 / f.QuadPart; }

static int g_k, g_sz;
static __declspec(naked) void T_Class(void) { __asm { push esi } __asm { push edi } __asm { lea esi, g_sz } __asm { lea edi, g_k } __asm { mov eax, 0x009F3AE0 } __asm { call eax } __asm { pop edi } __asm { pop esi } __asm { ret } }

int main(int argc, char **argv)
{
    int i, bad, r[3];
    DWORD p, q[64];
    double t0, t1, t2;
    HANDLE h[4];
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2 || !LoadImageFile(argv[1])) { printf("RESULT heaptest skipped: no wic.exe (exp - only if this line shows)\n"); return argc < 2 ? 0 : 1; }
    Runtime();
    for (i = 1, bad = 0; i <= 0x1000; i++) {
        __asm { mov ecx, i }
        __asm { call T_Class }
        bad += g_k != ClassOf(i) || g_sz != SizeOf(ClassOf(i));
    }
    Check(!bad, "sizes as in the game");

    Fresh(0); r[0] = Twice(); Fresh(0); r[1] = TwiceApart(); Fresh(0); r[2] = Late();
    printf("  the game's own pool: %d %d %d\n", r[0], r[1], r[2]);
    Check(r[0] && r[1] && r[2], "the game's own pool gives out nonsense after each of the three mistakes");
    Check(r[0] == 101 || r[1] == 101, "... among them the address of the crash (0xD86498)");
    Fresh(1); r[0] = Twice(); HeapGuard_Frame();
    Check(!r[0] && HeapGuard_Count() == 1 && strstr(g_log, "Memory guard: freed twice, ignored, block") && strstr(g_log, "of 240 bytes, was 00D86498"), "guard: freed twice at once");
    printf("%s", strstr(g_log, "Memory"));
    Fresh(1); r[0] = TwiceApart(); HeapGuard_Frame();
    Check(!r[0] && HeapGuard_Count() == 1 && strstr(g_log, "found at 9FE8DE"), "guard: freed twice, another one in between; the way there is in the log");
    printf("%s", strstr(g_log, "Memory"));
    Fresh(1); r[0] = Late(); HeapGuard_Frame();
    Check(!r[0] && HeapGuard_Count() == 1 && strstr(g_log, "written to after it was freed, put aside"), "guard: written to after it was freed");
    printf("%s", strstr(g_log, "Memory"));

    Fresh(1);
    p = Obj(); *(DWORD *)(p + 8) = 0x12345678; Del(p);
    Check(*(DWORD *)p == VT && *(DWORD *)(p + 8) == 0x12345678, "a freed block keeps its content for a while");
    for (i = 0, bad = 0; i < 31; i++) { q[i] = Obj(); bad += q[i] == p; }
    for (i = 0; i < 31; i++) Del(q[i]);
    Check(!bad && *(DWORD *)p == VT, "and is not given out again at once");
    Del(p); Del(p + 16); HeapGuard_Frame();
    Check(HeapGuard_Count() == 2 && strstr(g_log, "in the middle of a block"), "an address inside a block is not freed");
    Del(0); DelA(0);
    p = New(5000); memset((void *)p, 1, 5000); Check(s_big == 1, "above 4 KB: not from the pool"); Del(p); Check(!s_big, "... and back");
    for (i = 0; i < 200; i++) { p = Obj(); Del(p); Del(p); }
    HeapGuard_Frame();
    for (i = 0, bad = 0; g_log[i]; i++) bad += g_log[i] == '\n';
    Check(HeapGuard_Count() == 202 && bad < 70, "many at once: the log stays short");

    Fresh(0); bad = Storm(5, 60000, t_slot[0]);
    if (!HeapGuard_Install()) Check(0, "installed later");
    bad += Storm(6, 200000, t_slot[0]); Clear(t_slot[0]); HeapGuard_Frame();
    Check(!bad && !HeapGuard_Count(), "put in place later: blocks of before are known");

    Fresh(0); t0 = Ms(); bad = Storm(9, 3000000, t_slot[0]); t1 = Ms(); Clear(t_slot[0]); Check(!bad, "3 million random news and deletes, the game's own pool");
    Fresh(1); t2 = Ms(); bad = Storm(9, 3000000, t_slot[0]); t2 = Ms() - t2; Clear(t_slot[0]);
    Check(!bad && !HeapGuard_Count(), "... with the guard: no overlap, no false alarm");
    printf("  time: game %.0f ms, guard %.0f ms (%.0f ns more for each)\n", t1 - t0, t2, (t2 - (t1 - t0)) / 3.0);
    Check(t2 - (t1 - t0) < 900.0, "less than 300 ns more for each");
    for (i = 0; i < 4; i++) h[i] = CreateThread(NULL, 0, Worker, (LPVOID)i, 0, NULL);
    WaitForMultipleObjects(4, h, TRUE, INFINITE);
    for (i = 1; i < 5; i++) Clear(t_slot[i]);
    Check(!t_bad[0] && !t_bad[1] && !t_bad[2] && !t_bad[3] && !HeapGuard_Count(), "four threads at the same time");
    for (i = 0, bad = 0; i < NCLASS; i++) bad += *(DWORD *)(G_HEADS + i * 4) != s_head[i];
    Check(!bad, "the game's list heads are kept for crash dumps");
    printf("%d ok, %d failed\n", g_pass, g_fail);
    return g_fail != 0;
}
