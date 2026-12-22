/* survival and own missions (Coop_OwnSession, Map_HostOwn) */
static DWORD o_beginIp; static int o_again, o_ended; static char o_cmds[400];
void Wm_MateBegin(DWORD ip) { o_beginIp = ip; Story_Command(ip, "wf!xbegin 1"); }
void Wm_MateRestart(void) { o_again++; }
int Wm_MateCommand(const char *c) { strcat(strcat(o_cmds, c), ";"); if (!strcmp(c, "xagain")) End_Again(); return 1; }
void Wm_MateEnd(void) { o_ended++; }

static BYTE o_app[0x1200], o_gui[0x2000], o_camp[0x100], o_sp[0x3400];
static DWORD o_idle[4], o_wrap[4];
static char o_map[100], o_imports[200];
static void __fastcall O_StrSet(DWORD str, DWORD edx, const char *s) { strcpy(o_map, s); *(DWORD *)str = (DWORD)o_map; }
static char __cdecl O_Exists(const char *p) { return 1; }
static void *__cdecl O_Import(const char *n) { strcat(strcat(o_imports, n), " "); return (void *)1; }
static __declspec(naked) void O_SetEvent(void) { __asm { mov dword ptr [edx + 8], eax } __asm { ret } }
static __declspec(naked) void O_Handle(void) { __asm { mov al, 1 } __asm { ret } }
static DWORD o_teams[2][4];
static const DWORD o_va[5] = { 0x004017D0, 0x00401F10, 0x004A6D40, 0x00B42D00, 0x00B34740 };
static BYTE o_save[5][5];
static DWORD o_old[3];

static void OwnWorld(int on)
{
    int i;
    if (!on) {
        for (i = 0; i < 5; i++) memcpy((void *)o_va[i], o_save[i], 5);
        *(DWORD *)0x00E1E664 = o_old[0]; *(DWORD *)0x00E1F534 = o_old[1];
        return;
    }
    for (i = 0; i < 5; i++) memcpy(o_save[i], (void *)o_va[i], 5);
    Jmp(o_va[0], O_StrSet); Jmp(o_va[1], O_Exists); Jmp(o_va[2], O_Import); Jmp(o_va[3], O_SetEvent); Jmp(o_va[4], O_Handle);
    Pad(0x00B35877); Pad(0x00BBD010); Pad(0x0092592A);
    o_old[0] = *(DWORD *)0x00E1E664; o_old[1] = *(DWORD *)0x00E1F534;
    *(DWORD *)0x00E1E664 = (DWORD)o_app; *(DWORD *)0x00E1F534 = 0;
    *(DWORD *)(o_app + 0x65C) = (DWORD)o_gui; *(DWORD *)(o_app + 0xF0C) = (DWORD)o_camp; *(DWORD *)(o_app + 0x10E8) = (DWORD)o_idle;
    o_idle[0] = 0x00CFBA78; o_wrap[0] = 0x00CFBF70; o_wrap[2] = (DWORD)o_sp; *(DWORD *)o_sp = 0x00CFCC90;
}
static void Pump_(void) { memset(in_, 0, sizeof(in_)); in_[0] = in_[3] = (DWORD)o_app; if (Enter(0x00B35872) != 0x00B35877) { printf("  FAIL pump\n"); g_fail++; } }
static int Import(DWORD va, const char *name)
{
    memset(in_, 0, sizeof(in_)); memset(in_a, 0, sizeof(in_a)); in_a[0] = (DWORD)name; o_imports[0] = 0;
    return Enter(va) == va + 5 && out_r[0] == 1;
}
static int Records(void)                             /* sides and commanders */
{
    int i, n = 0;
    o_teams[0][0] = o_teams[1][0] = 1; o_teams[0][1] = o_teams[1][1] = 2;
    *(DWORD *)0x00E30B1C = (DWORD)o_teams[1]; *(DWORD *)G_TEAMS = (DWORD)o_teams[0];
    memset(in_, 0, sizeof(in_)); in_a[0] = 0x111; in_a[1] = 1; in_[5] = (DWORD)f_mode + HM_INFO; in_[6] = (DWORD)o_teams[1];
    if (Enter(0x00B41486) != 0x00B4148B) return -1;
    for (i = 1; i < 16; i++) n += *(int *)(REC(i) + PI_TYPE) == 1;
    return n;
}
static DWORD o_mark[3] = { 0x3F800000, 0x40000000, 0x40400000 };
static void OwnMark(DWORD off, DWORD obj, DWORD id) { t_fn = Vt(off); ((void (__fastcall *)(DWORD, DWORD, DWORD, DWORD, DWORD))0x00729000)((DWORD)f_host, 0, obj, id, off == 0x388 ? (DWORD)o_mark : 1); }

