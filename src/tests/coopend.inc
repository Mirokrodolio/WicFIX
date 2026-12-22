#define G_TIME 0x00E17CFC
static DWORD c_unitVt[0x40], c_unit[0x100], c_guns[0x100];
static BYTE c_owner[0x40];
static DWORD c_sup[0x40], c_stack[0x40];

static DWORD OwnerOf(DWORD at, DWORD pad, int slot)
{
    Pad(pad);
    memset(c_unitVt, 0, sizeof(c_unitVt));
    c_unitVt[0x54 / 4] = 0x00718DE0;
    c_unit[0] = (DWORD)c_unitVt;
    c_unit[0xC8 / 4] = (DWORD)c_owner;
    c_owner[0xC] = (BYTE)slot;
    in_[5] = (DWORD)c_unit;
    return Enter(at) == pad ? out_r[0] : 0xBAD;
}
static int Fine(DWORD at, DWORD yes, DWORD no, int slot)
{
    DWORD r;
    c_owner[0xC] = (BYTE)slot;
    in_[1] = 0x1234; in_[5] = (DWORD)c_unit;
    r = Enter(at);
    return r == yes ? 1 : r == no ? 0 : -1;
}
static int Shoots(int slot, int ignored)
{
    DWORD r;
    c_owner[0xC] = (BYTE)slot;
    c_guns[0xD8 / 4] = ignored;
    in_[0] = (DWORD)c_owner; in_[4] = (DWORD)c_guns;
    r = Enter(0x0070395C);
    return r == 0x00703970 ? 1 : r == 0x00703A7A ? 0 : -1;
}
static int AidOf(int slot)
{
    c_owner[0xC] = (BYTE)slot;
    c_sup[0x20 / 4] = (DWORD)c_stack; c_stack[0x1C / 4] = (DWORD)c_owner;
    in_[4] = (DWORD)c_sup;
    return Enter(0x00716CA2) == 0x00716CB9 ? (int)out_r[2] : -1;
}
static int c_filled[8], c_fills, c_natives;
static DWORD c_ret = 0x5151;
static void __stdcall F_Resupply(DWORD game, DWORD ip, int squad, int one) { if (ip == (DWORD)f_ip[7] && one == 1 && c_fills < 8) c_filled[c_fills] = squad; c_fills++; }
static DWORD __cdecl F_Native(DWORD self, DWORD args) { c_natives++; return c_ret; }

