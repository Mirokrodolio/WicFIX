/* cosame.c, rule "like the host" */
#define SPR_ 0x5B5B5B5B
static BYTE q_type[6][0x270], q_node[6][0x10], q_reg[0x20], q_uih[0x400], q_hud[0x40], q_ta[0x300], q_ent[4][0x40], q_rh[0x40];
static DWORD q_cost[6][8 * 3], q_black[6][8];
enum { Q_BAN, Q_MED, Q_FEW, Q_NONE, Q_FOE, Q_SQUAD };    /* sorted by hash */
static const DWORD k_hash[6] = { 0x10D202D9, 0x20EC04C1, 0x260304FE, 0x2BDF05B3, 0x3BC20678, 0x4799075D };
static DWORD QT(int i) { return (DWORD)q_type[i]; }

static void QType(int i, int team, int occ, int cost, int kind, int left)
{
    DWORD t = QT(i);
    memset(q_type[i], 0, sizeof(q_type[i]));
    *(DWORD *)(t + 0x4C) = k_hash[i]; *(int *)(t + 0xC0) = team; *(int *)(t + 0xF4) = occ; *(int *)(t + 0x260) = left;
    q_cost[i][0] = 0x10E00313; q_cost[i][1] = 800; q_cost[i][2] = 1;
    *(int *)(t + 0x180) = 1; *(int *)(t + 0x184) = 8; *(DWORD *)(t + 0x188) = 8; *(DWORD *)(t + 0x18C) = (DWORD)q_cost[i];
    *(int *)(t + 0x170) = 0; *(int *)(t + 0x174) = 8; *(DWORD *)(t + 0x178) = 8; *(DWORD *)(t + 0x17C) = (DWORD)q_black[i];
    q_black[i][0] = 0x0AE8026E; *(int *)(t + 0x170) = 1;
    if (cost == -1) { q_black[i][1] = SPR_; *(int *)(t + 0x170) = 2; }
    if (cost >= 0) { q_cost[i][3] = SPR_; q_cost[i][4] = cost; q_cost[i][5] = kind; *(int *)(t + 0x180) = 2; }
}
static void QWorld(int host)
{
    int i;
    QType(Q_BAN, 1, 2, host ? -1 : -2, 0, 0);
    QType(Q_MED, 1, 2, host ? 900 : -2, 1, 0);
    QType(Q_FEW, 1, 2, host ? 0 : -2, 4, host ? 3 : 0);
    QType(Q_NONE, 1, 3, -2, 0, 0);
    QType(Q_FOE, 3, 2, host ? 700 : -2, 1, 0);
    QType(Q_SQUAD, 1, 0, host ? 700 : -2, 1, 0);
    for (i = 0; i < 6; i++) { *(DWORD *)q_node[i] = QT(i); *(DWORD *)(q_node[i] + 4) = k_hash[i]; *(DWORD *)(q_node[i] + 8) = *(DWORD *)(q_node[i] + 12) = 0; }
    *(DWORD *)(q_node[3] + 8) = (DWORD)q_node[1]; *(DWORD *)(q_node[3] + 12) = (DWORD)q_node[4];
    *(DWORD *)(q_node[1] + 8) = (DWORD)q_node[0]; *(DWORD *)(q_node[1] + 12) = (DWORD)q_node[2]; *(DWORD *)(q_node[4] + 12) = (DWORD)q_node[5];
    *(DWORD *)(q_reg + 8) = (DWORD)q_node[3];
    *(DWORD *)0x00E30B3C = (DWORD)q_reg; *(DWORD *)0x00E9FF6C = SPR_;
    *(DWORD *)0x00E30B08 = (DWORD)q_uih; *(int *)(q_uih + 0x2C) = 1;
    memset(q_rh, 0, sizeof(q_rh)); *(DWORD *)q_rh = 0x00D4B0CC; *(DWORD *)(f_host + 0x11070) = (DWORD)q_rh;
}
static int QEntry(int i, int *cost, int *kind)
{
    int k;
    for (k = 0; k < *(int *)(QT(i) + 0x170); k++) if (q_black[i][k] == SPR_) return -1;
    for (k = 0; k < *(int *)(QT(i) + 0x180); k++) if (q_cost[i][k * 3] == SPR_) { *cost = q_cost[i][k * 3 + 1]; *kind = q_cost[i][k * 3 + 2]; return 1; }
    return 0;
}
static void QAid(int i, DWORD hash, int cat) { memset(q_ent[i], 0, 0x40); *(DWORD *)q_ent[i] = hash; *(int *)(q_ent[i] + 0x14) = cat; *(DWORD *)(q_ta + 0x1F8 + i * 4) = hash ? (DWORD)q_ent[i] : 0; }

