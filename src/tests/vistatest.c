/* Test harness for mod_ta.c, mod_vision.c and mod_camera.c (free camera) outside the game */
#define k_items k_items_ta
#include "../mod_ta.c"
#undef k_items
#define k_items k_items_vis
#include "../mod_vision.c"
#undef k_items
#define k_items k_items_cam
#include "../mod_camera.c"
#undef k_items
#include <stdio.h>

/* what the modules need from cheats.c / wicfix.c */
BYTE g_cheatActive;
static DWORD t_player;
DWORD Cheat_Player(void) { return t_player; }
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what) { return FALSE; }
void Log(const char *fmt, ...) { }
int g_de;
static int t_msgs;
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { t_msgs++; }

typedef struct { DWORD r_eax, r_ecx, r_edx, r_ebx, r_esi, r_edi, r_ebp; float r_xmm0, r_xmm1; } Regs;
static Regs t_in, t_out;
static DWORD t_target, t_savedEsp, t_entryEsp, t_outEsp, t_popX87, t_ret;
static float t_st0;

static __declspec(naked) void T_Land(void)
{
    __asm {
        mov t_out.r_eax, eax
        mov t_out.r_ecx, ecx
        mov t_out.r_edx, edx
        mov t_out.r_ebx, ebx
        mov t_out.r_esi, esi
        mov t_out.r_edi, edi
        mov t_out.r_ebp, ebp
        mov t_outEsp, esp
        movss t_out.r_xmm0, xmm0
        movss t_out.r_xmm1, xmm1
        cmp t_popX87, 0
        je land_nox87
        fstp t_st0
    land_nox87:
        mov esp, t_savedEsp
        pop ebp
        pop edi
        pop esi
        pop ebx
        ret
    }
}

static __declspec(naked) void T_Go(void)
{
    __asm {
        push ebx
        push esi
        push edi
        push ebp
        mov t_savedEsp, esp
        push t_ret
        sub esp, 0x14
        mov t_entryEsp, esp
        mov eax, t_in.r_eax
        mov ecx, t_in.r_ecx
        mov edx, t_in.r_edx
        mov ebx, t_in.r_ebx
        mov esi, t_in.r_esi
        mov edi, t_in.r_edi
        mov ebp, t_in.r_ebp
        movss xmm0, t_in.r_xmm0
        movss xmm1, t_in.r_xmm1
        jmp dword ptr [t_target]
    }
}

static void Run(void *stub, int popX87)
{
    t_target = (DWORD)stub;
    t_popX87 = popX87;
    t_st0 = -1.0f;
    memset(&t_out, 0xCC, sizeof(t_out));
    T_Go();
}

static int Kept(int keepEdx)
{
    return t_out.r_eax == t_in.r_eax && t_out.r_ecx == t_in.r_ecx && (!keepEdx || t_out.r_edx == t_in.r_edx) && t_out.r_ebx == t_in.r_ebx &&
           t_out.r_esi == t_in.r_esi && t_out.r_edi == t_in.r_edi && t_out.r_ebp == t_in.r_ebp && t_outEsp == t_entryEsp;
}

#define F(a) (*(volatile float *)(a))
#define RET_ROOT 0x00716832   /* return address of the root ctor call 0x71682D */

static BYTE s_bar[8][0x100], s_def[8][0x200], s_gp[0x40], s_other[0x40];

static DWORD Def(int i, float ini, float tba, int shots)
{
    DWORD d = (DWORD)s_def[i];
    memset(s_def[i], 0, sizeof(s_def[i]));
    F(d + 0xD8) = ini;
    F(d + 0x34) = tba;
    *(int *)(d + 0x44) = shots;
    return d;
}

/* a barrage as the ctor leaves it right before hook A: +0x58 = now + InitialTimeDelay */
static DWORD Bar(int i, DWORD def, BYTE *owner)
{
    DWORD b = (DWORD)s_bar[i];
    memset(s_bar[i], 0, sizeof(s_bar[i]));
    *(DWORD *)b = VT_BARRAGE;
    *(DWORD *)(b + 0x1C) = def;
    *(DWORD *)(b + 0x28) = (DWORD)owner;
    *(DWORD *)(b + 0x44) = *(DWORD *)(def + 0x44);
    F(b + 0x50) = F(0x00E17CE4);
    F(b + 0x54) = F(0x00E17CE4);
    F(b + 0x58) = F(0x00E17CE4) + F(def + 0xD8);
    F(b + 0x60) = 1000.0f;
    s_bar[i][0x5C] = s_bar[i][0x5D] = 9;
    return b;
}