static void CountFlow(void)
{
    static DWORD units[0x74 / 4 + 512], u[4][0x80];
    typedef DWORD (__cdecl *Nat_t)(DWORD, DWORD);
    int i;
    DWORD g = *(DWORD *)G_GAME, un = *(DWORD *)0x00E30D74;
    printf("the partner counts as the player for the mission script\n");
    Pad(0x00732EEF); Pad(0x00732ED7); Pad(0x0072E5E5); Pad(0x0072E5CD); Pad(0x007318AF); Pad(0x00731897); Pad(0x00703970); Pad(0x00703A7A); Pad(0x00716CB9);
    Count_Off();
    Check(OwnerOf(0x0072F766, 0x0072F777, 0) == 1 && OwnerOf(0x0072F766, 0x0072F777, 7) == 8 && OwnerOf(0x0072F766, 0x0072F777, 3) == 4, "no partner: owners as always");
    Count_Mate(7);
    Check(OwnerOf(0x0072F766, 0x0072F777, 7) == 1 && OwnerOf(0x0072F766, 0x0072F777, 0) == 1 && OwnerOf(0x0072F766, 0x0072F777, 3) == 4, "GetUnitMember: his unit is one of player 1, the others stay");
    Check(OwnerOf(0x0072FB81, 0x0072FB92, 7) == 1 && OwnerOf(0x0072FB81, 0x0072FB92, 0) == 1 && OwnerOf(0x0072FB81, 0x0072FB92, 5) == 6, "GetUnitData: the same");
    Check(Fine(0x00732EC8, 0x00732EEF, 0x00732ED7, 7) == 1 && Fine(0x00732EC8, 0x00732EEF, 0x00732ED7, 0) == 1 && Fine(0x00732EC8, 0x00732EEF, 0x00732ED7, 3) == 0 && Fine(0x00732EC8, 0x00732EEF, 0x00732ED7, 255) == 0, "health of his units can be set, not that of others");
    Check(Fine(0x0072E5BE, 0x0072E5E5, 0x0072E5CD, 7) == 1 && Fine(0x0072E5BE, 0x0072E5E5, 0x0072E5CD, 0) == 1 && Fine(0x0072E5BE, 0x0072E5E5, 0x0072E5CD, 3) == 0, "his units can be moved");
    Check(Fine(0x00731888, 0x007318AF, 0x00731897, 7) == 1 && Fine(0x00731888, 0x007318AF, 0x00731897, 0) == 1 && Fine(0x00731888, 0x007318AF, 0x00731897, 3) == 0, "... and promoted");
    Check(Shoots(7, 0) == 0 && Shoots(0, 0) == 0 && Shoots(3, 0) == 1 && Shoots(7, -1) == 1 && Shoots(7, 3) == 1, "who leaves the player alone leaves him alone too");
    Check(AidOf(7) == 1 && AidOf(0) == 1 && AidOf(3) == 4, "his tactical aid is that of the player");
    Count_Pause(1); i = OwnerOf(0x0072F766, 0x0072F777, 7) == 8; Count_Pause(0);
    Check(i && OwnerOf(0x0072F766, 0x0072F777, 7) == 1, "our own script sees the real owner");
    Count_Pause(1); Count_Pause(1); Count_Pause(0); i = OwnerOf(0x0072F766, 0x0072F777, 7) == 8; Count_Pause(0); i = i && OwnerOf(0x0072F766, 0x0072F777, 7) == 1; Count_Pause(0);
    Check(i && OwnerOf(0x0072F766, 0x0072F777, 7) == 1, "... also when one asks inside the other");
    {
        static DWORD on[4] = { 5, 0x00DC19A0, 1 }, off[4] = { 5, 0x00DC19A0, 0 }, magic[4] = { 5, 0x00DC19A0, 7701 }, tup[8] = { 1, 0, 2 };
        static const char *const k_map[] = { "usfarmland5", "newyork1", "seattle3" };
        int before = c_natives, refs = *(int *)0x00DC1CAC;
        tup[3] = (DWORD)magic; tup[4] = (DWORD)on;
        i = ((Nat_t)*(DWORD *)0x00DFD2A4)(0, (DWORD)tup) == 0x00DC1CAC && OwnerOf(0x0072F766, 0x0072F777, 7) == 8;
        tup[4] = (DWORD)off;
        i = i && ((Nat_t)*(DWORD *)0x00DFD2A4)(0, (DWORD)tup) == 0x00DC1CAC && OwnerOf(0x0072F766, 0x0072F777, 7) == 1;
        Check(i && c_natives == before && *(int *)0x00DC1CAC == refs + 2, "mission script switches it with SetSpawnerDirection(7701, ..)");
        Check(!Count_Script("ustown4") && Count_Script("usfarmland5"), "extra script only where needed");
        for (i = 0; i < 3; i++) {
            char f[60];
            FILE *h;
            sprintf(f, "coop\\fix_%s.py", k_map[i]);
            h = fopen(f, "wb");
            if (!h) {
                sprintf(f, "out\\coop\\fix_%s.py", k_map[i]);
                h = fopen(f, "wb");
            }
            if (h) { fputs(Count_Script(k_map[i]), h); fclose(h); }
        }
    }
    Jmp(0x00755F80, F_Resupply); Jmp(0x00734170, F_Native); Jmp(0x00728CF0, F_Native);
    *(DWORD *)G_GAME = (DWORD)f_game; *(DWORD *)0x00E30D74 = (DWORD)units;
    *(DWORD *)(f_game + GAME_CONN0) = (DWORD)f_gp[0]; *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LEAVING] = 0;
    for (i = 0; i < 4; i++) { u[i][0xC8 / 4] = (DWORD)f_ip[i == 3 ? 0 : 7]; u[i][0x110 / 4] = i == 1 ? 40 : 40 + i; units[0x74 / 4 + i * 3] = (DWORD)u[i]; }
    u[1][0x110 / 4] = 40;
    ((Nat_t)*(DWORD *)0x00DFCE74)(1, 2);
    Check(c_natives == 1 && c_fills == 2 && c_filled[0] == 40 && c_filled[1] == 42, "squads filled up: each of his once, none of the host");
    *(float *)(f_gp[0] + 0x1BC) = 1.5f; *(float *)(f_gp[0] + 0x1C4) = -2.0f; f_gp[0][0x1DC] = 1; f_gp[7][0x1DC] = 0;
    ((Nat_t)*(DWORD *)0x00DFD2A4)(1, 2);
    Check(c_natives == 2 && f_gp[7][0x1DC] == 1 && *(float *)(f_gp[7] + 0x1BC) == 1.5f && *(float *)(f_gp[7] + 0x1C4) == -2.0f, "his transport planes come from the same side");
    c_ret = 0; f_gp[7][0x1DC] = 0; ((Nat_t)*(DWORD *)0x00DFD2A4)(1, 2); c_ret = 0x5151;
    Check(!f_gp[7][0x1DC], "... not when the script function failed");
    Count_Ready(7); Check(f_gp[7][0x1DC] == 1, "... and he gets it when he comes later");
    f_gp[7][0x1DC] = 0; f_gp[0][0x1DC] = 0;
    Count_Off();
    Check(OwnerOf(0x0072F766, 0x0072F777, 7) == 8 && AidOf(7) == 8, "mission over: owners as always");
    *(DWORD *)G_GAME = g; *(DWORD *)0x00E30D74 = un;
}