static int q_ready; static DWORD q_readyH[8], q_readyS;
static void __cdecl ReadyC(DWORD hash, DWORD sup) { if (q_ready < 8) q_readyH[q_ready] = hash; q_ready++; q_readyS = sup; }
static __declspec(naked) void F_Ready(void) { __asm { push dword ptr [esp + 4] } __asm { push eax } __asm { call ReadyC } __asm { add esp, 8 } __asm { mov al, 1 } __asm { ret 4 } }
static float q_honor;
static char __fastcall F_Honor(DWORD self, DWORD e, float v) { q_honor += v; *(float *)(self + 0x14) += v; return 1; }

static DWORD y_ip, y_list;
static __declspec(naked) int Payload_(void)
{
    __asm {
        push ebp
        push ebx
        push esi
        push edi
        mov k_esp, esp
        sub esp, 0x40
        mov eax, y_ip
        mov dword ptr [esp + 0x34], eax
        mov dword ptr [esp + 0x30], 0x30303030
        mov dword ptr [esp + 0x14], 0x14141414
        mov ebp, y_list
        mov ebx, 0x3B
        mov ecx, 0x0070D82A
        jmp ecx
    }
}
static int Order(DWORD ip, int a, int b)
{
    static DWORD ty[4], li[4];
    ty[0] = QT(a); ty[1] = QT(b); li[0] = 2; li[3] = (DWORD)ty;
    y_ip = ip; y_list = (DWORD)li; k_pad = 0;
    Payload_();
    return k_pad - 5 == 0x0070D832 && out_r[1] == 0x14141414 && out_r[2] == 0x30303030 && out_r[4] == (DWORD)li && out_r[3] == 0x3B;
}

