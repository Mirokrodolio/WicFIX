/* missions as a text code */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wicfix.h"
#include "share.h"

#define HEAD 10
#define NMOD 8
#define SLOTS 65536
static const char k_abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-";

static const char k_sample[] =
    "; World in Conflict - WicFix mission. Plain text, no program code.\r\n[wfm]\r\nversion=1\r\nmode=survival\r\nname=Survival\r\nauthor=\r\n"
    "text=\r\nmap=usfarmland1\r\nteam=nato\r\ndifficulty=2\r\npoints=3000\r\nincome=30\r\ntacticalaid=20\r\nallunits=1\r\nallaid=1\r\n"
    "\r\n[survival]\r\nwaves=10\r\nstrength=2\r\ngrowth=15\r\npause=60\r\nkinds=31\r\nhold=2\r\n"
    "\r\n[point]\r\nid=1\r\nkind=start\r\nname=Start\r\npos=762.00 0.00 744.00\r\nradius=30.0\r\n"
    "\r\n[point]\r\nid=2\r\nkind=dropzone\r\nname=Absetzzone\r\npos=840.52 41.20 671.88\r\nradius=40.0\r\n"
    "\r\n[point]\r\nid=3\r\nkind=way\r\nname=Ziel 1\r\npos=513.27 38.75 914.63\r\nradius=20.0\r\n"
    "\r\n[group]\r\nid=1\r\nname=Verb\xC3\xBCndete 1\r\nside=ally\r\nspawn=3\r\ntarget=0\r\norder=follow\r\nbehave=defensive\r\narrive=airdrop\r\natstart=1\r\n"
    "unit=1 US_Engineer\r\nunit=1 US_Sniper\r\nunit=1 US_M730A2_AA\r\nunit=1 US_M88A1_Arv\r\nunit=1 US_M-939_Truck\r\n"
    "unit=2 US_Squad_Infantry\r\nunit=1 US_Squad_Mechanized\r\nunit=2 US_M60A3\r\nunit=1 US_HUMWEE\r\nunit=1 US_AAVP7A1\r\n"
    "unit=2 US_Bradley_APC\r\nunit=1 US_M163\r\nunit=2 US_Sheridan\r\nunit=2 US_Tank_Abrahms\r\nunit=2 US_M125_Mortar\r\nunit=1 US_M270\r\n"
    "unit=1 US_OH_6A_Cayuse\r\nunit=1 US_Blackhawk_UH\r\nunit=2 US_AH1_Super_Cobra\r\nunit=1 US_AH_Apache\r\n"
    "\r\n[group]\r\nid=2\r\nname=Allies 1\r\nside=ally\r\nspawn=1\r\ntarget=2\r\norder=patrol\r\nbehave=flank\r\narrive=stand\r\natstart=1\r\n"
    "unit=1 NATO_Engineer\r\nunit=1 NATO_Sniper\r\nunit=1 NATO_Marder_Roland\r\nunit=1 NATO_Chieftain_AAVR_CHAARV\r\nunit=4 NATO_Renault_4000\r\n"
    "unit=2 NATO_Squad_Infantry\r\nunit=1 NATO_Squad_Mechanized\r\nunit=2 NATO_Chieftain_MkV\r\nunit=1 NATO_LandRover\r\n"
    "unit=1 NATO_Recon_Luchs\r\nunit=2 NATO_Warrior_APC\r\nunit=1 NATO_Gepard_AA\r\nunit=2 NATO_AMX30\r\nunit=2 NATO_Tank_Leopard2\r\n"
    "unit=2 NATO_Mortar_Weasel\r\nunit=1 NATO_LARS_SF_2\r\nunit=1 NATO_PAH_1_Bo105\r\nunit=1 NATO_Superpuma_UH\r\nunit=2 NATO_Gazelle_341\r\n"
    "unit=1 NATO_Mangusta\r\n"
    "\r\n[trigger]\r\nid=1\r\nname=Event 1\r\nwhen=start 0 60\r\nrepeat=1\r\ndo=camera 1 0 0 \r\ndo=ta_points 0 0 20 \r\n"
    "\r\n[trigger]\r\nid=2\r\nname=Ablauf 2\r\nwhen=trigger 1 10\r\nrepeat=0\r\ndo=order 1 2 1 \r\ndo=order 1 0 3 \r\n"
    "\r\n[trigger]\r\nid=3\r\nname=Ablauf 3\r\nwhen=wave_done 0 5\r\nrepeat=0\r\ndo=points 0 0 1000 \r\n"
    "\r\n[trigger]\r\nid=4\r\nname=Ablauf 4\r\nwhen=player_in 2 0\r\nrepeat=0\r\ndo=win 0 0 0 \r\n"
    "\r\n[trigger]\r\nid=5\r\nname=Ablauf 5\r\nwhen=group_in 1 2\r\nrepeat=0\r\ndo=message 0 0 0 Geschafft!\r\ndo=win 0 0 0 \r\n"
    "map=berlin1\r\nmap=do_apocalypse\r\nmap=do_studio\r\nmap=do_tequila\r\nmap=europe1\r\nmap=europe2\r\nmap=europe3\r\n"
    "map=europe4\r\nmap=europe5\r\nmap=newyork1\r\nmap=norway1\r\nmap=russia1\r\nmap=russia2\r\nmap=russia3\r\nmap=russia4\r\n"
    "map=seattle1\r\nmap=seattle2\r\nmap=seattle3\r\nmap=seattle4\r\nmap=usdesert1\r\nmap=usdesert2\r\nmap=usfarmland1\r\n"
    "map=usfarmland2\r\nmap=usfarmland3\r\nmap=usfarmland4\r\nmap=usfarmland5\r\nmap=ustown1\r\nmap=ustown3\r\nmap=ustown4\r\n"
    "name=Attack: \r\n"
    "text=The enemy has dug in. Take the position and hold it until it is secured. Help for the enemy is on the way.\r\n"
    "name=Start\r\nname=Position\r\nname=Defenders\r\nname=Help 1\r\nname=Help 2\r\nname=Help 3\r\nname=Your troops\r\n"
    "name=Defenders 1\r\nname=Defenders 2\r\nname=Defenders 3\r\nname=Defenders 4\r\nname=Beginning\r\n"
    "do=message 0 0 0 The enemy has dug in there. Take the position!\r\n"
    "do=objective_add 2 0 0 Take Position and hold it for 45 seconds\r\nname=Victory\r\nname=Defeat\r\nname=Arrived\r\n"
    "do=message 0 0 0 You are in! Hold the position until it is secured.\r\ndo=message 0 0 0 The enemy sends help!\r\n"
    "name=Protect a convoy: \r\n"
    "text=A convoy has to cross the whole map. The enemy is waiting for it. Do not lose more than half of the trucks.\r\n"
    "name=Destination\r\nname=Halfway\r\nname=Ambush 2\r\nname=Ambush 3\r\nname=Convoy\r\nname=Ambush 1\r\nname=Ambush 4\r\n"
    "do=message 0 0 0 The convoy leaves in 45 seconds. Drive ahead and clear the way!\r\n"
    "do=objective_add 2 0 0 Bring Convoy safely to Destination\r\ndo=message 0 0 0 The convoy is on its way.\r\nname=Defeat 2\r\n"
    "do=message 0 0 0 Half of the way is done. Stay close to the trucks!\r\ndo=message 0 0 0 Enemies from the side!\r\n"
    "name=New mission\r\nname=Hold a position: \r\n"
    "text=The enemy wants your position and attacks again and again. Hold out until the time is up.\r\nname=Attack 1\r\n"
    "name=Attack 2\r\nname=Attack 3\r\nname=Attack 4\r\nname=Attack 5\r\nname=Attack 6\r\nname=Attack 7\r\nname=Attack 8\r\n"
    "do=message 0 0 0 Get into position. The first attack comes in 40 seconds.\r\n"
    "do=objective_add 2 0 0 Hold Position for 12 minutes\r\ndo=message 0 0 0 Here they come! Hold the position!\r\n"
    "do=message 0 0 0 This is the last attack. Hold out!\r\nname=Supplies\r\n"
    "do=message 0 0 0 Supplies: you can order more units.\r\nname=Raid: \r\n"
    "text=Enemy guns fire at our people. Destroy them before help arrives.\r\nname=Guns 1\r\nname=Guns 2\r\nname=Guns 3\r\n"
    "name=Help\r\ndo=message 0 0 0 Well done! There are more guns, look at the map.\r\ndo=objective_add 3 0 0 Destroy: Guns 2\r\n"
    "do=objective_add 4 0 0 Destroy: Guns 3\r\ndo=message 0 0 0 Their guns have to go. Hurry, help for them is on the way!\r\n"
    "do=objective_add 2 0 0 Destroy: Guns 1\r\ndo=message 0 0 0 Help for the enemy has arrived. They are looking for you!\r\n"
    "name=Survival: \r\ntext=Wave after wave, each one stronger than the last. How long can you hold out?\r\n"
    "do=objective_add 2 0 0 Hold Position for 7 minutes\r\ndo=objective_add 2 0 0 Hold Position for 4 minutes\r\nname=Guns\r\n"
    "do=objective_add 2 0 0 Destroy: Guns\r\n"
    "name=Last push\r\nname=Tanks\r\nname=Infantry\r\nname=Enemies 1\r\nname=Small troop\r\nname=Mixed\r\nname=Helicopters\r\nname=Artillery\r\nname=Strike\r\nname=Message\r\nname=Zone 1\r\n"
    "name=Angreifen: \r\n"
    "text=Der Gegner hat sich festgesetzt. Nimm die Stellung ein und halte sie, bis sie gesichert ist. F\xC3\xBCr den Gegner ist Hilfe unterwegs.\r\n"
    "name=Start\r\nname=Stellung\r\nname=Verteidiger\r\nname=Hilfe 1\r\nname=Hilfe 2\r\nname=Hilfe 3\r\nname=Deine Truppe\r\n"
    "name=Verteidiger 1\r\nname=Verteidiger 2\r\nname=Verteidiger 3\r\nname=Verteidiger 4\r\nname=Anfang\r\n"
    "do=message 0 0 0 Da vorn hat sich der Gegner festgesetzt. Nehmt die Stellung ein!\r\n"
    "do=objective_add 2 0 0 Stellung einnehmen und 45 Sekunden halten\r\nname=Sieg\r\nname=Niederlage\r\nname=Angekommen\r\n"
    "do=message 0 0 0 Ihr seid drin! Haltet die Stellung, bis sie gesichert ist.\r\ndo=message 0 0 0 Der Gegner schickt Hilfe!\r\n"
    "name=Konvoi besch\xC3\xBCtzen: \r\n"
    "text=Ein Konvoi muss quer \xC3\xBC" "ber die Karte. Der Gegner wartet schon. Verliere nicht die H\xC3\xA4lfte der Lastwagen.\r\n"
    "name=Ankunft\r\nname=Halber Weg\r\nname=Hinterhalt 2\r\nname=Hinterhalt 3\r\nname=Konvoi\r\nname=Hinterhalt 1\r\n"
    "name=Hinterhalt 4\r\ndo=message 0 0 0 Der Konvoi f\xC3\xA4hrt in 45 Sekunden los. Fahrt voraus und macht den Weg frei!\r\n"
    "do=objective_add 2 0 0 Konvoi heil ans Ziel bringen: Ankunft\r\ndo=message 0 0 0 Der Konvoi f\xC3\xA4hrt los.\r\n"
    "name=Niederlage 2\r\ndo=message 0 0 0 Die H\xC3\xA4lfte ist geschafft. Bleibt dicht bei den Lastwagen!\r\n"
    "do=message 0 0 0 Gegner von der Seite!\r\nname=Neue Mission\r\nname=Stellung halten: \r\n"
    "text=Der Gegner will deine Stellung und greift immer wieder an. Halte durch, bis die Zeit um ist.\r\nname=Angriff 1\r\n"
    "name=Angriff 2\r\nname=Angriff 3\r\nname=Angriff 4\r\nname=Angriff 5\r\nname=Angriff 6\r\nname=Angriff 7\r\n"
    "name=Angriff 8\r\ndo=message 0 0 0 Geht in Stellung. Der erste Angriff kommt in 40 Sekunden.\r\n"
    "do=objective_add 2 0 0 Stellung halten: 12 Minuten\r\ndo=message 0 0 0 Da kommen sie! Haltet die Stellung!\r\n"
    "do=message 0 0 0 Das ist der letzte Angriff. Haltet durch!\r\nname=Nachschub\r\n"
    "do=message 0 0 0 Nachschub: Du kannst weitere Einheiten bestellen.\r\nname=\xC3\x9C" "berfall: \r\n"
    "text=Feindliche Gesch\xC3\xBCtze beschie\xC3\x9F" "en unsere Leute. Zerst\xC3\xB6re sie, bevor Hilfe kommt.\r\n"
    "name=Gesch\xC3\xBCtze 1\r\nname=Gesch\xC3\xBCtze 2\r\nname=Gesch\xC3\xBCtze 3\r\nname=Hilfe\r\n"
    "do=message 0 0 0 Gut gemacht! Es gibt noch mehr Gesch\xC3\xBCtze, schaut auf die Karte.\r\n"
    "do=objective_add 3 0 0 Gesch\xC3\xBCtze 2 zerst\xC3\xB6ren\r\ndo=objective_add 4 0 0 Gesch\xC3\xBCtze 3 zerst\xC3\xB6ren\r\n"
    "do=message 0 0 0 Die Gesch\xC3\xBCtze m\xC3\xBCssen weg. Beeilt euch, der Gegner schickt Hilfe!\r\n"
    "do=objective_add 2 0 0 Gesch\xC3\xBCtze 1 zerst\xC3\xB6ren\r\n"
    "do=message 0 0 0 Die Hilfe des Gegners ist da. Sie suchen euch!\r\nname=\xC3\x9C" "berleben: \r\n"
    "text=Welle um Welle, jede st\xC3\xA4rker als die davor. Wie lange h\xC3\xA4ltst du durch?\r\n"
    "do=objective_add 2 0 0 Stellung halten: 7 Minuten\r\ndo=objective_add 2 0 0 Stellung halten: 4 Minuten\r\n"
    "name=Gesch\xC3\xBCtze\r\ndo=objective_add 2 0 0 Gesch\xC3\xBCtze zerst\xC3\xB6ren\r\n"
    "name=Einschlag\r\nname=Nachricht\r\nname=Zone 1\r\n"
    "name=Zweiter Angriff\r\nname=Dritter Angriff\r\nname=Verst\xC3\xA4rkung\r\nname=Panzer\r\nname=Infanterie\r\nname=Hubschrauber\r\n"
    "name=Artillerie\r\nname=Kleiner Trupp\r\nname=Gemischt\r\nname=Meine Einheiten 1\r\nname=Gegner 1\r\nname=Wachen\r\nname=Besatzung\r\n"
    "; World in Conflict - WicFix mission. Plain text, no program code.\r\n[wfm]\r\nversion=1\r\nmode=story\r\nname=Stellung halten\r\nauthor=\r\n"
    "text=Der Gegner greift an. Halte die Stellung, bis Hilfe kommt.\r\nmap=seattle3\r\nteam=us\r\ndifficulty=1\r\npoints=4000\r\n"
    "income=60\r\ntacticalaid=30\r\nallunits=0\r\nallaid=0\r\n"
    "\r\n[point]\r\nid=1\r\nkind=start\r\nname=Start\r\npos=780.00 0.00 678.00\r\nradius=30.0\r\n"
    "\r\n[point]\r\nid=2\r\nkind=zone\r\nname=Stellung\r\npos=777.00 0.00 676.00\r\nradius=60.0\r\n"
    "\r\n[point]\r\nid=3\r\nkind=spawn\r\nname=Angriff 1\r\npos=786.00 0.00 1296.00\r\nradius=30.0\r\n"
    "\r\n[point]\r\nid=4\r\nkind=spawn\r\nname=Angriff 2\r\npos=786.00 0.00 222.00\r\nradius=30.0\r\n"
    "\r\n[group]\r\nid=1\r\nname=Deine Truppe\r\nside=player\r\nspawn=1\r\ntarget=0\r\norder=hold\r\nbehave=normal\r\narrive=stand\r\natstart=1\r\n"
    "unit=2 US_Squad_Infantry\r\nunit=2 US_M60A3\r\nunit=1 US_M730A2_AA\r\n"
    "\r\n[group]\r\nid=2\r\nname=Erster Angriff\r\nside=enemy\r\nspawn=3\r\ntarget=2\r\norder=attack\r\nbehave=normal\r\narrive=stand\r\natstart=0\r\n"
    "unit=2 USSR_Squad_Infantry\r\nunit=1 USSR_UAZ469\r\nunit=2 USSR_Btr80\r\nunit=1 USSR_Squad_Mechanized\r\n"
    "\r\n[group]\r\nid=3\r\nname=Panzer\r\nside=enemy\r\nspawn=4\r\ntarget=2\r\norder=attack\r\nbehave=aggressive\r\narrive=stand\r\natstart=0\r\n"
    "unit=2 USSR_T62\r\nunit=2 USSR_Bmp_3\r\nunit=1 USSR_T80U\r\nunit=2 USSR_Bmp_R\r\nunit=1 USSR_ZSU_Shilka\r\nunit=1 USSR_SA13_Gopher\r\n"
    "\r\n[group]\r\nid=4\r\nname=Letzter Ansturm\r\nside=enemy\r\nspawn=3\r\ntarget=0\r\norder=hunt\r\nbehave=aggressive\r\narrive=stand\r\natstart=0\r\n"
    "unit=1 USSR_Mi28_Havoc\r\nunit=1 USSR_AH_MI24\r\nunit=2 USSR_2S9_Anona\r\nunit=1 USSR_2S7_Pion\r\nunit=1 USSR_Engineer\r\nunit=1 USSR_Sniper\r\n"
    "unit=1 USSR_VT55\r\nunit=4 USSR_Ural_4320\r\nunit=1 USSR_Ka-25_Hormone\r\nunit=1 USSR_Mi8_Hip\r\n"
    "\r\n[trigger]\r\nid=1\r\nname=Beginn\r\nwhen=start 0 3\r\nrepeat=0\r\ndo=message 0 0 0 Haltet die Stellung! Sie kommen gleich.\r\n"
    "do=objective_add 2 0 0 Halte die Stellung\r\ndo=timer 0 0 360 \r\n"
    "\r\n[trigger]\r\nid=2\r\nname=Erster Angriff\r\nwhen=start 0 40\r\nrepeat=0\r\ndo=spawn 2 0 0 \r\n"
    "\r\n[trigger]\r\nid=3\r\nname=Panzer\r\nwhen=start 0 120\r\nrepeat=0\r\ndo=spawn 3 0 0 \r\n"
    "do=message 0 0 0 Panzer! Hier sind neue Punkte f\xC3\xBCr Verst\xC3\xA4rkung.\r\ndo=points 0 0 1500 \r\n"
    "\r\n[trigger]\r\nid=4\r\nname=Letzter Ansturm\r\nwhen=start 0 230\r\nrepeat=0\r\ndo=strike 2 0 0 \r\ndo=spawn 4 0 0 \r\n"
    "\r\n[trigger]\r\nid=5\r\nname=Wachen geschw\xC3\xA4" "cht\r\nwhen=group_below 2 50\r\nrepeat=0\r\ndo=spawn 4 0 0 \r\n"
    "\r\n[trigger]\r\nid=6\r\nname=Sieg\r\nwhen=group_dead -1 0\r\nrepeat=0\r\ndo=objective_done 1 0 0 \r\ndo=message 0 0 0 Gut gemacht!\r\ndo=win 0 0 0 \r\n"
    "\r\n[trigger]\r\nid=7\r\nname=Sieg\r\nwhen=player_holds 2 120\r\nrepeat=0\r\ndo=objective_done 1 0 0 \r\ndo=message 0 0 0 Gut gemacht!\r\ndo=win 0 0 0 \r\n"
    "\r\n[trigger]\r\nid=8\r\nname=Stellung verloren\r\nwhen=enemy_in 2 30\r\nrepeat=0\r\ndo=objective_fail 1 0 0 \r\ndo=lose 0 0 0 \r\n"
    "\r\n[trigger]\r\nid=9\r\nname=Alles verloren\r\nwhen=player_dead 0 60\r\nrepeat=0\r\ndo=lose 0 0 0 \r\n";

