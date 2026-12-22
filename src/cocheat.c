/* co-op: cheats for the partner */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "cheatmod.h"
#include "coop.h"

#define VT_EXG_SUPPORT 0x00D83BD0

static BYTE s_v[MC_COUNT];                   /* what counts now */
static int s_on, s_healSeen = -1, s_errs;

int CoCheat_On(int k) { return s_on ? s_v[k] : 0; }

void CoCheat_Off(void)
{
    if (!s_on)
        return;
    s_on = 0;
    s_healSeen = -1;
    memset(s_v, 0, sizeof(s_v));
    Partner_Core(0, 0, 0);
    Partner_Damage(0, 0, 0);
    Partner_Ta(0);
    Partner_BoostOff();
    g_mateP = 0;
}

static void Tell(void)
{
    char t[400] = "";
    int k, n = 0;
    for (k = 0; k < MC_COUNT; k++)
        if (k != MC_HEAL && s_v[k])
            n += _snprintf(t + n, sizeof(t) - 1 - n, "%s%s %d", n ? ", " : "", Cheat_McId(k), s_v[k]);
    Log("Coop: cheats of the partner: %s", n ? t : "none");
}

/* tactical aid */
static void AidsReady(DWORD gp)
{
    DWORD sup = gp + 0x20, data, e;
    float now = RDF(G_NOW);
    int i, n;
    if (RD(sup) != VT_EXG_SUPPORT || RD(sup + 0x20) != gp)
        return;
    n = RDI(sup + 0x58);
    data = RD(sup + 0x64);
    for (i = 0; data && n <= 1024 && i < n; i++)
        if ((e = RD(data + i * 4)) != 0 && RDF(e + 8) > now)
            *(volatile float *)(e + 8) = now;
}

void CoCheat_Tick(DWORD game, DWORD p, DWORD gp, DWORD ip)
{
    BYTE v[MC_COUNT];
    int k;
    if (!ip || !Lobby_PartnerCheats(v)) {
        CoCheat_Off();
        return;
    }
    for (k = 0; k < MC_COUNT; k++)
        if (k != MC_HEAL && v[k] >= Cheat_McMax(k))
            v[k] = 0;
    __try {
        g_mateP = ip;
        s_on = 1;
        if (s_healSeen < 0)
            s_healSeen = v[MC_HEAL];
        k = memcmp(v, s_v, sizeof(v)) != 0;
        memcpy(s_v, v, sizeof(v));
        if (k)
            Tell();
        Partner_Core(v[MC_GOD], v[MC_DROP], v[MC_NOCD]);
        Partner_Damage(v[MC_ONEHIT], v[MC_DAMAGE], v[MC_TAKEN]);
        Partner_Ta(v[MC_AIDNOW]);
        Partner_Boost(game, p, v[MC_RANGE], v[MC_VIEW], v[MC_RATE], v[MC_SPEED]);
        if (v[MC_VET])
            Partner_Vet(game, p);
        if (v[MC_NOCD])
            AidsReady(gp);
        if (s_healSeen != v[MC_HEAL]) {
            s_healSeen = v[MC_HEAL];
            Log("Coop: %d units of the partner healed", Partner_Heal(game, p));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (s_errs++ < 10)
            Log("Coop: exception %08X, cheats of the partner", GetExceptionCode());
    }
}