static void SameHost(void)
{
    CoopRules r = { 1, 1, 3, 0 };
    printf("like the host: his side\n");
    Pad(0x0070D832);
    Jmp(0x00761540, R_Pause); Jmp(0x00760000, R_Obj); Jmp(0x0075FD60, R_Mark); Jmp(0x0075DAA0, R_Purge); Jmp(0x0092EF70, O_Cine);
    Jmp(0x0075E910, R_Cmd); Jmp(0x00930270, O_Cmd); Jmp(0x0075E890, R_Core); Jmp(0x00935640, O_Core); Jmp(0x00715680, F_Ready); Jmp(0x00763800, F_Honor);
    QWorld(1);
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    memset(q_hud, 0, sizeof(q_hud)); *(DWORD *)q_hud = 0x00D4DCCC; *(int *)(q_hud + 0x34) = 0; *(int *)(q_hud + 0x38) = 2; *(DWORD *)(f_host + 0xFC) = (DWORD)q_hud;
    memset(q_ta, 0, sizeof(q_ta)); *(DWORD *)q_ta = 0x00D4B5F8; *(DWORD *)(f_host + 0x1106C) = (DWORD)q_ta;
    *(float *)(f_host + 0x18) = -1.0f;
    QAid(0, 0x98990A38, 0); QAid(2, 0xA24A091E, 0);
    LobbyStart(&r);
    *(DWORD *)(f_gp[7] + 0x20) = 0x00D83BD0; *(float *)(f_ip[7] + 0x14) = 0;
    *(DWORD *)(REC(7) + PI_ROLE) = SPR_;
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7];
    f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    GateGo(); s_mate[7].readyAt -= 2000; GateGo();
    Check(!strcmp(e_cmds, "wf!rules 3;wf!start;"), "the rule goes to the partner");
    Clear(); f_coreN = q_ready = 0; f_evalRes = 3;
    Tick(4000);
    Check(!strcmp(e_cmds, "wf!units 0 3;wf!unit 10D202D9,-1,0,0;20EC04C1,900,1,0;260304FE,0,4,3;;wf!aids 2;wf!aid 98990A38,0;A24A091E,0;;"),
          "the mission's units of the own side with price, kind and number left, and the aids");
    Check(q_ready == 2 && q_readyH[0] == 0x98990A38 && q_readyH[1] == 0xA24A091E && q_readyS == (DWORD)f_gp[7] + 0x20, "his aids are ready");
    Check(f_coreN == 0, "nothing switched by the mission: display untouched");
    Check(strstr(f_src, "1313, ['US_M60A3'], 0)\n") != NULL, "he starts with tanks");
    Clear(); Tick(300); Tick(300); Check(!e_cmds[0] && q_ready == 2, "no change: nothing sent");
    Check(Order((DWORD)f_ip[7], Q_FEW, Q_MED) && *(int *)(QT(Q_FEW) + 0x260) == 2 && q_rh[0x34] == 1, "he orders one of the few: the common stock goes down, the host's menu shows it");
    Check(Order((DWORD)f_host, Q_FEW, Q_FEW) && *(int *)(QT(Q_FEW) + 0x260) == 2, "the host's own order: counted by his menu as always");
    Clear(); Tick(300); Check(strstr(e_cmds, "260304FE,0,4,2;") != NULL && !strstr(e_cmds, "aids"), "the new number goes to the partner");
    Order((DWORD)f_ip[7], Q_FEW, Q_FEW); Order((DWORD)f_ip[7], Q_FEW, Q_FEW); Check(*(int *)(QT(Q_FEW) + 0x260) == 0, "never below 0");
    *(int *)(QT(Q_FEW) + 0x260) = 2; f_noLim = 1; f_allOn = 1;
    Clear(); Tick(300); Check(!strncmp(e_cmds, "wf!units 1 3;", 13) && strstr(e_cmds, "260304FE,0,1,0;"), "cheats of the host, all types and no limits: for him too");
    Order((DWORD)f_ip[7], Q_FEW, Q_FEW); Check(*(int *)(QT(Q_FEW) + 0x260) == 2, "no limits: nothing counted"); f_noLim = f_allOn = 0;
    QAid(0, 0, 0); QAid(1, 0xB2940B56, 2); QAid(3, 0x849809AE, 0); q_ready = 0;
    Clear(); Tick(300); Check(strstr(e_cmds, "wf!aids 2;wf!aid B2940B56,2;A24A091E,0;;") && q_ready == 1 && q_readyH[0] == 0xB2940B56, "the mission changes the aids: only the new one is made ready, the script's nuke stays with the host");
    CoreAll(2, 2); f_coreN = 0; *(int *)(q_hud + 0x38) = 0; Tick(300);
    Check(f_coreN == 1 && f_core[0][0] == 2 && f_core[0][1] == 0, "the host sees the aid menu the mission hides (cheat): he too");
    f_coreN = 0; Tick(300); Check(!f_coreN, "only once");
    CoreAll(1, 2); f_coreN = 0; f_host[0x12A25] = 1; Tick(300); f_host[0x12A25] = 0; Check(!f_coreN, "not in a cutscene");
    *(int *)(q_hud + 0x34) = 2; Tick(300); Check(!f_coreN, "hidden for both: stays hidden");
    f_free = 1; *(int *)(f_ip[7] + IP_AP) = 100; f_points = 0; Tick(300); Check(f_points == 3900, "free reinforcements of the host, no hooks: his points are filled up"); f_free = 0; Tick(300);
    f_freeHook = f_free = 1; *(int *)(f_ip[7] + IP_AP) = 100; f_points = 0; Clear(); Tick(300); Tick(300);
    Check(!f_points && f_freeSlot[7] == 1 && !strcmp(e_cmds, "wf!free 1;") && strstr(g_logAll, "slot 7 cost nothing now"), "with the hooks: his orders cost nothing, his points stay, he is told once");
    f_free = 0; Clear(); Tick(300); Check(!f_freeSlot[7] && !strcmp(e_cmds, "wf!free 0;"), "off again"); f_freeHook = 0; Clear();
    f_aidPts = 999; Tick(300); Check(q_honor == 999.0f, "tactical aid points of the host's cheat"); f_aidPts = -1;
    *(float *)(f_host + 0x18) = 12.0f; Tick(300); Check(*(float *)(f_ip[7] + 0x14) == 12.0f, "the mission's limit of aid points holds for him"); *(float *)(f_host + 0x18) = -1.0f;
    *(DWORD *)(f_host + 0x1106C) = 0x10; Clear(); Tick(300); Check(!e_cmds[0] && !strstr(g_logAll, "gets the host's menus"), "no menu: nothing, no exception");
    *(DWORD *)(f_host + 0x1106C) = (DWORD)q_ta;
    f_gp[7][GP_LEAVING] = 1; Tick(300); f_gp[7][GP_LEAVING] = 0; q_ready = 0; Clear(); Tick(300); Tick(4000);
    Check(strstr(e_cmds, "wf!rules 3;wf!start;") && strstr(e_cmds, "wf!units 0 3;") && strstr(e_cmds, "wf!aids 2;") && q_ready == 2, "he comes back: both lists again");
    f_mcOn = 1; memset(f_mc, 0, sizeof(f_mc)); f_mc[MC_GOD] = 1; f_mc[MC_DAMAGE] = 4; f_mc[MC_TAKEN] = 9; f_mc[MC_SPEED] = 2; f_mc[MC_AIDNOW] = 1; f_mc[MC_HEAL] = 200;
    g_logAll[0] = 0; Tick(300);
    Check(g_mateP == (DWORD)f_ip[7] && !strcmp(f_told, "core 100 damage 0 4 0 ta 1 boost 0 0 0 2"), "his cheats reach the modules, a value that does not exist is off");
    Check(strstr(g_logAll, "cheats of the partner: c2 1, c9 2, c11 1, c13 4") && !f_healed, "said in the log; presses of 'heal' from before do not count");
    g_logAll[0] = 0; f_mc[MC_HEAL] = 201; Tick(300); Tick(300); Check(f_healed == 1 && !strstr(g_logAll, "cheats of the partner: c2 1, c9 2, c11 1, c13 4, "), "heal: once per press");
    f_mc[MC_VET] = 1; Tick(300); Check(f_vets == 1, "veterancy");
    *(int *)(f_ip[7] + IP_AP) = 0; f_points = 0; q_honor = 0; *(float *)(f_ip[7] + 0x14) = 0; f_mc[MC_FREE] = f_mc[MC_POINTS] = 1; Tick(300);
    Check(f_points == 4000 && *(float *)(f_ip[7] + 0x14) == 777.0f, "free reinforcements and tactical aid points");
    {
        static DWORD e[2][4], l[2];
        DWORD sup = (DWORD)f_gp[7] + 0x20;
        l[0] = (DWORD)e[0]; l[1] = (DWORD)e[1]; ((float *)e[0])[2] = 500.0f; ((float *)e[1])[2] = 50.0f; *(float *)0x00E17CE4 = 100.0f;
        *(DWORD *)(sup + 0x20) = (DWORD)f_gp[7]; *(int *)(sup + 0x58) = 2; *(DWORD *)(sup + 0x64) = (DWORD)l;
        Tick(300); Check(((float *)e[0])[2] == 500.0f, "cooldown as always");
        f_mc[MC_NOCD] = 1; Tick(300); Check(((float *)e[0])[2] == 100.0f && ((float *)e[1])[2] == 50.0f && strstr(f_told, "core 101"), "no cooldown: his tactical aid is ready");
    }
    f_boostOff = 0; f_mcOn = 0; Tick(300); Check(!f_freeSlot[7], "free reinforcements off"); Check(!g_mateP && f_boostOff == 1 && !strncmp(f_told, "core 000 damage 0 0 0 ta 0", 26) && !CoCheat_On(MC_FREE), "the host takes them back: everything off");
    f_boostOff = 0; Tick(300); Check(!f_boostOff, "only once");
    f_mcOn = 1; Tick(300); f_gp[7][GP_LEAVING] = 1; Tick(300); Check(!g_mateP && f_boostOff == 1 && f_freeSlot[7] == -1, "he leaves: off"); f_gp[7][GP_LEAVING] = 0;
    Tick(300); Tick(4000); Tick(300); Check(g_mateP == (DWORD)f_ip[7], "he comes back: on again");
    r.own = 1; LobbyStart(&r);
    Check(!g_mateP, "a new mission begins without them");
    f_mcOn = 0; memset(f_mc, 0, sizeof(f_mc));
    *(DWORD *)(f_game + GAME_CONN0 + 7 * 4) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1;
    *(DWORD *)(REC(7) + PI_ROLE) = 0x0AE8026E;
    GateGo(); s_mate[7].readyAt -= 2000; GateGo(); f_free = 1; f_points = 0; Tick(4000); Tick(300); f_free = 0;
    Check(!strcmp(e_cmds, "wf!rules 1;wf!start;"), "own branch: no lists");
    Check(strstr(f_src, "['US_AH1_Super_Cobra','US_OH_6A_Cayuse'], 0)\n") != NULL, "... and helicopters for air");
    *(int *)(QT(Q_FEW) + 0x260) = 2; Order((DWORD)f_ip[7], Q_FEW, Q_FEW); Check(*(int *)(QT(Q_FEW) + 0x260) == 2, "... and the mission's stock stays the host's");
    f_mcOn = 1; f_mc[MC_POINTS] = 1; *(float *)(f_ip[7] + 0x14) = 0; Tick(300); Check(*(float *)(f_ip[7] + 0x14) == 777.0f, "cheats with an own branch, too");
    f_boostOff = 0; *(DWORD *)G_GAME = 0; Coop_Frame(1); Check(!g_mateP && f_boostOff == 1, "mission over: off"); f_mcOn = 0;
}