static void HookA(DWORD b, DWORD ret)
{
    t_ret = ret;
    t_in.r_ebp = b;
    t_in.r_edi = *(DWORD *)(b + 0x1C);
    t_in.r_ebx = b + 0x38;
    t_in.r_xmm0 = 3.0f;
    t_in.r_xmm1 = 7.0f;
    Run((void *)Stub_TaA, 0);
}

static float HookB(DWORD b, float now)   /* activation at now */
{
    F(0x00E17CE4) = now;
    t_ret = 0;
    t_in.r_ebx = b;
    t_in.r_edi = *(DWORD *)(b + 0x1C);
    t_in.r_ebp = 0xB0B0B0B0;
    t_in.r_xmm0 = now;
    t_in.r_xmm1 = 7.0f;
    Run((void *)Stub_TaB, 0);
    return now + t_out.r_xmm1;
}

static void TaTests(void)
{
    DWORD b, d, c[6];
    float shot[6];
    int i, regs;
    r_taA = r_taB = r_taC = (DWORD)T_Land;
    s_taState = 1;
    g_cheatActive = g_viewOn = 1;
    *(DWORD *)0x00E30B00 = 0x12340000;
    F(0x00E17CE4) = 100.0f;
    *(DWORD *)(s_gp + 0x1C) = 0x12340000;
    *(DWORD *)(s_other + 0x1C) = 0x55550000;
    t_in.r_eax = 0xA1A1A1A1; t_in.r_ecx = 0xC1C1C1C1; t_in.r_edx = 0xD1D1D1D1; t_in.r_esi = 0x51515151;

    /* A: single strike */
    Ta_Set(1);
    d = Def(0, 2.0f, 18.0f, 1);
    b = Bar(0, d, s_gp);
    HookA(b, RET_ROOT);
    printf("RESULT TA A own: +54=%.1f +58=%.1f flags=%d%d regs=%d xmm=%.1f/%.1f (exp 100.0 82.0 00 1 3.0/7.0)\n",
           F(b + 0x54), F(b + 0x58), s_bar[0][0x5C], s_bar[0][0x5D], Kept(1), t_out.r_xmm0, t_out.r_xmm1);
    Bar(1, d, s_other);
    HookA((DWORD)s_bar[1], RET_ROOT);
    printf("RESULT TA A enemy: +58=%.1f flags=%d%d regs=%d (exp 102.0 00 1)\n", F(s_bar[1] + 0x58), s_bar[1][0x5C], s_bar[1][0x5D], Kept(1));
    Ta_Set(0);
    Bar(1, d, s_gp);
    HookA((DWORD)s_bar[1], RET_ROOT);
    printf("RESULT TA A off: +58=%.1f regs=%d (exp 102.0 1)\n", F(s_bar[1] + 0x58), Kept(1));
    {
        int k;
        for (k = 0; k < 4; k++) {
            DWORD m;
            Partner_Ta(k & 1); g_mateP = k & 1 ? 0x55550000 : 0; Ta_Set(k >> 1);
            F(0x00E17CE4) = 100.0f;
            m = Bar(1, d, s_other);
            HookA(m, RET_ROOT); regs = Kept(1);
            printf("RESULT TA partner %d%d: A +58=%.1f", k >> 1, k & 1, F(m + 0x58));
            HookB(m, 100.0f); regs &= Kept(1);
            printf(" B xmm1=%.1f", t_out.r_xmm1);
            t_in.r_ebx = m; Run((void *)Stub_TaC, 1); regs &= Kept(0);
            printf(" C=%.1f", t_st0);
            m = Bar(2, d, s_gp); HookA(m, RET_ROOT);
            printf(" regs=%d host +58=%.1f (exp %s)\n", regs, F(m + 0x58), k == 0 ? "102.0 18.0 0.0 1 102.0" : k == 1 ? "82.0 0.0 18.0 1 102.0" : k == 2 ? "102.0 18.0 0.0 1 82.0" : "82.0 0.0 18.0 1 82.0");
        }
        Partner_Ta(0); g_mateP = 0;
    }
    Ta_Set(1);

    /* B: activation, ebx = barrage, edi = def, xmm0 = now */
    F(b + 0x60) = 110.0f;
    HookB(b, 100.0f);
    printf("RESULT TA B own: +58=%.1f +60=%.1f xmm1=%.1f xmm0=%.1f regs=%d (exp 82.0 100.0 0.0 100.0 1)\n",
           F(b + 0x58), F(b + 0x60), t_out.r_xmm1, t_out.r_xmm0, Kept(1));
    F(b + 0x58) = 82.0f; F(b + 0x60) = 50.0f;
    HookB(b, 100.0f);
    printf("RESULT TA B own, LOS already due: +60=%.1f (exp 50.0)\n", F(b + 0x60));
    *(DWORD *)(b + 0x28) = (DWORD)s_other; F(b + 0x58) = 95.0f; F(b + 0x60) = 110.0f;
    HookB(b, 100.0f);
    printf("RESULT TA B enemy: +58=%.1f +60=%.1f xmm1=%.1f regs=%d (exp 95.0 110.0 18.0 1)\n",
           F(b + 0x58), F(b + 0x60), t_out.r_xmm1, Kept(1));
    g_cheatActive = 0; *(DWORD *)(b + 0x28) = (DWORD)s_gp;
    HookB(b, 100.0f);
    printf("RESULT TA B no mission: +58=%.1f xmm1=%.1f (exp 95.0 18.0)\n", F(b + 0x58), t_out.r_xmm1);
    g_cheatActive = g_viewOn = 1;
    F(b + 0x58) = 102.0f;
    HookB(b, 102.0f);
    printf("RESULT TA B own, placed with the item off: +58=%.1f xmm1=%.1f (exp 102.0 18.0)\n", F(b + 0x58), t_out.r_xmm1);

    F(0x00E17CE4) = 100.0f;
    c[0] = Bar(0, Def(0, 0.0f, 0.0f, 0), s_gp);
    HookA(c[0], RET_ROOT);
    regs = Kept(1);
    {
        static const float ini[5] = { 3.0f, 5.0f, 9.5f, 12.0f, 15.0f };
        for (i = 0; i < 5; i++) {
            c[i + 1] = Bar(i + 1, Def(i + 1, ini[i], 10.0f, 4), s_gp);
            HookA(c[i + 1], TA_RET_CHILD);
            regs &= Kept(1);
        }
    }
    printf("RESULT TA waves heavy air, start: %.1f %.1f %.1f %.1f %.1f %.1f regs=%d (exp 100.0 90.0 92.0 96.5 99.0 102.0 1)\n",
           F(c[0] + 0x58), F(c[1] + 0x58), F(c[2] + 0x58), F(c[3] + 0x58), F(c[4] + 0x58), F(c[5] + 0x58), regs);
    for (i = 1; i <= 4; i++)
        shot[i] = HookB(c[i], 100.0f);
    shot[5] = HookB(c[5], 102.0f);
    printf("RESULT TA waves heavy air, first shots: %.1f %.1f %.1f %.1f %.1f (exp 100.0 102.0 106.5 109.0 112.0)\n",
           shot[1], shot[2], shot[3], shot[4], shot[5]);
    Run((void *)Stub_TaC, 1);
    printf("RESULT TA waves heavy air, last wave animation: st0=%.1f (exp 0.0)\n", t_st0);

    F(0x00E17CE4) = 100.0f;
    c[0] = Bar(0, Def(0, 0.0f, 0.0f, 0), s_gp);
    HookA(c[0], RET_ROOT);
    c[1] = Bar(1, Def(1, 0.0f, 0.5f, 5), s_gp);
    HookA(c[1], TA_RET_CHILD);
    c[2] = Bar(2, Def(2, 0.0f, 2.7f, 7), s_gp);
    HookA(c[2], TA_RET_CHILD);
    c[3] = Bar(3, Def(3, 0.0f, 7.5f, 7), s_gp);
    HookA(c[3], TA_RET_CHILD);
    printf("RESULT TA waves artillery, start: %.1f %.1f %.1f %.1f (exp 100.0 99.5 99.5 99.5)\n",
           F(c[0] + 0x58), F(c[1] + 0x58), F(c[2] + 0x58), F(c[3] + 0x58));
    shot[1] = HookB(c[1], 100.0f);
    shot[2] = HookB(c[2], 100.0f);
    shot[3] = HookB(c[3], 100.0f);
    t_in.r_ebx = c[2];
    Run((void *)Stub_TaC, 1);
    printf("RESULT TA waves artillery, first shots: %.1f %.1f %.1f, 2nd battery animation st0=%.1f (exp 100.0 102.2 107.0 0.5)\n",
           shot[1], shot[2], shot[3], t_st0);

    /* the earliest wave built last */
    F(0x00E17CE4) = 100.0f;
    c[0] = Bar(0, Def(0, 0.0f, 0.0f, 0), s_gp);
    HookA(c[0], RET_ROOT);
    c[1] = Bar(1, Def(1, 15.0f, 10.0f, 4), s_gp);
    HookA(c[1], TA_RET_CHILD);
    shot[0] = F(c[1] + 0x58);
    c[2] = Bar(2, Def(2, 3.0f, 10.0f, 4), s_gp);
    HookA(c[2], TA_RET_CHILD);
    printf("RESULT TA waves, earliest built last: first child %.1f -> %.1f, second %.1f (exp 90.0 -> 102.0, 90.0)\n",
           shot[0], F(c[1] + 0x58), F(c[2] + 0x58));
    F(0x00E17CE4) = 101.0f;
    c[3] = Bar(3, Def(3, 3.0f, 10.0f, 4), s_gp);
    HookA(c[3], TA_RET_CHILD);
    printf("RESULT TA child of another tick: +58=%.1f, earlier group unchanged %.1f (exp 91.0 102.0)\n", F(c[3] + 0x58), F(c[1] + 0x58));
    c[4] = Bar(4, Def(4, 5.0f, 10.0f, 4), s_other);
    HookA(c[4], TA_RET_CHILD);
    printf("RESULT TA enemy child: +58=%.1f (exp 106.0)\n", F(c[4] + 0x58));
    Ta_Reset();
    printf("RESULT TA reset: parts tracked=%d (exp 0)\n", s_grp.n);

    /* C: own-team notify, ebx = barrage */
    F(0x00E17CE4) = 100.0f;
    *(DWORD *)(b + 0x8C) = 0x8C8C8C8C; F(b + 0x58) = 82.0f; *(DWORD *)(b + 0x28) = (DWORD)s_gp;
    t_in.r_ebx = b;
    Run((void *)Stub_TaC, 1);
    printf("RESULT TA C own: st0=%.1f edx=%08X regs=%d (exp 18.0 8C8C8C8C 1)\n", t_st0, t_out.r_edx, Kept(0));
    *(DWORD *)(b + 0x28) = (DWORD)s_other;
    Run((void *)Stub_TaC, 1);
    printf("RESULT TA C enemy: st0=%.1f edx=%08X regs=%d (exp 0.0 8C8C8C8C 1)\n", t_st0, t_out.r_edx, Kept(0));
    *(DWORD *)(b + 0x28) = 0;
    Run((void *)Stub_TaC, 1);
    printf("RESULT TA C no owner: st0=%.1f (exp 0.0)\n", t_st0);
}

