/* the film state of the game runs for real (0xB30410, 0xB9E6D0 and what they call) */
static DWORD v_app[0x480], v_film[2], v_filmVt[5], v_idle[4], v_scr[0x100];
static int v_made, v_gone, v_done, v_fail, v_cursor, v_idleGone, v_alloc, v_noMem;
static char v_list[2000];
static void *__cdecl V_New(size_t n) { if (v_noMem) return NULL; v_alloc++; return malloc(n); }
static void __cdecl V_Free(void *p) { if (p) v_alloc--; free(p); }
static int __cdecl V_Icmp(const char *a, const char *b) { return _stricmp(a, b); }
static void __cdecl V_Quiet(void) { }
static int __stdcall V_Cursor(int on) { v_cursor += on ? 1 : -1; return v_cursor; }
static DWORD __fastcall V_FilmDel(DWORD f, DWORD e, int del) { v_gone++; return f; }
static int __fastcall V_FilmDone(DWORD f) { return v_done; }
static DWORD __fastcall V_IdleDel(DWORD f, DWORD e, int del) { v_idleGone++; return f; }
static DWORD __stdcall V_Make(const char *file, const char *subs)
{
    strcat(strcat(strcat(strcat(v_list, file), ">"), subs), "|");
    if (v_fail) { v_fail--; return 0; }
    v_made++; v_done = 0;
    v_film[0] = (DWORD)v_filmVt; v_filmVt[0] = (DWORD)V_FilmDel; v_filmVt[4] = (DWORD)V_FilmDone;
    return (DWORD)v_film;
}
static int V_Update(int skip)
{
    DWORD st = v_app[0x10E8 / 4];
    return st ? ((int (__fastcall *)(DWORD, DWORD, int))(*(DWORD **)st)[1])(st, 0, skip) : -1;
}
static void V_Menu(void)
{
    DWORD st = v_app[0x10E8 / 4];
    if (st && st != (DWORD)v_idle) ((DWORD (__fastcall *)(DWORD, DWORD, int))(*(DWORD **)st)[0])(st, 0, 1);
    v_idle[0] = 0x00CFBA78; v_app[0x10E8 / 4] = (DWORD)v_idle; v_app[0x10F4 / 4] = 0;
}
static int V_Is(DWORD vt) { DWORD st = v_app[0x10E8 / 4]; return st && *(DWORD *)st == vt; }
static void MovieFlow(void)
{
    static const DWORD va[10] = { 0x00B2DDE0, 0x00B2DD60, 0x00B2DDA0, 0x00550FCE, 0x00A02800, 0x00945D90, 0x00B0AEE0, 0x00CFBA78, 0x00BEC540, 0x009FE8F0 };
    BYTE keep[10][5], *key = (BYTE *)v_app + 0x9E0;
    DWORD app = (DWORD)v_app, old = *(DWORD *)0x00E1E664;
    int i, k, n;
    printf("films before a mission\n");
    for (i = 0; i < 10; i++) memcpy(keep[i], (void *)va[i], 5);
    Jmp(va[0], V_New); Jmp(va[1], V_Free); Jmp(va[2], V_Free); Jmp(va[9], V_Free); Jmp(va[3], V_Icmp); Jmp(va[4], V_Quiet); Jmp(va[5], V_Quiet); Jmp(va[6], V_Make);
    *(DWORD *)va[7] = (DWORD)V_IdleDel; *(DWORD *)va[8] = (DWORD)V_Cursor;
    *(DWORD *)0x00E1E664 = app; v_app[0x594 / 4] = (DWORD)v_scr; ((BYTE *)v_scr)[0x3B4] = 1;
    V_Menu();
    Check(Movie_Count("berlin1") == 1 && Movie_Count("seattle2") == 2 && Movie_Count("NewYork1") == 3 && !Movie_Count("do_studio") && !Movie_Play("do_studio") && !Movie_Running(), "which mission has how many");
    v_app[0x150 / 4] = 7; v_app[(0x5A4 + 0xA4) / 4] = 5;
    Check(Movie_Play("newyork1") && Movie_Running() && !Movie_Play("berlin1") && !v_made, "asked for, once");
    g_mapPump(app);
    Check(V_Is(0x00CFBB54) && v_idleGone == 1 && v_app[0x150 / 4] == 0 && v_cursor == -1 && !v_app[(0x5A4 + 0xA4) / 4] && !Map_InMenu(), "the game is in its film state, afterwards it goes to the main menu");
    Check(V_Update(1) == 0 && v_made == 1 && !strcmp(v_list, "movies/switch_sides_ru-us_09.bik>campaign/subtitles/switch_sides_ru-us_09.ice|"), "film 1 runs, with its subtitles");
    for (i = k = 0; i < 50; i++) { g_mapPump(app); k |= V_Update(1); } Check(!k && v_made == 1 && Movie_Running(), "... as long as it is");
    v_list[0] = 0; v_done = 1; k = V_Update(1); k |= V_Update(1);
    Check(!k && v_made == 2 && v_gone == 1 && !strcmp(v_list, "movies/phonecalls/mission10_sawyer.bik>campaign/subtitles/phone_mission_10.ice|") && V_Is(0x00CFBB54), "then film 2, without the menu in between");
    v_list[0] = 0; key[0x1D] = 1; k = V_Update(0); Check(!k && v_gone == 1, "window in the background: no skipping"); k = V_Update(1); key[0x1D] = 0;
    for (n = 0; n < 3; n++) k |= V_Update(1);
    Check(!k && v_made == 3 && v_gone == 2 && !strcmp(v_list, "movies/cutscene_newyork.bik>|"), "Esc: on to film 3, one without subtitles");
    v_done = 1; k = V_Update(1); Check(k == 1 && Movie_Running(), "all seen: the game is told so");
    V_Menu(); Check(Movie_Running() && Map_InMenu(), "main menu"); g_mapPump(app); Check(!Movie_Running() && v_cursor == 0 && v_alloc == 0, "over; cursor back, no memory lost");
    /* files that are missing */
    v_list[0] = 0; v_fail = 1; k = v_made; Movie_Play("ustown4"); g_mapPump(app); n = V_Update(1);
    Check(n == 0 && v_made == k && Movie_Running(), "film 1 is missing: the game does not end"); n = V_Update(1); n |= V_Update(1);
    Check(!n && v_made == k + 1 && strstr(v_list, "|movies/phonecalls/mission03_bannon.bik>"), "... film 2 runs"); v_done = 1; n = V_Update(1); Check(n == 1, "... and the end is as always");
    V_Menu(); g_mapPump(app);
    v_fail = 9; Movie_Play("berlin1"); g_mapPump(app); n = V_Update(1); k = V_Update(1); V_Menu(); g_mapPump(app); v_fail = 0; Check(n == 0 && k == 1 && !Movie_Running(), "the only one is missing: back to the menu");
    /* the game does something else */
    Movie_Play("berlin1"); v_app[0x10F4 / 4] = 6; g_mapPump(app); Check(!Movie_Running() && V_Is(0x00CFBA78), "the game has something else to do: no film"); v_app[0x10F4 / 4] = 0;
    v_noMem = 1; Movie_Play("berlin1"); g_mapPump(app); v_noMem = 0; Check(v_app[0x10F4 / 4] == 1 && Movie_Running(), "refused: the way back to the menu is asked for"); V_Menu(); g_mapPump(app); Check(!Movie_Running(), "... and taken");
    __asm { push edi } __asm { push 0x00D5B820 } __asm { push 0x00CFBAD0 } __asm { mov edi, app } __asm { mov eax, 0x00B30410 } __asm { call eax } __asm { pop edi }
    v_fail = 1; n = V_Update(1); k = V_Update(1); v_done = 1; i = V_Update(1); Check(n == 2 && k == 0 && i == 1 && !Movie_Running(), "a film of the game itself: missing = the end, over = over, as before");
    V_Menu(); g_mapPump(app); Check(v_alloc == 0 && v_cursor == 0, "nothing left behind");
    *(DWORD *)0x00E1E664 = old;
    for (i = 0; i < 10; i++) memcpy((void *)va[i], keep[i], 5);
}