static int e_sent, e_order, e_ownAt;
static char __fastcall F_Send(DWORD c, DWORD e) { e_sent++; e_order = e_own.n; *(DWORD *)(c + 0x68) = 9; ((BYTE *)c)[0x70] = 9; ((BYTE *)c)[0x8C]++; return 1; }
static void FilmFlow(void)
{
    static DWORD client[0x40];
    CoopRules r = { 1, 1, 2, 1 };
    printf("films start for both at once\n");
    Jmp(0x0076C980, F_Send); Jmp(0x0075E910, R_Cmd); Jmp(0x00930270, O_Cmd); Jmp(0x00761540, R_Pause);
    LobbyStart(&r);
    *(DWORD *)(f_game + GAME_CONN0 + 28) = (DWORD)f_gp[7]; f_gp[7][GP_LOADED] = f_gp[7][GP_ROLE] = 1; f_gp[7][GP_LEAVING] = 0;
    GateGo(); s_mate[7].readyAt -= 2000; GateGo();
    Check(OwnerOf(0x0072F766, 0x0072F777, 7) == 1, "the partner of the session counts for the script");
    *(DWORD *)(f_ip[7] + 0x30) = (DWORD)client; client[0x48 / 4] = (DWORD)f_ip[7]; client[2] = (DWORD)w_packet; w_used = 0; client[0x68 / 4] = 5; ((BYTE *)client)[0x70] = 1; ((BYTE *)client)[0x8C] = 3;
    t_fn = Vt(0x290); Clear(); e_sent = 0;
    ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"FadeIn", 1); Check(!e_sent, "other commands wait for the end of the frame");
    Clear(); ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"LoadMMovie", 1);
    Check(e_sent == 1 && e_order == 0 && e_own.n == 1 && !strcmp(e_cmds, "LoadMMovie;"), "film: with the partner before the host reads it");
    Check(client[0x68 / 4] == 5 && ((BYTE *)client)[0x70] == 1 && ((BYTE *)client)[0x8C] == 3 && strstr(g_logAll, "film read in"), "the beat of the unit updates stays");
    client[2] = 0; ((Fc2)0x00729000)((DWORD)f_host, 0, (DWORD)"LoadMMovie", 1); Check(e_sent == 1, "nothing waiting: nothing sent");
    *(DWORD *)(f_ip[7] + 0x30) = 0;
    {
        static BYTE t[0x40], fin[0x500], orders[0x800], ui[0x100];
        DWORD keep = *(DWORD *)G_TIME, k2 = *(DWORD *)0x00E30B08;
        *(DWORD *)0x00E30B08 = (DWORD)ui; *(DWORD *)(f_host + 0x11034) = (DWORD)fin; *(DWORD *)(f_host + 0x11038) = (DWORD)orders;
        ui[0x22] = 1; Clear(); t_fn = Vt(0x428); ((Fc0)0x00729000)((DWORD)f_host, 0);
        Check(!ui[0x22] && !strcmp(e_cmds, "wf!set zone 0;"), "new drop zone: the partner is asked again, too");
        Clear(); t_fn = Vt(0x424); ((Fc1)0x00729000)((DWORD)f_host, 0, 0xABCDEF01); t_fn = Vt(0x41C); ((Fc1)0x00729000)((DWORD)f_host, 0, 0xABCDEF00);
        Check(fin[0x475] == 1 && !strcmp(e_cmds, "wf!set black 1;wf!set disband 0;"), "black last screen, disbanding forbidden: for both");
        Clear(); Story_Replay((DWORD)f_ip[7]); Check(strstr(e_cmds, "wf!set disband 0;wf!set black 1;") && !strstr(e_cmds, "hold"), "and for one who comes later");
        *(DWORD *)G_TIME = (DWORD)t; *(float *)(t + 0x20) = 1.0f; Clear(); Story_Speed(); Check(!e_cmds[0], "normal speed: nothing to say");
        *(float *)(t + 0x20) = 0.6f; Story_Speed(); Story_Speed(); Check(!strcmp(e_cmds, "wf!speed 1058642330;"), "slow motion: said once");
        *(float *)(t + 0x20) = 0.0f; Story_Speed(); *(float *)(t + 0x20) = 1.0f; Clear(); Story_Speed(); Check(!strcmp(e_cmds, "wf!speed 1065353216;"), "and when it is over");
        *(DWORD *)G_TIME = keep; *(DWORD *)0x00E30B08 = k2;
    }
}

