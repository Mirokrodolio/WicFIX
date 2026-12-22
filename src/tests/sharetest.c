/* the mission codes (share.c) */
#define _CRT_SECURE_NO_WARNINGS
#include "../share.c"
#include <time.h>
void Log(const char *f, ...) { (void)f; }
#include "golden.inc"                    /* k_goldText, k_goldCode */

static int g_ok, g_bad;
static void Check(int ok, const char *fmt, ...)
{
    va_list a;
    if (ok) {
        g_ok++;
        return;
    }
    g_bad++;
    va_start(a, fmt);
    printf("FAIL ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
static unsigned s_r = 1;
static int Rnd(int n) { s_r = s_r * 1103515245u + 12345u; return (int)((s_r >> 8) % (unsigned)n); }

static wchar_t *Wide(const char *s)
{
    int i, n = (int)strlen(s);
    wchar_t *w = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
    for (i = 0; i <= n; i++)
        w[i] = (unsigned char)s[i];
    return w;
}
static char *Slurp(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    char *b;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = (char *)malloc(*n + 1);
    *n = (int)fread(b, 1, *n, f);
    b[*n] = 0;
    fclose(f);
    return b;
}
static int Round(const char *t, int n, const char *name)
{
    char *code, *back;
    int k = Share_Encode(t, n, &code), r, m;
    wchar_t *w;
    Check(k > 5, "%s: no code", name);
    if (k <= 0)
        return 0;
    w = Wide(code);
    r = Share_Decode(w, &back, &m);
    Check(r == SH_OK && m == n && !memcmp(back, t, n), "%s: does not come back (%d)", name, r);
    free(back);
    free(w);
    free(code);
    return k;
}
static int Try(const wchar_t *w)
{
    char *t;
    int n, r = Share_Decode(w, &t, &n);
    Check((r == SH_OK) == (t != NULL) && (r != SH_OK || (n > 0 && n <= SH_MAXTEXT && t[n] == 0)), "result %d, text %p, %d", r, t, n);
    if (r == SH_OK)
        Check(n == (int)strlen(k_goldText) && !strcmp(t, k_goldText), "a damaged code gave another text");
    free(t);
    return r;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "sizes")) {
        WIN32_FIND_DATAA fd;
        char p[MAX_PATH];
        int n, k, sum = 0, most = 0, files = 0;
        HANDLE h;
        sprintf(p, "%s\\*.wfm", argv[2]);
        h = FindFirstFileA(p, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                char *t;
                sprintf(p, "%s\\%s", argv[2], fd.cFileName);
                t = Slurp(p, &n);
                k = Round(t, n, fd.cFileName);
                if (argc > 3)
                    printf("%6d -> %5d  %s\n", n, k, fd.cFileName);
                sum += k;
                files++;
                most = k > most ? k : most;
                free(t);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        printf("%d files, %d letters on average, at most %d, %d failed\n", files, files ? sum / files : 0, most, g_bad);
        return g_bad;
    }
    if (argc > 2 && !strcmp(argv[1], "make")) {
        int n, i, k;
        char *t = Slurp(argv[2], &n), *code;
        k = Share_Encode(t, n, &code);
        for (i = 0; i < k; i += 110)
            printf("    \"%.110s\"\n", code + i);
        return 0;
    }
    {
        char *code, *t;
        int n, k, i, hit[5] = { 0 }, len = (int)strlen(k_goldCode);
        int parts = argc > 3 && !strcmp(argv[1], "part") ? atoi(argv[3]) : 1, part = parts > 1 ? atoi(argv[2]) : 0;
        wchar_t *w = Wide(k_goldCode), *v;
        clock_t c0;
        k = Share_Encode(k_goldText, (int)strlen(k_goldText), &code);
        Check(k == len && !strcmp(code, k_goldCode), "THE FORMAT HAS CHANGED: old codes can no longer be opened");
        free(code);
        Check(Share_Decode(w, &t, &n) == SH_OK && !strcmp(t, k_goldText), "golden code does not open");
        free(t);
        v = (wchar_t *)malloc((size_t)len * 8 + 400);
        wcscpy(v, L"hey, WIC mission: \"\r\n```");
        for (i = 0, n = (int)wcslen(v); i < len; i++) {
            v[n++] = w[i];
            if (i > 5 && i % 60 == 0) {
                v[n++] = L'\r';
                v[n++] = L'\n';
                v[n++] = L' ';
            }
        }
        wcscpy(v + n, L"``` have fun!");
        Check(Try(v) == SH_OK, "inside a message, with line breaks");
        wcscpy(v, w);
        wcscat(v, L" viel Spass damit");
        Check(Try(v) == SH_OK, "words behind it");
        Check(Try(L"") == SH_NOCODE && Try(L"WIC") == SH_NOCODE && Try(L"WIC1-") == SH_BROKEN && Try(L"WIC3-AB") == SH_NEWER && Try(NULL) == SH_NOCODE, "no code");
        wcscpy(v, L"My WIC1-code: ");
        wcscat(v, w);
        Check(Try(v) == SH_OK, "the name of the code stands before it");
        wcscpy(v, L"broken: ");
        wcscat(v, w);
        v[8 + 5 + 20] = v[8 + 5 + 20] == L'A' ? L'B' : L'A';
        Check(Try(v) == SH_BROKEN, "one letter changed");
        wcscat(v, L" again: ");
        wcscat(v, w);
        Check(Try(v) == SH_OK, "a broken one before the good one");
        for (i = 0, v[0] = 0; i < 60; i++)
            wcscat(v, L"WIC1-");
        Check(Try(v) == SH_BROKEN, "only beginnings");
        /* damage: a letter changed, missing, twice */
        c0 = clock();
        for (i = 0; i < 20000; i++) {
            int kind = Rnd(6), a = Rnd(len), m;
            wcscpy(v, w);
            if (kind == 0)
                v[a] = (wchar_t)(Rnd(5) ? k_abc[Rnd(64)] : 1 + Rnd(0xFFFE));
            else if (kind == 1)
                memmove(v + a, v + a + 1, (len - a) * sizeof(wchar_t));
            else if (kind == 2)
                v[a] = 0;
            else if (kind == 3) {
                for (m = 0; m < 14; m++)
                    if (Rnd(3))
                        v[5 + m] = (wchar_t)k_abc[m % 4 < 2 && m < 8 && Rnd(4) ? 0 : Rnd(64)];
            } else if (kind == 4) {
                for (m = Rnd(40); m > 0; m--)
                    v[5 + Rnd(len - 5)] = (wchar_t)k_abc[Rnd(64)];
            } else {
                int q = Rnd(300);
                wcscpy(v, L"WIC1-AA");
                for (m = 7; m < q + 7; m++)
                    v[m] = (wchar_t)k_abc[Rnd(64)];
                v[m] = 0;
            }
            if (i % parts == part)
                hit[Try(v)]++;
        }
        printf("damage: %d opened unharmed, %d no code, %d broken, %d newer, %d no memory, %.0f s\n", hit[0], hit[1], hit[2], hit[3], hit[4], (double)(clock() - c0) / CLOCKS_PER_SEC);
        for (i = 0; i < 60; i++) {
            int m = i < 5 ? i + 1 : i == 5 ? SH_MAXTEXT : 1 + Rnd(i < 50 ? 4000 : 60000), j;
            t = (char *)malloc(m + 1);
            for (j = 0; j < m; j++)
                t[j] = (char)(i % 3 == 0 ? 1 + Rnd(255) : i % 3 == 1 ? 'a' + Rnd(3) : k_sample[(j * 7 + i) % (sizeof(k_sample) - 1)]);
            t[m] = 0;
            if (i % parts != part) {
                free(t);
                continue;
            }
            if (m > 50000 && i % 3 == 0) {
                c0 = clock();
                n = Share_Encode(t, m, &code);
                if (n > 0)
                    Round(t, m, "noise");
                free(code);
                printf("biggest text (%d): %d letters, %.0f ms\n", m, n, (double)(clock() - c0) * 1000 / CLOCKS_PER_SEC);
            } else
                Round(t, m, "any text");
            free(t);
        }
        Check(!Share_Encode("x", 0, &code) && !Share_Encode("x", SH_MAXTEXT + 1, &code) && !Share_Encode(NULL, 5, &code), "limits");
        free(v);
        free(w);
    }
    printf("RESULT %d checks ok, %d failed\n", g_ok, g_bad);
    return g_bad;
}