/* prediction */
typedef struct Cm {
    unsigned short p[NMOD][SLOTS];
    BYTE cnt[NMOD][SLOTS];
    int w[NMOD + 1][NMOD];
    unsigned h[NMOD];
    int slot[NMOD], in[NMOD], set, pr;
    unsigned c4, c8, word, prev, key, val;
    int inVal, c0;
    short stretch[4096];
} Cm;

static int Squash(int d)
{
    static const short t[33] = { 1, 2, 3, 6, 10, 16, 27, 45, 73, 120, 194, 310, 488, 747, 1101, 1546, 2047, 2549, 2994, 3348, 3607,
                                 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4094 };
    int w = d & 127;
    if (d > 2047)
        return 4095;
    if (d < -2047)
        return 0;
    d = (d >> 7) + 16;
    return (t[d] * (128 - w) + t[d + 1] * w + 64) >> 7;
}

static unsigned Hash(unsigned a, unsigned b)
{
    a = (a ^ (b + 0x9E3779B9u + (a << 6) + (a >> 2))) * 0x2545F491u;
    return a ^ (a >> 15);
}

static void Contexts(Cm *m)
{
    m->h[0] = Hash(1, m->c4 & 0xFF);
    m->h[1] = Hash(2, m->c4 & 0xFFFF);
    m->h[2] = Hash(3, m->c4 & 0xFFFFFF);
    m->h[3] = Hash(4, m->c4);
    m->h[4] = Hash(Hash(5, m->c4), m->c8 & 0xFFFF);
    m->h[5] = Hash(Hash(6, m->word), m->prev);
    m->h[6] = Hash(Hash(7, m->key), m->inVal ? m->val : 0);
    m->h[7] = Hash(Hash(8, m->key), m->c4 & 0xFFFF);
}