/* drop zones */
static char z_log[600];
static void ZoneNote(DWORD t, char k, const char *path, DWORD side) { char b[80]; sprintf(b, "%c %s %lu%s;", k, path, side, t == (DWORD)f_ip[7] ? "" : " ?"); strcat(z_log, b); }
static char __fastcall R_ZLoad(DWORD t, DWORD e, const char *path) { ZoneNote(t, 'L', path, 0); return 1; }
static char __fastcall R_ZAdd(DWORD t, DWORD e, const char *path, DWORD side) { ZoneNote(t, '+', path, side); return 1; }
static char __fastcall R_ZDel(DWORD t, DWORD e, const char *path, DWORD side) { ZoneNote(t, '-', path, side); return 1; }
static DWORD z_mgr[0x20], z_zone[3][0x10], z_list[2][2], z_teams[2] = { 1, 2 };
static void ZoneHost(void)
{
    DWORD m = *(DWORD *)0x00E1F54C, t = *(DWORD *)0x00E30D80;
    printf("drop zones for a later partner\n");
    Jmp(0x0075DBB0, R_ZLoad); Jmp(0x00760F90, R_ZAdd); Jmp(0x00760F30, R_ZDel);
    *(DWORD *)0x00E30D80 = (DWORD)z_teams;
    *(DWORD *)0x00E1F54C = 0; z_log[0] = 0; Story_Replay((DWORD)f_ip[7]); Check(!z_log[0], "none so far: nothing sent");
    *(DWORD *)0x00E1F54C = (DWORD)z_mgr;
    z_zone[0][8] = (DWORD)"river.tga"; z_zone[1][8] = (DWORD)"bridge.tga"; z_zone[2][8] = (DWORD)"enemy.tga";
    z_list[0][0] = (DWORD)z_zone[0]; z_list[0][1] = (DWORD)z_zone[1]; z_list[1][0] = (DWORD)z_zone[2];
    z_mgr[0x24 / 4] = 2; z_mgr[0x30 / 4] = (DWORD)z_list[0]; z_mgr[0x34 / 4] = 1; z_mgr[0x40 / 4] = (DWORD)z_list[1];
    z_log[0] = 0; Story_Replay((DWORD)f_ip[7]);
    Check(!strcmp(z_log, "L river.tga 0;- river.tga 1;+ river.tga 1;L bridge.tga 0;- bridge.tga 1;+ bridge.tga 1;L enemy.tga 0;- enemy.tga 2;+ enemy.tga 2;"), "each zone of each side: read, never twice in the list");
    *(DWORD *)0x00E1F54C = m; *(DWORD *)0x00E30D80 = t;
}
static int StartZone(int which)
{
    static DWORD map[0x3000 / 4];
    DWORD r;
    map[0x29DC / 4] = 0x4711;
    in_[1] = 0x77; in_[3] = 0; in_[6] = (DWORD)z_mgr;
    if (!which) {
        ((BYTE *)z_mgr)[0x54] = 0; in_[5] = (DWORD)map + 0x29DC;
        r = Enter(0x0089B520);
        return !((BYTE *)z_mgr)[0x54] || out_r[6] != (DWORD)z_mgr ? -1 : r == 0x0089B52A && out_r[1] == 0x4711 ? 1 : r == 0x0089B555 ? 0 : -1;
    }
    in_[5] = (DWORD)map;
    r = Enter(0x0089B61B);
    return out_r[5] != (DWORD)map + 0x29DC ? -1 : r == 0x0089B62B && out_r[1] == 0x4711 ? 1 : r == 0x0089B656 ? 0 : -1;
}
static void ZoneMate(void)
{
    printf("drop zones of the partner\n");
    Pad(0x0089B52A); Pad(0x0089B555); Pad(0x0089B62B); Pad(0x0089B656);
    Check(StartZone(0) == 0 && StartZone(1) == 0, "no starting areas of the multiplayer map, only those of the mission");
}