/* reveal map and free camera on fake objects */
/* light: stand-ins that do to the list what 0xB00220 and 0x93CD50 do */
static int s_bad;
#define CHK(name, cond) do { int ok_ = (cond) != 0; s_bad += !ok_; printf("RESULT light %s: %s (exp ok)\n", name, ok_ ? "ok" : "FAIL"); } while (0)
static BYTE m_list[0x80];
static DWORD m_name[8][4], *m_ptr[8];
static int m_nOver, m_nFiles, m_sets, m_loads;
static DWORD m_over[4];
#define MI(o) (*(int *)(m_list + (o)))
static void __cdecl MoodLoad(int on)
{
    BYTE *flag = (BYTE *)(t_player + P_AUTOMOOD);
    int i;
    if (*flag == (BYTE)on)
        return;
    *flag = (BYTE)on;
    m_loads++;
    MI(MD_CUR) = MI(0x18) = -1;
    F(m_list + 0x40) = 0; F(m_list + MD_FADE) = 1.0f; F(m_list + MD_START) = 0;
    MI(MD_COUNT) = on ? m_nFiles : m_nOver;
    for (i = 0; i < MI(MD_COUNT); i++) {
        m_name[i][0] = on ? 0x1000 + i : m_over[i];
        m_ptr[i] = m_name[i];
    }
    MI(MD_LIST) = (int)m_ptr;
}
static __declspec(naked) void T_MoodAuto(void)
{
    __asm {
        movzx eax, al
        push eax
        call MoodLoad
        add esp, 4
        mov ecx, 0xCCCCCCCC
        mov edx, ecx
        ret
    }
}
static float t_fade;
static void __cdecl MoodPick(BYTE *l, int n)
{
    m_sets++;
    if ((l[MD_LOCK] & 1) || n >= MI(MD_COUNT))
        return;
    F(l + MD_FADE) = t_fade; F(l + 0x40) = 0; F(l + MD_START) = F(0x00E17CE4);
    if (MI(MD_CUR) != n) { MI(0x18) = MI(MD_CUR); MI(MD_CUR) = n; }
}
static __declspec(naked) void T_MoodSet(void)
{
    __asm {
        movss t_fade, xmm0
        push edx
        push eax
        call MoodPick
        add esp, 8
        mov ecx, 0xCCCCCCCC
        mov edx, ecx
        ret
    }
}
/* a new map: the list as the game makes it */
static void Map(int nOver, DWORD a, DWORD b, int nFiles, int mp)
{
    memset(m_list, 0, sizeof(m_list));
    m_nOver = nOver; m_nFiles = nFiles; m_over[0] = a; m_over[1] = b;
    *(BYTE *)(t_player + P_AUTOMOOD) = (BYTE)!mp;
    MoodLoad(mp);
    m_sets = m_loads = t_msgs = 0;
    F(0x00E17CE4) += 1.0f;
    Light_Reset();
}
#define LT() Light_Tick(0, t_player)
#define AUTO (*(BYTE *)(t_player + P_AUTOMOOD))
static void ScriptPick(int n, float secs)
{
    __asm {
        lea eax, m_list
        mov edx, n
        movss xmm0, secs
        call T_MoodSet
    }
    F(0x00E17CE4) += 1.0f;
}
static void LightTests(BYTE *pl)
{
    t_player = (DWORD)pl;
    *(DWORD *)pl = VT_EXP_PLAYER;
    *(DWORD *)0x00E30B00 = t_player;
    *(DWORD *)G_MOODS = (DWORD)m_list;
    k_moodSet = (DWORD)T_MoodSet;
    k_moodAuto = (DWORD)T_MoodAuto;
    CHK("install: other code is refused", !Light_Install() && s_lgState == -1);
    s_lgState = 1;

    Map(0, 0, 0, 2, 0);
    LT();
    CHK("off: nothing is called", !m_sets && !m_loads);
    CHK("mission without lights: clear and gloomy", ModVision_Lights() == 7);
    Light_Set(LG_GLOOMY); LT(); LT(); LT();
    CHK("gloomy: the burnt one, no automatic", MI(MD_CUR) == 1 && MI(MD_COUNT) == 2 && !AUTO && m_loads == 1 && m_sets == 1 && ModVision_Lights() == 7);
    Light_Set(0); LT(); LT();
    CHK("off: list empty again, as before", MI(MD_COUNT) == 0 && MI(MD_CUR) == -1 && !AUTO && !s_lgList && !t_msgs);
    Light_Set(LG_NIGHT); LT(); LT();
    CHK("night: not here, said once, picture as it was", t_msgs == 1 && MI(MD_COUNT) == 0 && MI(MD_CUR) == -1 && !AUTO);
    Light_Set(LG_CLEAR); LT();
    CHK("clear: the map's own light", MI(MD_CUR) == -1 && !AUTO);
    Light_Set(0); LT();

    Map(2, 0x0B4E02E6, 0x0648021B, 2, 0);
    CHK("script lights: only what the map has", ModVision_Lights() == (1 | 2 | 1 << LG_NIGHT));
    ScriptPick(0, 2.0f);
    Light_Set(LG_NIGHT); LT(); LT();
    CHK("night picked, list untouched", MI(MD_CUR) == 1 && !m_loads && s_lgOld == 0);
    Light_Set(LG_CLEAR); LT();
    CHK("night -> clear", MI(MD_CUR) == -1 && s_lgOld == 0);
    Light_Set(0); LT();
    CHK("off: what the script had", MI(MD_CUR) == 0 && !m_loads);
    Light_Set(LG_NIGHT); LT();
    ScriptPick(-1, 3.0f); LT();
    CHK("the script picks another: ours stays, its one is kept", MI(MD_CUR) == 1 && s_lgOld == -1);
    ScriptPick(1, 3.0f); LT();
    CHK("the script picks the same", MI(MD_CUR) == 1 && s_lgOld == 1);
    Light_Set(0); LT();
    CHK("off: the script's last one", MI(MD_CUR) == 1);
    Light_Set(LG_GLOOMY); LT();
    CHK("gloomy: not here, the script's list is not exchanged", t_msgs == 1 && !m_loads && MI(MD_CUR) == 1 && MI(MD_COUNT) == 2);
    Light_Set(0); LT();

    /* skirmish against bots: follows the destruction */
    Map(0, 0, 0, 3, 1);
    MI(MD_CUR) = 1;
    Light_Set(LG_CLEAR); LT();
    CHK("skirmish clear: automatic off", MI(MD_CUR) == -1 && !AUTO);
    Light_Set(LG_GLOOMY); LT();
    CHK("skirmish gloomy", MI(MD_CUR) == 2 && !AUTO && MI(MD_COUNT) == 3);
    Light_Set(0); LT();
    CHK("skirmish off: automatic with its list", AUTO && MI(MD_COUNT) == 3 && !s_lgList);

    /* our co-op: multiplayer flag */
    Map(2, 0x0B4E02E6, 0x0648021B, 2, 1);
    Light_Set(LG_CLEAR); LT();
    CHK("co-op host: the script's list is there", !AUTO && MI(MD_COUNT) == 2 && m_name[1][0] == 0x0648021B);
    Light_Set(0); LT();
    CHK("co-op host off: as before", AUTO && MI(MD_COUNT) == 2 && m_name[1][0] == 0x1001);
    Light_Set(LG_CLEAR); LT();
    MoodLoad(1); m_sets = 0; LT();
    CHK("the script turns the automatic on: ours again on top", !AUTO && s_lgAuto && m_sets == 1);
    MoodLoad(1);
    Light_Set(0); LT();
    CHK("... and off at that moment: the script's word counts", AUTO && !s_lgList);

    Map(2, 0x0B4E02E6, 0x066E0218, 2, 0);
    m_list[MD_LOCK] = 1;
    Light_Set(LG_BOMB); LT();
    CHK("locked list: wait", !m_sets && !s_lgList);
    m_list[MD_LOCK] = 0; LT();
    CHK("after the bomb", MI(MD_CUR) == 1);
    m_sets = 0;
    Light_Reset();
    CHK("mission end: nothing is called", !m_sets && !s_lgList);
    Map(0, 0, 0, 2, 0); LT(); LT();
    CHK("next map without it: silent, untouched", !t_msgs && !AUTO && MI(MD_COUNT) == 0);
    Map(1, 0x066E0218, 0, 2, 0); LT();
    CHK("next map with it: on again", MI(MD_CUR) == 0);
    Light_Tick(0, 0);
    CHK("no player: nothing", s_lgList != 0);
    *(DWORD *)G_MOODS = 0; LT();
    CHK("no 3D world: nothing", ModVision_Lights() == ~0u);
    Light_Set(0); Light_Reset();
}