static void Predict(Cm *m)
{
    static const BYTE k_conf[17] = { 0, 12, 16, 19, 21, 22, 23, 24, 25, 26, 26, 27, 27, 28, 28, 28, 28 };   /* 16 = take it as it is */
    __int64 dot = 0;
    int i, d;
    m->set = 0;
    for (i = 0; i < NMOD; i++) {
        unsigned s = (m->h[i] + (unsigned)m->c0 * 0x9E35u) * 0x2C1B3C6Du;
        int n;
        s = (s ^ (s >> 12)) >> 16;
        m->slot[i] = (int)s;
        n = m->cnt[i][s];
        m->in[i] = m->stretch[m->p[i][s] >> 4] * k_conf[n > 16 ? 16 : n] / 16;
        if (n && i < 5)
            m->set = i + 1;
    }
    for (i = 0; i < NMOD; i++)
        dot += (__int64)m->in[i] * m->w[m->set][i];
    d = dot > ((__int64)2047 << 16) ? 2047 : dot < -((__int64)2047 << 16) ? -2047 : (int)(dot >> 16);
    d = Squash(d);
    m->pr = d < 1 ? 1 : d > 4095 ? 4095 : d;
}

static void Learn(Cm *m, int bit)
{
    int i, err = ((bit << 12) - m->pr) * 10;
    for (i = 0; i < NMOD; i++) {
        int s = m->slot[i], n = m->cnt[i][s], p = m->p[i][s], w;
        p += ((bit ? 65535 : 0) - p) * 2 / (2 * n + 3);
        m->p[i][s] = (unsigned short)(p < 32 ? 32 : p > 65503 ? 65503 : p);
        if (n < 30)
            m->cnt[i][s]++;
        w = m->w[m->set][i] + ((m->in[i] * err + 0x8000) >> 16);
        m->w[m->set][i] = w < -(1 << 20) ? -(1 << 20) : w > (1 << 20) ? 1 << 20 : w;
    }
    m->c0 = m->c0 << 1 | bit;
    if (m->c0 >= 256) {
        unsigned c = m->c0 & 0xFF;
        m->c0 = 1;
        m->c8 = m->c8 << 8 | m->c4 >> 24;
        m->c4 = m->c4 << 8 | c;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80 || c == '_')
            m->word = Hash(m->word, c);
        else if (m->word) {
            m->prev = m->word;
            m->word = 0;
        }
        if (c == '\n') {
            m->key = 0;
            m->val = 0;
            m->inVal = 0;
        } else if (c == '=' && !m->inVal)
            m->inVal = 1;
        else if (m->inVal)
            m->val = Hash(m->val, c);
        else
            m->key = Hash(m->key, c);
        Contexts(m);
    }
}

