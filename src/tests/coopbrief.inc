/* the briefing for both */
static DWORD b_app[0x400], b_menu[0x500], b_btn[2], b_btnVt[0x10], b_sound[0x20], b_info[0xC00], b_root = 0x700100, b_ui[0x100];
static DWORD b_gui[0x40], b_chat[0x20], b_other[0x20], *b_guis[3], b_ren[0x100], b_over[4][7];
static int b_chatOff, b_chatOn, b_fadeOut, b_fadeIn;
static DWORD b_fade[5];
#define CHAT_UP (((BYTE *)b_chat)[0x6D])
static int b_opened, b_closed, b_setups, b_shown, b_soundStops, b_slides = 6, b_noOpen;
static DWORD b_setup[4];
#define BH ((DWORD)b_menu + 0xE1C)
#define BB(o) (*(BYTE *)(BH + (o)))
static char __stdcall B_Open(DWORD gui, DWORD name, int z)
{
    if (gui == (DWORD)b_gui && name == 0x0CE802FB && !z) { b_chatOn++; CHAT_UP = 1; return 1; }
    if (gui != (DWORD)b_gui || name != 0x0AA802BF || z) return 0;
    if (b_noOpen) return 0;
    b_opened++; BB(0x78) = 1; BB(0x506) = 0;
    return 1;
}
static DWORD b_closeEsi, b_closeEdi;
static void __cdecl B_CloseC(void) { if (b_closeEsi == (DWORD)b_gui && b_closeEdi == 0x0CE802FB) { b_chatOff++; CHAT_UP = 0; return; } b_closed += b_closeEsi == (DWORD)b_gui && b_closeEdi == 0x0AA802BF; BB(0x78) = BB(0x506) = 0; f_host[0x110] = 0; }
static __declspec(naked) void B_Close(void) { __asm { mov b_closeEsi, esi } __asm { mov b_closeEdi, edi } __asm { mov ebx, 0x99 } __asm { jmp B_CloseC } }
static __declspec(naked) void B_Setup(void)
{
    __asm { inc b_setups } __asm { mov b_setup, edi }
    __asm { mov eax, [esp + 4] } __asm { mov b_setup + 4, eax } __asm { mov eax, [esp + 8] } __asm { mov b_setup + 8, eax } __asm { mov eax, [esp + 12] } __asm { mov b_setup + 12, eax }
    __asm { mov ebx, 1 } __asm { mov esi, 2 } __asm { mov al, 1 } __asm { ret 12 }
}
static __declspec(naked) void B_Stop(void) { __asm { cmp esi, offset b_sound } __asm { jne bad } __asm { cmp dword ptr [esp + 4], 0x40200000 } __asm { jne bad } __asm { inc b_soundStops } __asm { bad: ret 4 } }
static __declspec(naked) void B_Stop2(void) { __asm { ret } }
static void __fastcall B_Button(DWORD b, DWORD e, int s) { if (b == (DWORD)b_btn && !s) b_shown++; }
static DWORD __fastcall B_Node(DWORD n, DWORD e, const char *name, int one)
{
    static DWORD slides[8];
    slides[5] = b_slides;
    if (one != 1) return 0;
    if (n == b_root && !strcmp(name, "mySinglePlayerData.mySinglePlayerMissionStats")) return 0x700200;
    if (n == 0x700200 && !strcmp(name, "myLoadingBriefing")) return 0x700300;
    if (n == 0x700300 && !strcmp(name, "myLoadingSlides")) return (DWORD)slides;
    return 0;
}
/* OverlayFadeOut: eax = renderer, edi = name, (seconds) */
static void __cdecl B_FadeOutC(void) { int i; b_fadeOut++; if (b_fade[0] == (DWORD)b_ren && !b_fade[2]) for (i = 0; i < (int)b_ren[0xB3]; i++) if (b_over[i][0] == b_fade[1]) b_over[i][1] = b_over[i][3] = 0; }
static __declspec(naked) void B_FadeOut(void) { __asm { mov b_fade, eax } __asm { mov b_fade + 4, edi } __asm { mov eax, [esp + 4] } __asm { mov b_fade + 8, eax } __asm { call B_FadeOutC } __asm { mov ebx, 7 } __asm { mov esi, 7 } __asm { ret 4 } }
static void __cdecl B_FadeInC(void)
{
    int i;
    b_fadeIn++;
    if (b_fade[0] == (DWORD)b_ren && !b_fade[3]) for (i = 0; i < (int)b_ren[0xB3]; i++) if (b_over[i][0] == b_fade[1]) { b_over[i][1] = 1; b_over[i][2] = b_fade[2]; b_over[i][3] = 0x3F800000; b_over[i][6] = b_fade[4]; }
}
static __declspec(naked) void B_FadeIn(void) { __asm { mov b_fade, ecx } __asm { mov b_fade + 4, eax } __asm { mov eax, [esp + 4] } __asm { mov b_fade + 8, eax } __asm { mov eax, [esp + 8] } __asm { mov b_fade + 12, eax } __asm { mov eax, [esp + 12] } __asm { mov b_fade + 16, eax } __asm { call B_FadeInC } __asm { mov ebx, 7 } __asm { mov edi, 7 } __asm { ret 12 } }
/* the host's game has loaded: dark over everything */
static void B_Dark(int n) { static const DWORD o[2][7] = { { 1, 1, 0, 0x3F800000, 0, 0, 1 }, { 0xABBAABBA, 1, 0x0A0A10, 0x3F800000, 0, 0, 1 } }; memcpy(b_over, o, sizeof(o)); b_ren[0xB3] = n; b_ren[0xB6] = (DWORD)b_over; b_fadeOut = b_fadeIn = b_chatOff = b_chatOn = 0; }
static BYTE b_save[9][5];
static const DWORD b_va[9] = { 0x009BBB50, 0x009BB600, 0x00B54C80, 0x00945DF0, 0x00945D90, 0x007864E0, 0x00B55175, 0x00B034C0, 0x00B03570 };
static DWORD b_old[5];
static void BriefOn(void)
{
    int i;
    for (i = 0; i < 9; i++) memcpy(b_save[i], (void *)b_va[i], 5);
    Jmp(0x00B034C0, B_FadeOut); Jmp(0x00B03570, B_FadeIn); b_old[4] = *(DWORD *)0x00E1E69C; *(DWORD *)0x00E1E69C = (DWORD)b_ren; B_Dark(0);
    b_guis[0] = b_other; b_guis[1] = b_chat; b_guis[2] = NULL; b_chat[0x17] = 0x0CE802FB; b_other[0x17] = 0x0AA802BF; ((BYTE *)b_other)[0x6D] = CHAT_UP = 1; b_gui[1] = 3; b_gui[4] = (DWORD)b_guis;
    Jmp(0x009BBB50, B_Open); Jmp(0x009BB600, B_Close); Jmp(0x00B54C80, B_Setup); Jmp(0x00945DF0, B_Stop); Jmp(0x00945D90, B_Stop2); Jmp(0x007864E0, B_Node);
    b_old[0] = *(DWORD *)0x00E1E664; b_old[1] = *(DWORD *)0x00E30B10; b_old[2] = *(DWORD *)0x00E011C0; b_old[3] = *(DWORD *)(f_host + 0x11034);
    *(DWORD *)0x00E1E664 = (DWORD)b_app; b_app[0x65C / 4] = (DWORD)b_menu; *(DWORD *)0x00E30B10 = (DWORD)b_info; b_info[0x29C0 / 4] = b_root; *(float *)0x00E011C0 = 2.5f;
    *(DWORD *)BH = 0x00CF40D0; *(DWORD *)(BH + 4) = (DWORD)b_gui; *(DWORD *)(BH + 0x4C) = (DWORD)b_sound; *(DWORD *)(BH + 0x68) = (DWORD)b_btn; b_btn[0] = (DWORD)b_btnVt; b_btnVt[8] = (DWORD)B_Button;
    *(DWORD *)(f_host + 0x11034) = (DWORD)b_ui; ((BYTE *)b_ui)[0x26] = 0; b_sound[0] = 0x5; f_host[0x110] = 0; f_host[0x444] = 1;
    b_opened = b_closed = b_setups = b_shown = b_soundStops = 0;
}
static void BriefOff(void)
{
    int i;
    for (i = 0; i < 9; i++) memcpy((void *)b_va[i], b_save[i], 5);
    *(DWORD *)0x00E1E69C = b_old[4];
    *(DWORD *)0x00E1E664 = b_old[0]; *(DWORD *)0x00E30B10 = b_old[1]; *(DWORD *)0x00E011C0 = b_old[2]; *(DWORD *)(f_host + 0x11034) = b_old[3];
}
/* "OK" is called from <ret> */
static int Ok(DWORD ret)
{
    DWORD r;
    BYTE keep[5];
    memcpy(keep, (void *)ret, 5);
    Pad(0x00B55175); Pad(ret);
    in_[0] = BH; in_[5] = 0x55; in_[6] = 0x66; in_a[0] = ret;
    r = Enter(0x00B55170);
    memcpy((void *)ret, keep, 5);
    return r == ret && (out_r[0] & 0xFF) == 1 && out_d == 4 && out_r[5] == 0x55 && out_r[6] == 0x66 ? 1 : r == 0x00B55175 && out_d == -0x1C && out_r[0] == BH ? 2 : 0;
}
/* the loading screen asks for its chat in every frame */
static DWORD b_line[4], b_cleared;
static __declspec(naked) void B_Clear(void) { __asm { cmp ecx, offset b_line } __asm { jne bad } __asm { inc b_cleared } __asm { bad: mov eax, 0x1234 } __asm { mov ecx, eax } __asm { mov edx, eax } __asm { ret } }
static int LoadChat(int want)
{
    DWORD r;
    BYTE keep[5], keep2[5];
    memcpy(keep, (void *)0x009AF950, 5); memcpy(keep2, (void *)0x00B54175, 5);
    Jmp(0x009AF950, B_Clear); Pad(0x00B54175); b_cleared = 0;
    *(DWORD *)(BH + 0x34) = (DWORD)b_line;
    in_[0] = 0xAB00 | want; in_[3] = 0x33; in_[4] = 0x44; in_[5] = BH; in_[6] = 0x66;
    r = Enter(0x00B54170);
    memcpy((void *)0x009AF950, keep, 5); memcpy((void *)0x00B54175, keep2, 5);
    if (r != 0x00B54175 || out_d || out_r[1] != (DWORD)b_line || out_r[3] != 0x33 || out_r[4] != 0x44 || out_r[5] != BH || out_r[6] != 0x66) return -1;
    if ((out_r[0] & 0xFF) == 0xFF && (out_r[7] & 1)) return 1;
    return (out_r[0] & 0xFF) || (out_r[7] & 1) ? -1 : 0;
}
static int BClick(DWORD ret) { int r; Wait(1000); r = Ok(ret); Coop_Frame(0); return r; }