/* films */
static double m_t = 1000.0, m_vPos, m_vAt;
static DWORD m_world[0xC0], m_film[0x40], m_voice[0x20], m_snd[2], m_sndVt[0x10], m_time[0x10], m_run = 1;
static int m_sets;
double Test_Clock(void) { return m_t; }
static float __fastcall M_Pos(DWORD t, DWORD e, DWORD v) { return v == (DWORD)m_voice ? (float)(m_vPos + m_t - m_vAt) : -5.0f; }
static void __fastcall M_Set(DWORD t, DWORD e, DWORD v, float to) { m_vPos = to; m_vAt = m_t; m_sets++; }
#define NOWF (*(float *)0x00E17CE4)
#define STARTF (*(float *)0x00E1ED9C)
#define HEARDD (*(double *)0x00E1EDB8)
static DWORD m_old[5];
static void FilmOn(void)
{
    m_old[0] = *(DWORD *)0x00E14724; m_old[1] = *(DWORD *)0x00E1E204; m_old[2] = *(DWORD *)G_TIME;
    *(DWORD *)0x00E14724 = (DWORD)m_world; m_world[0x2F4 / 4] = (DWORD)m_film;
    m_film[0x30 / 4] = (DWORD)&m_run; m_film[0x48 / 4] = 5; m_film[0x5C / 4] = 3; m_film[1] = (DWORD)m_voice; m_voice[0x24 / 4] = 0;
    *(DWORD *)0x00E1E204 = (DWORD)m_snd; m_snd[0] = (DWORD)m_sndVt; m_sndVt[0x30 / 4] = (DWORD)M_Pos; m_sndVt[0x34 / 4] = (DWORD)M_Set;
    *(DWORD *)G_TIME = (DWORD)m_time; *(float *)&m_time[8] = 1.0f; m_time[7] = 0;
}
static void FilmOff(void) { *(DWORD *)0x00E14724 = m_old[0]; *(DWORD *)0x00E1E204 = m_old[1]; *(DWORD *)G_TIME = m_old[2]; }
static void FilmHost(void)
{
    int page; long pic, snd;
    printf("where the film of the host is\n");
    Clear(); Film_Tick(); Check(!e_cmds[0], "no film: nothing");
    FilmOn(); STARTF = 500.0f; NOWF = 512.5f; m_vPos = 12.25; m_vAt = m_t;
    Film_Tick(); Wait(50); Film_Tick();
    Check(sscanf(e_cmds, "wf!film %d %ld %ld;", &page, &pic, &snd) == 3 && page == 3 && pic == 125000 && snd == 122500 && !strchr(strchr(e_cmds, ';') + 1, ';'), "page, picture and sound, not with every tick");
    Wait(120); Clear(); Film_Tick(); Check(e_cmds[0], "... and again after a tenth of a second");
    Wait(1500); Film_Tick(); Wait(120); Clear(); Film_Tick(); Check(!e_cmds[0], "after a second and a half less often");
    m_film[1] = 0; Wait(400); Clear(); Film_Tick(); Check(strstr(e_cmds, " 125000 -1;") != NULL, "a page without voice");
    m_film[0x48 / 4] = 1; Wait(400); Clear(); Film_Tick(); Check(!e_cmds[0], "not before the page runs");
    FilmOff();
}
/* Host and partner in true time */
static int m_back;
static double FilmRun(double picOff, double sndOff, int msgs, double fps, double *snd)
{
    typedef double (__cdecl *Fr_t)(double);
    double host = m_t, end = m_t + 6.0, send = m_t + 0.05, next = m_t, worst = 0.0, due[4], dt, e, r;
    char q[4][64];
    int n = 0, i, k = 0;
    STARTF = 700.0f; NOWF = (float)(700.0 - picOff);
    m_vPos = -sndOff; m_vAt = m_t; m_sets = m_back = 0;
    m_film[0x48 / 4] = 5; m_film[1] = (DWORD)m_voice;
    while (m_t < end) {
        dt = 1.0 / fps * (0.8 + 0.4 * ((k * 7) % 11) / 10.0);
        k++;
        m_t += dt;
        while (msgs && send <= m_t && n < 4) {
            sprintf(q[n], "%d %ld %ld", (int)m_film[0x5C / 4], (long)((send - host) * 10000), (long)((send - host) * 10000));
            due[n] = send + 0.001 + 0.024 * ((k * 5) % 7) / 6.0;
            n++;
            send += send - host < 1.5 ? 0.1 : 0.4;
        }
        for (i = 0; i < n; )
            if (due[i] <= m_t) { Film_Sample(q[i]); n--; memmove(q[i], q[i + 1], sizeof(q[0]) * (n - i)); memmove(due + i, due + i + 1, sizeof(due[0]) * (n - i)); }
            else i++;
        HEARDD = M_Pos(0, 0, (DWORD)m_voice);
        Film_MateFrame();
        r = ((Fr_t)*(DWORD *)0x00E1F2A0)(dt);
        if (r < 0.0 || r > 0.1000001) m_back = 1;
        NOWF = (float)(NOWF + r);
        e = fabs((m_t - host) - (NOWF - STARTF));
        if (m_t - host > 0.5 && e > worst) worst = e;
        (void)next;
    }
    *snd = fabs((m_t - host) - M_Pos(0, 0, (DWORD)m_voice));
    return worst;
}
static void FilmMate(void)
{
    double w, s, w0, s0;
    printf("the partner's film follows that of the host\n");
    FilmOn(); *(DWORD *)0x00E1F2A0 = 0x00AAFDD0;
    w0 = FilmRun(0.15, 0.12, 0, 60.0, &s0);
    Check(w0 > 0.05 && s0 > 0.1 && *(DWORD *)0x00E1F2A0 != 0x00AAFDD0, "without messages: apart as before (the clock of the game)");
    printf("       picture %.0f ms, sound %.0f ms\n", w0 * 1000, s0 * 1000);
    w = FilmRun(0.15, 0.12, 1, 60.0, &s); printf("       picture %.0f ms, sound %.0f ms\n", w * 1000, s * 1000);
    Check(w < 0.02 && s < 0.02 && m_sets == 1 && !m_back, "partner behind: picture and sound together after half a second, sound moved once");
    m_film[0x5C / 4] = 4;
    w = FilmRun(-0.2, -0.15, 1, 60.0, &s); printf("       picture %.0f ms, sound %.0f ms\n", w * 1000, s * 1000);
    Check(w < 0.02 && s < 0.02 && m_sets == 1 && !m_back, "next page, partner ahead: he waits, the picture never runs back");
    m_film[0x5C / 4] = 5;
    w = FilmRun(0.9, 0.9, 1, 30.0, &s); printf("       picture %.0f ms, sound %.0f ms\n", w * 1000, s * 1000);
    Check(w < 0.6 && s < 0.03 && !m_back, "a second behind at 30 pictures a second: he catches up");
    m_film[0x5C / 4] = 6;
    w = FilmRun(0.0, 0.0, 1, 144.0, &s); Check(w < 0.02 && s < 0.02 && !m_sets && !m_back, "already together: the sound is left alone");
    s = NOWF; Film_Sample("2 990000 990000"); Film_Sample("nonsense"); Film_MateFrame();
    Check(((double(__cdecl *)(double))*(DWORD *)0x00E1F2A0)(0.016) < 0.02, "messages of another page and nonsense do not count");
    m_time[7] = 1; Check(fabs(((double(__cdecl *)(double))*(DWORD *)0x00E1F2A0)(0.016) - 0.016) < 0.002, "during a pause: the clock of the game"); m_time[7] = 0;
    m_run = 0; Film_MateFrame(); m_run = 1;
    Check(strstr(g_logAll, "film like the host: ") != NULL, "film over: noted");
    *(DWORD *)0x00E1F2A0 = 0x00AAFDD0; FilmOff();
}