static Cm *CmNew(void)
{
    Cm *m = (Cm *)calloc(1, sizeof(Cm));
    int i, k, x, pi = 0;
    if (!m)
        return NULL;
    for (x = -2047; x <= 2047; x++) {
        int v = Squash(x);
        for (i = pi; i <= v; i++)
            m->stretch[i] = (short)x;
        pi = v + 1;
    }
    for (; pi < 4096; pi++)
        m->stretch[pi] = 2047;
    for (i = 0; i < NMOD; i++)
        for (k = 0; k < SLOTS; k++)
            m->p[i][k] = 32768;
    for (k = 0; k <= NMOD; k++)
        for (i = 0; i < NMOD; i++)
            m->w[k][i] = 20000;
    m->c0 = 1;
    Contexts(m);
    for (i = 0; k_sample[i]; i++)
        for (k = 7; k >= 0; k--) {
            Predict(m);
            Learn(m, ((BYTE)k_sample[i] >> k) & 1);
        }
    return m;
}

static DWORD Crc(const BYTE *p, int n)
{
    DWORD c = 0xFFFFFFFF;
    int k;
    while (n-- > 0) {
        c ^= *p++;
        for (k = 0; k < 8; k++)
            c = c >> 1 ^ (0xEDB88320 & (0u - (c & 1)));
    }
    return ~c;
}