static void OwnHost(void)
{
    CoopRules r = { 0, 1, 3, 0, 1 };
    const wchar_t *why = NULL;
    DWORD a7[7] = { 0x500, 2, 3, 1, 5, 0, 7 };
    float pos[3] = { 1.0f, 2.0f, 3.0f };
    int i, marks;
    printf("survival or an own mission for two, host\n");
    OwnWorld(1);
    f_gp[7][GP_LEAVING] = 0; *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = 0; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = f_gp[7][GP_DROPZONE] = 0; *(int *)(f_ip[7] + IP_AP) = 0;
    *(DWORD *)G_GAME = 0; Coop_Frame(1);
    Check(!Coop_Own() && Coop_MateOwner() == -1, "nothing runs");
    Coop_OwnSession(&r); HostStart("maps/seattle2/seattle2.ice");
    Check(!s_session && !Coop_Own(), "somebody else's LAN game although the lobby wanted ours: normal multiplayer");
    Coop_OwnSession(&r);
    Check(Map_HostOwn("do_studio", 1, 1, "boot", &why) && !why, "map accepted");
    Pump_(); *(DWORD *)(o_app + 0x10E8) = (DWORD)o_wrap; o_sp[0x322C] = 1; *(DWORD *)(o_app + 0x10F4) = 0;
    Check(*(DWORD *)(o_app + 0x150) == 5 && Map_IsCustom() && !strcmp(o_map, "maps/do_studio/do_studio.ice"), "the game is told to host it");
    HostStart(o_map);
    Check(s_session && Coop_Own() && s_rules.anywhere && !s_rules.tanks && !s_rules.brief && s_rules.orders && f_initArg == 1, "co-op on a map without a campaign mission: single player rules for the host");
    Check(Records() == 0 && *(int *)(REC(0) + PI_TEAM) == 1 && o_teams[0][0] == 1 && o_teams[0][1] == 3 && o_teams[1][1] == 3, "no commanders, sides of the mission on server and client");
    Check(Import(0x00BBD00B, "server") && !strcmp(o_imports, "serverimports "), "server script: ours");
    Check(Import(0x00925925, "client") && !strcmp(o_imports, "clientimports "), "client script: ours");
    *(DWORD *)G_GAME = (DWORD)f_game; *(DWORD *)G_PLAYER = (DWORD)f_host; f_game[0x13207D] = 0; f_game[0x13209D] = 0; *(int *)(REC(7) + PI_TEAM) = 1;
    f_pauses = f_points = f_order = f_execs = 0; Coop_Frame(0); Clear();
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    Check(GateGo() == 0x007587C6 && Coop_MateOwner() == 8, "still loading: the server waits, the partner is seen");
    s_mate[7].readyAt -= 2000;
    Check(GateGo() == 0x007587C6 && !e_cmds[0], "both there, but the mission script has not run: the server waits");
    o_sp[0x322C] = 0; Map_Frame();
    Check(f_execs == 1 && !strcmp(f_src, "boot") && Map_BootDone(), "mission script started");
    Check(GateGo() == 0x00757984 && !s_hold, "now it goes on");
    Check(!strcmp(e_cmds, "wf!rules 3;wf!xbegin 1;wf!start;") && o_beginIp == (DWORD)f_ip[7], "the partner learns the rules, the mission, then the start");
    f_execs = 0; Tick(0); Tick(4000); Tick(4000);
    Check(f_points == 4000 && f_order == 1 && !f_execs, "he gets the points and the menu, no tanks: the mission's script gives him his units");

    Jmp(0x00935080, O_Mark); Jmp(0x0075FD60, R_Mark); Jmp(0x00935000, O_Mark); Jmp(0x0093C630, O_Obj);
    Jmp(*(DWORD *)(VT_EXR_PLAYER + 0x38C), R_Mark); Jmp(*(DWORD *)(VT_EXR_PLAYER + 0x384), R_Obj);
    a7[5] = (DWORD)pos;
    for (i = 0; i < 300; i++) {              /* a long survival */
        OwnMark(0x388, 0x500, i); OwnMark(0x38C, 0x500, i);
        t_fn = Vt(0x384); a7[4] = i; ((Fc7)0x00729000)((DWORD)f_host, 0, a7[0], a7[1], a7[2], a7[3], a7[4], a7[5], a7[6]);
    }
    OwnMark(0x388, 0x500, 1000); OwnMark(0x388, 0x501, 1000); OwnMark(0x38C, 0x501, 1000);
    f_markN = 0; Clear(); Story_Replay((DWORD)f_ip[7]); marks = f_markN;
    Check(marks == 1 && f_markA == 0x500 && e_far.n == 1, "one who comes later gets the marks that still hold, not the 300 before");

    printf("restart in the Esc menu\n");
    {
        void (__fastcall *esc)(DWORD, DWORD) = (void (__fastcall *)(DWORD, DWORD))*(DWORD *)(0x00D78F94 + 0x198);
        BYTE k[5]; DWORD z = *(DWORD *)(0x00D78F94 + 0x180);
        memcpy(k, (void *)z, 5); Jmp(z, F_No0);
        l_have = 0; l_go = o_again = 0; esc((DWORD)f_game + 8, 0);
        Check(!f_game[0x13209D] && !o_again && !l_go, "without the lobby: nothing, the game's own would stop the server for good");
        l_have = 1; esc((DWORD)f_game + 8, 0);
        Check(!f_game[0x13209D] && o_again == 1 && l_go == 2, "with it: the partner is told, the lobby starts it again, the game's own restart is not used");
        s_own = 0; o_again = l_go = 0; esc((DWORD)f_game + 8, 0); s_own = 1;
        Check(!f_game[0x13209D] && o_again == 1 && l_go == 2, "campaign for two: the same way");
        { BYTE was = s_session; s_session = 0; o_again = l_go = 0; esc((DWORD)f_game + 8, 0); s_session = was; }
        Check(f_game[0x13209D] == 1 && !o_again && !l_go, "any other game: its own restart"); f_game[0x13209D] = 0;
        memcpy((void *)z, k, 5);
    }
    *(DWORD *)G_GAME = 0; *(DWORD *)(o_app + 0x10E8) = (DWORD)o_idle; Coop_Frame(1); Map_Frame();
    Check(!Coop_Own() && Coop_MateOwner() == -1 && !Map_IsCustom(), "over");
    Coop_LobbySession(&r); HostStart("maps/seattle2/seattle2.ice");
    Check(s_session && !Coop_Own() && Coop_MateOwner() == -1, "a campaign mission after it: nothing of the own one is left");
    *(DWORD *)G_GAME = (DWORD)f_game; Coop_Frame(0); *(DWORD *)G_GAME = 0; Coop_Frame(1);
    *(DWORD *)G_TEAMS = (DWORD)f_teams;
    OwnWorld(0);
}

