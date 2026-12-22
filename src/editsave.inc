/* part of editor.c: draft */
#define DRAFT_MS 120000
static DWORD s_draftTick;
static int s_draftRev = -1;
static int s_draftMine;

static void DraftMark(int on)
{
    char b[400];
    if (!on) {
        WritePrivateProfileStringA("Editor", "Draft", NULL, g_ini);
        WritePrivateProfileStringA("Editor", "DraftName", NULL, g_ini);
        s_draftMine = 0;
        return;
    }
    ToU(AutoName(), b, sizeof(b));
    WritePrivateProfileStringA("Editor", "Draft", b, g_ini);
    lstrcpynA(b, s_m.name, sizeof(b));
    WritePrivateProfileStringA("Editor", "DraftName", b, g_ini);
    s_draftMine = 1;
}

static int UniqueFile(const wchar_t *want, wchar_t out[64]);
static void DraftKeepOld(void)
{
    static WmMission m;
    char f[400], n[400];
    wchar_t to[64], from[64];
    const wchar_t *err = NULL;
    GetPrivateProfileStringA("Editor", "Draft", "", f, sizeof(f), g_ini);
    GetPrivateProfileStringA("Editor", "DraftName", "", n, sizeof(n), g_ini);
    if (!f[0])
        return;
    lstrcpynW(from, W8(f), 64);
    ReadFiles();
    if (FileThere(from) != 1)
        return;
    memset(&m, 0, sizeof(m));
    if (Wm_Load(&m, from, &err) && UniqueFile(F(L"%s %s", Sh(n[0] ? W8(n) : from), TR(L"(kept)", L"(gesichert)")), to) && Wm_Save(&m, to, &err))
        Log("Editor: the old draft is kept as %ls", to);
}

static int DraftSave(void)               /* 1 = the work is on the disk */
{
    const wchar_t *err = NULL;
    s_draftTick = GetTickCount();
    if (!s_have || !Dirty())
        return 1;
    if (s_draftRev == s_rev && s_draftMine)
        return 1;
    if (!s_draftMine)
        DraftKeepOld();
    if (!Wm_Save(&s_m, AutoName(), &err)) {
        Log("Editor: draft not saved: %ls", err ? err : L"?");
        return 0;
    }
    s_draftRev = s_rev;
    s_draft.have = 0;
    DraftMark(1);
    return 1;
}

static void DraftDone(int stored)
{
    char f[400];
    if (s_draftMine && stored) {
        GetPrivateProfileStringA("Editor", "Draft", "", f, sizeof(f), g_ini);
        if (f[0] && IsAutoName(W8(f)))
            Wm_Delete(W8(f));
        DraftMark(0);
    }
    s_draftMine = 0;
    s_draftRev = -1;
}

static void DraftFrame(void)
{
    if (!s_have || !Dirty() || s_test) {
        s_draftTick = GetTickCount();
        return;
    }
    if (GetTickCount() - s_draftTick >= DRAFT_MS && !s_drag.mode)
        DraftSave();
}

static void DraftLook(void)
{
    char f[400], n[400];
    wchar_t wd[MAX_PATH], wp[MAX_PATH + 80];
    WIN32_FILE_ATTRIBUTE_DATA a;
    SYSTEMTIME st, now;
    FILETIME lt;
    memset(&s_draft, 0, sizeof(s_draft));
    if (s_draftMine)
        return;
    GetPrivateProfileStringA("Editor", "Draft", "", f, sizeof(f), g_ini);
    if (!f[0])
        return;
    if (FileThere(W8(f)) != 1) {
        DraftMark(0);
        return;
    }
    GetPrivateProfileStringA("Editor", "DraftName", "", n, sizeof(n), g_ini);
    lstrcpynW(s_draft.name, n[0] ? W8(n) : AutoName(), 72);
    if (Wm_Dir(wd, MAX_PATH)) {
        _snwprintf(wp, N(wp) - 1, L"%s\\%s.wfm", wd, W8(f));
        wp[N(wp) - 1] = 0;
        if (GetFileAttributesExW(wp, GetFileExInfoStandard, &a) && FileTimeToLocalFileTime(&a.ftLastWriteTime, &lt) && FileTimeToSystemTime(&lt, &st)) {
            GetLocalTime(&now);
            if (now.wYear == st.wYear && now.wMonth == st.wMonth && now.wDay == st.wDay)
                _snwprintf(s_draft.when, 63, TR(L"today, %d:%02d", L"heute, %d:%02d Uhr"), st.wHour, st.wMinute);
            else
                _snwprintf(s_draft.when, 63, g_de ? L"%d.%d.%d, %d:%02d Uhr" : L"%d/%d/%d, %d:%02d", g_de ? st.wDay : st.wMonth, g_de ? st.wMonth : st.wDay, st.wYear, st.wHour, st.wMinute);
            s_draft.when[63] = 0;
        }
    }
    s_draft.have = 1;
}