/* code */
int Share_Encode(const char *txt, int len, char **code)
{
    Cm *m;
    BYTE *b;
    char *o;
    DWORD x1 = 0, x2 = 0xFFFFFFFF, crc;
    int i, k, n = HEAD, cap = len + len / 8 + 64, bits, v, at;
    *code = NULL;
    if (!txt || len <= 0 || len > SH_MAXTEXT)
        return 0;
    m = CmNew();
    b = (BYTE *)malloc(cap);
    if (!m || !b) {
        free(m);
        free(b);
        return 0;
    }
    for (i = 0; i < len && n < cap - 16; i++)
        for (k = 7; k >= 0; k--) {
            int bit = ((BYTE)txt[i] >> k) & 1;
            DWORD mid;
            Predict(m);
            mid = x1 + (DWORD)(((unsigned __int64)(x2 - x1) * m->pr) >> 12);
            if (bit)
                x2 = mid;
            else
                x1 = mid + 1;
            while (!((x1 ^ x2) >> 24) && n < cap - 8) {
                b[n++] = (BYTE)(x2 >> 24);
                x1 <<= 8;
                x2 = x2 << 8 | 255;
            }
            Learn(m, bit);
        }
    free(m);
    if (i < len) {                      /* cannot get smaller */
        free(b);
        return 0;
    }
    b[n++] = (BYTE)((x1 + 0x00FFFFFF) >> 24);
    crc = Crc((const BYTE *)txt, len);
    k = n - HEAD;
    b[0] = (BYTE)(len >> 16);
    b[1] = (BYTE)(len >> 8);
    b[2] = (BYTE)len;
    b[3] = (BYTE)(k >> 16);
    b[4] = (BYTE)(k >> 8);
    b[5] = (BYTE)k;
    memcpy(b + 6, &crc, 4);
    o = (char *)malloc((size_t)n * 4 / 3 + 16);
    if (!o) {
        free(b);
        return 0;
    }
    memcpy(o, "WIC1-", 5);
    at = 5;
    for (i = v = bits = 0; i < n; i++) {
        v = v << 8 | b[i];
        for (bits += 8; bits >= 6; bits -= 6)
            o[at++] = k_abc[(v >> (bits - 6)) & 63];
        v &= 0xFF;
    }
    if (bits)
        o[at++] = k_abc[(v << (6 - bits)) & 63];
    o[at] = 0;
    free(b);
    *code = o;
    return at;
}

