/* pictures of the mission editor */
#define UITEST_NO_MAIN
#define Log   UtLog
#define g_ini UtIni
#define g_dir UtDir
#define g_de  UtDe
#define g_noLaa UtNoLaa
#include "uitest.c"

extern int Pic_Count(void), Pic_Marks(UiMark *m, int max), Pic_World(void), Pic_Set(int sc, int W, int H, const char *dir), Pic_Hot(void);
extern const char *Pic_Name(int i);
extern const UiWs *Pic_Ws(void);

static float s_time;
static void FrameOf(int W, int H, int hot)
{
    const UiWs *ws = Pic_Ws();
    s_f.ws.n = s_f.ws.ntext = s_f.ws.world = s_f.ws.back = s_f.ws.toastY = 0;
    s_f.ws.vw = W / Ws_Unit(W, H);
    s_f.ws.vh = H / Ws_Unit(W, H);
    s_f.ws.hot = hot;
    s_f.ws.now = s_time;
    s_time += 0.02f;
    if (ws)
        ws->build(&s_f.ws);
    s_f.nmarks = Pic_Marks(s_f.marks, UI_MAXMARKS);
}

static int Waiting(void)
{
    int i, n = 0;
    for (i = 0; i < s_f.ws.n; i++)
        if ((s_f.ws.it[i].kind == WI_IMAGE || s_f.ws.it[i].kind == WI_SKIN) && Art_Ready(s_f.ws.it[i].txt) == 0)
            n++;
    return n;
}

int main(int argc, char **argv)
{
    static const int size[4][2] = { { 1920, 1080 }, { 1024, 768 }, { 3840, 2160 }, { 3440, 1440 } };
    GpInput in = { 1, NULL, FALSE, FALSE };
    ULONG_PTR tok;
    HRESULT hr;
    int i, s, k, only = -1, W0 = argc > 4 ? atoi(argv[3]) : 0, H0 = argc > 4 ? atoi(argv[4]) : 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    lstrcpynA(s_out, argc > 1 ? argv[1] : ".", MAX_PATH - 40);
    for (i = 0; argc > 2 && i < Pic_Count(); i++)
        if (!strcmp(argv[2], Pic_Name(i)))
            only = i;
    GdiplusStartup(&tok, &in, NULL);
    hr = D3D10CreateDevice(NULL, getenv("WARP") ? (D3D10_DRIVER_TYPE)5 : D3D10_DRIVER_TYPE_HARDWARE, NULL, 0, D3D10_SDK_VERSION, &s_d10);
    s_d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
    if (FAILED(hr) || !s_d3d9 || !LoadD3DX10() || !LoadD3DX9()) {
        printf("no device or D3DX missing: %08lX\n", hr);
        return 99;
    }
    s_quiet = 1;
    s_f.open = 0;
    for (i = 0; i < 4; i++) {
        int W = W0 ? W0 : size[i][0], H = H0 ? H0 : size[i][1];
        if (W0 && i)
            break;
        LoadBg(W, H);
        for (s = 0; s < Pic_Count(); s++) {
            char name[80];
            DWORD *px;
            if (only >= 0 && s != only)
                continue;
            FrameOf(W, H, 0);
            free(Render10(W, H));
            if (!Pic_Set(s, W, H, s_out))
                continue;
            for (k = 0; k < 400; k++) {
                FrameOf(W, H, 0);
                free(Render10(W, H));
                if (k > 2 && !Waiting())
                    break;
                Sleep(10);
            }
            for (k = 0; k < 40; k++) {
                FrameOf(W, H, Pic_Hot());
                if (k < 25 && !(k % 5)) {
                    free(Render10(W, H));
                    Sleep(k ? 40 : 200);
                }
            }
            px = getenv("DX9") ? Render9(W, H) : Render10(W, H);
            Check(s_f.ws.n < WS_MAXITEMS && s_f.ws.ntext < WS_MAXTEXT && !Waiting(), "%s %dx%d: %d items, %d letters, %d pictures missing", Pic_Name(s), W, H, s_f.ws.n, s_f.ws.ntext, Waiting());
            sprintf(name, "e_%s_%d", Pic_Name(s), W);
            Save(name, px, W, H);
            printf("%-20s %4d x %4d  %4d items %5d letters %3d marks\n", Pic_Name(s), W, H, s_f.ws.n, s_f.ws.ntext, s_f.nmarks);
            free(px);
        }
    }
    printf("RESULT %d checks ok, %d failed\n", s_ok, s_bad);
    return s_bad;
}