static void OwnMate(void)
{
    int n;
    printf("survival or an own mission for two, partner\n");
    OwnWorld(1);
    f_host[0x11418] = 1; *(DWORD *)G_PLAYER = (DWORD)f_host; o_cmds[0] = 0; o_ended = 0;
    Mate_Expect("do_studio", 1, 0x10E00313, CR_ANYWHERE | CR_SAME, L"Mia"); Mate_ExpectOwn(1);
    Check(Init(0x00B38805, "maps/do_studio/do_studio.ice") && Mate_Running(), "joined through the lobby, a map without a campaign mission");
    f_full = 6; LoadC((DWORD)f_mode, 0);
    n = Records();
    Check(n == 0 && o_teams[1][0] == 1 && o_teams[1][1] == 3, "his copy of the map: no commanders either, the same sides");
    Check(Import(0x00925925, "client") && !strcmp(o_imports, "clientimports "), "plain client script");
    Coop_Frame(0);
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!xhud 1 2 3", 0); ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!start", 0);
    Check(!strcmp(o_cmds, "xhud 1 2 3;"), "commands of the mission reach mission.c, the others do not");
    Check(!End_Mate(), "still playing");
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!xagain", 0);
    Check(End_Mate() == 2 && Mate_Line() && wcsstr(Mate_Line(), L"startet die Mission neu") && Enter(0x00781CA3) == 0x00781CA8, "restart: he is told, the lost connection is no news");
    *(DWORD *)G_PLAYER = 0; Coop_Frame(1);
    Check(!Mate_Running() && End_Mate() == 2 && o_ended == 1, "back in the menu: the lobby knows that he follows, his display is cleared");
    Check(Import(0x00925925, "client") && !strcmp(o_imports, "client "), "next game: its own client script");
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    Mate_Expect("seattle2", 1, 0x10E00313, CR_ANYWHERE, L"Mia");
    Check(Init(0x00B38805, "maps/seattle2/seattle2.ice") && Mate_Running() && !End_Mate() && Import(0x00925925, "client") && !strcmp(o_imports, "client "), "a campaign mission after it: as always");
    *(DWORD *)G_PLAYER = 0; Coop_Frame(1);
    OwnWorld(0);
}