static int Six(wchar_t c)
{
    const char *p = c && c < 128 ? strchr(k_abc, (char)c) : NULL;
    return p ? (int)(p - k_abc) : -1;
}

static int Space(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == 0xA0 || c == 0x200B || c == 0xFEFF; }

/* bytes of the code from text on; skips line breaks */
static int Bytes(const wchar_t *s, BYTE *out, int want)
{
    int n = 0, bits = 0, v = 0, c;
    for (; *s && n < want; s++) {
        if (Space(*s))
            continue;
        c = Six(*s);
        if (c < 0)
            break;
        v = v << 6 | c;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[n++] = (BYTE)(v >> bits);
            v &= (1 << bits) - 1;
        }
    }
    return n;
}

/* one code, from the letters behind "WIC1-" on */
static int DecodeAt(const wchar_t *p, char **txt, int *len, int *work)
{
    BYTE head[HEAD], *b;
    char *o;
    Cm *m;
    DWORD x1 = 0, x2 = 0xFFFFFFFF, x = 0, crc;
    int i, k, n, raw, pack;
    if (Bytes(p, head, HEAD) < HEAD)
        return SH_BROKEN;
    raw = head[0] << 16 | head[1] << 8 | head[2];
    pack = head[3] << 16 | head[4] << 8 | head[5];
    memcpy(&crc, head + 6, 4);
    if (raw < 1 || raw > SH_MAXTEXT || pack < 1 || pack > SH_MAXTEXT + SH_MAXTEXT / 8 + 64)
        return SH_BROKEN;
    *work = 1;
    b = (BYTE *)malloc((size_t)HEAD + pack);
    o = (char *)malloc((size_t)raw + 1);
    m = CmNew();
    if (!b || !o || !m) {
        free(b);
        free(o);
        free(m);
        return SH_NOMEM;
    }
    n = Bytes(p, b, HEAD + pack);
    if (n == HEAD + pack) {
        int at = HEAD;
#define NEXT (at < n ? b[at++] : 0)
        for (i = 0; i < 4; i++)
            x = x << 8 | NEXT;
        for (i = 0; i < raw; i++) {
            int c = 0;
            for (k = 0; k < 8; k++) {
                DWORD mid;
                int bit;
                Predict(m);
                mid = x1 + (DWORD)(((unsigned __int64)(x2 - x1) * m->pr) >> 12);
                bit = x <= mid;
                if (bit)
                    x2 = mid;
                else
                    x1 = mid + 1;
                while (!((x1 ^ x2) >> 24)) {
                    x1 <<= 8;
                    x2 = x2 << 8 | 255;
                    x = x << 8 | NEXT;
                }
                Learn(m, bit);
                c = c << 1 | bit;
            }
            o[i] = (char)c;
        }
#undef NEXT
        o[raw] = 0;
    }
    free(m);
    free(b);
    if (n < HEAD + pack || Crc((const BYTE *)o, raw) != crc) {
        free(o);
        return SH_BROKEN;
    }
    *txt = o;
    *len = raw;
    return SH_OK;
}

