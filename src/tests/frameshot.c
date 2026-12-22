#define main uitest_main
#include "uitest.c"
#undef main
#include "framefile.h"

static void Crop(const char *name, const DWORD *a, int W, int H, RECT r)
{
    int w, h, y;
    DWORD *b;
    InflateRect(&r, 8, 8);
    r.left = max(r.left, 0); r.top = max(r.top, 0); r.right = min(r.right, W); r.bottom = min(r.bottom, H);
    w = r.right - r.left;
    h = r.bottom - r.top;
    b = (DWORD *)malloc((size_t)w * h * 4);
    for (y = 0; y < h; y++)
        memcpy(b + y * w, a + (y + r.top) * W + r.left, (size_t)w * 4);
    Save(name, b, w, h);
    free(b);
}

int main(int argc, char **argv)
{
    GpInput in = { 1, NULL, FALSE, FALSE };
    ULONG_PTR tok;
    FrameRec *r = (FrameRec *)malloc(sizeof(FrameRec));
    FILE *f;
    int W = argc > 4 ? atoi(argv[3]) : 1920, H = argc > 4 ? atoi(argv[4]) : 1080, i, part;
    if (argc < 3 || !(f = fopen(argv[2], argc > 5 && !strcmp(argv[5], "metrics") ? "ab+" : "rb")))
        return 1;
    lstrcpynA(s_out, argv[1], MAX_PATH - 40);
    g_de = !getenv("FT_EN");
    GdiplusStartup(&tok, &in, NULL);
    if (FAILED(D3D10CreateDevice(NULL, D3D10_DRIVER_TYPE_HARDWARE, NULL, 0, D3D10_SDK_VERSION, &s_d10)) || !LoadD3DX10())
        return 99;
    LoadBg(W, H);
    if (argc > 5 && !strcmp(argv[5], "metrics")) {
        int f1, c;
        FILE *o = fopen("metrics.bin", "wb");
        memset(&s_f, 0, sizeof(s_f));
        s_f.scale = 1.0f;
        s_f.ws.n = 1;
        free(Render10(W, H));
        for (f1 = 0; o && f1 < 8; f1++)
            for (c = 0; c < 0x2200; c++) {
                wchar_t t[2] = { 0, 0 };
                float v;
                t[0] = (wchar_t)c;
                v = c < 32 ? 0.0f : Ui_TextW(f1, t);
                fwrite(&v, 4, 1, o);
            }
        if (o)
            fclose(o);
        return 0;
    }
    while (fread(r, sizeof(*r), 1, f) == 1) {
        s_f = r->f;
        for (i = 0; i < UIS_COUNT; i++)
            s_f.section[i] = r->section[i][0] ? r->section[i] : NULL;
        if (argc > 5)
            s_f.scale = (float)atof(argv[5]);
        for (part = 0; part < 4; part++) {
            char name[64];
            DWORD *a;
            _snprintf(name, sizeof(name), part ? "%s_%d" : "%s", r->name, part + 1);
            if (part)
                Ui_ScrollTo(1.0f);
            a = Render10(W, H);
            Save(name, a, W, H);
            strcat(name, "_teil");
            if (s_f.open)
                Crop(name, a, W, H, g_hit.panel);
            free(a);
            if (!s_f.open || part || g_hit.scroll.bottom <= g_hit.scroll.top)
                break;
        }
    }
    fclose(f);
    return 0;
}