static void BStart(const CoopRules *r) { LobbyStart(r); f_host[0x11418] = 0; *(DWORD *)0x00E30B10 = (DWORD)b_info; }
static void BriefHost(void)
{
    CoopRules r = { 1, 1, 0, 1, 1 };
    char c[40];
    int i;
    printf("briefing, host\n");
    BriefOn();
    Check(Ok(0x00B5534B) == 2 && Ok(0x00B5676A) == 2, "no briefing of ours: the loading screen as always");
    BStart(&r); f_briefed = 0;
    Check(Coop_Cover() == 1, "loaded: dark screen until the partner is there");
    ((BYTE *)b_ui)[0x26] = 1; Check(!Coop_Cover(), "... not over the Esc menu"); ((BYTE *)b_ui)[0x26] = 0;
    Check(GateGo() == 0x007587C6 && f_game[0x13207D] && !b_opened, "waits, paused as before");
    *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LEAVING] = 0; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo();
    Check(!b_opened, "partner has loaded: a moment longer"); Clear(); Wait(2000);
    B_Dark(2); CHAT_UP = 1; i = GateGo(); Ok(0x00B5534B); Coop_Frame(0); Check(Brief_Showing(), "a click in the first moment: ignored");
    Check(b_fadeOut == 1 && !b_over[1][1] && b_over[0][1] == 1 && !b_fadeIn, "the dark overlay of the game is taken away, only that one");
    Check(LoadChat(1) == 0 && b_cleared == 1 && LoadChat(0) == 0, "the chat of the loading screen stays hidden, typed text is thrown away");
    Check(b_chatOff == 1 && !CHAT_UP && !b_chatOn, "the chat window is closed"); CHAT_UP = 1; Coop_Frame(0); Coop_Frame(0); Check(b_chatOff == 2 && !CHAT_UP, "a message opens it: closed again");
    Check(i == 0x007587C6 && b_opened == 1 && !f_game[0x13207D] && s_hold, "then the briefing opens, the server waits without a pause");
    sprintf(c, "wf!brief %lu;", s_briefNo);
    Check(!strcmp(e_cmds, c) && s_briefNo, "his partner's opens at the same moment");
    Check(b_setups == 1 && b_setup[0] == BH && b_setup[1] == 0x700300 && b_setup[2] == (DWORD)b_sound && b_setup[3] == 0 && BB(0x506) == 1 && b_shown == 1, "with the data of the campaign, ready to be clicked");
    Check(f_host[0x110] == 1 && f_host[0x444] == 0 && !Coop_Cover(), "world and input off, no dark screen over it");
    Check(Coop_Line() && wcsstr(Coop_Line(), L"Einsatzbesprechung f") != NULL, "line: how it goes on"); Wait(9500); Check(!Coop_Line(), "... only at the beginning");
    Clear(); GateGo(); Check(!strcmp(e_cmds, "wf!wait 0;") && b_opened == 1, "a sign of life"); Clear(); GateGo(); Check(!e_cmds[0], "... once a second"); Wait(1100); GateGo(); Check(!strcmp(e_cmds, "wf!wait 0;"), "... and again");
    Check(BClick(0x00B5676A) == 1 && BClick(0x00B566F5) == 1 && BClick(0x00B55919) == 1 && Brief_Showing(), "a click anywhere, another key or the last picture: it stays");
    f_briefed = 1; GateGo(); Check(Coop_Line() && wcsstr(Coop_Line(), L"Mitspieler ist so weit") != NULL, "the partner has finished: he sees it"); f_briefed = 0;
    Check(BClick(0x00B5534B) == 1 && !Brief_Showing() && b_closed == 1 && b_soundStops == 1 && f_host[0x444] == 1 && f_host[0x110] == 0 && !b_sound[1], "the button: closed, narrator off, input back");
    Check(b_fadeIn == 1 && b_over[1][1] == 1 && b_over[1][2] == 0x0A0A10 && b_over[1][3] == 0x3F800000 && b_over[1][6] == 1 && b_chatOn == 1 && CHAT_UP, "overlay and chat are back as they were");
    Check(LoadChat(1) == 1 && LoadChat(0) == 0 && !b_cleared, "without the briefing the loading screen decides itself");
    Coop_Frame(0); Coop_Frame(0); Check(b_fadeIn == 1 && b_chatOn == 1 && b_fadeOut == 1 && b_chatOff == 2, "... and nothing more happens to them");
    Check(GateGo() == 0x007587C6 && s_hold && Coop_Cover() && wcsstr(Coop_Line(), L"noch in der Einsatz") != NULL, "his partner is still in it: dark screen, the server waits");
    Clear(); Wait(1100); GateGo(); Check(!strcmp(e_cmds, "wf!wait 1;"), "... and is told that the host is ready");
    f_briefed = 1; Clear();
    Check(GateGo() == 0x00757984 && !s_hold && strstr(e_cmds, "wf!start;") && !strstr(e_cmds, "wf!brief") && f_briefNo == s_briefNo && !Coop_Cover() && !Coop_Line(), "both have finished: the mission starts");
    printf("briefing, what can go wrong\n");
    BStart(&r); f_briefed = 0; *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); Clear(); GateGo();
    Check(Brief_Showing() && strstr(e_cmds, "wf!brief"), "next mission: again");
    *(DWORD *)(f_game + GAME_CONN0 + 28) = 0; GateGo(); Check(Brief_Showing() && !f_game[0x13207D], "partner falls out: the host stays in it");
    *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; Clear(); GateGo(); GateGo(); Check(strstr(e_cmds, "wf!brief") && !strstr(strstr(e_cmds, "wf!brief") + 4, "wf!brief"), "he comes back in the middle of it: gets it once");
    *(DWORD *)(f_game + GAME_CONN0 + 28) = 0; BClick(0x00B5534B); Check(GateGo() == 0x007587C6 && s_hold && f_game[0x13207D] && !Coop_Cover(), "gone, host has finished: waits for him as before");
    Clear(); *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; GateGo(); Wait(2000); Check(GateGo() == 0x00757984 && !strstr(e_cmds, "wf!brief"), "back: starts, no second briefing");
    BStart(&r); f_briefed = -1; *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); GateGo(); BClick(0x00B5534B); GateGo();
    i = s_hold; Wait(10500); Check(i && GateGo() == 0x00757984, "no connection of the lobby: ten seconds after the host");
    BStart(&r); f_briefed = 0; *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); GateGo(); i = Brief_Showing();
    Coop_StartAlone(); Check(i && GateGo() == 0x00757984 && !Brief_Showing(), "Start without a partner: at once");
    b_slides = 0; BStart(&r); *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); Clear();
    Check(GateGo() == 0x00757984 && !strstr(e_cmds, "wf!brief"), "a mission without pictures: starts"); b_slides = 6;
    b_noOpen = 1; BStart(&r); *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000);
    Check(GateGo() == 0x00757984 && f_host[0x444] == 1 && f_host[0x110] == 0, "the screen does not open: starts, input stays"); b_noOpen = 0;
    BStart(&r); *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); GateGo(); i = Brief_Showing();
    b_fadeIn = b_chatOn = 0; *(DWORD *)(f_host + 0x11384) = 1; Coop_Frame(0); Check(i && !Brief_Showing(), "the game leaves the mission: closed in time"); Check(!b_fadeIn && !b_chatOn, "... without the overlay, it would lie over the main menu"); *(DWORD *)(f_host + 0x11384) = 0;
    BriefOff();
    { CoopRules off = { 1, 1, 2, 1, 0 }; LobbyStart(&off); *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; GateGo(); Wait(2000); Clear();
      Check(!Coop_Cover() && GateGo() == 0x00757984 && !strstr(e_cmds, "brief") && !b_noOpen, "switched off in the lobby: as before"); }
}
static void BriefMate(void)
{
    printf("briefing, partner\n");
    BriefOn(); *(DWORD *)(f_host + 0x10738 + 0x24) = 3; Coop_Frame(0);
    Check(*(DWORD *)(f_host + 0x10738 + 0x24) == 0, "music of a multiplayer game: silent");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!brief 77", 0);
    Check(Brief_Showing() && b_opened == 1 && b_setup[3] == 0 && !Brief_Answer() && f_host[0x11418] == 1, "opens on the host's word");
    Check(LoadChat(1) == 0 && b_cleared == 1, "the chat of the loading screen is hidden there too");
    Check(!CHAT_UP && !b_fadeOut, "chat closed there too, no overlay to take away");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!wait 1", 0); Check(wcsstr(Brief_Line(0), L"Der Host ist so weit") != NULL, "sees that the host is ready");
    BClick(0x00B5534B); Check(!Brief_Showing() && Brief_Answer() == 77 && wcsstr(Brief_Line(0), L"Der Host ist noch") != NULL, "finished: the lobby tells the host the number");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!brief 78", 0); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!start", 0);
    Check(!Brief_Showing() && !Brief_Answer() && b_closed == 2 && f_host[0x444] == 1, "the host starts without waiting: closed");
    b_noOpen = 1; ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!brief 79", 0); Check(!Brief_Showing() && Brief_Answer() == 79, "cannot be opened: the host does not wait for him"); b_noOpen = 0;
    Brief_Reset(); BriefOff();
}