int Share_Decode(const wchar_t *text, char **txt, int *len)
{
    const wchar_t *p;
    int newer = 0, tries = 0, work, r, res = SH_NOCODE;
    *txt = NULL;
    *len = 0;
    for (p = text; p && (p = wcsstr(p, L"WIC")) != NULL; p += 3) {
        if (p[3] == L'1' && p[4] == L'-') {
            work = 0;
            r = DecodeAt(p + 5, txt, len, &work);
            if (r == SH_OK || r == SH_NOMEM)
                return r;
            res = SH_BROKEN;
            tries += work;
            if (tries >= 8)
                break;
        }
        newer |= p[3] >= L'2' && p[3] <= L'9' && p[4] == L'-' && Six(p[5]) >= 0 && Six(p[6]) >= 0;
    }
    return res == SH_NOCODE && newer ? SH_NEWER : res;
}

/* short codes: the bytes and their CRC-32, nothing packed */
int Share_Pack(const char *tag, const BYTE *data, int n, char *out, int cap)
{
    BYTE b[128];
    DWORD crc;
    int i, v = 0, bits = 0, at = (int)strlen(tag);
    if (n < 1 || n > (int)sizeof(b) - 4 || at + (n + 4) * 4 / 3 + 3 > cap)
        return 0;
    memcpy(b, data, n);
    crc = Crc(data, n);
    memcpy(b + n, &crc, 4);
    memcpy(out, tag, at);
    for (i = 0; i < n + 4; i++) {
        v = v << 8 | b[i];
        for (bits += 8; bits >= 6; bits -= 6)
            out[at++] = k_abc[(v >> (bits - 6)) & 63];
        v &= 0xFF;
    }
    if (bits)
        out[at++] = k_abc[(v << (6 - bits)) & 63];
    out[at] = 0;
    return at;
}

