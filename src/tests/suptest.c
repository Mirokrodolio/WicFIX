/* Test harness for mod_support.c's tab sorting outside the game */
#include <stdio.h>
#include <stdarg.h>
#include "../mod_support.c"

int g_de;
BYTE g_cheatActive;
void Log(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("  log: ");
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
DWORD Cheat_SpGame(void) { return 0; }
DWORD Cheat_Player(void) { return 0; }
BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    (void)va; (void)target; (void)expect; (void)n; (void)what;
    return FALSE;
}
void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...) { (void)ms; (void)fmt; }

static BYTE s_h[0x300];          /* fake TA handler: slots at +0x1F8 */
static BYTE s_ent[TA_SLOTS][0x40];
static char s_loc[TA_SLOTS][64];

static void Put(int slot, DWORD hash, const char *loc, int cat)
{
    memset(s_ent[slot], 0, sizeof(s_ent[slot]));
    *(DWORD *)(s_ent[slot] + 0) = hash;
    if (loc) {
        lstrcpynA(s_loc[slot], loc, 64);
        *(DWORD *)(s_ent[slot] + 4) = (DWORD)s_loc[slot];
    }
    *(int *)(s_ent[slot] + 0x14) = cat;
    *(DWORD *)(s_h + 0x1F8 + slot * 4) = (DWORD)s_ent[slot];
}
static void Clear(int slot) { *(DWORD *)(s_h + 0x1F8 + slot * 4) = 0; }
static int Cat(int slot) { return *(int *)(s_ent[slot] + 0x14); }
static int Pass(void)
{
    Menu m;
    ScanMenu((DWORD)s_h, &m);
    return SortMission(&m);
}