/* the last screen */
static int l_ended = -1, l_have = 1, l_more = 1, l_go;
void Lobby_Ended(int won) { l_ended = won; }
int Lobby_Next(int mission) { return l_have && (!mission || l_more); }
void Lobby_Go(int what) { l_go = what; }
static DWORD e_btnVt[0x10], e_btn[3][0x40], e_scr[0x20], e_ig[2], e_igVt[0x80], e_app[0x300], e_camp[0x20], e_ui[0x80], e_ui2[0x60];
static int e_state[3], e_left, e_unpaused, e_msgs, e_cycles;
static void __fastcall F_State(DWORD b, DWORD e, int s) { e_state[(b - (DWORD)e_btn) / sizeof(e_btn[0])] = s; }
static char __fastcall F_Leave(DWORD ig, DWORD e, DWORD p) { e_left++; return 1; }
static char __fastcall F_Unpause(DWORD ig, DWORD e, DWORD p, int on) { e_unpaused += !on; return 1; }
static __declspec(naked) void F_No(void) { __asm { xor eax, eax } __asm { ret 4 } }
static __declspec(naked) void F_Nothing(void) { __asm { ret } }
static int e_earned, e_asked, e_fills, e_regs; static DWORD e_heap[2][0x40], e_heapN, e_regAt[2];
static char __stdcall F_Medal(DWORD medal, DWORD results) { e_asked++; return (char)(medal == 0xAA && results == 0x4242 && e_earned); }
static DWORD __fastcall F_Results(DWORD ig, DWORD e) { return 0x4242; }
static void *__cdecl F_New(DWORD size) { DWORD *p = e_heap[e_heapN & 1]; memset(p, 0xCD, sizeof(e_heap[0])); p[0x3F] = size; e_heapN++; return p; }
static void __stdcall F_Reg(DWORD gui, DWORD name, DWORD handler) { if (gui == 0x617171 && e_regs < 2) e_regAt[e_regs] = handler; e_regs++; }
static __declspec(naked) void F_Fill(void) { __asm { inc e_fills } __asm { mov eax, edi } __asm { cmp eax, offset e_scr } __asm { je ok } __asm { mov e_fills, -99 } __asm { ok: ret } }
static int Medal(int number)
{
    in_[0] = number; in_a[0] = 0xAA; in_a[1] = 0x4242;
    return Enter(0x00B79901) == 0x00B79906 && out_d == 8 ? (int)(out_r[0] & 0xFF) : -1;
}
static DWORD Results(void) { in_[3] = 0x3333; return Enter(0x00B7986F) == 0x00B79881 && out_r[3] == 0x3333 && !out_d ? out_r[5] : 0xBAD; }
typedef char (__fastcall *Scr0_t)(DWORD, DWORD);
typedef char (__fastcall *Scr1_t)(DWORD, DWORD, DWORD *);
static int Click(int which)
{
    DWORD ev[2];
    ev[0] = 100 + which; ev[1] = 0x20000; l_go = 0; e_left = 0;
    return ((Scr1_t)*(DWORD *)0x00D4F07C)((DWORD)e_scr, 0, ev) && ev[0] == (DWORD)(100 + which);
}
static void EndScreen(void)
{
    int i;
    memset(e_scr, 0, sizeof(e_scr));
    e_btnVt[0x20 / 4] = (DWORD)F_State;
    for (i = 0; i < 3; i++) { e_btn[i][0] = (DWORD)e_btnVt; e_btn[i][0xD4 / 4] = 100 + i; e_scr[0x54 / 4 + i] = (DWORD)e_btn[i]; e_state[i] = -1; }
    e_scr[0x14 / 4] = 1;                     /* "is built" */
    e_ig[0] = (DWORD)e_igVt; e_igVt[0x110 / 4] = (DWORD)F_Leave; e_igVt[0x128 / 4] = (DWORD)F_Unpause;
    *(DWORD *)0x00E30B04 = (DWORD)e_ig;
    e_scr[0x4C / 4] = (DWORD)e_btn[0];
    *(DWORD *)(f_host + 0x440) = (DWORD)e_app; e_app[0x854 / 4] = (DWORD)e_camp;
    e_ui[0x1F8 / 4 % 0x80] = 0;
    *(DWORD *)0x00E30B08 = (DWORD)e_ui; e_ui[0x1F8 / 4] = (DWORD)e_ui2;
    Jmp(0x009471E0, F_Nothing); Jmp(0x009FA4C0, F_No);
}
static DWORD Which(int team, int winner)
{
    static BYTE recs[0x3000];
    DWORD rec = (DWORD)recs + f_host[0xC] * 0x274;
    *(DWORD *)(f_host + 8) = (DWORD)recs;
    *(int *)(rec + 0x234) = team; *(int *)(f_host + 0x111B4) = winner;
    *(DWORD *)G_PLAYER = (DWORD)f_host;
    in_[2] = (DWORD)f_host; in_[3] = 0;
    return Enter(0x0094E266);
}
static void EndHost(void)
{
    BYTE a[5], b[5], c[5];
    DWORD ig = *(DWORD *)0x00E30B04, uih = *(DWORD *)0x00E30B08;
    printf("end of the mission, host\n");
    memcpy(a, (void *)0x0094E26F, 5); memcpy(b, (void *)0x0094E2B3, 5); memcpy(c, (void *)0x0074EF10, 5);
    Pad(0x00B79881); Pad(0x00B79906); Jmp(0x00BCF530, F_Medal); e_igVt[0x1BC / 4] = (DWORD)F_Results;
    Pad(0x0094E26F); Pad(0x0094E2B3); Pad(0x0074EF10); Pad(0x00B3FC06);
    EndScreen(); f_host[0x11418] = 0; l_ended = -1;
    Check(s_session && Which(1, 1) == 0x0094E2B3 && l_ended == 1 && out_d == -4, "won: screen of the campaign, the lobby knows");
    Check(Which(1, 3) == 0x0094E2B3 && l_ended == 0, "lost: the same screen, the lobby knows");
    in_[0] = (DWORD)f_game;
    Check(Enter(0x00B3FC01) == 0x00B3FC06 && out_d == 16, "no countdown to the next map: the screen stays");
    Which(1, 1); ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(e_state[1] == 0 && e_state[2] == -1, "won: Continue can be clicked");
    Check(Click(1) && l_go == 1 && e_left == 1 && e_unpaused && ((BYTE *)e_camp)[0x45] == 1, "Continue: lobby goes on, leaves like the main menu button");
    Check(Click(2) && l_go == 2 && e_left == 1, "Restart: the same mission again");
    Check(Click(0) && l_go == 0 && e_left == 1, "Main menu: as always");
    Clear(); ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(!strstr(e_cmds, "medals"), "no medal: nothing to tell");
    e_asked = 0; e_earned = 1; Check(Results() == 0x4242 && Medal(0) == 1 && Medal(5) == 1 && e_asked == 2, "medals: the host's game decides"); e_earned = 0; Check(Medal(2) == 0, "... also that one is missing");
    Clear(); ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(!strcmp(e_cmds, "wf!medals 33;"), "the partner is told once which");
    l_more = 0; ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(e_state[1] == 1 && Click(1) && !l_go && !e_left, "last mission of the campaign: no Continue"); l_more = 1;
    Which(1, 3); ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(e_state[1] == 1 && Click(1) && !l_go && !e_left && Click(2) && l_go == 2, "lost: only Restart");
    *(DWORD *)G_GAME = 0; Coop_Frame(1);
    f_host[0x11418] = 1; l_ended = -1;
    Check(!s_session && Which(1, 1) == 0x0094E26F && l_ended == -1, "normal multiplayer game: its own table");
    f_host[0x11418] = 0; Check(Which(1, 1) == 0x0094E2B3 && l_ended == -1, "single player: its own screen");
    Check(Init(0x00B38805, "maps/as_x/as_x.ice"), "another game is loaded"); in_[0] = (DWORD)f_game;
    Check(Enter(0x00B3FC01) == 0x0074EF10 && out_r[0] == (DWORD)f_game, "there the countdown runs");
    memcpy((void *)0x0094E26F, a, 5); memcpy((void *)0x0094E2B3, b, 5); memcpy((void *)0x0074EF10, c, 5);
    *(DWORD *)0x00E30B04 = ig; *(DWORD *)0x00E30B08 = uih;
}
static void EndMate(void)
{
    DWORD ig = *(DWORD *)0x00E30B04, uih = *(DWORD *)0x00E30B08, ev[2];
    BYTE a[5], b[5], c[5], d[5], f[5];
    printf("end of the mission, partner\n");
    memcpy(a, (void *)0x0094E26F, 5); memcpy(b, (void *)0x0094E2B3, 5);
    Pad(0x0094E26F); Pad(0x0094E2B3); Pad(0x00995680); Pad(0x00781CA8); Pad(0x00781D68); Pad(0x00782370); Pad(0x009451B2); Pad(0x0093A125);
    memcpy(c, (void *)0x00B2DDE0, 5); memcpy(d, (void *)0x009BB6D0, 5); memcpy(f, (void *)0x00B79540, 5);
    Jmp(0x00B2DDE0, F_New); Jmp(0x009BB6D0, F_Reg); Jmp(0x00B79540, F_Fill);
    EndScreen(); *(DWORD *)0x00E30B04 = ig;
    *(DWORD *)(f_host + 0x10780) = 0x6171; *(DWORD *)(f_host + 0x1078C) = 0x00627EE7; *(DWORD *)(f_host + 0x11040) = *(DWORD *)(f_host + 0x11044) = 0;
    e_heapN = e_regs = 0;
    Check(Enter(0x00781CA3) == 0x00995680 && !End_Mate(), "the connection breaks during the mission: he is told");
    f_host[0x11418] = 1;
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!medals 33", 0); Check(!e_fills, "medals of the host before his own screen is there: kept");
    *(DWORD *)(f_host + 0x10780) = 0; Check(Which(1, 1) == 0x0094E2B3 && !e_heapN, "no display: no screens, no crash");
    *(DWORD *)(f_host + 0x10780) = 0x00616171; Which(1, 1); Check(e_heapN == 2, "display there");
    *(DWORD *)(f_host + 0x11040) = *(DWORD *)(f_host + 0x11044) = 0; e_heapN = e_regs = 0; *(DWORD *)(f_host + 0x10780) = 0x00617171;
    Check(Which(1, 1) == 0x0094E2B3 && End_Mate() && l_ended == -1, "the screen of the campaign, not the table");
    Check(e_heapN == 2 && *(DWORD *)(f_host + 0x11040) == (DWORD)e_heap[0] && *(DWORD *)(f_host + 0x11044) == (DWORD)e_heap[1] && e_heap[0][0x3F] == 0x28 && e_heap[1][0x3F] == 0x84,
          "the parts behind the campaign's screens are made and belong to the player");
    Check(e_heap[0][0] == 0x00D4EEE8 && e_heap[1][0] == 0x00D4F070 && e_heap[0][1] == 0x00617171 && e_heap[1][1] == 0x00617171 && e_heap[0][4] == 0x00627EE7 && e_heap[1][6] == 0x00627EE7
          && e_regs == 2 && e_regAt[0] == (DWORD)e_heap[0] && e_regAt[1] == (DWORD)e_heap[1], "... by the game's own code, known to the display");
    Which(1, 1); Check(e_heapN == 2, "not twice");
    Check(Results() == 1 && Medal(0) == 1 && Medal(1) == 0 && Medal(5) == 1 && Medal(6) == 0, "medals: what the host has said");
    *(DWORD *)(f_host + 0x11044) = (DWORD)e_scr; e_scr[0] = 0x00D4F070; e_scr[2] = (DWORD)e_ui; e_fills = 0; e_state[1] = -1; e_scr[0x4C / 4] = 0;
    ((Fc2)Vt(0x290))((DWORD)f_host, 0, (DWORD)"wf!medals 2", 0); Check(e_fills == 1 && Medal(1) == 1 && Medal(0) == 0 && e_state[1] == 1 && f_host[0x11418] == 1, "they come after his screen: it is filled in again");
    e_scr[0x4C / 4] = (DWORD)e_btn[0]; *(DWORD *)(f_host + 0x11044) = *(DWORD *)(f_host + 0x11040) = 0;
    ((Scr0_t)*(DWORD *)0x00D4F074)((DWORD)e_scr, 0); Check(e_state[1] == 1 && e_state[2] == 1 && f_host[0x11418] == 1, "Continue and Restart are off");
    Check(Mate_Line() && wcsstr(Mate_Line(), L"Der Host w\x00E4hlt") != NULL, "line: the host decides");
    Check(Enter(0x00781CA3) == 0x00781CA8 && out_d == 4 && Enter(0x00781D63) == 0x00781D68 && out_d == 4, "the host goes: no error message");
    Check(Enter(0x0078236B) == 0x00782370 && out_d == 4 && Enter(0x009451AD) == 0x009451B2 && out_d == 4 && Enter(0x0093A120) == 0x0093A125 && out_d == 4, "... none of the other three either, \"the host has closed the game\" included");
    *(DWORD *)0x00E30B04 = (DWORD)e_ig;
    Check(Click(1) && !l_go && !e_left && Click(2) && !e_left && Click(0) && e_left == 1, "he can only go to the main menu");
    ev[0] = 200; ev[1] = 0x20000; e_left = 0; Check(((Scr1_t)*(DWORD *)0x00D4F07C)((DWORD)e_scr, 0, ev) && !e_left, "statistics: closed, his game has no data for them");
    memcpy((void *)0x0094E26F, a, 5); memcpy((void *)0x0094E2B3, b, 5); memcpy((void *)0x00B2DDE0, c, 5); memcpy((void *)0x009BB6D0, d, 5); memcpy((void *)0x00B79540, f, 5);
    *(DWORD *)0x00E30B04 = ig; *(DWORD *)0x00E30B08 = uih; *(DWORD *)(f_host + 0x10780) = *(DWORD *)(f_host + 0x1078C) = 0;
}