static void VisCamTests(BYTE *pl)
{
    static BYTE cam[0x400], holder[8], sc[0x10];
    DWORD p = (DWORD)pl, c = (DWORD)cam;
    static const float orig[FC_N] = { -0.85f, -0.3f, 0.6f, 1.1f, 0.0f, 0.0f, 1500.0f, 1200.0f };
    int i;

    *(DWORD *)p = VT_EXP_PLAYER;
    *(DWORD *)0x00E30B00 = p;
    t_player = p;
    /* reveal */
    s_revState = 1;
    Rev_Set(1);
    printf("RESULT reveal on: flag=%d (exp 1)\n", pl[P_LOSCHEAT]);
    pl[P_LOSCHEAT] = 0;
    Rev_Tick(0, p);
    printf("RESULT reveal tick rewrites: flag=%d (exp 1)\n", pl[P_LOSCHEAT]);
    Rev_Set(0);
    printf("RESULT reveal off: flag=%d (exp 0)\n", pl[P_LOSCHEAT]);
    Rev_Set(1);
    *(DWORD *)0x00E30B00 = 0;
    pl[P_LOSCHEAT] = 1;
    Rev_Reset();
    printf("RESULT reveal reset, old player: flag=%d (exp 1)\n", pl[P_LOSCHEAT]);
    *(DWORD *)0x00E30B00 = p;
    Rev_Set(1);
    Rev_Reset();
    printf("RESULT reveal reset, current player: flag=%d (exp 0)\n", pl[P_LOSCHEAT]);

    /* free camera */
    *(DWORD *)(p + P_CAMHOLDER) = (DWORD)holder;
    *(DWORD *)holder = c;
    *(DWORD *)c = VT_WICCAMERA;
    for (i = 0; i < FC_N; i++)
        F(c + k_fcOff[i]) = orig[i];
    *(DWORD *)G_SCRIPTCAM = 0;
    s_fcState = 1;
    Fc_Set(1);
    printf("RESULT free cam on: up %.2f/%.2f down %.2f/%.2f min %.0f/%.0f max %.0f/%.0f (exp -1.55/-1.55 1.55/1.55 -500/-500 2000/1700)\n",
           F(c + 0x84), F(c + 0x8C), F(c + 0x88), F(c + 0x90), F(c + 0xF0), F(c + 0xF4), F(c + 0xF8), F(c + 0xFC));
    F(c + 0x88) = 0.7f;
    F(c + 0x90) = 2.5f;
    Fc_Tick(0, p);
    printf("RESULT free cam, game changed: down %.2f/%.2f (exp 1.55/2.50)\n", F(c + 0x88), F(c + 0x90));
    *(DWORD *)sc = VT_SCRIPTCAM;
    sc[SC_GRABBED] = 1;
    *(DWORD *)G_SCRIPTCAM = (DWORD)sc;
    Fc_Tick(0, p);
    printf("RESULT free cam, cutscene: up %.2f/%.2f down %.2f/%.2f min %.0f max %.0f (exp -0.85/-0.30 0.70/2.50 0 1500)\n",
           F(c + 0x84), F(c + 0x8C), F(c + 0x88), F(c + 0x90), F(c + 0xF0), F(c + 0xF8));
    sc[SC_GRABBED] = 0;
    Fc_Tick(0, p);
    printf("RESULT free cam, after cutscene: up %.2f down %.2f max %.0f (exp -1.55 1.55 2000)\n",
           F(c + 0x84), F(c + 0x88), F(c + 0xF8));
    /* game-end freedom */
    F(c + 0x248) = F(c + 0x88); F(c + 0x24C) = F(c + 0x90); F(c + 0x250) = F(c + 0x84); F(c + 0x254) = F(c + 0x8C);
    F(c + 0x84) = F(c + 0x8C) = -0.2f; F(c + 0x88) = F(c + 0x90) = 0.9f;
    cam[CAM_FREEDOM] = 1;
    Fc_Set(0);
    printf("RESULT free cam off during game-end camera: up %.2f bak %.2f (exp -0.20 -1.55)\n", F(c + 0x84), F(c + 0x250));
    Fc_Reset();
    printf("RESULT free cam reset: up %.2f bak %.2f/%.2f/%.2f/%.2f min %.0f max %.0f/%.0f (exp -0.20 -0.85/-0.30/0.70/2.50 0 1500/1200)\n",
           F(c + 0x84), F(c + 0x250), F(c + 0x254), F(c + 0x248), F(c + 0x24C), F(c + 0xF0), F(c + 0xF8), F(c + 0xFC));
    cam[CAM_FREEDOM] = 0;
    for (i = 0; i < FC_N; i++)
        F(c + k_fcOff[i]) = orig[i];
    *(DWORD *)(c + 0xF0) = 0x7FC00000;   /* NaN */
    Fc_Set(1);
    printf("RESULT free cam with NaN min X: minX=%08X minZ %.0f (exp 7FC00000 -500)\n", *(DWORD *)(c + 0xF0), F(c + 0xF4));
    *(DWORD *)0x00E30B00 = 0;
    Fc_Reset();
    printf("RESULT free cam reset, player gone: up %.2f (exp -1.55)\n", F(c + 0x84));
}

int main(void)
{
    BYTE *pl;
    /* game globals 0xE17CE4 */
    if (!VirtualAlloc((void *)0x00E10000, 0x30000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) {
        printf("RESULT vistatest: address 0x00E10000 not free (error %u), SKIPPED\n", GetLastError());
        return 1;
    }
    pl = (BYTE *)VirtualAlloc(NULL, 0x13000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);   /* fake EXP_Player */
    TaTests();
    VisCamTests(pl);
    LightTests(pl);
    printf("RESULT vistatest checks failed: %d (exp 0)\n", s_bad);
    return s_bad != 0;
}