int main(void)
{
    int n, i;
    memset(s_h, 0, sizeof(s_h));
    /* usfarmland3-like */
    Put(0, 0x677D0865, "InGame_TA_AerialRecon", 0);
    Put(1, 0xF0250D5A, "InGame_TA_LightArtillery", 0);
    Put(2, 0x861E09E1, "InGame_TA_NapalmStrike", 0);
    Put(3, 0x7B8C0958, "InGame_TA_AirStrike", 0);
    Put(4, 0xA50A0B0C, "InGame_TA_HeavyAirSupport", 1);
    Put(5, MISSION_NUKE, "InGame_TA_TacticalNuke", 0);
    Put(6, 0x12345678, "InGame_TA_AirDropTank", 0);
    Put(8, 0xF06F0D5F, "InGame_TA_HeavyArtillery", 2);
    Put(9, 0x11111111, NULL, 0);                         /* no loc key */
    g_mineEnt[0] = (DWORD)s_ent[4]; g_mine[0] = 0xA50A0B0C; g_mineSlot[0] = 4; g_nMine = 1;

    g_syncTabs = 1;
    n = Pass();
    printf("RESULT sort: n=%d moved=%d cats recon %d light %d napalm %d air %d ours %d nuke %d drop %d heavyarty %d noloc %d"
           " (exp 3 3 / 0 2 1 2 1 0 0 2 0)\n", n, g_nMoved, Cat(0), Cat(1), Cat(2), Cat(3), Cat(4), Cat(5), Cat(6), Cat(8), Cat(9));
    n = Pass();
    printf("RESULT second pass: n=%d moved=%d (exp 0 3)\n", n, g_nMoved);

    for (i = 10; i < 18; i++)
        Put(i, 0x20000000 + i, "InGame_TA_CarpetBombing", 2);
    Put(18, 0x695208A4, "InGame_TA_AirStrike", 0);
    n = Pass();
    printf("RESULT full tab: n=%d new airstrike cat %d (exp 0 0)\n", n, Cat(18));
    for (i = 10; i < 19; i++)
        Clear(i);

    /* hide the tabs */
    g_syncTabs = 0;
    n = Pass();
    printf("RESULT tabs hidden: n=%d moved=%d cats light %d napalm %d air %d ours %d heavyarty %d (exp 3 0 / 0 0 0 1 2)\n",
           n, g_nMoved, Cat(1), Cat(2), Cat(3), Cat(4), Cat(8));
    n = Pass();
    printf("RESULT tabs hidden again: n=%d (exp 0)\n", n);

    g_syncTabs = 1;
    Pass();
    Clear(2);
    Put(3, 0x7B8C0958, "InGame_TA_AirStrike", 0);
    n = Pass();
    printf("RESULT gone + reused address: n=%d moved=%d air %d (exp 1 2 2)\n", n, g_nMoved, Cat(3));
    g_syncTabs = 0;
    n = Pass();
    printf("RESULT hidden after that: n=%d moved=%d light %d air %d (exp 2 0 0 0)\n", n, g_nMoved, Cat(1), Cat(3));

    /* the player moved nothing */
    g_syncTabs = 1;
    Pass();
    *(int *)(s_ent[1] + 0x14) = 1;
    g_syncTabs = 0;
    n = Pass();
    printf("RESULT changed by someone else: n=%d light %d air %d (exp 1 1 0)\n", n, Cat(1), Cat(3));

    printf("RESULT LocCat: nuke %d napalm %d recon %d bridge %d null %d (exp 2 1 0 0 0)\n",
           LocCat((DWORD)"InGame_TA_TacticalNuke"), LocCat((DWORD)"InGame_TA_NapalmStrike"),
           LocCat((DWORD)"InGame_TA_AerialRecon"), LocCat((DWORD)"InGame_TA_RepairBridge"), LocCat(0));
    printf("RESULT LocCat 2026-12-17 rows: tank %d transport %d phosphorus %d (exp 0 0 2)\n",
           LocCat((DWORD)"InGame_TA_AirDropTank"), LocCat((DWORD)"InGame_TA_AirDropTransport"),
           LocCat((DWORD)"InGame_TA_PhosphorusBomb"));

    {
        int f, t, k, t2, k2, rows[F_COUNT] = { 0 }, cats[F_COUNT][TA_CATS] = { { 0 } }, dup = 0, gap = 0, named = 1;
        for (t = 0; t < NTYPES; t++) {
            if (!k_types[t].name || !k_types[t].name[0])
                named = 0;
            for (f = 0; f < F_COUNT; f++) {
                if (k_types[t].h[f][0]) {
                    rows[f]++;
                    cats[f][k_types[t].cat]++;
                }
                for (k = 0; k < 3; k++) {
                    DWORD x = k_types[t].h[f][k];
                    if (!x) {
                        for (k2 = k + 1; k2 < 3; k2++)
                            if (k_types[t].h[f][k2])
                                gap = 1;
                        break;
                    }
                    for (t2 = 0; t2 < NTYPES; t2++)
                        for (k2 = 0; k2 < 3; k2++)
                            if (t2 != t && k_types[t2].h[f][k2] == x)
                                dup = 1;
                }
            }
        }
        printf("RESULT k_types: rows %d per side US %d USSR %d NATO %d dup %d gap %d named %d (exp 19 18 19 18 0 0 1)\n",
               NTYPES, rows[F_US], rows[F_USSR], rows[F_NATO], dup, gap, named);
        printf("RESULT k_types tabs: US %d/%d/%d USSR %d/%d/%d NATO %d/%d/%d (exp 5/6/7 5/6/8 5/6/7)\n",
               cats[F_US][0], cats[F_US][1], cats[F_US][2], cats[F_USSR][0], cats[F_USSR][1], cats[F_USSR][2],
               cats[F_NATO][0], cats[F_NATO][1], cats[F_NATO][2]);
        printf("RESULT limits: MAX_MINE %d >= rows %d, TA_CAP %d >= rows %d: %d %d (exp 30 19 26 19 1 1)\n",
               MAX_MINE, NTYPES, TA_CAP, NTYPES, MAX_MINE >= NTYPES, TA_CAP >= NTYPES);
    }
    {
        char b[24];
        b[0] = 0;
        AddName(b, sizeof(b), "airdrop tank");
        AddName(b, sizeof(b), "nuke");
        AddName(b, sizeof(b), "bridge repair");
        printf("RESULT AddName: '%s' (exp 'airdrop tank, nuke')\n", b);
    }
    return 0;
}