int Share_Unpack(const char *tag, const wchar_t *text, BYTE *out, int n)
{
    BYTE b[128];
    wchar_t w[16];
    const wchar_t *p;
    DWORD crc;
    int i, len = (int)strlen(tag), res = SH_NOCODE, newer = 0;
    if (len < 3 || len > 15 || n < 1 || n > (int)sizeof(b) - 4)
        return SH_BROKEN;
    for (i = 0; i <= len; i++)
        w[i] = (BYTE)tag[i];
    w[len - 2] = 0;                         /* without the version */
    for (p = text; p && (p = wcsstr(p, w)) != NULL; p += len - 2) {
        if (p[len - 2] > (wchar_t)tag[len - 2] && p[len - 2] <= L'9' && p[len - 1] == L'-')
            newer = 1;
        if (p[len - 2] != (wchar_t)tag[len - 2] || p[len - 1] != L'-')
            continue;
        res = SH_BROKEN;
        if (Bytes(p + len, b, n + 4) < n + 4)
            continue;
        memcpy(&crc, b + n, 4);
        if (crc != Crc(b, n))
            continue;
        memcpy(out, b, n);
        return SH_OK;
    }
    return res == SH_NOCODE && newer ? SH_NEWER : res;
}

/* clipboard, folder */
static int ClipOpen(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        if (OpenClipboard(NULL))
            return 1;
        Sleep(8);
    }
    return 0;
}

int Clip_Set(const char *ascii)
{
    size_t i, n = strlen(ascii) + 1;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n * sizeof(wchar_t));
    wchar_t *w = h ? (wchar_t *)GlobalLock(h) : NULL;
    if (!w) {
        if (h)
            GlobalFree(h);
        return 0;
    }
    for (i = 0; i < n; i++)
        w[i] = (BYTE)ascii[i];
    GlobalUnlock(h);
    if (!ClipOpen()) {
        GlobalFree(h);
        return 0;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, h)) {
        GlobalFree(h);
        h = NULL;
    }
    CloseClipboard();
    return h != NULL;
}

wchar_t *Clip_Get(void)
{
    wchar_t *o = NULL;
    HANDLE h;
    if (!ClipOpen())
        return NULL;
    h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        size_t n = GlobalSize(h) / sizeof(wchar_t);
        const wchar_t *w = (const wchar_t *)GlobalLock(h);
        if (w && n) {
            n = min(n, (size_t)1 << 20);
            o = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
            if (o) {
                memcpy(o, w, n * sizeof(wchar_t));
                o[n] = 0;
            }
        }
        if (w)
            GlobalUnlock(h);
    }
    CloseClipboard();
    return o;
}

/* A started process instead of ShellExecute */
int Folder_Open(const wchar_t *dir, const wchar_t *file)
{
    wchar_t cmd[MAX_PATH * 2 + 32], win[MAX_PATH];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    if (!GetWindowsDirectoryW(win, MAX_PATH - 16))
        return 0;
    lstrcatW(win, L"\\explorer.exe");
    if (file)
        _snwprintf(cmd, MAX_PATH * 2 + 31, L"explorer.exe /select,\"%s\"", file);
    else
        _snwprintf(cmd, MAX_PATH * 2 + 31, L"explorer.exe \"%s\"", dir);
    cmd[MAX_PATH * 2 + 31] = 0;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    AllowSetForegroundWindow(ASFW_ANY);
    if (!CreateProcessW(win, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        Log("Explorer could not be started (error %lu)", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