static int q_lists, q_listMp, q_listSp, q_list;
static void __stdcall F_List(DWORD rh, int list) { q_lists++; q_list = rh == (DWORD)q_rh ? list : -1; q_listMp = f_host[0x11418]; q_listSp = f_clientIg[4]; }
static int ListVia(DWORD va, DWORD back)
{
    q_lists = 0; in_a[0] = (DWORD)q_rh; in_a[1] = 5;
    return Enter(va) == back && out_d == 8 && q_lists == 1 && q_list == 5;
}
static void SameMate(void)
{
    static BYTE ui[0x400];
    int c, k, ok;
#define TO(t) ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)(t), 0)
    printf("like the host: this copy is the partner\n");
    QWorld(0);
    *(DWORD *)G_PLAYER = (DWORD)f_host; *(DWORD *)G_GAMEHANDLER = (DWORD)f_clientIg; f_host[0x11418] = 1; f_clientIg[4] = 0;
    Jmp(0x008D6AA0, F_List); Pad(0x008D8241); Pad(0x008D76DB); Pad(0x008D85FC); Pad(0x008D8254); Pad(0x008D8442); Pad(0x008D6496);
    ok = ListVia(0x008D823C, 0x008D8241) && q_listMp == 1 && q_listSp == 0;
    in_[1] = (DWORD)f_host; ok &= Enter(0x008D8247) == 0x008D8254; f_host[0x11418] = 0; ok &= Enter(0x008D8247) == 0x008D8442; f_host[0x11418] = 1;
    in_[1] = (DWORD)q_rh; ok &= Enter(0x008D6490) == 0x008D6496 && out_d == -0x24;
    Check(ok, "normal multiplayer game: order menu as before");
    TO("wf!units 0 1"); TO("wf!unit 20EC04C1,900,1,0;"); Check(QEntry(Q_MED, &c, &k) == 0, "... and nobody changes his prices");
    *(DWORD *)0x00E30B08 = (DWORD)ui; *(int *)(ui + 0x2C) = 1;
    Mate_Expect("seattle2", 1, 0x0AE8026E, CR_ANYWHERE | CR_SAME, L"Mia");
    Init(0x00B38805, "maps/seattle2/seattle2.ice");
    Coop_Frame(0);
    u_role = 0; Screen((DWORD)ui, 8); Check(u_role == SPR_, "he joins with the role of the campaign's player, whatever his branch");
    *(DWORD *)0x00E30B08 = (DWORD)q_uih;
    f_uSet = f_uTick = 0; Coop_Frame(0); Check(!f_uTick, "no list yet: menu left alone");
    TO("wf!units 0 4"); TO("wf!unit 10D202D9,-1,0,0;20EC04C1,900,1,0;"); Check(!f_uSet, "half a list: waits");
    TO("wf!unit 260304FE,0,4,3;12345678,5,1,0;");
    ok = QEntry(Q_BAN, &c, &k) == -1 && QEntry(Q_MED, &c, &k) == 1 && c == 900 && k == 1 && QEntry(Q_FEW, &c, &k) == 1 && c == 0 && k == 4 && *(int *)(QT(Q_FEW) + 0x260) == 3;
    Check(ok && QEntry(Q_NONE, &c, &k) == 0 && q_cost[Q_MED][0] == 0x10E00313 && q_cost[Q_MED][1] == 800, "the game's own code writes prices, kinds, numbers; the rest stays");
    Check(f_uSet == 1 && f_uAll == 0 && f_uAnew == 3 && f_uMp == 0 && f_host[0x11418] == 1 && f_clientIg[4] == 0, "menu anew by the campaign's rules, then multiplayer again");
    Check(strstr(g_logAll, "orders like the host: 4 unit types, 1 unknown") != NULL, "a type he does not have: said");
    q_rh[0x34] = 0; TO("wf!units 0 1"); TO("wf!unit 260304FE,0,4,2;");
    Check(f_uSet == 2 && f_uAnew == 0 && *(int *)(QT(Q_FEW) + 0x260) == 2 && q_rh[0x34] == 1, "only the number changed: his cart stays");
    TO("wf!units 1 2"); TO("wf!unit 10D202D9,650,1,0;20EC04C1,-1,0,0;");
    Check(f_uAll == 1 && QEntry(Q_BAN, &c, &k) == 1 && c == 650 && k == 1 && QEntry(Q_MED, &c, &k) == -1, "allowed and ruled out later on");
    TO("wf!aids 2"); TO("wf!aid 98990A38,0;A24A091E,2;"); Check(f_aN == 2 && f_aH[0] == 0x98990A38 && f_aH[1] == 0xA24A091E && f_aC[1] == 2, "tactical aids");
    f_aN = -1; TO("wf!aids 0"); Check(f_aN == 0, "none at all");
    TO("wf!unit"); TO("wf!unit 1,2"); TO("wf!aid ;;"); Check(f_uSet == 3, "broken texts: ignored");
    f_uTick = 0; f_uMp = 9; Coop_Frame(0); Check(f_uTick == 1 && f_uMp == 0 && f_host[0x11418] == 1, "every frame: tabs of 'all unit types', by the campaign's rules");
    ok = ListVia(0x008D823C, 0x008D8241) && !q_listMp && q_listSp;
    in_[0] = 5; in_[6] = (DWORD)q_rh; ok &= ListVia(0x008D76D6, 0x008D76DB) && !q_listMp && q_listSp;
    ok &= ListVia(0x008D85F7, 0x008D85FC) && !q_listMp && q_listSp && f_host[0x11418] == 1 && f_clientIg[4] == 0;
    Check(ok, "button list at opening, anew and at a tab: by the campaign's rules");
    in_[1] = (DWORD)f_host; ok = Enter(0x008D8247) == 0x008D8442;
    in_[1] = (DWORD)q_rh; in_a[0] = 0x008D8241; in_a[1] = 1; ok &= Enter(0x008D6490) == 0x008D8241 && out_d == 8;
    Check(ok, "no branch tabs, no keys for them");
    f_uEnd = f_aEnd = 0; *(DWORD *)G_PLAYER = 0; Coop_Frame(1);
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    Check(!Mate_Running() && f_uEnd == 1 && f_aEnd == 1 && ListVia(0x008D823C, 0x008D8241) && q_listMp == 1, "mission over: normal again");
}
