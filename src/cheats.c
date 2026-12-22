/* menu, input and most of the cheats */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <wchar.h>
#include "cheatmod.h"
#include "ui.h"
#include "wskit.h"
#include "settings.h"
#include "pyrun.h"
#include "gametext.h"
#include "world.h"
#include "mapstart.h"
#include "mission.h"
#include "share.h"
#include "coop.h"

/* game addresses (wic.exe 1.0.1.1; shared ones in cheatmod.h) */
#define VT_EXG_GAME   0x00D78F6C
#define VT_EXP_PLAYER 0x00D4397C
#define VT_EXG_SUPPORT 0x00D83BD0
#define FN_GAMEOVER   0x00714040   /* WICG_GameMode::GameOver */
#define VT_RH         0x00D4B0CC
#define FN_MENUREFRESH 0x009395A0  /* EXP_Player vt+0x3DC */
typedef void(__fastcall *MenuRefresh_t)(DWORD self, DWORD unusedEdx);
/* mouse */
#define G_HWND        0x00E1470C   /* game main window */
#define G_CURSOR      0x00E30B60   /* EXP_Cursor* (myGuiMouse) */
#define VT_CURSOR     0x00D442E8
#define G_NEWMOUSE    0x00E1F2BB   /* byte: 1 = Windows cursor */
/* LAN game against bots */
#define VT_EXG_PLAYER 0x00D7AC5C   /* EXG_Player, server player (ctor 0x73F290) */
#define VT_AIPLAYER   0x00D66844
#define VT_CLIENTFAC  0x00D737C8   /* WICR_ClientFactory (ctor 0x772970) */
#define G_CLIENTFAC   0x00E30DA8
#define G_MGSERVER    0x00E30D2F
#define G_MGMSG       0x00E30D40
#define P_MP          0x11418      /* byte EXP_Player */
/* main menu + text fields */
#define G_APP         0x00E1E664
#define G_APP2        0x00E0E2F0
#define APP_ROOT      0x5A4        /* the GUI root */
#define APP_STATE     0x10E8       /* EX_AppState* */
#define APP_EVENT     0x10F4       /* EX_AppStateNavigator */
#define VT_IDLESTATE  0x00CFBA78
#define VT_MG_GUI     0x00D31F94
#define VT_TEXTINPUT  0x00D325AC   /* MG_TextInput: +0x14 parent widget */

/* menu entries + settings */
/* Built-in items */
enum { C_AP, C_TA, C_GOD, C_DROP, C_NOCD, C_SPEED, C_PAUSE, C_STATUS, C_WIN, C_TAVAL,
       C_SPDOWN, C_SPUP, C_SPNORM,
       C_COUNT };

/* 0.1x / 0.25x slow motion */
static const float k_speeds[] = { 0.1f, 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f };
static const wchar_t *const k_speedNames[][2] = {
    { L"0.1x", L"0,1x" }, { L"0.25x", L"0,25x" }, { L"0.5x", L"0,5x" }, { L"1x (normal)", L"1x (normal)" },
    { L"1.5x", L"1,5x" }, { L"2x", L"2x" }, { L"3x", L"3x" }, { L"4x", L"4x" } };
#define NSPEED  8
#define SPEED_NORMAL 3
/* steps of the slider for the tactical aid points */
static const int k_taSteps[] = { 10, 20, 30, 50, 75, 100, 150, 200, 300, 500, 750, 999 };
#define NTASTEP 12
static const wchar_t *const k_taNames[NTASTEP][2] = {
    { L"10", L"10" }, { L"20", L"20" }, { L"30", L"30" }, { L"50", L"50" }, { L"75", L"75" }, { L"100", L"100" }, { L"150", L"150" },
    { L"200", L"200" }, { L"300", L"300" }, { L"500", L"500" }, { L"750", L"750" }, { L"999", L"999" } };

/* LAN game against bots: every built-in item also works there (CF_MPOK) */
#define MPOK_REST NULL, NULL, NULL, NULL, NULL, CF_MPOK
static const CheatItem k_core[C_COUNT] = {
    { "FreeReinforcements",    { L"Free reinforcements",              L"Verstärkung kostenlos" },                  CG_POINTS, CK_TOGGLE, NULL, 0, MPOK_REST },
    { "TacticalAidPoints",     { L"Tactical aid points at %d",        L"Hilfspunkte auf %d" },                     CG_POINTS, CK_TOGGLE, NULL, 0, MPOK_REST },
    { "Invulnerable",          { L"Own units invulnerable",           L"Eigene Einheiten unverwundbar" },          CG_UNITS,  CK_TOGGLE, NULL, 0, MPOK_REST },
    { "InstantReinforcements", { L"Reinforcements arrive instantly",  L"Verstärkung kommt sofort" },               CG_UNITS,  CK_TOGGLE, NULL, 0, MPOK_REST },
    { "NoCooldowns",           { L"No cooldowns",                     L"Keine Abklingzeiten" },                    CG_COMBAT, CK_TOGGLE, NULL, 0, MPOK_REST },
    { "GameSpeed",             { L"Game speed",                       L"Spieltempo" },                             CG_GAME,   CK_CHOICE, k_speedNames, NSPEED, MPOK_REST },
    /* tactical pause */
    { NULL,                    { L"Tactical pause",                   L"Taktische Pause" },                        CG_GAME,   CK_TOGGLE,
      NULL, 0, MPOK_REST, "TacticalPauseKey", 0x19, { L"PAUSE", L"PAUSE" } },
    { "StatusLine",            { L"Status line while the menu is closed", L"Statuszeile bei geschlossenem Menü" }, CG_GAME,   CK_TOGGLE, NULL, 0, MPOK_REST },
    { NULL,                    { L"Win mission",                      L"Mission gewinnen" },                       CG_GAME,   CK_ACTION, NULL, 0,
      NULL, NULL, NULL, NULL, NULL, CF_MPOK | CF_CONFIRM | CF_CLOSEMENU },
    { "TacticalAidPointsValue", { L"Tactical aid points: amount",     L"Höhe der Hilfspunkte" },                   CG_POINTS, CK_CHOICE, k_taNames, NTASTEP, MPOK_REST },
    { NULL,                    { L"Game slower",                      L"Spiel langsamer" },                        CG_GAME,   CK_ACTION, NULL, 0, MPOK_REST, "SpeedDownKey", 0 },
    { NULL,                    { L"Game faster",                      L"Spiel schneller" },                        CG_GAME,   CK_ACTION, NULL, 0, MPOK_REST, "SpeedUpKey", 0 },
    { NULL,                    { L"Normal game speed",                L"Normales Spieltempo" },                    CG_GAME,   CK_ACTION, NULL, 0, MPOK_REST, "SpeedNormalKey", 0 },
};

enum { H_ORDER, H_CHOICE, H_PROTECT, H_VALUES, H_EFFECT, H_OWN, H_ENEMY, H_CHALLENGE, H_MAP, H_FLOW, H_SAVE, H_OTHER, H_COUNT };
static const wchar_t *const k_heads[H_COUNT][2] = {
    { L"Ordering", L"Bestellen" },          { L"Selection", L"Auswahl" },
    { L"Protection", L"Schutz" },           { L"Values", L"Werte" },
    { L"Points and effect", L"Punkte und Wirkung" },
    { L"Own side", L"Eigene Seite" },       { L"Enemies", L"Gegner" },
    { L"Challenge", L"Herausforderung" },
    { L"Map and camera", L"Karte und Kamera" }, { L"Pace", L"Ablauf" },
    { L"Saved games", L"Spielstand" },      { L"More", L"Weiteres" },
};
typedef struct {
    const char *key;
    const wchar_t *enLabel;
    const char *id;
    BYTE page, head;
    BYTE slider;
    BYTE fair;              /* 1 = no advantage */
    const wchar_t *label[2], *full[2];
    const wchar_t *button[2];           /* CK_ACTION: caption */
    const wchar_t *desc[2], *risk[2];
} Place;
static const Place k_place[] = {
    { "FreeReinforcements", NULL, "FreeReinforcements", PG_REINF, H_ORDER, 0, 0,
      { L"Reinforcements for free", L"Verstärkung kostenlos" }, { NULL, NULL }, { NULL, NULL },
      { L"Orders in the reinforcement menu cost no points.", L"Bestellungen im Verstärkungsmenü kosten keine Punkte." },
      { L"Switching empties the current order cart.", L"Umschalten leert den aktuellen Bestell-Warenkorb." } },
    { "InstantReinforcements", NULL, "InstantReinforcements", PG_REINF, H_ORDER, 0, 0,
      { L"Reinforcements arrive at once", L"Verstärkung kommt sofort" }, { NULL, NULL }, { NULL, NULL },
      { L"Ordered units land after about 1 second, without the long flight in.",
        L"Bestellte Einheiten landen nach etwa 1 Sekunde, ohne langen Anflug." }, { NULL, NULL } },
    { "NoUnitLimits", NULL, "NoUnitLimits", PG_REINF, H_ORDER, 0, 0,
      { L"No unit limits", L"Keine Einheiten-Limits" }, { NULL, NULL }, { NULL, NULL },
      { L"Order units the mission limits (e.g. 2x M270) as often as you like.",
        L"Einheiten, die die Mission begrenzt (z. B. 2x M270), beliebig oft bestellen." }, { NULL, NULL } },
    { "AllUnits", NULL, "AllUnits", PG_REINF, H_CHOICE, 0, 0,
      { L"All units (like multiplayer)", L"Alle Einheiten (wie Mehrspieler)" }, { NULL, NULL }, { NULL, NULL },
      { L"All unit types of your side in the reinforcement menu, each in its tab.",
        L"Alle Einheitentypen deiner Seite im Verstärkungsmenü, jede im passenden Reiter." },
      { L"Units the mission never uses are untested.", L"Einheiten, die die Mission nicht vorsieht, sind ungetestet." } },
    { "DropZoneAnywhere", NULL, "DropZoneAnywhere", PG_REINF, H_CHOICE, 0, 0,
      { L"Drop zone anywhere", L"Absetzzone überall" }, { NULL, NULL }, { NULL, NULL },
      { L"Drop reinforcements anywhere on the map, not only in the drop zone.",
        L"Verstärkung überall auf der Karte absetzen, nicht nur in der Absetzzone." }, { NULL, NULL } },
    { "ReinforcementMenuAlways", NULL, "ReinforcementMenuAlways", PG_REINF, H_CHOICE, 0, 0,
      { L"Reinforcement menu always available", L"Verstärkungsmenü immer verfügbar" }, { NULL, NULL }, { NULL, NULL },
      { L"Reinforcement menu also where the mission hides or switches it off.",
        L"Verstärkungsmenü auch dort, wo die Mission es ausblendet oder abschaltet." }, { NULL, NULL } },

    { "Invulnerable", NULL, "Invulnerable", PG_UNITS, H_PROTECT, 0, 0,
      { L"Invulnerable", L"Unverwundbar" }, { L"Own units invulnerable", L"Eigene Einheiten unverwundbar" }, { NULL, NULL },
      { L"Your units take no damage.", L"Deine Einheiten nehmen keinen Schaden." }, { NULL, NULL } },
    { "DamageTaken", NULL, "DamageTaken", PG_UNITS, H_PROTECT, 0, 0,
      { L"Damage taken", L"Erlittener Schaden" }, { L"Damage taken by own units", L"Erlittener Schaden eigener Einheiten" }, { NULL, NULL },
      { L"Damage to your units is divided: 1/2, 1/4 or 1/10.", L"Schaden an deinen Einheiten wird geteilt: 1/2, 1/4 oder 1/10." },
      { NULL, NULL } },
    { NULL, L"Heal/repair all own units", "Heal", PG_UNITS, H_PROTECT, 0, 0,
      { L"Heal and repair all", L"Alle heilen und reparieren" }, { L"Heal and repair all own units", L"Eigene Einheiten heilen und reparieren" },
      { L"Run", L"Ausführen" },
      { L"Heals or repairs all your units to full strength right away.",
        L"Heilt bzw. repariert sofort alle deine Einheiten auf volle Stärke." }, { NULL, NULL } },
    { "SelfRepair", NULL, "SelfRepair", PG_UNITS, H_PROTECT, 0, 0,
      { L"Self-repair", L"Selbstreparatur" }, { L"Self-repair of own units", L"Selbstreparatur eigener Einheiten" }, { NULL, NULL },
      { L"Your units slowly recover after 8 seconds without a hit; fallen soldiers do not come back.",
        L"Deine Einheiten erholen sich langsam, wenn sie 8 Sekunden nicht getroffen wurden; gefallene Soldaten kommen nicht zurück." },
      { NULL, NULL } },
    { "MaxVeterancy", NULL, "MaxVeterancy", PG_UNITS, H_VALUES, 0, 0,
      { L"Highest veterancy", L"Höchste Erfahrungsstufe" }, { L"Own units: highest veterancy", L"Eigene Einheiten: höchste Erfahrung" }, { NULL, NULL },
      { L"All your units get the highest veterancy level, new ones too.",
        L"Alle deine Einheiten erhalten die höchste Erfahrungsstufe, auch neue." }, { NULL, NULL } },
    { "UnitRange", NULL, "UnitRange", PG_UNITS, H_VALUES, 0, 0,
      { L"Weapon range", L"Waffenreichweite" }, { L"Own units: weapon range", L"Waffenreichweite eigener Einheiten" }, { NULL, NULL },
      { L"Weapon range of your units: 1.25x, 1.5x or 2x.", L"Waffenreichweite deiner Einheiten: 1,25x, 1,5x oder 2x." },
      { NULL, NULL } },
    { "UnitViewRange", NULL, "UnitViewRange", PG_UNITS, H_VALUES, 0, 0,
      { L"View range", L"Sichtweite" }, { L"Own units: view range", L"Sichtweite eigener Einheiten" }, { NULL, NULL },
      { L"View range of your units: 1.25x, 1.5x or 2x.", L"Sichtweite deiner Einheiten: 1,25x, 1,5x oder 2x." }, { NULL, NULL } },
    { "UnitFireRate", NULL, "UnitFireRate", PG_UNITS, H_VALUES, 0, 0,
      { L"Fire rate", L"Feuerrate" }, { L"Own units: fire rate", L"Feuerrate eigener Einheiten" }, { NULL, NULL },
      { L"Your units fire 1.5, 2 or 3 times as fast.", L"Deine Einheiten feuern 1,5-, 2- oder 3-mal so schnell." }, { NULL, NULL } },
    { "UnitSpeed", NULL, "UnitSpeed", PG_UNITS, H_VALUES, 0, 0,
      { L"Speed", L"Geschwindigkeit" }, { L"Own units: speed", L"Geschwindigkeit eigener Einheiten" }, { NULL, NULL },
      { L"Your units move 1.25, 1.5 or 2 times as fast.", L"Deine Einheiten bewegen sich 1,25-, 1,5- oder 2-mal so schnell." },
      { NULL, NULL } },

    { "TacticalAidPoints", NULL, "TacticalAidPoints", PG_TA, H_EFFECT, 0, 0,
      { L"Tactical aid points at %d", L"Hilfspunkte auf %d" }, { NULL, NULL }, { NULL, NULL },
      { L"Keeps your tactical aid points at %d.", L"Hält deine Hilfspunkte ständig auf %d." }, { NULL, NULL } },
    { "TacticalAidPointsValue", NULL, "TacticalAidPointsValue", PG_TA, H_EFFECT, 1, 2,
      { L"Amount of points", L"Höhe der Hilfspunkte" }, { L"Tactical aid points: amount", L"Höhe der Hilfspunkte" }, { NULL, NULL },
      { L"That many tactical aid points the switch above keeps ready.", L"So viele Hilfspunkte hält der Schalter darüber bereit." },
      { NULL, NULL } },
    { "InstantTacticalAid", NULL, "InstantTacticalAid", PG_TA, H_EFFECT, 0, 0,
      { L"Hits at once", L"Schlagen sofort ein" }, { L"Tactical aid hits at once", L"Hilfswaffen schlagen sofort ein" }, { NULL, NULL },
      { L"Your tactical aid hits without the waiting time; waves keep their spacing.",
        L"Deine Hilfswaffen schlagen ohne Vorlaufzeit ein; Wellen behalten ihren Abstand." }, { NULL, NULL } },
    { "AllTacticalAid", NULL, "AllTacticalAid", PG_TA, H_CHOICE, 0, 0,
      { L"Unlock all tactical aid", L"Alle Hilfswaffen freischalten" }, { NULL, NULL }, { NULL, NULL },
      { L"All tactical aid of your side, also what the mission does not offer.",
        L"Alle Hilfswaffen deiner Seite, auch wenn die Mission sie nicht vorsieht." }, { NULL, NULL } },
    { "TacticalAidTabs", NULL, "TacticalAidTabs", PG_TA, H_CHOICE, 0, 0,
      { L"Show all three tabs", L"Alle drei Reiter zeigen" }, { L"Tactical aid: all three tabs", L"Hilfswaffen: alle drei Reiter" }, { NULL, NULL },
      { L"Like in multiplayer: up to 30 instead of 10 entries.", L"Wie im Mehrspieler: bis zu 30 statt 10 Einträge." }, { NULL, NULL } },
    { "TacticalAidMenuAlways", NULL, "TacticalAidMenuAlways", PG_TA, H_CHOICE, 0, 0,
      { L"Tactical aid menu always available", L"Hilfswaffen-Menü immer verfügbar" }, { NULL, NULL }, { NULL, NULL },
      { L"Tactical aid menu also where the mission hides it (e.g. tutorials).",
        L"Hilfswaffen-Menü auch dort, wo die Mission es ausblendet (z. B. Tutorial)." }, { NULL, NULL } },

    { "NoCooldowns", NULL, "NoCooldowns", PG_COMBAT, H_OWN, 0, 0,
      { L"No cooldowns", L"Keine Abklingzeiten" }, { NULL, NULL }, { NULL, NULL },
      { L"Unit abilities and tactical aid are ready again right away.",
        L"Fähigkeiten der Einheiten und Hilfswaffen sind sofort wieder bereit." }, { NULL, NULL } },
    { "DamageMultiplier", NULL, "DamageMultiplier", PG_COMBAT, H_OWN, 0, 0,
      { L"Damage of own units", L"Schaden eigener Einheiten" }, { NULL, NULL }, { NULL, NULL },
      { L"Your units deal 2, 3, 5 or 10 times the damage.", L"Deine Einheiten richten 2-, 3-, 5- oder 10-fachen Schaden an." },
      { NULL, NULL } },
    { "OneHitKills", NULL, "OneHitKills", PG_COMBAT, H_OWN, 0, 0,
      { L"Enemies die from one hit", L"Gegner sterben mit einem Treffer" }, { NULL, NULL }, { NULL, NULL },
      { L"Every hit by your units destroys enemy units.", L"Jeder Treffer deiner Einheiten zerstört gegnerische Einheiten." },
      { NULL, NULL } },
    { "AllyProtection", NULL, "AllyProtection", PG_COMBAT, H_OWN, 0, 0,
      { L"Damage to allied units", L"Schaden an Verbündeten" }, { NULL, NULL }, { NULL, NULL },
      { L"The computer's units on your side take half the damage or none, so that escort missions do not fail because of them.",
        L"Einheiten des Computers auf deiner Seite nehmen halben oder keinen Schaden, damit Begleit-Missionen nicht an ihnen scheitern." },
      { L"With none, a mission in which an ally has to fall can get stuck.",
        L"Bei \"keiner\" kann eine Mission hängen, in der ein Verbündeter fallen muss." } },
    { "EnemySpeed", NULL, "EnemySpeed", PG_COMBAT, H_ENEMY, 0, 0,
      { L"Slow enemies down", L"Gegner langsamer" }, { NULL, NULL }, { NULL, NULL },
      { L"Enemy units move slower: 0.75x, 0.5x or 0.25x.", L"Gegnerische Einheiten bewegen sich langsamer: 0,75x, 0,5x oder 0,25x." },
      { NULL, NULL } },
    { NULL, L"Freeze enemies (can block missions!)", "FreezeEnemies", PG_COMBAT, H_ENEMY, 0, 0,
      { L"Freeze enemies", L"Gegner einfrieren" }, { NULL, NULL }, { NULL, NULL },
      { L"Enemy units stand still. Not saved.", L"Gegnerische Einheiten bleiben stehen. Wird nicht gespeichert." },
      { L"Careful: mission scripts can get stuck.", L"Achtung: Missions-Skripte können hängen bleiben." } },
    { "EnemyDamage", NULL, "EnemyDamage", PG_COMBAT, H_CHALLENGE, 0, 1,
      { L"Enemies hit harder", L"Gegner treffen härter" }, { NULL, NULL }, { NULL, NULL },
      { L"Enemy units do 1.25, 1.5 or 2 times the damage to your units.",
        L"Gegnerische Einheiten richten bei deinen 1,25-, 1,5- oder 2-fachen Schaden an." }, { NULL, NULL } },
    { "EnemyViewRange", NULL, "EnemyViewRange", PG_COMBAT, H_CHALLENGE, 0, 1,
      { L"Enemies see farther", L"Gegner sehen weiter" }, { NULL, NULL }, { NULL, NULL },
      { L"Enemy units notice yours from 1.25 or 1.5 times the distance.",
        L"Gegnerische Einheiten entdecken deine aus 1,25- oder 1,5-facher Entfernung." }, { NULL, NULL } },

    { "RevealMap", NULL, "RevealMap", PG_VIEW, H_MAP, 0, 0,
      { L"Reveal map", L"Karte aufdecken" }, { NULL, NULL }, { NULL, NULL },
      { L"Shows all units on the map. AI and scripts still use the real sight.",
        L"Zeigt alle Einheiten auf der Karte. KI und Skripte sehen weiter normal." }, { NULL, NULL } },
    { "CameraZoom", NULL, "CameraZoom", PG_VIEW, H_MAP, 1, 1,
      { L"Camera zoom", L"Kamera-Zoom" }, { NULL, NULL }, { NULL, NULL },
      { L"The camera may go higher: 1.5x to 5x the normal 60 m.", L"Die Kamera darf höher: 1,5x bis 5x der normalen Höhe von 60 m." },
      { NULL, NULL } },
    { "FreeCamera", NULL, "FreeCamera", PG_VIEW, H_MAP, 0, 1,
      { L"Free camera (photo mode)", L"Freie Kamera (Fotomodus)" }, { NULL, NULL }, { NULL, NULL },
      { L"Tilt the camera further and move it past the map edge.",
        L"Kamera stärker neigen und über den Kartenrand hinaus bewegen." }, { NULL, NULL } },
    { "MissionLight", NULL, "MissionLight", PG_VIEW, H_MAP, 0, 1,
      { L"Light", L"Licht" }, { L"Map lighting", L"Licht der Karte" }, { NULL, NULL },
      { L"Different lighting for screenshots; you can choose what the map of this mission offers.",
        L"Anderes Licht für Fotos; zur Wahl steht, was die Karte dieser Mission hat." }, { NULL, NULL } },

    { "GameSpeed", NULL, "GameSpeed", PG_GAME, H_FLOW, 1, 0,
      { L"Game speed", L"Spieltempo" }, { NULL, NULL }, { NULL, NULL },
      { L"Game speed from 0.1x to 4x. Slow motion does not apply in cutscenes.",
        L"Spieltempo von 0,1x bis 4x. Zeitlupe gilt nicht in Zwischensequenzen." }, { NULL, NULL } },
    { "TacticalPauseKey", NULL, "TacticalPause", PG_GAME, H_FLOW, 0, 1,
      { L"Tactical pause", L"Taktische Pause" }, { NULL, NULL }, { NULL, NULL },
      { L"Stops the game, orders still work. Ends with the mission.", L"Hält das Spiel an, Befehle gehen weiter. Endet mit der Mission." },
      { NULL, NULL } },
    { "QuickSaveKey", NULL, "QuickSave", PG_GAME, H_SAVE, 0, 1,
      { L"Quicksave", L"Schnellspeichern" }, { NULL, NULL }, { L"Save", L"Speichern" },
      { L"Saves right away, in turn as Quicksave 1 and Quicksave 2 (replaces the older one).",
        L"Speichert sofort, abwechselnd als Schnellspeicherung 1 und 2 (ersetzt die ältere)." }, { NULL, NULL } },
    { "QuickLoadKey", NULL, "QuickLoad", PG_GAME, H_SAVE, 0, 1,
      { L"Quickload", L"Schnellladen" }, { NULL, NULL }, { L"Load", L"Laden" },
      { L"Loads the newer of the two quicksaves.", L"Lädt die neuere der beiden Schnellspeicherungen." },
      { L"Progress since that save is lost (press twice).", L"Fortschritt seit dem Speichern geht verloren (zweimal drücken)." } },
    { "AutoSave", NULL, "AutoSave", PG_GAME, H_SAVE, 0, 2,
      { L"Save automatically", L"Automatisch speichern" }, { NULL, NULL }, { NULL, NULL },
      { L"Saves every 5, 10 or 15 minutes of play, in turn as WicFix Autosave 1, 2 and 3 (list in the game's own load menu).",
        L"Speichert alle 5, 10 oder 15 Spielminuten, reihum als WicFix Auto-Speicherung 1, 2 und 3 (Liste im Lademenü des Spiels)." },
      { NULL, NULL } },
    { NULL, L"Win mission", "WinMission", PG_GAME, H_SAVE, 0, 0,
      { L"Win mission", L"Mission gewinnen" }, { NULL, NULL }, { L"Win", L"Gewinnen" },
      { L"Ends the mission as won right away.", L"Beendet die Mission sofort als gewonnen." },
      { L"For safety: press twice.", L"Zur Sicherheit zweimal drücken." } },

    { "StatusLine", NULL, "StatusLine", PG_MENU, H_OTHER, 0, 2,
      { L"Status line while the menu is closed", L"Statuszeile bei geschlossenem Menü" }, { NULL, NULL }, { NULL, NULL },
      { L"With the menu closed, a small line top left shows all active cheats.",
        L"Bei geschlossenem Menü zeigt eine kleine Zeile oben links alle aktiven Cheats." }, { NULL, NULL } },
};
#define NPLACE ((int)(sizeof(k_place) / sizeof(k_place[0])))
static const char k_favDef[] = "FreeReinforcements,Invulnerable,Heal,TacticalAidPoints,NoCooldowns,GameSpeed,TacticalPause,QuickSave";

typedef struct {
    const CheatItem *it;
    const Place *pl;
    int have;
    int value;
    int normal;    /* value meaning "off" */
    int page;
    int rank;
    int core;
    int err;
    DWORD key;     /* hotkey DIK code (it->keyIni), 0 = none */
    DWORD confirmUntil;
    wchar_t keyName[16];
    int forced;
    int ovr, ovrVal;
    int mc;               /* MC_* in coop.h */
    int keep, sent;
} Entry;
#define MAXENT 64
static Entry g_ent[MAXENT];
static int g_nEnt;
static int g_coreEnt[C_COUNT];
static BYTE g_lanMode;
/* usable now: in a LAN game against bots only items with CF_MPOK */
#define ALLOWED(e) ((!g_lanMode || ((e).it->flags & CF_MPOK)) && !(g_coop && CoopLock(&(e))) && (!g_mateIn || MateMay(&(e))))
static BYTE g_coop;
static int CoopLock(const Entry *e);
static int IsSaveLoad(const Entry *e);
static BYTE g_mateIn;
static DWORD g_mateAllow;        /* bits MC_* */
static BYTE g_mateHeal;          /* presses of "heal" */
static int MateMay(const Entry *e);
#define CORE(c) (g_ent[g_coreEnt[c]])
static int Eff(const Entry *e) { return e->ovr ? e->ovrVal : e->value; }
#define ON(c)   (CORE(c).have && ALLOWED(CORE(c)) && Eff(&CORE(c)) != CORE(c).normal)

static int g_taValue = 999;
static BYTE g_lanBots;                /* [Cheats] LanBots=1 */
static DWORD g_menuKey = 0xCF;
static wchar_t g_keyName[32] = L"End";

/* where the menu may be open now */
enum { CTX_NONE, CTX_MISSION, CTX_MAIN };
static int g_ctx;
static int g_menuOpen, g_inMission;
static BYTE g_custom;
static BYTE g_uiOk;
static BYTE g_mouseOk;
static float g_menuFX = -1.0f, g_menuFY = -1.0f;
static int g_size = 100, g_opacity = 100;
static int g_restore = 1;                           /* [Menu] RestoreCheats */
static int g_langPos;
static int g_langAuto = -1;                         /* what auto means here (0/1), -1 = not known yet */
static DWORD g_hintUntil, g_msgUntil;
static int g_msgWarn;
static wchar_t g_msg[160];

BYTE g_cheatActive;
/* read by the asm stubs; refreshed every frame by the input hook */
BYTE g_godOn, g_dropOn, g_cdOn, g_freeOn;
static BYTE g_mGodOn, g_mDropOn, g_mCdOn;
static BYTE g_freeShown;
static BYTE g_mateFree[16];  /* host, by slot */
static BYTE g_freeTold, g_freeWant;
static BYTE g_freeHooks;
static BYTE g_freeRefreshOk;
float g_speedEff = 1.0f;
float g_dropBefore = 1.0f;
float g_dropAfter = 0.0f;
float g_abilCd = 0.1f;       /* ability cooldown */

static const char *A(const wchar_t *w)
{
    static char buf[128];
    if (!w || !WideCharToMultiByte(CP_ACP, 0, w, -1, buf, sizeof(buf), NULL, NULL))
        return "?";
    buf[sizeof(buf) - 1] = 0;
    return buf;
}

static void MsgV(DWORD ms, int warn, const wchar_t *fmt, va_list ap)
{
    _vsnwprintf(g_msg, 159, fmt, ap);
    g_msg[159] = 0;
    g_msgWarn = warn;
    g_msgUntil = GetTickCount() + ms;
}

enum { M_INFO, M_WARN };
static void Msg(DWORD ms, int warn, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    MsgV(ms, warn, fmt, ap);
    va_end(ap);
}

void Cheat_Msg(DWORD ms, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    MsgV(ms, M_INFO, fmt, ap);
    va_end(ap);
}

void Menu_Toast(DWORD ms, int warn, const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    MsgV(ms, warn ? M_WARN : M_INFO, fmt, ap);
    va_end(ap);
}

static const char *const k_oldKeys[][2] = {
    { "Enabled", "Aktiv" }, { "MenuKey", "MenueTaste" }, { "ReinforcementPoints", "Verstaerkungspunkte" },
    { "FreeReinforcements", "VerstaerkungKostenlos" },
    { "TacticalAidPoints", "Hilfspunkte" }, { "Invulnerable", "Unverwundbar" },
    { "InstantReinforcements", "SchnelleVerstaerkung" }, { "NoCooldowns", "KeineAbklingzeiten" },
    { "GameSpeed", "Spieltempo" }, { "StatusLine", "Statuszeile" }, { "TacticalAidPointsValue", "HilfspunkteWert" },
    { "ReinforcementPointsValue", "VerstaerkungspunkteWert" }, { "OneHitKills", "EinTrefferKills" },
    { "DamageMultiplier", "SchadenFaktor" }, { "MaxVeterancy", "MaxErfahrung" }, { "NoUnitLimits", "KeineLimits" },
    { "AllTacticalAid", "AlleHilfswaffen" }, { "TacticalAidMenuAlways", "TAMenueImmer" }, { "CameraZoom", "KameraZoom" },
};

static int IniHas(const char *key)
{
    char s[8];
    GetPrivateProfileStringA("Cheats", key, "~?~", s, sizeof(s), g_ini);
    return lstrcmpA(s, "~?~") != 0;
}

static const char *IniKey(const char *key)
{
    int i;
    if (IniHas(key))
        return key;
    for (i = 0; i < (int)(sizeof(k_oldKeys) / sizeof(k_oldKeys[0])); i++)
        if (!lstrcmpA(key, k_oldKeys[i][0]))
            return IniHas(k_oldKeys[i][1]) ? k_oldKeys[i][1] : key;
    return key;
}

static int CheatIniInt(const char *key, int def)
{
    return (int)GetPrivateProfileIntA("Cheats", IniKey(key), def, g_ini);
}

static void CheatIniStr(const char *key, const char *def, char *out, DWORD cap)
{
    GetPrivateProfileStringA("Cheats", IniKey(key), def, out, cap, g_ini);
}

static void SaveEntry(const Entry *e)
{
    char v[16];
    if (!e->it->iniKey)
        return;
    if (e->core == C_SPEED)
        _snprintf(v, sizeof(v), "%.2f", k_speeds[e->value]);
    else if (e->core == C_TAVAL)
        _snprintf(v, sizeof(v), "%d", g_taValue);
    else
        _snprintf(v, sizeof(v), "%d", e->value);
    v[sizeof(v) - 1] = 0;
    WritePrivateProfileStringA("Cheats", IniKey(e->it->iniKey), v, g_ini);
}

static int LoadValue(const Entry *e)
{
    const CheatItem *it = e->it;
    char s[32];
    int i, best = SPEED_NORMAL, v;
    double sp;
    if (!it->iniKey)
        return e->normal;
    if (e->core == C_SPEED) {
        CheatIniStr("GameSpeed", "1.0", s, sizeof(s));
        sp = atof(s);
        for (i = 0; i < NSPEED; i++)
            if (fabs(k_speeds[i] - sp) < fabs(k_speeds[best] - sp))
                best = i;
        return best;
    }
    if (e->core == C_TAVAL) {
        for (best = i = 0; i < NTASTEP; i++)
            if (abs(k_taSteps[i] - g_taValue) < abs(k_taSteps[best] - g_taValue))
                best = i;
        return best;
    }
    if (e->core == C_AP && !IniHas("FreeReinforcements") && !IniHas("VerstaerkungKostenlos"))
        return CheatIniInt("ReinforcementPoints", 0) != 0;
    v = CheatIniInt(it->iniKey, e->core == C_STATUS ? 1 : 0);
    if (it->kind == CK_TOGGLE)
        return v != 0;
    if (it->kind == CK_CHOICE)
        return v >= 0 && v < it->nChoices ? v : e->normal;
    return e->normal;
}

static float MenuFrac(const char *s)
{
    double v = atof(s);
    if (!s[0] || v < 0.0)
        return -1.0f;
    return v > 1.0 ? 1.0f : (float)v;
}

static int IClamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void MenuIniSet(const char *key, int v)   /* [Menu] */
{
    char s[16];
    _snprintf(s, sizeof(s) - 1, "%d", v);
    s[sizeof(s) - 1] = 0;
    WritePrivateProfileStringA("Menu", key, s, g_ini);
}

static void LoadGlobals(void)
{
    char s[32];
    g_lanBots = (BYTE)(CheatIniInt("LanBots", 0) != 0);
    g_taValue = CheatIniInt("TacticalAidPointsValue", 999);
    if (g_taValue < 1) g_taValue = 1;
    if (g_taValue > 9999) g_taValue = 9999;
    CheatIniStr("MenuKey", "0xCF", s, sizeof(s));
    g_menuKey = strtoul(s, NULL, 0);
    if (g_menuKey == 0 || g_menuKey > 0xFF)
        g_menuKey = 0xCF;
    CheatIniStr("MenuX", "-1", s, sizeof(s));
    g_menuFX = MenuFrac(s);
    CheatIniStr("MenuY", "-1", s, sizeof(s));
    g_menuFY = MenuFrac(s);
    g_size = IClamp(((int)GetPrivateProfileIntA("Menu", "Size", 100, g_ini) + 5) / 10 * 10, 80, 130);
    g_opacity = IClamp(((int)GetPrivateProfileIntA("Menu", "Opacity", 100, g_ini) + 5) / 10 * 10, 60, 100);
    g_restore = GetPrivateProfileIntA("Menu", "RestoreCheats", 1, g_ini) != 0;
    GetPrivateProfileStringA("WicFix", "Language", "auto", s, sizeof(s), g_ini);
    g_langPos = !_stricmp(s, "de") || !_stricmp(s, "german") || !_stricmp(s, "deutsch") ? 1
              : !_stricmp(s, "en") || !_stricmp(s, "english") ? 2 : 0;
    g_langAuto = g_langPos == 0 ? g_de : -1;
}

static void EntryFault(Entry *e, const char *where, DWORD code)
{
    e->err++;
    Log("Cheat '%s': exception %08X in %s (%d)", A(e->it->label[0]), code, where, e->err);
    if (e->err >= 3 && e->have) {
        e->have = 0;
        if (e->it->set && Eff(e) != e->normal) {
            __try { e->it->set(e->normal); } __except (EXCEPTION_EXECUTE_HANDLER) { }
        }
        e->value = e->normal;
        e->ovr = 0;
        Msg(6000, M_WARN, TR(L"%s was switched off after an error", L"%s wurde wegen eines Fehlers abgeschaltet"), LBL(e->it));
    }
}

/* game state */
/* EXG_Game* while a single-player mission is running, else 0 */
static DWORD SpGame(void)
{
    DWORD game, p, gm;
    __try {
        game = RD(G_GAME);
        if (!game || RD(game) != VT_EXG_GAME || RDB(game + 0xC) != 1 || RD(G_GAMEHANDLER) != game + 8)
            return 0;
        p = RD(G_PLAYER);
        if (!p || RD(p) != VT_EXP_PLAYER)
            return 0;
        gm = RD(game + 0x5256C);
        if (!gm || RD(gm + 0x10) != 1)   /* game mode state 1 = mission running */
            return 0;
        return game;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static int HumanTeamIndex(DWORD p, DWORD teams)
{
    DWORD mission = RD(p + 8);
    int id = RDB(p + 0xC), team;
    if (!mission || !teams || id >= 16)
        return -1;
    team = RDI(mission + id * 0x274 + 0x234);
    if (RDI(teams) == team)
        return 0;
    if (RDI(teams + 4) == team)
        return 1;
    return -1;
}

enum { LAN_NOMATCH, LAN_CLOSED, LAN_HUMAN, LAN_OPEN };
typedef struct {
    DWORD game, gm;
    int bots;
    const char *why;
} LanInfo;

static int HostBotGame(LanInfo *li)
{
    DWORD game, p, gm, f, mission, gp, ip;
    int i, own, me = 0;
    li->game = li->gm = 0;
    li->bots = 0;
    li->why = "no LAN game hosted here";
    __try {
        game = RD(G_GAME);
        if (!game || RD(game) != VT_EXG_GAME || RDB(game + 0xC) != 0 || RD(G_GAMEHANDLER) != game + 8)
            return LAN_NOMATCH;
        p = RD(G_PLAYER);
        if (!p || RD(p) != VT_EXP_PLAYER || RDB(p + P_MP) != 1)
            return LAN_NOMATCH;
        /* 3. match running */
        gm = RD(game + 0x5256C);
        if (!gm || RD(gm + 0x10) != 1)
            return LAN_NOMATCH;
        li->game = game;
        li->gm = gm;
        /* 4. no Massgate */
        if (RDB(G_MGSERVER) || RD(G_MGMSG)) {
            li->why = "Massgate (internet game or login)";
            return LAN_HUMAN;
        }
        /* 5. no network client */
        f = RD(G_CLIENTFAC);
        if (!f || RD(f) != VT_CLIENTFAC) {
            li->why = "no client factory (not a hosted network game)";
            return LAN_CLOSED;
        }
        for (i = 0; i < 16; i++)
            if (RD(f + 0x50 + i * 4)) {
                li->why = "a network client is connected";
                return LAN_HUMAN;
            }
        mission = RD(G_PLAYERINFO);
        own = RDB(p + 0xC);
        if (!mission || RD(p + 8) != mission || own >= 16) {
            li->why = "player records not found";
            return LAN_CLOSED;
        }
        for (i = 0; i < 16; i++) {
            gp = RD(game + 0x1007C + i * 4);
            if (!gp)
                continue;
            if (RD(gp) != VT_EXG_PLAYER) {
                li->why = "unknown player object";
                return LAN_CLOSED;
            }
            if (RDB(gp + 0x112))
                continue;
            ip = RD(gp + 0x1C);
            if (!ip) {
                li->why = "player slot without a player";
                return LAN_CLOSED;
            }
            if (ip == p) {
                if (i != own || RDI(mission + i * 0x274 + 4) != 0) {
                    li->why = "own player slot does not match";
                    return LAN_CLOSED;
                }
                me = 1;
            } else if (RD(ip) == VT_AIPLAYER && RDI(mission + i * 0x274 + 4) == 1) {
                li->bots++;
            } else {
                li->why = "a player who is not a bot";
                return LAN_HUMAN;
            }
        }
        if (!me) {
            li->why = "own player not in the game";
            return LAN_CLOSED;
        }
        if (!li->bots) {
            li->why = "no bots";
            return LAN_CLOSED;
        }
        li->why = NULL;
        return LAN_OPEN;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        li->why = "exception while checking";
        return li->game ? LAN_CLOSED : LAN_NOMATCH;
    }
}

static BYTE g_lanLatch;
static DWORD g_lanGame, g_lanGm;
static const char *g_lanWhy;
static const wchar_t *g_lanUserWhy;
static DWORD g_lanShutSince;
static BYTE g_lanToldUser;

static void LanForget(void)
{
    g_lanLatch = 0;
    g_lanGame = g_lanGm = 0;
    g_lanWhy = NULL;
    g_lanUserWhy = NULL;
    g_lanShutSince = 0;
    g_lanToldUser = 0;
}

/* LanBots=1 and a hosted match runs, but the cheats stay off */
static void LanTellUser(int menuKey)
{
    if (!g_lanUserWhy || !g_lanShutSince)
        return;
    if (!menuKey && (g_lanToldUser || (LONG)(GetTickCount() - g_lanShutSince) < 3000))
        return;
    g_lanToldUser = 1;
    Msg(8000, M_WARN, L"%s", g_lanUserWhy);
}

static void LanShut(const char *why, int latched)
{
    if (!g_lanShutSince)
        g_lanShutSince = GetTickCount() | 1;
    if (latched)
        g_lanUserWhy = strstr(why, "Massgate")
            ? TR(L"WicFix: cheats off - Massgate is active. For LAN vs bots restart the game and go straight to LAN",
                 L"WicFix: Cheats aus - Massgate ist aktiv. Für LAN gegen Bots das Spiel neu starten und direkt ins LAN")
            : TR(L"WicFix: another player is in the game - cheats are off until this match ends",
                 L"WicFix: Ein weiterer Spieler ist im Spiel - Cheats bleiben bis zum Ende dieser Partie aus");
    else
        g_lanUserWhy = strstr(why, "no bots")
            ? TR(L"WicFix: cheats only work in a LAN game with bots (no bots here)",
                 L"WicFix: Cheats gehen nur in einem LAN-Spiel mit Bots (hier sind keine)")
            : TR(L"WicFix: cheats are not available in this LAN game (reason in wicfix.log)",
                 L"WicFix: Cheats in diesem LAN-Spiel nicht verfügbar (Grund in wicfix.log)");
    LanTellUser(0);
}

static DWORD LanGate(int *bots)
{
    LanInfo li;
    int r;
    *bots = 0;
    if (!g_lanBots)
        return 0;
    r = HostBotGame(&li);
    if (r == LAN_NOMATCH) {
        if (g_lanLatch)
            Log("LAN game: match over, the next one is checked afresh");
        LanForget();
        return 0;
    }
    if (li.game != g_lanGame || li.gm != g_lanGm) {   /* another match */
        LanForget();
        g_lanGame = li.game;
        g_lanGm = li.gm;
    }
    if (g_lanLatch) {
        LanTellUser(0);
        return 0;
    }
    if (r == LAN_OPEN) {
        g_lanWhy = NULL;
        g_lanUserWhy = NULL;
        g_lanShutSince = 0;
        g_lanToldUser = 0;
        *bots = li.bots;
        return li.game;
    }
    if (r == LAN_HUMAN) {
        g_lanLatch = 1;
        Log("LAN game: %s - cheats stay off until this match ends", li.why);
        if (g_lanMode)
            g_lanShutSince = (GetTickCount() - 5000) | 1;
        LanShut(li.why, 1);
        return 0;
    }
    if (li.why != g_lanWhy) {
        g_lanWhy = li.why;
        Log("LAN game: cheats not available (%s)", li.why);
    }
    LanShut(li.why ? li.why : "", 0);
    return 0;
}

/* The game the cheats may act on now */
static DWORD ActiveGame(void)
{
    LanInfo li;
    DWORD game = SpGame();
    if (game || !g_lanBots || g_lanLatch)
        return game;
    return HostBotGame(&li) == LAN_OPEN ? li.game : 0;
}

/* helpers for the modules (cheatmod.h) */
DWORD Cheat_SpGame(void)
{
    return ActiveGame();
}

DWORD Cheat_Player(void)
{
    return ActiveGame() ? RD(G_PLAYER) : 0;
}

/* server tick: points + TA cooldown */
typedef char(__fastcall *ChangeHonors_t)(DWORD self, DWORD edx, float delta);
static int g_tickErr;
static DWORD g_taPlayer;
static float g_taOrigMax;
static float g_taOrigPts;

static BYTE g_taPaused;

int Cheat_MateFree(int slot, int on)
{
    if (slot > 0 && slot < 16)
        g_mateFree[slot] = (BYTE)(on < 0 ? 0 : on ? 3 : g_mateFree[slot] & 2);
    return g_freeHooks;
}
void Cheat_MateToldFree(int on) { g_freeWant = on != 0; }
int Cheat_FreeOrders(void) { return g_cheatActive && g_freeOn; }
int Cheat_AidPoints(void) { return g_cheatActive && ON(C_TA) && !g_taPaused ? g_taValue : -1; }
static float g_taT0 = -1.0f;

/* ustown3: SetNukeTacticalAid sets cap = points = 50 and adds SINGLEPLAYER_TacticalNuke_US */
static int MissionNukeWaiting(DWORD p)
{
    DWORD th = RD(p + 0x1106C), e;
    int i;
    if (!th || RD(th) != 0x00D4B5F8)   /* WICP_TacticalAidHandler */
        return 0;
    for (i = 0; i < 30; i++) {
        e = RD(th + 0x1F8 + i * 4);
        if (e && RD(e) == 0x849809AE)
            return 1;
    }
    return 0;
}

static void ChangeHonors(DWORD p, float delta)
{
    /* the game's own EXP_Player::ChangeHonors (vt+0x38) */
    ChangeHonors_t f = (ChangeHonors_t)((DWORD *)RD(p))[0x38 / 4];
    f(p, 0, delta);
}

static void CoreTick(DWORD game)
{
    DWORD p, gp, mission, settings, sup, data;
    int id, idx, M, i, n, taWait;
    if (!g_inMission || !(g_freeOn != g_freeShown || ON(C_TA) || ON(C_NOCD) || g_taPlayer))
        return;
    __try {
        if (ActiveGame() != game)
            return;
        p = RD(G_PLAYER);
        id = RDB(p + 0xC);
        if (id >= 16)
            return;
        gp = RD(game + 0x1007C + id * 4);                     /* server EXG_Player */
        if (!gp || RD(gp + 0x1C) != p || RDB(gp + 0x112))
            return;
        mission = RD(p + 8);
        if (!mission || RDI(mission + id * 0x274 + 4) != 0)    /* player type 0 = HUMAN (also the LAN host) */
            return;

        if (g_freeOn != g_freeShown) {
            DWORD rh = RD(p + 0x11070);
            g_freeShown = g_freeOn;
            idx = HumanTeamIndex(p, RD(p + 0x24));
            settings = RD(mission + 0x29B4);
            M = idx >= 0 && settings ? RDI(settings + 0x3A8 + idx * 4) : -1;
            Log("Cheat: free reinforcements %s (points %d, mission maximum %d)", g_freeOn ? "on" : "off",
                RDI(p + 0x10), M);
            if (g_freeRefreshOk && RD(p) == VT_EXP_PLAYER)
                ((MenuRefresh_t)FN_MENUREFRESH)(p, 0);
            if (rh && RD(rh) == VT_RH)
                *(volatile BYTE *)(rh + 0x34) = 1;   /* button refresh 0x8D73D0 runs again (grey-out) */
        }
        taWait = 0;
        if (ON(C_TA) && g_taPlayer != p) {
            float now = RDF(G_NOW);
            if (g_taT0 < 0.0f || now < g_taT0)
                g_taT0 = now;
            taWait = now - g_taT0 < 1.0f;
        }
        if (ON(C_TA) && MissionNukeWaiting(p)) {
            if (g_taPlayer == p) {
                float mx = RDF(p + 0x18), cur = RDF(p + 0x14);
                if (mx != -1.0f)
                    g_taOrigMax = mx;
                *(volatile float *)(p + 0x18) = g_taOrigMax;
                if (g_taOrigMax >= 0.0f && cur > g_taOrigMax)
                    ChangeHonors(p, g_taOrigMax - cur);
            }
            g_taPlayer = 0;
            if (!g_taPaused) {
                g_taPaused = 1;
                Log("Cheat: TA points paused - the mission waits for its scripted nuke");
            }
        } else if (ON(C_TA) && taWait) {
        } else if (ON(C_TA)) {
            g_taPaused = 0;
            /* The mission caps TA points */
            float mx = RDF(p + 0x18), cur = RDF(p + 0x14), tgt = (float)g_taValue;
            if (g_taPlayer != p) {
                g_taPlayer = p;
                g_taOrigMax = mx;
                g_taOrigPts = cur;
                Log("Cheat: mission TA cap %.0f lifted, target %d", mx, g_taValue);
            } else if (mx != -1.0f) {
                g_taOrigMax = mx;
            }
            if (mx != -1.0f)
                *(volatile float *)(p + 0x18) = -1.0f;
            if (fabsf(tgt - cur) > 0.01f)
                ChangeHonors(p, tgt - cur);
        } else if (g_taPlayer) {
            if (g_taPlayer == p) {
                float cur = RDF(p + 0x14);
                float top = g_taOrigMax >= 0.0f ? g_taOrigMax : g_taOrigPts;
                *(volatile float *)(p + 0x18) = g_taOrigMax;
                if (cur > top)
                    ChangeHonors(p, top - cur);
                Log("Cheat: TA cap %.0f restored, points %.0f -> %.0f", g_taOrigMax, cur, cur > top ? top : cur);
            }
            g_taPlayer = 0;
        }
        if (ON(C_NOCD)) {
            sup = gp + 0x20;
            if (RD(sup) == VT_EXG_SUPPORT && RD(sup + 0x20) == gp) {
                float now = RDF(G_NOW);
                n = RDI(sup + 0x58);
                data = RD(sup + 0x64);
                if (data && n > 0 && n <= 1024)
                    for (i = 0; i < n; i++) {
                        DWORD e = RD(data + i * 4);
                        if (e && RDF(e + 8) > now)
                            *(volatile float *)(e + 8) = now;
                    }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!g_tickErr++)
            Log("Cheat tick: exception %08X caught (cheats keep running)", GetExceptionCode());
    }
}

/* Server tick (EXG_Game::Update, main thread): built-in cheats, then the module ticks */
void __cdecl CheatTick(DWORD game)
{
    DWORD p;
    int i;
    if (!g_inMission)
        return;
    __try {
        if (ActiveGame() != game)
            return;
        p = RD(G_PLAYER);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    CoreTick(game);
    __try {
        Coop_Tick(game, p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static int s_err;
        if (s_err++ < 5)
            Log("Coop: exception %08X in the server tick", GetExceptionCode());
    }
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (e->core >= 0 || !e->have || !e->it->tick || !ALLOWED(*e) || (g_custom && IsSaveLoad(e)))
            continue;
        __try {
            e->it->tick(game, p);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            EntryFault(e, "tick", GetExceptionCode());
        }
    }
}

/* win mission */
static DWORD g_savedEsp;

static void CallGameOver(int idx, DWORD gm)
{
    __asm {
        pushad
        mov g_savedEsp, esp
        push 2
        push gm
        mov eax, idx
        mov ecx, FN_GAMEOVER
        call ecx
        mov esp, g_savedEsp
        popad
    }
}

static void DoWin(DWORD game)
{
    __try {
        DWORD p = RD(G_PLAYER), gm = RD(game + 0x5256C);
        int idx = HumanTeamIndex(p, RD(G_TEAMS));
        if (idx < 0 || !gm || RD(gm + 0x10) != 1) {
            Log("Cheat: win mission not possible (team index %d)", idx);
            Msg(5000, M_WARN, TR(L"Cannot win the mission here (own team not found)", L"Mission gewinnen geht hier nicht (eigenes Team nicht gefunden)"));
            return;
        }
        Log("Cheat: win mission (team index %d)", idx);
        CallGameOver(idx, gm);
        Msg(5000, M_INFO, TR(L"Mission won.", L"Mission gewonnen."));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("Cheat: win mission - exception %08X", GetExceptionCode());
    }
}

/* keyboard (DirectInput records of the game) */
#define DIK_ESC   0x01
#define DIK_ENTER 0x1C
#define DIK_NUMENTER 0x9C
#define DIK_UP    0xC8
#define DIK_LEFT  0xCB
#define DIK_RIGHT 0xCD
#define DIK_DOWN  0xD0
#define DIK_TAB   0x0F
#define DIK_PRIOR 0xC9
#define DIK_NEXT  0xD1
/* the open menu's own keys */
static const BYTE k_navKeys[] = { DIK_ESC, DIK_ENTER, DIK_NUMENTER, DIK_UP, DIK_LEFT, DIK_RIGHT, DIK_DOWN,
                                  DIK_TAB, DIK_PRIOR, DIK_NEXT };

#ifndef ASYNCKEY
#define ASYNCKEY(vk) GetAsyncKeyState(vk)
#endif

static BYTE *KeyRec(DWORD kb, DWORD dik)
{
    DWORD recs = RD(kb + 0x10C), cnt = RD(kb + 0x110);
    if (!recs || dik >= cnt || dik > 0xFF)
        return NULL;
    return (BYTE *)(recs + dik * 0x108);
}

static BYTE g_eaten[256];

static void HideRec(BYTE *r)
{
    r[0x100] = r[0x101] = r[0x102] = r[0x103] = 0;
}

static int KeyDownNow(DWORD dik)
{
    UINT sc = (dik & 0x7F) | ((dik & 0x80) ? 0xE000 : 0);   /* DIK code = scan code, 0x80 = E0 prefix */
    UINT vk = MapVirtualKeyW(sc, MAPVK_VSC_TO_VK_EX);
    return vk && (ASYNCKEY((int)vk) & 0x8000);
}

/* The game fills the key records in one of two ways (MI_InputDInputDevice::Update 0x9F0FA0) */
static BYTE g_physPrev[256];

static int PhysDown(BYTE *r)
{
    return r[0x100] || r[0x103];
}

static void TrackKey(DWORD kb, DWORD dik)
{
    BYTE *r = KeyRec(kb, dik);
    if (r)
        g_physPrev[dik] = (BYTE)PhysDown(r);
}

static int TakeKey(DWORD kb, DWORD dik)
{
    BYTE *r = KeyRec(kb, dik);
    int phys, pressed;
    if (!r)
        return 0;
    phys = PhysDown(r);
    pressed = phys && !g_physPrev[dik];
    g_physPrev[dik] = (BYTE)phys;
    if (phys || r[0x101])
        g_eaten[dik] = 3;
    HideRec(r);
    return pressed;
}

static void KeepEatenHidden(DWORD kb)
{
    DWORD dik;
    for (dik = 0; dik < 256; dik++) {
        BYTE *r;
        if (!g_eaten[dik])
            continue;
        r = KeyRec(kb, dik);
        if (!r) {
            g_eaten[dik] = 0;
            continue;
        }
        HideRec(r);
        if (KeyDownNow(dik))
            g_eaten[dik] = 3;
        else
            g_eaten[dik]--;
    }
}

static DWORD Adler(const char *s)   /* the game's name hash 0xA03830 */
{
    DWORD a = 1, b = 0;
    for (; *s; s++) {
        a = (a + (BYTE)*s) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

static int PtrOk(DWORD p) { return p >= 0x10000 && !(p & 3); }

static DWORD App(void)
{
    DWORD a = RD(G_APP);
    return PtrOk(a) && RD(G_APP2) == a ? a : 0;
}

static BYTE g_mainSelf;

static int MainMenuShown(void)
{
    static const char *const k_show[2] = { "Menu_Main", "Menu_Background" };
    static const char *const k_block[6] = { "Loading", "Credits", "EndSplashScreen", "AcceptVideoSettings", "PythonDebug",
                                            "OptionsControlsPopup" };
    static DWORD s_show[2], s_block[6];
    DWORD app, st, root, arr, g, h;
    int i, j, n, shown = 0;
    g_mainSelf = 0;
    if (!s_show[0]) {
        for (i = 0; i < 6; i++)
            s_block[i] = Adler(k_block[i]);
        for (i = 1; i >= 0; i--)
            s_show[i] = Adler(k_show[i]);
    }
    __try {
        app = App();
        if (!app)
            return 0;
        st = RD(app + APP_STATE);
        if (!PtrOk(st) || RD(st) != VT_IDLESTATE || RD(app + APP_EVENT) != 0)
            return 0;
        if (RDB(G_MGSERVER) || RD(G_MGMSG))   /* logged into Massgate */
            return 0;
        root = app + APP_ROOT;
        n = RDI(root + 4);
        arr = RD(root + 0x10);
        if (n <= 0 || n > 2048 || !PtrOk(arr))
            return 0;
        for (i = 0; i < n; i++) {
            g = RD(arr + i * 4);
            if (!PtrOk(g) || RD(g) != VT_MG_GUI || !RDB(g + 0x6D))
                continue;
            h = RD(g + 0x5C);
            for (j = 0; j < 6; j++)
                if (h == s_block[j])
                    return 0;
            if (!RDB(g + 0x6E) && (h == s_show[0] || h == s_show[1]))
                shown |= h == s_show[0] ? 2 : 1;
        }
        g_mainSelf = shown == 2;
        return shown != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static int TextFocus(void)
{
    DWORD app, w, up;
    int i;
    __try {
        app = App();
        if (!app)
            return 0;
        w = RD(app + APP_ROOT + 0xA4);
        if (!PtrOk(w) || RD(w) != VT_TEXTINPUT)
            return 0;
        for (i = 0; i < 64 && PtrOk(up = RD(w + 0x14)); i++)
            w = up;
        return RD(w) != VT_MG_GUI || RDB(w + 0x6D) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static int CustomAlive(void)
{
    DWORD game, p;
    __try {
        game = RD(G_GAME);
        p = RD(G_PLAYER);
        return g_custom && PtrOk(game) && RD(game) == VT_EXG_GAME && PtrOk(p) && RD(p) == VT_EXP_PLAYER &&
               RD(G_GAMEHANDLER) == game + 8 && RD(game + 0x5256C) && RDI(RD(game + 0x5256C) + 0x10) >= 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

static int Selectable(int i)
{
    return i >= 0 && i < g_nEnt && g_ent[i].have && ALLOWED(g_ent[i]);
}

static const UiPage *g_pages[PG_COUNT];
static UiFrame g_frame;
static UiRow g_tmpRow[UI_MAXROWS];
static int g_page = PG_FAV;
static int g_pageOf[3] = { PG_FAV, PG_FAV, -1 };
static int g_selId = -1, g_sel = -1;   /* selected row */
static DWORD g_selCtx;
static struct { DWORD ctx; int id; } g_selMem[32];
static int g_selMemNext;
static BYTE g_shown;
static BYTE g_hitOk;
static BYTE g_wantVis;
static int g_openWish = -1;
static DWORD g_openWishTick;
static int g_hotNav = -1, g_hotBtn = -1, g_hotRow = -1, g_hotPart = -1;   /* under the mouse */
/* key capture (UR_KEY) and text entry (UR_TEXT) */
enum { CAP_NONE, CAP_KEY, CAP_TEXT };
static int g_cap, g_capId;
static BYTE g_capFresh;
static wchar_t g_text[64];
/* small x of a row (UO_DELETE) and its second press */
static int g_armId = -1;
static DWORD g_armUntil;
/* point picking */
static int (*g_pickFn)(int x, int y, int cancelled);
static wchar_t g_pickText[160];
static const UiWs *g_ws;
static BYTE g_wsHide;
static BYTE g_wsBack;
static int g_wsHot, g_wsErr;
static int g_wsX, g_wsY;
/* world marks and HUD box of a custom mission */
static int (*g_marksFn)(UiMark *out, int max);
static wchar_t g_hud1[64], g_hud2[96];
static float g_hudBar = -1.0f;
/* settings that wait for a restart */
static struct { int page, id, orig; } g_dirty[48];
static int g_nDirty, g_dirtyMore;
static int g_actPage, g_actId;
static BYTE g_inAct, g_actDirty;
static BYTE g_keepSel;
static BYTE g_cheated;
/* status strip, refreshed once a second by the input hook */
static struct { wchar_t map[40], side[16], mem[40]; } g_stat;
static DWORD g_mouseTick;              /* last MouseUpdate */
static int g_dx;

static void PageFault(int p, const char *where, DWORD code)
{
    static int s_n[PG_COUNT];
    if (s_n[p]++ < 3)
        Log("Menu page %d: exception %08X in %s", p, code, where);
}

static const wchar_t *PageCrumb(int p)
{
    const wchar_t *c = NULL;
    if (p < 0 || p >= PG_COUNT || !g_pages[p] || !g_pages[p]->crumb)
        return NULL;
    __try {
        c = g_pages[p]->crumb();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(p, "crumb", GetExceptionCode());
    }
    return c && c[0] ? c : NULL;
}

static int PageRows(int p, UiRow *rows)
{
    int i, n = 0;
    memset(rows, 0, sizeof(UiRow) * UI_MAXROWS);
    for (i = 0; i < UI_MAXROWS; i++) {
        rows[i].id = -1;
        rows[i].bar = -1.0f;
    }
    if (p < 0 || p >= PG_COUNT || !g_pages[p])
        return 0;
    __try {
        n = g_pages[p]->rows(rows, UI_MAXROWS);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(p, "rows", GetExceptionCode());
        n = 0;
    }
    n = IClamp(n, 0, UI_MAXROWS);
    for (i = 0; i < n; i++) {
        UiRow *r = &rows[i];
        r->label[71] = r->value[63] = r->key[15] = r->desc[199] = r->risk[119] = 0;
        if (r->kind == UR_HEAD || r->kind == UR_NOTE)
            r->id = -1;
        if (r->kind == UR_CHOICE || r->kind == UR_SLIDER) {
            r->n = r->n < 1 ? 1 : r->n;
            r->pos = IClamp(r->pos, 0, r->n - 1);
        }
    }
    return n;
}

static int RowSel(int i)
{
    return i >= 0 && i < g_frame.nrows && g_frame.rows[i].id >= 0;
}

static int RowNav(int i)
{
    return RowSel(i) && !(g_frame.rows[i].flags & URF_NA);
}

static int FindRow(int id)
{
    int i;
    for (i = 0; id >= 0 && i < g_frame.nrows; i++)
        if (g_frame.rows[i].id == id)
            return i;
    return -1;
}

static int FirstRow(void)
{
    int i;
    for (i = 0; i < g_frame.nrows; i++)
        if (RowNav(i))
            return i;
    for (i = 0; i < g_frame.nrows; i++)
        if (RowSel(i))
            return i;
    return -1;
}

static DWORD CtxHash(int page, const wchar_t *crumb)
{
    DWORD h = 2166136261u ^ (DWORD)page;
    for (h *= 16777619u; crumb && *crumb; crumb++)
        h = (h ^ *crumb) * 16777619u;
    return h | 1;
}

static void SelStore(DWORD ctx, int id)
{
    int i;
    if (!ctx)
        return;
    for (i = 0; i < 32 && g_selMem[i].ctx != ctx; i++)
        ;
    if (i == 32) {
        i = g_selMemNext;
        g_selMemNext = (g_selMemNext + 1) % 32;
        g_selMem[i].ctx = ctx;
    }
    g_selMem[i].id = id;
}

static int SelRecall(DWORD ctx)
{
    int i;
    for (i = 0; i < 32; i++)
        if (g_selMem[i].ctx == ctx)
            return g_selMem[i].id;
    return -1;
}

static void SelectRow(int i)
{
    if (!RowSel(i))
        return;
    if (g_frame.rows[i].id != g_selId && g_nEnt)
        CORE(C_WIN).confirmUntil = 0;
    g_sel = i;
    g_selId = g_frame.rows[i].id;
}

static void CapEnd(void) { g_cap = CAP_NONE; }

/* builds the rows of the page on screen and repairs the selection */
static void Refresh(void)
{
    const wchar_t *crumb;
    DWORD ctx;
    int i;
    g_frame.nrows = PageRows(g_page, g_frame.rows);
    crumb = PageCrumb(g_page);
    lstrcpynW(g_frame.crumb, crumb ? crumb : L"", 96);
    ctx = CtxHash(g_page, crumb);
    if (ctx != g_selCtx) {
        int old = g_selId;
        SelStore(g_selCtx, g_selId);
        g_selCtx = ctx;
        g_selId = SelRecall(ctx);
        if (g_selId < 0 && g_keepSel)
            g_selId = old;
        g_sel = -1;
        g_armId = -1;
        CapEnd();
        g_hitOk = 0;
        g_wantVis = 1;
    }
    i = FindRow(g_selId);
    if (i < 0 && g_sel >= 0) {
        for (i = g_sel < g_frame.nrows ? g_sel : g_frame.nrows - 1; i >= 0 && !RowSel(i); i--)
            ;
    }
    if (i < 0)
        i = FirstRow();
    g_sel = i;
    g_selId = i >= 0 ? g_frame.rows[i].id : -1;
    if (g_cap && FindRow(g_capId) < 0)
        CapEnd();
}

static void MoveSel(int d)
{
    int i, pass, n = g_frame.nrows, s;
    for (pass = 0; n > 0 && pass < 2; pass++) {
        s = g_sel >= 0 ? g_sel : d > 0 ? -1 : n;
        for (i = 0; i < n; i++) {
            s = (s + d + n) % n;
            if (pass ? RowSel(s) : RowNav(s)) {
                SelectRow(s);
                g_wantVis = 1;
                return;
            }
        }
    }
}

static void SetPage(int p)
{
    if (p < 0 || p >= PG_COUNT || !g_pages[p])
        return;
    if (g_nEnt)
        CORE(C_WIN).confirmUntil = 0;
    g_page = p;
    g_pageOf[g_ctx] = p;
    g_hitOk = 0;
    Refresh();
}

/* Pages that can be chosen now */
static int PageShown(int p)
{
    if (p < 0 || p >= PG_COUNT || !g_pages[p])
        return 0;
    if (g_pages[p]->section != UIS_MISSIONS)
        return 1;
    if (g_wsBack)
        return 0;
    if (g_ctx != CTX_MISSION || (g_menuOpen && p == g_page))
        return 1;
    return p == PG_COOP ? g_coop || g_mateIn : g_custom;
}

static void StepPage(int d)
{
    int i, p = g_page;
    for (i = 0; i < PG_COUNT; i++) {
        p = (p + d + PG_COUNT) % PG_COUNT;
        if (PageShown(p)) {
            SetPage(p);
            return;
        }
    }
}

static int GoBack(void)   /* leave a sub page; 0 = there is none */
{
    int r = 0;
    if (!g_pages[g_page] || !g_pages[g_page]->back)
        return 0;
    __try {
        r = g_pages[g_page]->back();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(g_page, "back", GetExceptionCode());
    }
    if (r) {
        Refresh();
        g_hitOk = 0;
    }
    return r;
}

/* interface for the other modules (ui.h) */
void Menu_AddPage(const UiPage *pg)
{
    if (!pg || pg->id < 0 || pg->id >= PG_COUNT || pg->section < 0 || pg->section >= UIS_COUNT || !pg->rows || !pg->act ||
        !pg->name[0] || !pg->name[1]) {
        Log("  [skipped] menu page %d: incomplete", pg ? pg->id : -1);
        return;
    }
    g_pages[pg->id] = pg;
}

static int DefaultPage(int ctx)
{
    static const BYTE k_main[] = { PG_SURVIVAL, PG_EDITOR, PG_GFX, PG_ENGINE, PG_MENU };
    int i;
    for (i = 0; ctx == CTX_MAIN && i < (int)sizeof(k_main); i++)
        if (g_pages[k_main[i]])
            return k_main[i];
    for (i = 0; i < PG_COUNT; i++)
        if (g_pages[i])
            return i;
    return -1;
}

void Menu_Open(int page)
{
    int p = page >= 0 && page < PG_COUNT && g_pages[page] ? page : g_pageOf[g_ctx];
    if (g_ctx == CTX_NONE) {
        g_openWish = page >= 0 && page < PG_COUNT ? page : PG_COUNT;
        g_openWishTick = GetTickCount();
        return;
    }
    if (p < 0 || !g_pages[p] || (p != page && !PageShown(p)))
        p = DefaultPage(g_ctx);
    if (p < 0)
        return;
    if (!g_menuOpen) {
        g_menuOpen = 1;
        g_shown = 0;
        g_hintUntil = 0;
        Log("Menu opened");
    }
    SetPage(p);
    g_wantVis = 1;
}

void Menu_Close(void)
{
    if (g_menuOpen)
        Log("Menu closed");
    g_menuOpen = 0;
    g_armId = -1;
    g_openWish = -1;
    CapEnd();
    g_hotNav = g_hotBtn = g_hotRow = g_hotPart = -1;
}

int Menu_IsOpen(void) { return g_menuOpen; }
const wchar_t *Menu_InputText(void) { return g_text; }

void Menu_SetDirty(void)
{
    if (g_inAct)
        g_actDirty = 1;
    else
        g_dirtyMore++;
}

static int DirtyCount(void) { return g_nDirty + g_dirtyMore; }

static void DirtyNote(int page, int id, int before, int now)
{
    int i;
    for (i = 0; i < g_nDirty; i++)
        if (g_dirty[i].page == page && g_dirty[i].id == id) {
            if (g_dirty[i].orig == now)
                g_dirty[i] = g_dirty[--g_nDirty];
            return;
        }
    if (g_nDirty < (int)(sizeof(g_dirty) / sizeof(g_dirty[0]))) {
        g_dirty[g_nDirty].page = page;
        g_dirty[g_nDirty].id = id;
        g_dirty[g_nDirty++].orig = before;
    }
}

void Menu_Pick(const wchar_t *prompt, int (*pick)(int x, int y, int cancelled))
{
    if (!g_mouseOk || !g_mouseTick) {
        Msg(5000, M_WARN, TR(L"This needs the mouse in the menu ([Cheats] MenuMouse=1)", L"Dafür muss die Maus im Menü an sein ([Cheats] MenuMouse=1)"));
        return;
    }
    g_pickFn = pick;
    lstrcpynW(g_pickText, prompt ? prompt : L"", 160);
    g_shown = 0;
    CapEnd();
}

int Menu_Picking(void) { return g_pickFn != NULL; }

static void PickCall(int x, int y, int cancelled)
{
    int (*fn)(int, int, int) = g_pickFn;
    int more = 0;
    if (!fn)
        return;
    if (cancelled)
        g_pickFn = NULL;   /* before the call */
    __try {
        more = fn(cancelled ? -1 : x, cancelled ? -1 : y, cancelled);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(g_page, "pick", GetExceptionCode());
    }
    if (!cancelled && !more && g_pickFn == fn)
        g_pickFn = NULL;
    if (!g_pickFn)
        g_shown = 0;
    Refresh();
    g_hitOk = 0;
}

/* workspace */
static int ScreenSize(int *W, int *H);
static int WsOn(void) { return g_ws && !g_menuOpen && !g_pickFn && !g_wsHide && g_ctx != CTX_NONE; }
static int WsSeen(void) { return WsOn() || (g_ws && g_wsBack && g_menuOpen && !g_pickFn && !g_wsHide && g_ctx != CTX_NONE); }   /* drawn */

int Menu_WsOpen(const UiWs *ws)
{
    if (!g_mouseOk || !g_mouseTick)
        return 0;
    if (g_ws != ws) {
        g_ws = ws;
        g_wsHot = g_wsErr = g_wsBack = 0;
        g_frame.ws.n = 0;
    }
    return 1;
}

void Menu_WsClose(void)
{
    g_ws = NULL;
    g_wsHot = g_wsBack = 0;
    g_frame.ws.n = 0;
}

int Menu_WsIsOpen(void) { return g_ws != NULL; }

static void WsFault(const char *where, DWORD code)
{
    Log("Workspace: exception %08X in %s (%d)", code, where, ++g_wsErr);
    if (g_wsErr >= 5)
        Menu_WsClose();
}

static int WsHit(int x, int y)
{
    const WsFrame *w = &g_frame.ws;
    int i, hit = 0, W, H;
    float u, fx, fy;
    const WsItem *clip = NULL;
    if (!WsSeen() || w->n <= 0 || !ScreenSize(&W, &H))
        return w->world ? 0 : WSH_GAME;
    u = Ws_Unit(W, H);
    fx = ((float)x + 0.5f) / u;
    fy = ((float)y + 0.5f) / u;
    if (!w->world)
        hit = WSH_GAME;
    for (i = 0; i < w->n && i < WS_MAXITEMS; i++) {
        const WsItem *it = &w->it[i];
        if (it->kind == WI_CLIP) {
            clip = it->w > 0.0f ? it : NULL;
            continue;
        }
        if (!it->hit || fx < it->x || fy < it->y || fx >= it->x + it->w || fy >= it->y + it->h ||
            (clip && (fx < clip->x || fy < clip->y || fx >= clip->x + clip->w || fy >= clip->y + clip->h)))
            continue;
        hit = it->hit;
    }
    return hit;
}

static int WsState(void)
{
    int s = 0;
    if (!WsOn())
        return 0;
    __try {
        s = g_ws->state();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WsFault("state", GetExceptionCode());
    }
    return s;
}

static void WsKey(int k, wchar_t ch)
{
    if (!WsOn())
        return;
    __try {
        g_ws->key(k, ch);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WsFault("key", GetExceptionCode());
    }
}

static int WsPress(int right, int x, int y)
{
    int r = 0;
    __try {
        r = g_ws->press(WsHit(x, y), right, x, y);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WsFault("press", GetExceptionCode());
    }
    g_wsX = x;
    g_wsY = y;
    return r;
}

static void WsDrag(int end)
{
    if (!g_ws)
        return;
    __try {
        g_ws->drag(g_wsX, g_wsY, end);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WsFault("drag", GetExceptionCode());
    }
}

static int WsHover(int cur, int x, int y)   /* 1 = over something of ours */
{
    g_wsHot = cur ? WsHit(x, y) : 0;
    __try {
        g_ws->hover(g_wsHot, cur ? x : -1, cur ? y : -1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WsFault("hover", GetExceptionCode());
    }
    return cur && g_wsHot != 0 && g_wsHot != WSH_GAME;
}

static void WsBuild(UiFrame *f)   /* render hook */
{
    WsFrame *w = &f->ws;
    int W, H;
    LARGE_INTEGER t, fr;
    static LONGLONG s_t0;
    w->n = w->ntext = w->world = w->toastY = w->back = 0;
    if (!WsSeen() || !ScreenSize(&W, &H))
        return;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&fr);
    if (!s_t0)
        s_t0 = t.QuadPart;
    w->now = (float)((double)(t.QuadPart - s_t0) / (double)fr.QuadPart);
    w->vw = (float)W / Ws_Unit(W, H);
    w->vh = (float)H / Ws_Unit(W, H);
    w->hot = g_wsHot;
    __try {
        g_ws->build(w);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        w->n = 0;
        WsFault("build", GetExceptionCode());
    }
    g_wsBack = (BYTE)(w->n && w->back);
}

void Menu_SetMarks(int (*marks)(UiMark *out, int max)) { g_marksFn = marks; }

void Menu_SetHud(const wchar_t *line1, const wchar_t *line2, float bar)
{
    lstrcpynW(g_hud1, line1 ? line1 : L"", 64);
    lstrcpynW(g_hud2, line2 ? line2 : L"", 96);
    g_hudBar = bar;
}

static int g_showFps;
static LARGE_INTEGER g_fpsT0;
static int g_fpsN;

void Menu_ShowFps(int on)
{
    if ((on != 0) == g_showFps)
        return;
    g_fpsT0.QuadPart = 0;
    g_showFps = on != 0;
}

static void FrameFps(UiFrame *f)
{
    LARGE_INTEGER now, hz;
    double s;
    if (!g_showFps) {
        f->fps[0] = 0;
        return;
    }
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&hz);
    s = g_fpsT0.QuadPart ? (double)(now.QuadPart - g_fpsT0.QuadPart) / (double)hz.QuadPart : -1.0;
    if (s < 0.0 || s > 5.0) {
        g_fpsT0 = now;
        g_fpsN = 0;
        if (s < 0.0)
            f->fps[0] = 0;
        return;
    }
    g_fpsN++;
    if (s < 0.5)
        return;
    _snwprintf(f->fps, 15, L"%d FPS", (int)(g_fpsN / s + 0.5));
    f->fps[15] = 0;
    g_fpsT0 = now;
    g_fpsN = 0;
}

/* cheats: names, state, values */
/* item matches a k_place row: key against its iniKey, then its keyIni */
static int ItemIs(const CheatItem *it, const char *key, const wchar_t *enLabel)
{
    if (key)
        return (it->iniKey && !lstrcmpA(it->iniKey, key)) || (it->keyIni && !lstrcmpA(it->keyIni, key));
    return enLabel && it->label[0] && !lstrcmpW(it->label[0], enLabel);
}

/* stable name of an entry (favourites in wicfix.ini), NULL = none */
static const char *EntryId(const Entry *e)
{
    return e->pl ? e->pl->id : e->it->iniKey ? e->it->iniKey : e->it->keyIni;
}

static int EntryById(const char *id)
{
    int i;
    for (i = 0; i < g_nEnt; i++) {
        const char *s = EntryId(&g_ent[i]);
        if (s && !lstrcmpiA(s, id))
            return i;
    }
    return -1;
}

static void EntryName(const Entry *e, int full, wchar_t *buf, int cap)
{
    const wchar_t *s = !e->pl ? LBL(e->it) : full && e->pl->full[g_de] ? e->pl->full[g_de] : e->pl->label[g_de];
    if (e->core == C_TA)
        _snwprintf(buf, cap - 1, s, g_taValue);
    else
        lstrcpynW(buf, s, cap);
    buf[cap - 1] = 0;
}

static void EntryLabel(const Entry *e, wchar_t *buf, int cap) { EntryName(e, 1, buf, cap); }

/* "1x (normal)" -> "1x" */
static void ShortChoice(const Entry *e, int v, wchar_t *buf, int cap)
{
    wchar_t *p;
    buf[0] = 0;
    if (e->it->choices && v >= 0 && v < e->it->nChoices)
        lstrcpynW(buf, CHO(e->it, v), cap);
    p = wcsstr(buf, L" (");
    if (p)
        *p = 0;
    if (e->core == C_TAVAL)
        _snwprintf(buf, cap - 1, L"%d", g_taValue);
}

/* saving and loading: not in co-op and in custom missions */
static int IsSaveLoad(const Entry *e)
{
    if (e->it->iniKey && !lstrcmpA(e->it->iniKey, "AutoSave"))
        return 1;
    return e->it->keyIni && (!lstrcmpA(e->it->keyIni, "QuickSaveKey") || !lstrcmpA(e->it->keyIni, "QuickLoadKey"));
}

/* co-op mission: what would leave the partner behind (tempo, pause, saved games) */
static int CoopLock(const Entry *e)
{
    return e->core == C_SPEED || e->core == C_PAUSE || e->core >= C_SPDOWN || IsSaveLoad(e);
}

static int IsSetting(const Entry *e) { return e->core == C_STATUS || (e->pl && e->pl->fair == 2); }

/* the light: the next choice the running map has */
static int IsLight(const Entry *e) { return e->it->iniKey && !lstrcmpA(e->it->iniKey, "MissionLight"); }
static int LightSkip(const Entry *e, int v)
{
    int n = e->it->nChoices, dir = v == (e->value + n - 1) % n ? n - 1 : 1;
    DWORD m = ModVision_Lights();
    while (v && !(m >> v & 1))
        v = (v + dir) % n;
    return v;
}

static int MateMay(const Entry *e) { return e->core == C_STATUS || (e->mc >= 0 && (g_mateAllow >> e->mc & 1)); }
static int Playing(void) { return g_inMission || g_mateIn; }

static int Ahead(const Entry *e) { return g_ctx == CTX_MAIN && !Playing() && e->it->kind != CK_ACTION && e->core != C_PAUSE && e->core != C_STATUS; }

static int Armed(const Entry *e) { return (e->it->flags & CF_CONFIRM) && GetTickCount() < e->confirmUntil; }

/* why the entry cannot be used now, NULL = it can */
static const wchar_t *EntryWhy(const Entry *e)
{
    if (!e->have)
        return TR(L"Not available with this game version (details in wicfix.log).",
                  L"Mit dieser Spielversion nicht verfügbar (Details in wicfix.log).");
    if (e->core == C_STATUS)
        return NULL;
    if (g_mateIn)
        return MateMay(e) ? NULL : e->mc >= 0 ? TR(L"Not allowed by the host.", L"Vom Host nicht erlaubt.")
                                              : TR(L"In a co-op mission this is up to the host.", L"In einer Koop-Mission ist das Sache des Hosts.");
    if (!g_inMission)
        return Ahead(e) ? NULL : TR(L"Only in a mission.", L"Nur in einer Mission.");
    if (g_coop && CoopLock(e))
        return TR(L"Locked in a co-op mission.", L"In einer Koop-Mission gesperrt.");
    if (!ALLOWED(*e))
        return TR(L"Locked in a LAN game, single player only.", L"Im LAN-Spiel gesperrt, nur im Einzelspieler.");
    if (e->ovr)
        return TR(L"Set by this mission.", L"Diese Mission legt das fest.");
    if (g_custom && IsSaveLoad(e))
        return TR(L"Not possible in custom missions.", L"In eigenen Missionen nicht möglich.");
    return NULL;
}

static void ExplainBlocked(const Entry *e)
{
    wchar_t lab[96];
    EntryLabel(e, lab, 96);
    if (g_mateIn && e->have)
        Msg(3000, M_WARN, e->mc >= 0 ? TR(L"%s: not allowed by the host", L"%s: vom Host nicht erlaubt")
                                     : TR(L"%s: up to the host", L"%s: Sache des Hosts"), lab);
    else if (e->have && ALLOWED(*e) && g_custom && IsSaveLoad(e))
        Msg(4000, M_WARN, TR(L"Saving and loading does not work in custom missions", L"In eigenen Missionen geht Speichern und Laden nicht"));
    else
        Msg(3000, M_WARN, !e->have ? TR(L"%s: not available", L"%s: nicht verfügbar")
                         : g_coop && CoopLock(e) ? TR(L"%s: locked in a co-op mission", L"%s: in einer Koop-Mission gesperrt")
                         : !ALLOWED(*e) ? TR(L"%s: single player only", L"%s: nur Einzelspieler")
                         : e->ovr ? TR(L"%s: set by this mission", L"%s: von dieser Mission festgelegt")
                                  : TR(L"%s: only in a mission", L"%s: nur in einer Mission"), lab);
}

static void SendSet(Entry *e, int v)
{
    if (e->core >= 0 || !e->it->set)
        return;
    __try {
        e->it->set(v);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        EntryFault(e, "set", GetExceptionCode());
    }
}

static void SetValue(Entry *e, int v)
{
    if (v == e->value)
        return;
    if (e->ovr) {
        ExplainBlocked(e);
        return;
    }
    e->value = v;
    if (e->core == C_TAVAL)
        g_taValue = k_taSteps[v];
    if (!g_mateIn || e->core == C_STATUS) {
        SendSet(e, v);
        if (Ahead(e) && e->core < 0 && e->it->reset)
            __try {
                e->it->reset();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                EntryFault(e, "reset", GetExceptionCode());
            }
        SaveEntry(e);
    }
    if (e->core == C_SPEED)
        Log("Cheat: game speed = %.2f", k_speeds[e->value]);
    else if (e->it->kind == CK_TOGGLE)
        Log("Cheat: %s = %s", e->it->iniKey ? e->it->iniKey : A(e->it->label[0]), e->value ? "ON" : "OFF");
    else
        Log("Cheat: %s = %d (%s)", e->it->iniKey ? e->it->iniKey : A(e->it->label[0]), e->value, A(e->it->choices[e->value][0]));
}

void Cheat_Override(const char *iniKey, int value)
{
    int i = iniKey ? EntryById(iniKey) : -1;
    Entry *e = i >= 0 ? &g_ent[i] : NULL;
    int before;
    if (!e || !e->have || e->it->kind == CK_ACTION) {
        Log("Mission setting %s=%d: not available", iniKey ? iniKey : "?", value);
        return;
    }
    before = Eff(e);
    e->ovr = 1;
    e->ovrVal = e->it->kind == CK_TOGGLE ? value != 0 : IClamp(value, 0, e->it->nChoices - 1);
    if (e->ovrVal != before)
        SendSet(e, e->ovrVal);
    Log("Mission setting: %s = %d (own value %d kept)", iniKey, e->ovrVal, e->value);
}

void Cheat_OverrideClear(void)
{
    int i, n = 0;
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (!e->ovr)
            continue;
        e->ovr = 0;
        n++;
        if (e->have && e->ovrVal != e->value)
            SendSet(e, e->value);
    }
    if (n)
        Log("Mission settings taken back (%d)", n);
}

static int AnyCheatOn(void)
{
    int i;
    for (i = 0; i < g_nEnt; i++) {
        const Entry *e = &g_ent[i];
        if (!e->have || e->ovr || !ALLOWED(*e) || e->it->kind == CK_ACTION || e->value == e->normal || (e->pl && e->pl->fair))
            continue;
        if (e->core != C_SPEED || e->value < e->normal)
            return 1;
    }
    return 0;
}

int Cheat_AnyUsed(void) { return g_cheated || AnyCheatOn(); }

/* cheats switched on by the player (status line, hint, "all off") */
static int CountsAsOn(const Entry *e)
{
    return e->have && ALLOWED(*e) && !e->ovr && !IsSetting(e) && e->it->kind != CK_ACTION && e->value != e->normal;
}

static int ActiveCount(void)
{
    int i, on = 0;
    for (i = 0; i < g_nEnt; i++)
        on += CountsAsOn(&g_ent[i]);
    return on;
}

static void AllOff(void)
{
    int i, n = 0;
    for (i = 0; i < g_nEnt; i++)
        if (CountsAsOn(&g_ent[i])) {
            SetValue(&g_ent[i], g_ent[i].normal);
            n++;
        }
    Msg(3000, M_INFO, n ? TR(L"All cheats off (%d)", L"Alle Cheats aus (%d)") : TR(L"No cheat was on", L"Es war kein Cheat an"), n);
}

/* the three keys for the game speed: moves the slider */
static void SpeedKey(int core)
{
    Entry *e = &CORE(C_SPEED);
    wchar_t v[24];
    SetValue(e, core == C_SPNORM ? SPEED_NORMAL : IClamp(e->value + (core == C_SPUP ? 1 : -1), 0, NSPEED - 1));
    if (e->ovr)
        return;
    ShortChoice(e, e->value, v, 24);
    Msg(2500, M_INFO, L"%s: %s", e->pl->label[g_de], v);
}

static void RunAction(Entry *e, DWORD game)
{
    if (!ALLOWED(*e))
        return;
    if (g_mateIn) {
        g_mateHeal++;
        Msg(3000, M_INFO, TR(L"Your units are being healed", L"Deine Einheiten werden geheilt"));
        return;
    }
    if (!game) {
        if (g_lanBots)
            Msg(4000, M_WARN, TR(L"Only possible in a single-player mission or a LAN game against bots only",
                                 L"Nur in einer Einzelspieler-Mission oder einem LAN-Spiel nur gegen Bots möglich"));
        else
            Msg(4000, M_WARN, TR(L"Only possible during a single-player mission", L"Nur während einer Einzelspieler-Mission möglich"));
        return;
    }
    if (e->core >= C_SPDOWN) {
        SpeedKey(e->core);
        return;
    }
    if (g_custom && IsSaveLoad(e)) {
        ExplainBlocked(e);
        return;
    }
    if (e->it->flags & CF_CONFIRM) {
        if (GetTickCount() >= e->confirmUntil) {
            e->confirmUntil = GetTickCount() + 4000;
            return;
        }
        e->confirmUntil = 0;
    }
    if (e->it->flags & CF_CLOSEMENU)
        Menu_Close();
    if (!IsSaveLoad(e))
        g_cheated = 1;
    if (e->core == C_WIN) {
        DoWin(game);
        return;
    }
    if (e->it->action) {
        Log("Cheat: action '%s'", A(e->it->label[0]));
        __try {
            e->it->action(game, RD(G_PLAYER));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            EntryFault(e, "action", GetExceptionCode());
            Msg(5000, M_WARN, TR(L"That did not work (error caught)", L"Das hat nicht geklappt (Fehler abgefangen)"));
        }
    }
}

/* new position of a choice / slider after UO_SET or UO_STEP */
static int NewPos(int op, int v, int pos, int n)
{
    return IClamp(op == UO_STEP ? pos + v : v, 0, n - 1);
}

/* favourites */
#define MAXFAV 24
static char g_fav[MAXFAV][40];
static int g_nFav;
static UiRow g_favRow[MAXFAV];
static BYTE g_favSeen[MAXFAV];
static const char *const k_pgKey[PG_COUNT] = { "Fav", "Reinf", "Units", "TA", "Combat", "View", "Game", "Survival", "Editor", "Coop",
                                               "Graphics", "Engine", "Log", "Menu", "Info" };

static int FavFind(const char *key)
{
    int i;
    for (i = 0; i < g_nFav; i++)
        if (!lstrcmpiA(g_fav[i], key))
            return i;
    return -1;
}

static void FavLoad(void)
{
    char s[MAXFAV * 40], *p, *q;
    GetPrivateProfileStringA("Menu", "Favorites", k_favDef, s, sizeof(s), g_ini);
    g_nFav = 0;
    memset(g_favSeen, 0, sizeof(g_favSeen));
    for (p = s; *p && g_nFav < MAXFAV; p = q) {
        char *end;
        for (q = p; *q && *q != ','; q++)
            ;
        end = q;
        if (*q)
            q++;
        while (p < end && (*p == ' ' || *p == '\t'))
            p++;
        while (end > p && (end[-1] == ' ' || end[-1] == '\t'))
            end--;
        *end = 0;
        if (*p && lstrlenA(p) < 40 && FavFind(p) < 0)
            lstrcpyA(g_fav[g_nFav++], p);
    }
}

static void FavSave(void)
{
    char s[MAXFAV * 40 + 1];
    int i;
    s[0] = 0;
    for (i = 0; i < g_nFav; i++) {
        if (i)
            lstrcatA(s, ",");
        lstrcatA(s, g_fav[i]);
    }
    WritePrivateProfileStringA("Menu", "Favorites", s, g_ini);
}

/* page and row id behind favourite i */
static int FavTarget(int i, int *page, int *id)
{
    const char *dot;
    int p, n, e;
    if (i < 0 || i >= g_nFav)
        return 0;
    e = EntryById(g_fav[i]);
    if (e >= 0) {
        *page = g_ent[e].page;
        *id = e;
        return 1;
    }
    dot = strchr(g_fav[i], '.');
    if (!dot)
        return 0;
    n = (int)(dot - g_fav[i]);
    for (p = 0; p < PG_COUNT; p++)
        if (lstrlenA(k_pgKey[p]) == n && !_strnicmp(k_pgKey[p], g_fav[i], n)) {
            *page = p;
            *id = atoi(dot + 1);
            return p != PG_FAV && g_pages[p] != NULL;
        }
    return 0;
}

static int MenuRowEntry(int id);

static int FavKey(int p, int id, char *out, int cap)
{
    const char *s = NULL;
    if (p == PG_FAV) {
        if (id < 0 || id >= g_nFav)
            return 0;
        s = g_fav[id];
    } else if (p >= PG_REINF && p <= PG_GAME) {
        if (id < 0 || id >= g_nEnt || (s = EntryId(&g_ent[id])) == NULL)
            return 0;
    } else if (p == PG_MENU && MenuRowEntry(id) >= 0) {
        s = EntryId(&g_ent[MenuRowEntry(id)]);
    }
    if (s) {
        lstrcpynA(out, s, cap);
        return 1;
    }
    _snprintf(out, cap - 1, "%s.%d", k_pgKey[p], id);
    out[cap - 1] = 0;
    return 1;
}

static void ToggleFav(int i)
{
    const UiRow *r = &g_frame.rows[i];
    char key[40];
    int k;
    if (!RowSel(i) || !(r->flags & URF_FAVABLE) || !FavKey(g_page, r->id, key, sizeof(key)))
        return;
    k = FavFind(key);
    if (k >= 0) {
        for (; k + 1 < g_nFav; k++)
            lstrcpyA(g_fav[k], g_fav[k + 1]);
        g_nFav--;
    } else if (g_nFav >= MAXFAV) {
        Msg(4000, M_WARN, TR(L"No more than %d favorites", L"Mehr als %d Favoriten gehen nicht"), MAXFAV);
        return;
    } else {
        lstrcpyA(g_fav[g_nFav++], key);
    }
    memset(g_favSeen, 0, sizeof(g_favSeen));
    FavSave();
    Log("Favorites: %s %s", key, FavFind(key) >= 0 ? "added" : "removed");
    if (g_page == PG_FAV)
        g_sel = i;
    Refresh();
    g_hitOk = 0;
}

/* cheat pages */
static void EntryRow(int i, UiRow *r, int full)
{
    const Entry *e = &g_ent[i];
    const CheatItem *it = e->it;
    const wchar_t *why = EntryWhy(e), *d = e->pl ? e->pl->desc[g_de] : L"";
    const char *id = EntryId(e);
    wchar_t desc[200];
    int v = ALLOWED(*e) ? Eff(e) : e->normal;
    r->id = i;
    r->bar = -1.0f;
    EntryName(e, full, r->label, 72);
    if (it->kind == CK_TOGGLE) {
        r->kind = UR_TOGGLE;
        lstrcpynW(r->value, v ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"), 64);
        if (v)
            r->flags |= URF_ON;
    } else if (it->kind == CK_CHOICE) {
        r->kind = e->pl && e->pl->slider ? UR_SLIDER : UR_CHOICE;
        ShortChoice(e, v, r->value, 64);
        r->pos = v;
        r->n = it->nChoices;
        if (v != e->normal)
            r->flags |= URF_ON;
    } else {
        r->kind = UR_ACTION;
        lstrcpynW(r->value, e->pl && e->pl->button[g_de] ? e->pl->button[g_de] : TR(L"Run", L"Ausführen"), 64);
        if (Armed(e)) {
            r->flags |= URF_ARMED;
            lstrcpynW(r->value, TR(L"Sure?", L"Sicher?"), 64);
        }
    }
    if (why)
        r->flags |= URF_NA;
    if (id)
        r->flags |= URF_FAVABLE | (FavFind(id) >= 0 ? URF_FAV : 0);
    if (e->key)
        lstrcpynW(r->key, e->keyName, 16);
    _snwprintf(desc, 199, d, g_taValue);
    desc[199] = 0;
    if (!why && Ahead(e))
        why = TR(L"Counts in the next mission.", L"Gilt in der nächsten Mission.");
    if (why)
        _snwprintf(r->desc, 199, L"%s %s", why, desc);
    else
        lstrcpynW(r->desc, desc, 200);
    r->desc[199] = 0;
    if (e->pl && e->pl->risk[g_de])
        lstrcpynW(r->risk, e->pl->risk[g_de], 120);
    if (v && IsLight(e) && !(ModVision_Lights() >> v & 1))
        lstrcpynW(r->risk, TR(L"This map does not have this lighting.", L"Diese Karte hat dieses Licht nicht."), 120);
}

static int HeadRow(UiRow *r, const wchar_t *text)
{
    r->kind = UR_HEAD;
    r->id = -1;
    lstrcpynW(r->label, text, 72);
    return 1;
}

static int NoteRow(UiRow *r, const wchar_t *text)
{
    r->kind = UR_NOTE;
    r->id = -1;
    lstrcpynW(r->label, text, 72);
    return 1;
}

static int CheatRows(int page, UiRow *out, int max)
{
    int i, n = 0, head = -1;
    for (i = 0; i < g_nEnt && n + 2 <= max; i++) {
        const Entry *e = &g_ent[i];
        int h = e->pl ? e->pl->head : H_OTHER;
        if (e->page != page)
            continue;
        if (h != head)
            n += HeadRow(&out[n], k_heads[h][g_de]);
        head = h;
        EntryRow(i, &out[n++], 0);
    }
    return n;
}

static void CheatAct(int id, int op, int v)
{
    Entry *e;
    if (id < 0 || id >= g_nEnt)
        return;
    e = &g_ent[id];
    if (EntryWhy(e)) {
        ExplainBlocked(e);
        return;
    }
    switch (e->it->kind) {
    case CK_TOGGLE:
        if (op == UO_SET)
            SetValue(e, v != 0);
        break;
    case CK_CHOICE:
        if (op == UO_SET || op == UO_STEP) {
            v = NewPos(op, v, e->value, e->it->nChoices);
            SetValue(e, IsLight(e) ? LightSkip(e, v) : v);
        }
        break;
    default:
        if (op == UO_RUN)
            RunAction(e, ActiveGame());
        break;
    }
}

/* number in the navigation: cheats switched on in that page */
static int PageOnCount(int page)
{
    int i, on = 0;
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].page == page)
            on += CountsAsOn(&g_ent[i]);
    return on;
}

#define CHEATPAGE(fn, pg) \
    static int fn##_Rows(UiRow *out, int max) { return CheatRows(pg, out, max); } \
    static int fn##_Badge(void) { return PageOnCount(pg); }
CHEATPAGE(Reinf, PG_REINF)
CHEATPAGE(Units, PG_UNITS)
CHEATPAGE(TacAid, PG_TA)
CHEATPAGE(Combat, PG_COMBAT)
CHEATPAGE(View, PG_VIEW)
CHEATPAGE(Game, PG_GAME)

static int Fav_Rows(UiRow *out, int max)
{
    BYTE fresh[MAXFAV] = { 0 };
    int i, j, p, n = 0, tp[MAXFAV], tid[MAXFAV], known[MAXFAV];
    for (i = 0; i < g_nFav; i++)
        known[i] = FavTarget(i, &tp[i], &tid[i]);
    for (p = PG_SURVIVAL; p < PG_COUNT; p++) {
        int m;
        for (i = 0; i < g_nFav && !(known[i] && tp[i] == p && EntryById(g_fav[i]) < 0); i++)
            ;
        if (i == g_nFav || PageCrumb(p))
            continue;
        m = PageRows(p, g_tmpRow);
        for (i = 0; i < g_nFav; i++)
            for (j = 0; known[i] && tp[i] == p && j < m; j++)
                if (g_tmpRow[j].id == tid[i]) {
                    g_favRow[i] = g_tmpRow[j];
                    g_favSeen[i] = fresh[i] = 1;
                }
    }
    for (i = 0; i < g_nFav && n + 1 < max; i++) {
        int e = known[i] ? EntryById(g_fav[i]) : -1;
        if (e >= 0) {
            EntryRow(e, &out[n], 1);
        } else if (known[i] && g_favSeen[i]) {
            out[n] = g_favRow[i];
            out[n].flags &= ~URF_DELETABLE;
            if (!fresh[i]) {
                out[n].kind = UR_LINK;
                out[n].flags = 0;
                out[n].value[0] = 0;
            }
        } else {
            continue;
        }
        out[n].id = i;
        out[n].flags |= URF_FAVABLE | URF_FAV;
        n++;
    }
    if (n < max)
        n += NoteRow(&out[n], n ? TR(L"Click a star (or press Shift+Enter) to add or remove an entry here.",
                                     L"Stern anklicken (oder Umschalt+Enter): aufnehmen oder entfernen.")
                                : TR(L"No favorites yet. Click a star on one of the other pages.",
                                     L"Noch keine Favoriten. Klick auf einer anderen Seite auf einen Stern."));
    return n;
}

static void Fav_Act(int id, int op, int v)
{
    int page, row;
    if (!FavTarget(id, &page, &row))
        return;
    if (EntryById(g_fav[id]) >= 0) {
        CheatAct(row, op, v);
        return;
    }
    if (PageCrumb(page)) {
        SetPage(page);
        return;
    }
    g_actPage = page;
    g_actId = row;
    g_pages[page]->act(row, op, v);
    if (op == UO_RUN && g_menuOpen && PageCrumb(page))
        SetPage(page);
}

/* page "Menü" */
enum { MR_LANG, MR_SIZE, MR_OPACITY, MR_STATUS, MR_POS, MR_KEYMENU, MR_KEYPAUSE, MR_KEYSAVE, MR_KEYLOAD, MR_RESTORE, MR_LAN,
       MR_KEYHEAL, MR_KEYSPDOWN, MR_KEYSPUP, MR_KEYSPNORM };

static int KeyEntry(const char *keyIni)
{
    int i;
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].it->keyIni && !lstrcmpA(g_ent[i].it->keyIni, keyIni))
            return i;
    return -1;
}

static int MenuRowEntry(int id)
{
    if (!g_nEnt)
        return -1;
    return id == MR_STATUS ? g_coreEnt[C_STATUS] : id == MR_KEYPAUSE ? KeyEntry("TacticalPauseKey")
         : id == MR_KEYSAVE ? KeyEntry("QuickSaveKey") : id == MR_KEYLOAD ? KeyEntry("QuickLoadKey")
         : id == MR_KEYHEAL ? KeyEntry("HealKey") : id >= MR_KEYSPDOWN && id <= MR_KEYSPNORM ? g_coreEnt[C_SPDOWN + id - MR_KEYSPDOWN] : -1;
}

static UiRow *MRow(UiRow *r, int id, int kind, DWORD flags, const wchar_t *label, const wchar_t *value, const wchar_t *desc)
{
    char key[40];
    r->id = id;
    r->kind = kind;
    r->bar = -1.0f;
    r->flags = flags;
    if ((flags & URF_FAVABLE) && FavKey(PG_MENU, id, key, sizeof(key)) && FavFind(key) >= 0)
        r->flags |= URF_FAV;
    lstrcpynW(r->label, label, 72);
    lstrcpynW(r->value, value, 64);
    lstrcpynW(r->desc, desc, 200);
    return r;
}

static int KeyRow(UiRow *r, int id, const wchar_t *label, const wchar_t *desc)
{
    int e = MenuRowEntry(id);
    if (id != MR_KEYMENU && e < 0)
        return 0;
    MRow(r, id, UR_KEY, 0, label, id == MR_KEYMENU ? g_keyName : g_ent[e].key ? g_ent[e].keyName : TR(L"none", L"keine"), desc);
    return 1;
}

static int Menu_Rows(UiRow *out, int max)
{
    static const wchar_t *const k_lang[3][2] = { { L"automatic", L"automatisch" }, { L"Deutsch", L"Deutsch" }, { L"English", L"English" } };
    const wchar_t *how = TR(L"Click, then press the new key. Del = no key, Esc cancels.",
                            L"Anklicken, dann die neue Taste drücken. Entf = keine Taste, Esc bricht ab.");
    wchar_t v[16];
    UiRow *r;
    int n = 0;
    if (max < 20)
        return 0;
    n += HeadRow(&out[n], TR(L"Look", L"Aussehen"));
    r = MRow(&out[n++], MR_LANG, UR_CHOICE, URF_FAVABLE, TR(L"Language", L"Sprache"), k_lang[g_langPos][g_de],
             TR(L"Automatic takes the language of the game.", L"Automatisch nimmt die Sprache des Spiels."));
    r->pos = g_langPos;
    r->n = 3;
    _snwprintf(v, 15, L"%d %%", g_size);
    v[15] = 0;
    r = MRow(&out[n++], MR_SIZE, UR_SLIDER, URF_FAVABLE | URF_NEW, TR(L"Size", L"Größe"), v,
             TR(L"Makes the whole menu smaller or larger.", L"Macht das ganze Menü kleiner oder größer."));
    r->pos = (g_size - 80) / 10;
    r->n = 6;
    _snwprintf(v, 15, L"%d %%", g_opacity);
    v[15] = 0;
    r = MRow(&out[n++], MR_OPACITY, UR_SLIDER, URF_FAVABLE | URF_NEW, TR(L"Opacity", L"Deckkraft"), v,
             TR(L"How much of the game shines through.", L"Wie stark das Spiel durchscheint."));
    r->pos = (g_opacity - 60) / 10;
    r->n = 5;
    if (g_nEnt) {
        EntryRow(g_coreEnt[C_STATUS], &out[n], 1);
        out[n++].id = MR_STATUS;
    }
    MRow(&out[n++], MR_POS, UR_ACTION, URF_FAVABLE, TR(L"Place of the menu", L"Platz des Menüs"), TR(L"Reset", L"Zurücksetzen"),
         TR(L"Puts the menu back to its normal place. Drag it by its title bar to move it.",
            L"Setzt das Menü wieder an den normalen Platz. Verschieben: an der Titelleiste ziehen."));
    n += HeadRow(&out[n], TR(L"Control", L"Bedienung"));
    n += KeyRow(&out[n], MR_KEYMENU, TR(L"Key for the menu", L"Taste für das Menü"),
                TR(L"Click, then press the new key. Esc cancels.", L"Anklicken, dann die neue Taste drücken. Esc bricht ab."));
    n += KeyRow(&out[n], MR_KEYPAUSE, TR(L"Key for the tactical pause", L"Taste für die taktische Pause"), how);
    n += KeyRow(&out[n], MR_KEYSAVE, TR(L"Key for quicksave", L"Taste für Schnellspeichern"), how);
    n += KeyRow(&out[n], MR_KEYLOAD, TR(L"Key for quickload", L"Taste für Schnellladen"), how);
    n += KeyRow(&out[n], MR_KEYHEAL, TR(L"Key for healing all units", L"Taste für alle heilen"), how);
    n += KeyRow(&out[n], MR_KEYSPDOWN, TR(L"Key for a slower game", L"Taste für Spiel langsamer"), how);
    n += KeyRow(&out[n], MR_KEYSPUP, TR(L"Key for a faster game", L"Taste für Spiel schneller"), how);
    n += KeyRow(&out[n], MR_KEYSPNORM, TR(L"Key for normal speed", L"Taste für normales Tempo"), how);
    if (!g_nEnt)
        return n;
    n += HeadRow(&out[n], L"Cheats");
    MRow(&out[n++], MR_RESTORE, UR_TOGGLE, URF_NEW | (g_restore ? URF_ON : 0), TR(L"Cheats on again at the next start", L"Cheats beim Start wieder an"),
         g_restore ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"),
         TR(L"Off: every session starts without cheats.", L"Aus: Jede Sitzung beginnt ohne Cheats."));
    MRow(&out[n++], MR_LAN, UR_TOGGLE, g_lanBots ? URF_ON : 0, TR(L"Also in LAN games against bots", L"Auch im LAN-Spiel gegen Bots"),
         g_lanBots ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"),
         TR(L"Only in a LAN game you host against bots. Switches itself off when another player joins.",
            L"Nur im selbst erstellten LAN-Spiel gegen Bots. Schaltet sich ab, sobald ein weiterer Mensch mitspielt."));
    return n;
}

/* what "automatic" means */
static int AutoGerman(void)
{
    char path[MAX_PATH], buf[4097];
    WIN32_FIND_DATAA fd;
    HANDLE f, h;
    DWORD n = 0;
    char *p;
    if (g_langAuto >= 0)
        return g_langAuto;
    g_langAuto = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_GERMAN;
    _snprintf(path, MAX_PATH - 1, "%sgoggame-*.info", g_dir);   /* "language" : "german" */
    path[MAX_PATH - 1] = 0;
    f = FindFirstFileA(path, &fd);
    if (f == INVALID_HANDLE_VALUE)
        return g_langAuto;
    FindClose(f);
    _snprintf(path, MAX_PATH - 1, "%s%s", g_dir, fd.cFileName);
    path[MAX_PATH - 1] = 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return g_langAuto;
    if (!ReadFile(h, buf, sizeof(buf) - 1, &n, NULL))
        n = 0;
    CloseHandle(h);
    buf[n] = 0;
    p = strstr(buf, "\"language\"");
    if (p && (p = strchr(p + 10, ':')) != NULL && (p = strchr(p, '"')) != NULL)
        g_langAuto = !_strnicmp(p + 1, "german", 6) || !_strnicmp(p + 1, "de", 2);
    return g_langAuto;
}

static void SetHotkey(int row, DWORD k);

static void ResetMenuPos(void);

static void Menu_Act(int id, int op, int v)
{
    static const char *const k_lang[3] = { "auto", "de", "en" };
    switch (id) {
    case MR_LANG:
        g_langPos = NewPos(op, v, g_langPos, 3);
        Cfg_SetStr("Language", k_lang[g_langPos]);
        g_de = g_langPos == 0 ? AutoGerman() : g_langPos == 1;
        Log("Menu language: %s (%s)", k_lang[g_langPos], g_de ? "German" : "English");
        break;
    case MR_SIZE:
        g_size = 80 + 10 * NewPos(op, v, (g_size - 80) / 10, 6);
        MenuIniSet("Size", g_size);
        break;
    case MR_OPACITY:
        g_opacity = 60 + 10 * NewPos(op, v, (g_opacity - 60) / 10, 5);
        MenuIniSet("Opacity", g_opacity);
        break;
    case MR_STATUS:
        CheatAct(g_coreEnt[C_STATUS], op, v);
        break;
    case MR_POS:
        if (op == UO_RUN)
            ResetMenuPos();
        break;
    case MR_KEYMENU:
    case MR_KEYPAUSE:
    case MR_KEYSAVE:
    case MR_KEYLOAD:
    case MR_KEYHEAL:
    case MR_KEYSPDOWN:
    case MR_KEYSPUP:
    case MR_KEYSPNORM:
        if (op == UO_KEY)
            SetHotkey(id, (DWORD)v);
        break;
    case MR_RESTORE:
        if (op == UO_SET) {
            g_restore = v != 0;
            MenuIniSet("RestoreCheats", g_restore);
        }
        break;
    case MR_LAN:
        if (op == UO_SET) {
            g_lanBots = (BYTE)(v != 0);
            WritePrivateProfileStringA("Cheats", IniKey("LanBots"), g_lanBots ? "1" : "0", g_ini);
            Log("LAN games against bots: %s", g_lanBots ? "on" : "off");
        }
        break;
    }
}

static const UiPage k_myPages[] = {
    { PG_FAV,    UIS_FAV,    IC_STAR,    { L"Favorites", L"Favoriten" },         Fav_Rows,    Fav_Act,  NULL, NULL, NULL },
    { PG_REINF,  UIS_CHEATS, IC_CHUTE,   { L"Reinforcements", L"Verstärkung" },   Reinf_Rows,  CheatAct, NULL, NULL, Reinf_Badge },
    { PG_UNITS,  UIS_CHEATS, IC_TANK,    { L"Units", L"Einheiten" },              Units_Rows,  CheatAct, NULL, NULL, Units_Badge },
    { PG_TA,     UIS_CHEATS, IC_TARGET,  { L"Tactical aid", L"Hilfswaffen" },     TacAid_Rows, CheatAct, NULL, NULL, TacAid_Badge },
    { PG_COMBAT, UIS_CHEATS, IC_BURST,   { L"Combat", L"Kampf" },                 Combat_Rows, CheatAct, NULL, NULL, Combat_Badge },
    { PG_VIEW,   UIS_CHEATS, IC_EYE,     { L"View", L"Ansicht" },                 View_Rows,   CheatAct, NULL, NULL, View_Badge },
    { PG_GAME,   UIS_CHEATS, IC_CLOCK,   { L"Game", L"Spiel" },                   Game_Rows,   CheatAct, NULL, NULL, Game_Badge },
    { PG_MENU,   UIS_WICFIX, IC_SLIDERS, { L"Menu", L"Menü" },                    Menu_Rows,   Menu_Act, NULL, NULL, NULL },
};

/* what a click or key does to a row */
static int RowVal(const UiRow *r)
{
    const wchar_t *p;
    DWORD h = 0;
    if (r->kind == UR_TOGGLE)
        return (r->flags & URF_ON) != 0;
    if (r->kind == UR_CHOICE || r->kind == UR_SLIDER)
        return r->pos;
    for (p = r->value; *p; p++)
        h = h * 31 + *p;
    return (int)h;
}

static void DoAct(int id, int op, int v)
{
    int pg = g_page, i = FindRow(id), before = i >= 0 ? RowVal(&g_frame.rows[i]) : 0, now;
    if (!g_pages[pg])
        return;
    g_actPage = pg;
    g_actId = id;
    g_actDirty = 0;
    g_inAct = 1;
    __try {
        g_pages[pg]->act(id, op, v);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(pg, "act", GetExceptionCode());
        Msg(5000, M_WARN, TR(L"That did not work (error caught)", L"Das hat nicht geklappt (Fehler abgefangen)"));
    }
    g_inAct = 0;
    g_keepSel = op != UO_RUN;
    Refresh();
    g_keepSel = 0;
    g_hitOk = 0;
    if (g_actDirty) {
        i = g_page == pg ? FindRow(id) : -1;
        now = i >= 0 ? RowVal(&g_frame.rows[i]) : before + 1;
        DirtyNote(g_actPage, g_actId, before, now);
    }
}

int Menu_PageRows(int page, UiRow *out) { return PageRows(page, out); }
void Menu_SetInput(const wchar_t *text) { lstrcpynW(g_text, text, 64); }
int Menu_Where(void) { return g_ctx == CTX_MISSION ? MW_MISSION : g_ctx != CTX_MAIN ? MW_NOWHERE : g_mainSelf ? MW_MAIN : MW_SUB; }
const wchar_t *Menu_KeyName(void) { return g_keyName; }
void Menu_PageAct(int page, int id, int op, int v)
{
    if (page < 0 || page >= PG_COUNT || !g_pages[page])
        return;
    __try {
        g_pages[page]->act(id, op, v);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(page, "act", GetExceptionCode());
        Msg(5000, M_WARN, TR(L"That did not work (error caught)", L"Das hat nicht geklappt (Fehler abgefangen)"));
    }
}

static void CapStart(int kind, const UiRow *r)
{
    g_cap = kind;
    g_capId = r->id;
    g_capFresh = 1;
    g_armId = -1;
    lstrcpynW(g_text, kind == CAP_TEXT ? r->value : L"", 64);
}

static void CapDone(int op, int v)
{
    int id = g_capId;
    CapEnd();
    Refresh();
    DoAct(id, op, v);
}

static void ExplainRow(const UiRow *r)
{
    int page = g_page, id = r->id;
    if (page == PG_FAV && !FavTarget(id, &page, &id))
        return;
    if (page >= PG_REINF && page <= PG_GAME && id >= 0 && id < g_nEnt)
        ExplainBlocked(&g_ent[id]);
    else
        Msg(4000, M_WARN, L"%s", r->desc[0] ? r->desc : TR(L"Not available now", L"Geht gerade nicht"));
}

static void StepRow(const UiRow *r, int d, int wrap)
{
    if (r->pos + d >= 0 && r->pos + d < r->n)
        DoAct(r->id, UO_STEP, d);
    else if (wrap && r->n > 1)
        DoAct(r->id, UO_SET, d > 0 ? 0 : r->n - 1);
}

/* Enter or a click of the primary button on row i */
static void PressRow(int i)
{
    const UiRow *r = &g_frame.rows[i];
    if (r->flags & URF_NA) {
        ExplainRow(r);
        return;
    }
    switch (r->kind) {
    case UR_TOGGLE: DoAct(r->id, UO_SET, !(r->flags & URF_ON)); break;
    case UR_CHOICE:
    case UR_SLIDER: StepRow(r, 1, 1); break;
    case UR_ACTION:
    case UR_LINK:   DoAct(r->id, UO_RUN, 0); break;
    case UR_KEY:    CapStart(CAP_KEY, r); break;
    case UR_TEXT:   CapStart(CAP_TEXT, r); break;
    }
}

static void PressDelete(int i)
{
    const UiRow *r = &g_frame.rows[i];
    if (!(r->flags & URF_DELETABLE))
        return;
    if (g_armId == r->id && GetTickCount() < g_armUntil) {
        g_armId = -1;
        DoAct(r->id, UO_DELETE, 0);
        return;
    }
    g_armId = r->id;
    g_armUntil = GetTickCount() + 4000;
}

/* quick bar */
enum { BT_PAUSE, BT_SAVE, BT_OFF, BT_CLOSE };

static void PressButton(int id)
{
    int e = id == BT_PAUSE && g_nEnt ? g_coreEnt[C_PAUSE] : id == BT_SAVE ? KeyEntry("QuickSaveKey") : -1;
    if (id == BT_CLOSE) {
        Menu_Close();
    } else if (id == BT_OFF) {
        AllOff();
    } else if (e >= 0) {
        CheatAct(e, id == BT_PAUSE ? UO_SET : UO_RUN, !g_ent[e].value);
    }
    if (g_menuOpen) {
        Refresh();
        g_hitOk = 0;
    }
}

/* keyboard: hotkeys, menu keys, key capture, text entry */
#define DIK_BACK   0x0E
#define DIK_DELETE 0xD3

static DWORD g_kb;

static void KeyNameOf(DWORD k, wchar_t *buf, int cap)   /* the game's own */
{
    BYTE *r = g_kb ? KeyRec(g_kb, k) : NULL;
    if (r && ((wchar_t *)r)[0])
        lstrcpynW(buf, (const wchar_t *)r, cap);
    else if (cap > 8)
        _snwprintf(buf, cap - 1, L"DIK %02X", k);
    buf[cap - 1] = 0;
}

static int IsHotkey(DWORD k)
{
    int i;
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].key == k)
            return 1;
    return k == g_menuKey;
}

static const wchar_t *KeyOwner(DWORD k, int own)
{
    static wchar_t s_name[96];
    int i;
    for (i = 0; i < (int)sizeof(k_navKeys); i++)
        if (k == k_navKeys[i])
            return TR(L"the menu itself", L"das Menü selbst");
    if (k == DIK_BACK || k == DIK_DELETE)
        return TR(L"the menu itself", L"das Menü selbst");
    if (k == g_menuKey && own != -2)
        return TR(L"opening the menu", L"Menü öffnen");
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].key == k && i != own) {
            EntryLabel(&g_ent[i], s_name, 96);
            return s_name;
        }
    return NULL;
}

static void SetHotkey(int row, DWORD k)   /* row = MR_KEY*, k = DIK code, 0 = none */
{
    char v[16];
    int e = MenuRowEntry(row);
    if (row == MR_KEYMENU && !k) {
        Msg(4000, M_WARN, TR(L"The menu needs a key", L"Das Menü braucht eine Taste"));
        return;
    }
    if (row != MR_KEYMENU && e < 0)
        return;
    _snprintf(v, sizeof(v) - 1, "0x%02X", k);
    v[sizeof(v) - 1] = 0;
    if (row == MR_KEYMENU) {
        g_menuKey = k;
        KeyNameOf(k, g_keyName, 32);
        WritePrivateProfileStringA("Cheats", IniKey("MenuKey"), v, g_ini);
        Log("Menu key: %s", v);
    } else {
        g_ent[e].key = k;
        g_ent[e].keyName[0] = 0;
        if (k)
            KeyNameOf(k, g_ent[e].keyName, 16);
        WritePrivateProfileStringA("Cheats", IniKey(g_ent[e].it->keyIni), k ? v : "0", g_ini);
        Log("Hotkey %s: %s", g_ent[e].it->keyIni, k ? v : "none");
    }
}

static int KeyRepeat(DWORD dik, int pressed)
{
    static DWORD s_dik, s_next;
    DWORD now = GetTickCount();
    if (pressed) {
        s_dik = dik;
        s_next = now + 400;
        return 1;
    }
    if (s_dik != dik)
        return 0;
    if (!KeyDownNow(dik)) {
        s_dik = 0;
        return 0;
    }
    if ((int)(now - s_next) < 0)
        return 0;
    s_next = now + 50;
    return 1;
}

/* characters typed with key dik in the active keyboard layout */
static int KeyChars(DWORD dik, wchar_t *out, int cap)
{
    static const wchar_t k_pad[13] = L"789-456+1230";   /* number block 0x47..0x52 with Num Lock */
    BYTE ks[256] = { 0 };
    HKL hkl = GetKeyboardLayout(0);
    UINT sc = (dik & 0x7F) | ((dik & 0x80) ? 0xE000 : 0), vk = MapVirtualKeyExW(sc, MAPVK_VSC_TO_VK_EX, hkl);
    int n;
    if (dik >= 0x47 && dik <= 0x52 && ((GetKeyState(VK_NUMLOCK) & 1) || dik == 0x4A || dik == 0x4E)) {
        out[0] = k_pad[dik - 0x47];
        return 1;
    }
    if (!vk || (dik >= 0x47 && dik <= 0x53))
        return 0;
    if (ASYNCKEY(VK_SHIFT) & 0x8000)
        ks[VK_SHIFT] = ks[VK_LSHIFT] = 0x80;
    if (ASYNCKEY(VK_CONTROL) & 0x8000)
        ks[VK_CONTROL] = ks[VK_LCONTROL] = 0x80;
    if (ASYNCKEY(VK_MENU) & 0x8000)
        ks[VK_MENU] = ks[VK_LMENU] = 0x80;
    if (ASYNCKEY(VK_RMENU) & 0x8000)
        ks[VK_MENU] = ks[VK_RMENU] = ks[VK_CONTROL] = ks[VK_LCONTROL] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1)
        ks[VK_CAPITAL] = 1;
    n = ToUnicodeEx(vk, sc & 0xFF, ks, out, cap, 0, hkl);
    return n < 0 ? 0 : n;
}

static int CtrlDown(void);
static void PasteText(void)
{
    wchar_t *c = Clip_Get();
    int i, len = lstrlenW(g_text);
    for (i = 0; c && c[i] && (c[i] == L' ' || c[i] == L'\t' || c[i] == L'\r' || c[i] == L'\n'); i++)
        ;
    for (; c && c[i] && c[i] != L'\r' && c[i] != L'\n' && len < 63; i++)
        if (c[i] >= 0x20 && c[i] != 0x7F)
            g_text[len++] = c[i];
    while (c && len > 0 && g_text[len - 1] == L' ')
        len--;
    g_text[len] = 0;
    free(c);
}

static void CaptureInput(DWORD kb)
{
    static const BYTE k_mods[] = { 0x1D, 0x9D, 0x2A, 0x36, 0x38, 0xB8, 0xDB, 0xDC, 0xDD, 0x3A, 0x45 };
    BYTE press[256];
    DWORD dik;
    wchar_t ch[8];
    int i, n, len, id = g_capId;
    for (dik = 0; dik < 256; dik++)
        press[dik] = (BYTE)(TakeKey(kb, dik) && !g_capFresh);
    if (g_capFresh) {   /* keys already down */
        g_capFresh = 0;
        return;
    }
    if (press[DIK_ESC]) {
        CapEnd();
        return;
    }
    if (g_cap == CAP_TEXT) {
        if (press[DIK_ENTER] || press[DIK_NUMENTER]) {
            CapDone(UO_TEXT, 0);
            return;
        }
        len = lstrlenW(g_text);
        if (KeyRepeat(DIK_BACK, press[DIK_BACK]) && len > 0)
            g_text[--len] = 0;
        for (dik = 1; dik < 256; dik++) {
            if (!press[dik] || dik == DIK_BACK || dik == DIK_TAB)
                continue;
            if (CtrlDown()) {
                if (dik == (MapVirtualKeyW('V', MAPVK_VK_TO_VSC) & 0xFF))
                    PasteText();
                len = lstrlenW(g_text);
                continue;
            }
            n = KeyChars(dik, ch, 8);
            for (i = 0; i < n && len < 63; i++)
                if (ch[i] >= 0x20 && ch[i] != 0x7F) {
                    g_text[len++] = ch[i];
                    g_text[len] = 0;
                }
        }
        return;
    }
    if (press[DIK_DELETE]) {
        CapDone(UO_KEY, 0);
        return;
    }
    for (dik = 1; dik < 256; dik++) {
        const wchar_t *owner;
        wchar_t name[32];
        int own;
        if (!press[dik])
            continue;
        for (i = 0; i < (int)sizeof(k_mods) && k_mods[i] != dik; i++)
            ;
        if (i < (int)sizeof(k_mods))
            continue;
        own = g_page == PG_MENU ? (id == MR_KEYMENU ? -2 : MenuRowEntry(id)) : -1;
        owner = KeyOwner(dik, own);
        if (owner) {
            KeyNameOf(dik, name, 32);
            Msg(4000, M_WARN, TR(L"%s is already used: %s", L"%s ist schon belegt: %s"), name, owner);
            return;
        }
        CapDone(UO_KEY, (int)dik);
        return;
    }
}

/* Tab / Shift+Tab / Page Down / Page Up -> +1 / -1 / 0 pages */
static int TabDir(int tab, int shift, int alt, int pgup, int pgdn)
{
    int d = (tab && !alt ? (shift ? -1 : 1) : 0) + pgdn - pgup;
    return d < -1 ? -1 : d > 1 ? 1 : d;
}

/* the keys of the open menu this frame (MenuKeys) */
enum { K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_ENTER = 16, K_ESC = 32, K_TABNEXT = 64, K_TABPREV = 128,
       K_BACK = 256, K_DELETE = 512, K_STAR = 1024 };

static void MenuKeys(DWORD k)
{
    const UiRow *r;
    if (k & K_ESC) {
        Menu_Close();
        return;
    }
    if (k & K_BACK)
        GoBack();
    if (k & K_TABNEXT)
        StepPage(1);
    if (k & K_TABPREV)
        StepPage(-1);
    if (k & K_UP)
        MoveSel(-1);
    if (k & K_DOWN)
        MoveSel(1);
    if (!RowSel(g_sel) || !(k & (K_LEFT | K_RIGHT | K_ENTER | K_DELETE | K_STAR)))
        return;
    r = &g_frame.rows[g_sel];
    g_wantVis = 1;
    if (k & K_STAR)
        ToggleFav(g_sel);
    else if (k & K_DELETE)
        PressDelete(g_sel);
    else if (k & K_ENTER)
        PressRow(g_sel);
    else if (r->flags & URF_NA)
        ;
    else if (r->kind == UR_TOGGLE)
        PressRow(g_sel);
    else if (r->kind == UR_CHOICE || r->kind == UR_SLIDER)
        StepRow(r, (k & K_RIGHT) ? 1 : -1, 0);
}

static void TrackFree(DWORD kb, DWORD dik)
{
    if (!IsHotkey(dik))
        TrackKey(kb, dik);
}

static void MenuInput(DWORD kb)
{
    int up = KeyRepeat(DIK_UP, TakeKey(kb, DIK_UP)), down = KeyRepeat(DIK_DOWN, TakeKey(kb, DIK_DOWN));
    int left = TakeKey(kb, DIK_LEFT), right = TakeKey(kb, DIK_RIGHT);
    int enter = TakeKey(kb, DIK_ENTER) | TakeKey(kb, DIK_NUMENTER);
    int esc = TakeKey(kb, DIK_ESC), tab = TakeKey(kb, DIK_TAB);
    int pgup = TakeKey(kb, DIK_PRIOR), pgdn = TakeKey(kb, DIK_NEXT);
    int shift = (ASYNCKEY(VK_SHIFT) & 0x8000) != 0, alt = (ASYNCKEY(VK_MENU) & 0x8000) != 0;
    int d = TabDir(tab, shift, alt, pgup, pgdn), back = 0, del = 0;
    if (g_frame.crumb[0] && !IsHotkey(DIK_BACK))
        back = TakeKey(kb, DIK_BACK);
    else
        TrackFree(kb, DIK_BACK);
    if (RowSel(g_sel) && (g_frame.rows[g_sel].flags & URF_DELETABLE) && !IsHotkey(DIK_DELETE))
        del = TakeKey(kb, DIK_DELETE);
    else
        TrackFree(kb, DIK_DELETE);
    MenuKeys((up ? K_UP : 0) | (down ? K_DOWN : 0) | (left ? K_LEFT : 0) | (right ? K_RIGHT : 0) |
             (enter && !alt ? (shift ? K_STAR : K_ENTER) : 0) | (esc ? K_ESC : 0) | (d > 0 ? K_TABNEXT : 0) |
             (d < 0 ? K_TABPREV : 0) | (back ? K_BACK : 0) | (del ? K_DELETE : 0));
}

/* menu closed, or the keys belong to the game */
static void TrackMenuKeys(DWORD kb, int esc, int del)   /* 1 = somebody else looks at that key this frame */
{
    int i;
    for (i = 0; i < (int)sizeof(k_navKeys); i++)
        if (!esc || k_navKeys[i] != DIK_ESC)
            TrackKey(kb, k_navKeys[i]);
    TrackFree(kb, DIK_BACK);
    if (!del)
        TrackFree(kb, DIK_DELETE);
}

static int CtrlDown(void) { return (ASYNCKEY(VK_CONTROL) & 0x8000) && !(ASYNCKEY(VK_MENU) & 0x8000); }

/* the keys of the workspace while nothing is typed there */
static void WsKeys(DWORD kb, int esc)
{
    static const struct { UINT vk; int k; } k_ctrl[2] = { { 'Z', WSK_UNDO }, { 'S', WSK_SAVE } };
    int i, ctrl = CtrlDown();
    if (esc && TakeKey(kb, DIK_ESC))
        WsKey(WSK_ESC, 0);
    if (!IsHotkey(DIK_DELETE) && TakeKey(kb, DIK_DELETE))
        WsKey(WSK_DEL, 0);
    for (i = 0; i < 2; i++) {
        DWORD dik = MapVirtualKeyW(k_ctrl[i].vk, MAPVK_VK_TO_VSC) & 0xFF;
        if (!dik || IsHotkey(dik))
            continue;
        if (!ctrl)
            TrackKey(kb, dik);
        else if (TakeKey(kb, dik))
            WsKey(k_ctrl[i].k, 0);
    }
}

static void WsType(DWORD kb)
{
    static BYTE s_was;
    BYTE press[256];
    DWORD dik, now = GetTickCount();
    static DWORD s_last;
    wchar_t ch[8];
    int i, n, fresh = now - s_last > 300 || !s_was, ctrl = CtrlDown();
    for (dik = 0; dik < 256; dik++)
        press[dik] = (BYTE)(TakeKey(kb, dik) && !fresh);
    s_last = now;
    s_was = 1;
    if (fresh)
        return;
    if (press[DIK_ESC]) {
        WsKey(WSK_ESC, 0);
        return;
    }
    if (press[DIK_ENTER] || press[DIK_NUMENTER]) {
        WsKey(WSK_ENTER, 0);
        return;
    }
    if (KeyRepeat(DIK_BACK, press[DIK_BACK]))
        WsKey(WSK_BACK, 0);
    for (dik = 1; dik < 256; dik++) {
        if (!press[dik] || dik == DIK_BACK || dik == DIK_TAB)
            continue;
        if (ctrl) {
            if (dik == (MapVirtualKeyW('V', MAPVK_VK_TO_VSC) & 0xFF))
                WsKey(WSK_PASTE, 0);
            continue;
        }
        n = KeyChars(dik, ch, 8);
        for (i = 0; i < n; i++)
            if (ch[i] >= 0x20 && ch[i] != 0x7F)
                WsKey(WSK_CHAR, ch[i]);
    }
}

/* mouse The game reads a click twice */
static BYTE g_mOwn[3];     /* per physical button */
static BYTE g_mHold[3];
static BYTE g_mPrev[3];
static BYTE g_mGame[3];
static BYTE g_wmSeen[3];
static BYTE g_mNew[3];
static POINT g_mAt[3];
enum { DR_NONE, DR_TITLE, DR_SLIDER, DR_SCROLL, DR_WS /* the workspace's own */ };
static BYTE g_drag, g_dragMoved;
static int g_sizeShown = 100;
static int g_dragB;
static int g_dragId;               /* DR_SLIDER: row id */
static int g_grabX, g_grabY;
static int g_pressX, g_pressY;
static DWORD g_titleTick;
static int g_hoverX = -1, g_hoverY = -1;   /* cursor last frame */
static int g_scrollRows;
static BYTE g_scrolled;
static float g_wheel;

int Menu_TakeScrollRows(void)
{
    int r = g_scrollRows;
    g_scrollRows = 0;
    if (r)
        g_scrolled = 1;
    return r;
}

/* size of the picture = overlay pixels */
static int ScreenSize(int *W, int *H)
{
    RECT rc;
    if (Ov_ScreenSize(W, H) && *W > 0 && *H > 0)
        return 1;
    if (!GetClientRect((HWND)RD(G_HWND), &rc) || rc.right <= 0 || rc.bottom <= 0)
        return 0;
    *W = rc.right;   /* nothing drawn yet */
    *H = rc.bottom;
    return 1;
}

/* point in the client area of window h */
static int ClientToOv(HWND h, int cx, int cy, int *x, int *y)
{
    HWND gw = (HWND)RD(G_HWND);
    POINT pt;
    RECT rc;
    int W, H;
    if (!gw || !ScreenSize(&W, &H))
        return 0;
    pt.x = cx;
    pt.y = cy;
    if (h != gw)
        MapWindowPoints(h, gw, &pt, 1);
    if (!GetClientRect(gw, &rc) || rc.right <= 0 || rc.bottom <= 0)
        return 0;
    *x = MulDiv(pt.x, W, rc.right);
    *y = MulDiv(pt.y, H, rc.bottom);
    return 1;
}

static int CursorOv(int *x, int *y)
{
    HWND gw = (HWND)RD(G_HWND);
    POINT pt;
    DWORD c;
    int W, H;
    if (!gw || GetForegroundWindow() != gw || IsIconic(gw))
        return 0;
    if (RDB(G_NEWMOUSE)) {   /* Windows cursor */
        if (!GetCursorPos(&pt) || !ScreenToClient(gw, &pt))
            return 0;
        return ClientToOv(gw, pt.x, pt.y, x, y);
    }
    c = RD(G_CURSOR);
    if (!c || RD(c) != VT_CURSOR || !RDB(c + 0x3B4) || !ScreenSize(&W, &H))
        return 0;
    *x = (int)(RDF(c + 0x2AC) * (W - 1) + 0.5f);
    *y = (int)(RDF(c + 0x2B0) * (H - 1) + 0.5f);
    return 1;
}

static void HitAt(int x, int y, UiHit *h)
{
    memset(h, 0, sizeof(*h));
    h->id = h->part = -1;
    if (g_menuOpen && g_shown && !g_pickFn)
        Ui_Hit(x, y, h);
}

/* a press there belongs to us */
static int OursAt(int b, int x, int y)
{
    UiHit h;
    if (g_pickFn)
        return b < 2;
    if (WsOn())
        return b < 2 && WsHit(x, y) != WSH_GAME;
    HitAt(x, y, &h);
    return h.zone != UZ_NONE || (b < 2 && WsSeen() && WsHit(x, y) != WSH_GAME);
}

static void MenuPosStr(float f, char *v, int cap)
{
    if (f < 0.0f) {
        lstrcpynA(v, "-1", cap);
    } else {
        _snprintf(v, cap - 1, "%.4f", f);
        v[cap - 1] = 0;
    }
}

static void SaveMenuPos(const char *what)
{
    char x[16], y[16];
    MenuPosStr(g_menuFX, x, sizeof(x));
    MenuPosStr(g_menuFY, y, sizeof(y));
    WritePrivateProfileStringA("Cheats", "MenuX", x, g_ini);
    WritePrivateProfileStringA("Cheats", "MenuY", y, g_ini);
    Log("%s (MenuX=%s, MenuY=%s)", what, x, y);
}

static void ResetMenuPos(void)
{
    g_menuFX = g_menuFY = -1.0f;
    SaveMenuPos("Menu position reset");
}

/* panel corner wanted at (l, t) */
static void MoveMenu(int l, int t)
{
    RECT p;
    int W, H, fw, fh;
    if (!Ov_MenuRect(&p, &W, &H) || (l == p.left && t == p.top))
        return;
    fw = W - (p.right - p.left);
    fh = H - (p.bottom - p.top);
    g_menuFX = fw > 0 ? (float)IClamp(l, 0, fw) / (float)fw : 0.0f;
    g_menuFY = fh > 0 ? (float)IClamp(t, 0, fh) / (float)fh : 0.0f;
    g_dragMoved = 1;
}

static void EndDrag(void)
{
    if (g_drag == DR_TITLE && g_dragMoved) {
        g_titleTick = 0;
        SaveMenuPos("Menu moved");
    }
    if (g_drag == DR_WS)
        WsDrag(g_dragMoved ? -1 : 1);
    g_drag = DR_NONE;
    g_dragMoved = 0;
}

static void DragSlider(int i, int x)
{
    const UiRow *r = &g_frame.rows[i];
    int v = IClamp((int)(Ui_TrackFrac(i, x) * (float)(r->n - 1) + 0.5f), 0, r->n - 1);
    if (v != r->pos)
        DoAct(r->id, UO_SET, v);
}

static void StartDrag(int kind, int b, int x, int y)
{
    g_drag = (BYTE)kind;
    g_dragB = b;
    g_dragMoved = 0;
    g_pressX = x;
    g_pressY = y;
}

/* click on row i: it becomes the selection, then works like Enter */
static void ClickRow(int i, int part, int b, int prim, int x, int y)
{
    const UiRow *r = &g_frame.rows[i];
    if (!RowSel(i)) {
        if (!prim)
            GoBack();
        return;
    }
    SelectRow(i);
    if (prim && part == UP_STAR && (r->flags & URF_FAVABLE)) {
        ToggleFav(i);
        return;
    }
    if (r->flags & URF_NA) {
        if (prim)
            ExplainRow(r);
        else
            GoBack();
        return;
    }
    if (prim && part == UP_DELETE && (r->flags & URF_DELETABLE)) {
        PressDelete(i);
        return;
    }
    if (r->kind == UR_CHOICE || r->kind == UR_SLIDER) {
        if (!prim)
            StepRow(r, -1, r->kind == UR_CHOICE);
        else if (part == UP_LEFT || part == UP_RIGHT)
            StepRow(r, part == UP_LEFT ? -1 : 1, 0);
        else if (r->kind == UR_CHOICE)
            StepRow(r, 1, 1);
        else if (part == UP_TRACK) {
            g_dragId = r->id;
            StartDrag(DR_SLIDER, b, x, y);
            DragSlider(i, x);
        }
        return;
    }
    if (prim || r->kind == UR_TOGGLE)
        PressRow(i);
    else
        GoBack();
}

static void MouseClick(int b, int x, int y)
{
    UiHit h;
    RECT p;
    DWORD now = GetTickCount();
    int prim = b == (GetSystemMetrics(SM_SWAPBUTTON) ? 1 : 0);
    if (g_pickFn) {
        if (b < 2)
            PickCall(x, y, !prim);
        return;
    }
    if (WsOn()) {
        if (g_drag == DR_WS)
            return;
        if (b < 2 && WsPress(!prim, x, y))
            StartDrag(DR_WS, b, x, y);
        return;
    }
    if (!g_menuOpen)
        return;
    HitAt(x, y, &h);
    if (h.zone == UZ_NONE && b < 2 && WsSeen()) {
        CapEnd();
        WsPress(!prim, x, y);
        return;
    }
    if (g_cap && b < 2) {
        int row = h.zone == UZ_ROW && RowSel(h.id) ? g_frame.rows[h.id].id : -1, same = row == g_capId;
        if (g_cap == CAP_TEXT && same)
            return;
        if (g_cap == CAP_TEXT)
            CapDone(UO_TEXT, 0);
        CapEnd();
        if (same)
            return;
        if (row >= 0 && (h.id = FindRow(row)) < 0)
            return;
    }
    if (b > 1)
        return;
    switch (h.zone) {
    case UZ_CLOSE:
        if (prim)
            Menu_Close();
        break;
    case UZ_NAV:
        SetPage(h.id);
        break;
    case UZ_BACK:
        GoBack();
        break;
    case UZ_BTN:
        if (prim)
            PressButton(h.id);
        break;
    case UZ_ROW:
        if (h.id >= 0 && h.id < g_frame.nrows)
            ClickRow(h.id, h.part, b, prim, x, y);
        break;
    case UZ_SCROLL:
        if (prim) {
            StartDrag(DR_SCROLL, b, x, y);
            Ui_ScrollTo(h.frac);
            g_scrolled = 1;
        }
        break;
    case UZ_TITLE:
        if (!prim || !Ov_MenuRect(&p, NULL, NULL))
            break;
        if (g_titleTick && now - g_titleTick < GetDoubleClickTime()) {
            g_titleTick = 0;
            g_drag = DR_NONE;
            ResetMenuPos();
            break;
        }
        g_titleTick = now;
        StartDrag(DR_TITLE, b, x, y);
        g_grabX = x - p.left;
        g_grabY = y - p.top;
        break;
    default:
        if (!prim)
            GoBack();
        break;
    }
}

/* WndProc 0xB2DFD0, WM_LBUTTONDOWN/UP and WM_RBUTTONDOWN/UP */
BYTE __stdcall Mouse_WmButton(HWND h, UINT msg, LPARAM lp)
{
    HWND gw;
    int b, down, ok = 0, x = 0, y = 0;
    __try {
        b = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ? 0 : 1;
        if (GetSystemMetrics(SM_SWAPBUTTON))
            b ^= 1;
        if (GetTickCount() - g_mouseTick > 1000) {
            g_mOwn[b] = g_mNew[b] = 0;
            return 0;
        }
        down = msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN;
        if (down)
            g_wmSeen[b] = 2;
        gw = (HWND)RD(G_HWND);
        if (gw && (h == gw || IsChild(gw, h)))
            ok = RDB(G_NEWMOUSE) ? ClientToOv(h, (short)LOWORD(lp), (short)HIWORD(lp), &x, &y) : CursorOv(&x, &y);
        if (g_mOwn[b]) {
            /* our button */
            if (down && !g_mPrev[b] && (!ok || !g_ctx || !OursAt(b, x, y))) {
                g_mOwn[b] = g_mHold[b] = 0;
                return 0;
            }
            if (down && ok && !g_mPrev[b]) {
                g_mNew[b] = 1;
                g_mAt[b].x = x;
                g_mAt[b].y = y;
                g_mHold[b] = 3;
            }
            return 1;
        }
        if (!down || !ok || !g_ctx || g_mGame[b] || !OursAt(b, x, y))
            return 0;
        g_mOwn[b] = 1;
        g_mHold[b] = 3;
        g_mNew[b] = 1;
        g_mAt[b].x = x;
        g_mAt[b].y = y;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

/* wheel turn v over the open panel (DirectInput units times scale sc) */
static void WheelScroll(float v, float sc)
{
    int notches;
    UINT lines = 3;
    if (v == 0.0f)
        return;
    g_wheel += sc != 0.0f ? v / (sc * WHEEL_DELTA) : v > 0.0f ? 1.0f : -1.0f;
    notches = (int)(g_wheel + (g_wheel > 0.0f ? 0.02f : -0.02f));
    if (!notches)
        return;
    g_wheel -= (float)notches;
    if (WsOn()) {
        __try {
            g_ws->wheel(g_wsHot, notches);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            WsFault("wheel", GetExceptionCode());
        }
        return;
    }
    if (RowNav(g_hotRow) && g_hitOk && (g_hotPart == UP_TRACK || g_hotPart == UP_LEFT || g_hotPart == UP_RIGHT)) {
        StepRow(&g_frame.rows[g_hotRow], notches > 0 ? 1 : -1, 0);
        return;
    }
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    g_scrollRows -= notches * (lines == WHEEL_PAGESCROLL ? 8 : IClamp((int)lines, 1, 10));
}

static int MouseHover(int cur, int x, int y)
{
    UiHit h;
    g_hotNav = g_hotBtn = g_hotRow = g_hotPart = -1;
    if (WsOn())
        return WsHover(cur, x, y);
    memset(&h, 0, sizeof(h));
    if (cur && !g_drag) {
        HitAt(x, y, &h);
        if (h.zone == UZ_NAV)
            g_hotNav = h.id;
        else if (h.zone == UZ_BTN)
            g_hotBtn = h.id;
        else if (h.zone == UZ_ROW && g_hitOk && h.id >= 0 && h.id < g_frame.nrows) {
            g_hotRow = h.id;
            g_hotPart = h.part;
            if (!g_cap && g_hoverX >= 0 && (x != g_hoverX || y != g_hoverY || g_scrolled) && h.id != g_sel)
                SelectRow(h.id);
        }
    }
    if (WsSeen()) {
        int on = h.zone == UZ_NONE && !g_drag;
        if (WsHover(cur && on, x, y))
            h.zone = UZ_PANEL;
    }
    g_scrolled = 0;
    g_hoverX = cur ? x : -1;
    g_hoverY = cur ? y : -1;
    return h.zone != UZ_NONE || (cur && g_drag);
}

static void DragMove(int x, int y)
{
    int i;
    if (g_drag == DR_TITLE) {
        if (g_dragMoved || abs(x - g_pressX) > GetSystemMetrics(SM_CXDRAG) || abs(y - g_pressY) > GetSystemMetrics(SM_CYDRAG))
            MoveMenu(x - g_grabX, y - g_grabY);
    } else if (!g_hitOk) {
        ;
    } else if (g_drag == DR_SLIDER) {
        i = FindRow(g_dragId);
        if (i >= 0 && g_frame.rows[i].kind == UR_SLIDER && RowNav(i))
            DragSlider(i, x);
    } else if (g_drag == DR_SCROLL) {
        Ui_ScrollTo(Ui_ScrollFrac(y));
        g_scrolled = 1;
    }
}

/* every frame from the input hook */
static void MouseUpdate(DWORD ms)
{
    static const int vk[3] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON };   /* physical buttons */
    DWORD recs = RD(ms + 0x10C), cnt = RD(ms + 0x110), axes = RD(ms + 0x104);
    int b, x = 0, y = 0, cur, hover, held[3];

    g_mouseTick = GetTickCount();
    cur = (g_menuOpen || g_pickFn || WsOn()) && CursorOv(&x, &y);
    hover = MouseHover(cur, x, y);
    if (!g_menuOpen)
        g_scrollRows = 0;
    for (b = 0; b < 3; b++) {
        BYTE *r = recs && (DWORD)b < cnt ? (BYTE *)(recs + b * 0x108) : NULL;   /* 'Button 0'..'Button 2' */
        int phys = r && PhysDown(r), pressed = phys && !g_mPrev[b];
        g_mPrev[b] = (BYTE)phys;
        held[b] = phys || (ASYNCKEY(vk[b]) & 0x8000) != 0;
        /* a press no window message decided */
        if (pressed && !g_mOwn[b] && cur && (b == 2 || !g_wmSeen[b]) && OursAt(b, x, y)) {
            g_mOwn[b] = 1;
            g_mHold[b] = 3;
            g_mNew[b] = 1;
            g_mAt[b].x = x;
            g_mAt[b].y = y;
        }
        if (!held[b])
            g_mGame[b] = 0;
        else if (pressed && !g_mOwn[b])
            g_mGame[b] = 1;
        if (g_mNew[b] && (g_hitOk || !g_menuOpen || g_pickFn)) {
            g_mNew[b] = 0;
            MouseClick(b, g_mAt[b].x, g_mAt[b].y);
        }
        if (g_mOwn[b]) {
            if (r)
                HideRec(r);
            if (held[b])
                g_mHold[b] = 3;
            else if (!g_mHold[b] || !--g_mHold[b])
                g_mOwn[b] = 0;
        }
        if (g_wmSeen[b])
            g_wmSeen[b]--;
    }
    if (g_drag == DR_WS) {
        if (!WsOn() || !g_mOwn[g_dragB] || !held[g_dragB]) {
            g_dragMoved = !WsOn();
            EndDrag();
        } else if (cur) {
            g_wsX = x;
            g_wsY = y;
            WsDrag(0);
        }
    } else if (g_drag) {
        if (!g_menuOpen || !g_mOwn[g_dragB] || !held[g_dragB])
            EndDrag();
        else if (cur)
            DragMove(x, y);
    }
    /* 'Wheel' axis 2 (axes stride 0x114) */
    if (hover && axes && RD(ms + 0x108) > 2) {
        volatile float *wz = (volatile float *)(axes + 2 * 0x114 + 0x100);
        float v = *wz;
        *wz = 0.0f;
        WheelScroll(v, *(volatile float *)(axes + 2 * 0x114 + 0x108));
    } else {
        g_wheel = 0.0f;
    }
}

/* ScriptCam / cinematic */
static int CinematicRuns(void)
{
    DWORD p = RD(G_PLAYER), sc = RD(0x00E30B90);
    if (p && RD(p) == VT_EXP_PLAYER && RDB(p + 0x12A25))
        return 1;
    return sc >= 0x10000 && RD(sc) == 0x00D48BFC && RDB(sc + 8) != 0;
}

static int GameMenuOpen(void)
{
    DWORD p = RD(G_PLAYER), h;
    if (!p || RD(p) != VT_EXP_PLAYER)
        return 1;
    h = RD(p + 0x11034);
    return h >= 0x10000 && (RDB(h + 0x26) || RDB(h + 0x1D0));
}

static int TypingKey(DWORD dik)
{
    return (dik >= 0x02 && dik <= 0x0D) || (dik >= 0x10 && dik <= 0x1B) || (dik >= 0x1E && dik <= 0x29) ||
           (dik >= 0x2B && dik <= 0x35) || dik == 0x39 || dik == 0x56;
}

static void HotKey(Entry *e, DWORD game)
{
    wchar_t lab[96];
    if (EntryWhy(e)) {
        ExplainBlocked(e);
        return;
    }
    EntryLabel(e, lab, 96);
    if (e->it->kind == CK_TOGGLE) {
        SetValue(e, !e->value);
        if (e->core != C_PAUSE)
            Msg(2500, M_INFO, L"%s: %s", lab, e->value ? TR(L"ON", L"AN") : TR(L"OFF", L"AUS"));
    } else if (e->it->kind == CK_ACTION) {
        RunAction(e, game);
        if (Armed(e))
            Msg(4000, M_WARN, TR(L"Press %s again: %s", L"%s nochmal drücken: %s"), e->keyName, lab);
    }
}

/* The LAN gate shut while the match goes on (another player came) */
static void LanRestoreCore(void)
{
    DWORD p, rh;
    __try {
        p = RD(G_PLAYER);
        if (!p || RD(p) != VT_EXP_PLAYER)
            return;
        if (g_taPlayer == p) {
            float cur = RDF(p + 0x14), tgt = cur;
            *(volatile float *)(p + 0x18) = g_taOrigMax;
            if (g_taOrigMax >= 0.0f && tgt > g_taOrigMax)
                tgt = g_taOrigMax;
            if (tgt > g_taOrigPts)
                tgt = g_taOrigPts;
            if (tgt < cur)
                ChangeHonors(p, tgt - cur);
            Log("LAN game: TA cap %.0f restored, points %.0f -> %.0f", g_taOrigMax, cur, tgt);
        }
        if (g_freeShown) {
            /* free reinforcements */
            if (g_freeRefreshOk)
                ((MenuRefresh_t)FN_MENUREFRESH)(p, 0);
            rh = RD(p + 0x11070);
            if (rh && RD(rh) == VT_RH)
                *(volatile BYTE *)(rh + 0x34) = 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("LAN game: restoring the built-in cheats failed (exception %08X)", GetExceptionCode());
    }
}

static void CheatsIdle(void)
{
    int i;
    Log(g_lanMode ? "LAN game against bots over or closed: cheats idle" : "Mission over / left: cheats idle");
    if (g_lanMode && g_lanGame)
        LanRestoreCore();
    g_taPlayer = 0;
    g_taPaused = 0;
    g_taT0 = -1.0f;
    g_freeShown = 0;
    CORE(C_PAUSE).value = 0;
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (e->core < 0 && e->have && e->it->reset) {
            __try {
                e->it->reset();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                EntryFault(e, "reset", GetExceptionCode());
            }
        }
        if (e->core < 0 && e->have && !e->it->iniKey && e->it->kind == CK_TOGGLE && e->value != e->normal)
            SendSet(e, e->normal);
    }
    if (g_lanMode) {
        for (i = 0; i < g_nEnt; i++) {
            Entry *e = &g_ent[i];
            if (!e->forced)
                continue;
            e->forced = 0;
            if (e->have && e->value != e->normal)
                SendSet(e, e->value);
        }
        g_lanMode = 0;
    }
}

static void CheatsReady(int lan, int bots)
{
    int i, nf = 0;
    g_hintUntil = GetTickCount() + 10000;
    g_cheated = 0;
    if (lan || !g_custom)
        Cheat_OverrideClear();
    if (lan) {
        /* items without CF_MPOK do nothing here */
        g_lanMode = 1;
        for (i = 0; i < g_nEnt; i++) {
            Entry *e = &g_ent[i];
            if (e->core >= 0 || !e->have || (e->it->flags & CF_MPOK) || e->value == e->normal)
                continue;
            e->forced = 1;
            nf++;
            SendSet(e, e->normal);
        }
        Log("LAN bot game: cheats ready (%d bots, 0 humans)", bots);
        if (nf)
            Log("LAN bot game: %d single-player-only cheat(s) paused until the match ends", nf);
    } else {
        Log("%s running: cheat menu ready", g_custom ? "Custom mission" : g_coop ? "Co-op mission" : "Single-player mission");
        __try {
            Settings_MissionStarted();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log("Settings: exception %08X at the mission start", GetExceptionCode());
        }
    }
    if (g_noLaa)
        Msg(10000, M_WARN, TR(L"WicFix: wic.exe has no 4 GB patch (LAA) - please run WicFix-Setup",
                              L"WicFix: wic.exe ohne 4-GB-Patch (LAA) - bitte WicFix-Setup ausführen"));
}

enum { FR_MAP, FR_COOP, FR_SETTINGS, FR_MISSION, FR_EDITOR, FR_FRONT, FR_COUNT };
static void PartFrame(int part)
{
    static int s_err[FR_COUNT];
    static const char *const k_name[FR_COUNT] = { "map start", "co-op", "settings", "custom mission", "editor", "pages" };
    if (s_err[part] >= 10)
        return;
    __try {
        switch (part) {
        case FR_MAP:      Map_Frame(); break;
        case FR_COOP:     Coop_Frame(g_ctx == CTX_MAIN); break;
        case FR_SETTINGS: Settings_Frame(g_inMission); break;
        case FR_MISSION:  Wm_Frame(); break;
        case FR_EDITOR:   Editor_Frame(); break;
        case FR_FRONT:    Front_Frame(); break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        s_err[part]++;
        Log("Module '%s': exception %08X (%d)%s", k_name[part], GetExceptionCode(), s_err[part],
            s_err[part] >= 10 ? ", switched off" : "");
    }
}

static int IsCustom(void)
{
    __try {
        return Map_IsCustom() != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

/* the place where the menu may be open changed: it closes */
static void SetCtx(int ctx)
{
    static int s_hint;
    if (g_pickFn)
        PickCall(-1, -1, 1);
    if (g_menuOpen)
        Menu_Close();
    g_ctx = ctx;
    if (ctx == CTX_NONE)
        return;
    if (g_openWish >= 0) {
        int p = g_openWish;
        g_openWish = -1;
        if (GetTickCount() - g_openWishTick < 120000)
            Menu_Open(p < PG_COUNT ? p : -1);
    }
    if (ctx == CTX_MAIN && !g_menuOpen && !s_hint)
        g_hintUntil = GetTickCount() + 10000;   /* once per session */
    s_hint = 1;
}

/* status strip of the menu, once a second while it is open */
static void StatUpdate(void)
{
    static DWORD s_tick;
    MEMORYSTATUSEX m;
    char folder[40];
    DWORD p, mission;
    int i, team = 0;
    if (g_stat.mem[0] && GetTickCount() - s_tick < 1000)
        return;
    s_tick = GetTickCount();
    m.dwLength = sizeof(m);
    if (GlobalMemoryStatusEx(&m)) {
        double gb = 1024.0 * 1024.0 * 1024.0, all = (double)m.ullTotalVirtual / gb, used = all - (double)m.ullAvailVirtual / gb;
        wchar_t *c;
        _snwprintf(g_stat.mem, 39, TR(L"%.2f of %.0f GB", L"%.2f von %.0f GB"), used, all);
        g_stat.mem[39] = 0;
        if (g_de && (c = wcschr(g_stat.mem, L'.')) != NULL)
            *c = L',';
    }
    g_stat.map[0] = g_stat.side[0] = 0;
    if (g_ctx != CTX_MISSION)
        return;
    __try {
        folder[0] = 0;
        if (Map_Current(folder, sizeof(folder)) && folder[0]) {
            const MapInfo *mi = (i = Map_Find(folder)) >= 0 ? Map_Get(i) : NULL;
            if (mi && mi->name[g_de])
                lstrcpynW(g_stat.map, mi->name[g_de], 40);
            else
                MultiByteToWideChar(CP_ACP, 0, folder, -1, g_stat.map, 40);
        }
        p = RD(G_PLAYER);
        if (PtrOk(p) && RD(p) == VT_EXP_PLAYER && (mission = RD(p + 8)) != 0 && RDB(p + 0xC) < 16)
            team = RDI(mission + RDB(p + 0xC) * 0x274 + 0x234);   /* names at 0xDFFB50: 1 US, 2 NATO, 3 USSR */
        lstrcpynW(g_stat.side, team == 1 ? L"USA" : team == 2 ? L"NATO" : team == 3 ? TR(L"USSR", L"UdSSR") : L"", 16);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ;   /* shown without them */
    }
}

/* the keys of this frame: one part gets them */
static void KeyInput(DWORD kb, DWORD game)
{
    static BYTE s_menuWasDown;
    int i, typing, hot, picking = g_pickFn != NULL, ws;
    g_wsHide = (BYTE)(g_ws && g_ctx == CTX_MISSION && GameMenuOpen());
    typing = g_ctx != CTX_NONE && TextFocus() && (g_ctx == CTX_MAIN || g_lanMode || g_coop || g_mateIn || GameMenuOpen());
    if (g_cap && (!g_menuOpen || typing))
        CapEnd();
    if (g_cap) {
        CaptureInput(kb);
        return;
    }
    ws = typing ? 0 : WsOn() ? WsState() | 0x100 : 0;
    if (ws & WSS_TYPING) {
        WsType(kb);
        return;
    }
    if (!g_menuOpen || picking || typing)
        TrackMenuKeys(kb, (picking && !typing) || (ws & WSS_ESC), ws);
    if (ws)
        WsKeys(kb, ws & WSS_ESC);
    if (g_ctx == CTX_NONE || typing) {
        BYTE was = s_menuWasDown;
        TrackKey(kb, g_menuKey);
        s_menuWasDown = g_physPrev[g_menuKey & 0xFF];
        if (g_ctx == CTX_NONE && g_lanUserWhy && s_menuWasDown && !was)
            LanTellUser(1);
    } else if (picking) {
        if (TakeKey(kb, g_menuKey) | TakeKey(kb, DIK_ESC))
            PickCall(-1, -1, 1);
    } else if (TakeKey(kb, g_menuKey)) {
        if (g_menuOpen)
            Menu_Close();
        else if (!Front_Key())
            Menu_Open(-1);
    }
    hot = Playing() && !typing && !GameMenuOpen();
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (!e->key)
            continue;
        if (!hot || ((g_lanMode || g_coop || g_mateIn) && TypingKey(e->key)))
            TrackKey(kb, e->key);
        else if (TakeKey(kb, e->key))
            HotKey(e, game);
    }
    if (g_menuOpen && !picking && !typing && !ws)
        MenuInput(kb);
}

static int MateEff(const Entry *e) { return MateMay(e) ? e->value : e->normal; }

static void MateSwitch(int on)
{
    int i;
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (e->core == C_STATUS)
            continue;
        if (on) {
            e->keep = e->value;
            e->value = e->sent = e->normal;
        } else {
            if (e->have && e->it->reset && e->mc >= MC_MAP)
                e->it->reset();
            e->value = e->keep;
        }
        if (e->have && e->mc >= MC_MAP)
            SendSet(e, e->value);
    }
    g_mateIn = (BYTE)on;
    g_mateAllow = 0;
    g_mateHeal = 0;
    if (!on)
        g_freeTold = g_freeWant = 0;
    Partner_LocalSpeed(0, 0);
    Log(on ? "Co-op mission as the partner: the menu shows what the host allows" : "Co-op mission as the partner is over");
}

static void MateFrame(void)
{
    static DWORD s_last;
    DWORD p = RD(G_PLAYER), now = GetTickCount(), allow;
    int i, on = Mate_Playing(), k;
    if (on != g_mateIn)
        MateSwitch(on);
    if (!on)
        return;
    if (g_freeTold != g_freeWant && g_freeHooks) {
        DWORD rh = RD(p + 0x11070);
        g_freeTold = g_freeWant;
        Log("Coop: my reinforcements %s", g_freeTold ? "cost nothing now" : "cost points again");
        if (g_freeRefreshOk && RD(p) == VT_EXP_PLAYER) {
            int same = Same_MateOn();
            if (same)
                Sp_Enter();
            __try {
                ((MenuRefresh_t)FN_MENUREFRESH)(p, 0);
            } __finally {
                if (same)
                    Sp_Leave();
            }
        }
        if (rh && RD(rh) == VT_RH)
            *(volatile BYTE *)(rh + 0x34) = 1;
    }
    allow = Lobby_Allowed();
    if (allow != g_mateAllow) {
        g_mateAllow = allow;
        for (i = k = 0; i < MC_COUNT; i++)
            k += allow >> i & 1;
        Log("Coop: the host allows %d cheats", k);
        if (k)
            Msg(10000, M_INFO, TR(L"The host allows you %d cheats: %s opens the menu", L"Der Host erlaubt dir %d Cheats: %s öffnet das Menü"),
                k, g_keyName);
    }
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        if (e->mc < MC_MAP || !e->have)
            continue;
        k = MateEff(e);
        if (k != e->sent) {
            SendSet(e, k);
            e->sent = k;
        }
        if (e->it->tick)
            e->it->tick(0, p);
    }
    if (now - s_last >= 200) {
        s_last = now;
        for (i = k = 0; i < g_nEnt; i++)
            if (g_ent[i].mc == MC_SPEED)
                k = MateEff(&g_ent[i]);
        Partner_LocalSpeed(p, k);
    }
}

void Cheat_MateWant(BYTE *v)
{
    int i;
    memset(v, 0, MC_COUNT);
    if (!g_mateIn)
        return;
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].mc >= 0 && g_ent[i].have)
            v[g_ent[i].mc] = (BYTE)MateEff(&g_ent[i]);
    v[MC_HEAL] = g_mateHeal;
}

static const char *const k_mcId[MC_COUNT] = {
    "FreeReinforcements", "InstantReinforcements", "Invulnerable", "DamageTaken", "Heal", "MaxVeterancy", "UnitRange", "UnitViewRange",
    "UnitFireRate", "UnitSpeed", "TacticalAidPoints", "InstantTacticalAid", "NoCooldowns", "DamageMultiplier", "OneHitKills", "RevealMap",
    "CameraZoom", "FreeCamera" };
const char *Cheat_McId(int k) { return k_mcId[k]; }

static const Entry *McEntry(int k)
{
    int i;
    for (i = 0; i < g_nEnt; i++)
        if (g_ent[i].mc == k && g_ent[i].have)
            return &g_ent[i];
    return NULL;
}

int Cheat_McLabel(int k, wchar_t *out, int cap)
{
    const Entry *e = McEntry(k);
    out[0] = 0;
    if (e)
        EntryLabel(e, out, cap);
    return e != NULL;
}

int Cheat_McMax(int k)
{
    const Entry *e = McEntry(k);
    return !e ? 0 : e->it->kind == CK_CHOICE ? e->it->nChoices : 2;
}

int Cheat_TaValue(void) { return g_taValue; }

void Partner_Core(int god, int drop, int noCooldown)
{
    g_mGodOn = (BYTE)(god != 0);
    g_mDropOn = (BYTE)(drop != 0);
    g_mCdOn = (BYTE)(noCooldown != 0);
}

void __stdcall Input_Update(DWORD mi)
{
    static int s_err, s_mErr, s_laa, s_keyNames;
    DWORD kb = 0, ms = 0, game;
    int i, n, active, lan = 0, bots = 0, ctx;
    __try {
        PartFrame(FR_MAP);
        PartFrame(FR_COOP);
        g_custom = (BYTE)IsCustom();
        g_coop = (BYTE)(Coop_Running() != 0);
        game = SpGame();
        if (game)
            LanForget();
        else if ((game = LanGate(&bots)) != 0)
            lan = 1;
        active = game != 0;
        if (g_inMission && (!active || lan != g_lanMode)) {
            CheatsIdle();
            g_inMission = 0;
        }
        if (active && !g_inMission)
            CheatsReady(lan, bots);
        g_inMission = active;
        MateFrame();
        ctx = active || g_mateIn || CustomAlive() ? CTX_MISSION : MainMenuShown() ? CTX_MAIN : CTX_NONE;
        if (ctx != g_ctx)
            SetCtx(ctx);
        g_cheatActive = (BYTE)active;
        g_viewOn = (BYTE)(active || g_mateIn);
        g_godOn = (BYTE)(active && ON(C_GOD));
        g_dropOn = (BYTE)(active && ON(C_DROP));
        g_cdOn = (BYTE)((active || g_mateIn) && ON(C_NOCD));
        g_freeOn = (BYTE)(active && ON(C_AP));
        g_speedEff = active && ON(C_SPEED) ? k_speeds[Eff(&CORE(C_SPEED))] : 1.0f;
        if (active && ON(C_PAUSE))
            g_speedEff = 0.0f;
        if (g_speedEff < 1.0f && CinematicRuns())
            g_speedEff = 1.0f;
        if (active && !g_cheated && AnyCheatOn())
            g_cheated = 1;
        PartFrame(FR_SETTINGS);
        PartFrame(FR_MISSION);
        PartFrame(FR_EDITOR);
        PartFrame(FR_FRONT);

        n = (int)RD(mi + 0x90);
        if (n > 32)
            n = 32;
        for (i = 0; i < n; i++) {
            DWORD d = RD(mi + 0x10 + i * 4);
            if (!d)
                continue;
            if (!kb && RD(d + 0x118) == 0)        /* device type 0 = keyboard */
                kb = d;
            else if (!ms && RD(d + 0x118) == 1)   /* 1 = mouse */
                ms = d;
        }
        g_kb = kb;
        if (!kb)
            return;
        if (!s_laa && g_noLaa) {
            s_laa = 1;
            Msg(20000, M_WARN, TR(L"WicFix: wic.exe has no 4 GB patch (LAA) - please run WicFix-Setup",
                                  L"WicFix: wic.exe ohne 4-GB-Patch (LAA) - bitte WicFix-Setup ausführen"));
        }
        if (!s_keyNames) {   /* the game's own */
            BYTE *r = KeyRec(kb, g_menuKey);
            if (r && ((wchar_t *)r)[0])
                KeyNameOf(g_menuKey, g_keyName, 32);
            for (i = 0; i < g_nEnt; i++)
                if (g_ent[i].key)
                    KeyNameOf(g_ent[i].key, g_ent[i].keyName, 16);
            s_keyNames = 1;
        }
        KeyInput(kb, game);
        KeepEatenHidden(kb);
        if (g_menuOpen)
            StatUpdate();
        if (g_mouseOk && ms) {
            __try {
                MouseUpdate(ms);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                if (!s_mErr++)
                    Log("Menu mouse: exception %08X caught", GetExceptionCode());
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!s_err++)
            Log("Menu input: exception %08X caught", GetExceptionCode());
    }
}

/* what the overlay shows */
/* short names for the status line (menu closed) */
static void ShortName(const Entry *e, wchar_t *buf, int cap)
{
    static const struct { const char *key; const wchar_t *name[2]; } k[] = {
        { "FreeReinforcements", { L"Free units", L"Gratis-Einheiten" } }, { "TacticalAidPoints", { L"TA %d", L"TA %d" } },
        { "DropZoneAnywhere", { L"Drop zone anywhere", L"Absetzzone überall" } },
        { "Invulnerable", { L"Invulnerable", L"Unverwundbar" } },
        { "InstantReinforcements", { L"Instant reinforcements", L"Sofort-Verstärkung" } },
        { "NoCooldowns", { L"No cooldowns", L"Keine Abklingzeit" } },  { "GameSpeed", { L"Speed %s", L"Tempo %s" } },
        { "OneHitKills", { L"One-hit kills", L"1-Treffer-Kills" } },   { "DamageMultiplier", { L"Damage %s", L"Schaden %s" } },
        { "MaxVeterancy", { L"Max. veterancy", L"Max. Erfahrung" } },  { "NoUnitLimits", { L"No limits", L"Keine Limits" } },
        { "AllTacticalAid", { L"All TA", L"Alle TA" } },               { "TacticalAidMenuAlways", { L"TA menu", L"TA-Menü" } },
        { "CameraZoom", { L"Zoom %s", L"Zoom %s" } },
    };
    const wchar_t *name = LBL(e->it), *val = L"";
    wchar_t v[24];
    int i;
    if (e->it->kind == CK_CHOICE && e->it->choices) {
        lstrcpynW(v, CHO(e->it, e->value), 24);
        for (i = 0; v[i]; i++)
            if (v[i] == L' ') {
                v[i] = 0;
                break;
            }
        val = v;
    }
    for (i = 0; i < (int)(sizeof(k) / sizeof(k[0])); i++)
        if (e->it->iniKey && !lstrcmpA(e->it->iniKey, k[i].key)) {
            name = k[i].name[g_de];
            break;
        }
    if (e->it->shortLbl[0])
        name = e->it->shortLbl[g_de];
    if (e->core == C_TA)
        _snwprintf(buf, cap - 1, name, g_taValue);
    else if (wcsstr(name, L"%s"))
        _snwprintf(buf, cap - 1, name, val);
    else if (e->it->kind == CK_CHOICE)
        _snwprintf(buf, cap - 1, L"%s %s", name, val);
    else
        lstrcpynW(buf, name, cap);
    buf[cap - 1] = 0;
}

static int StatusText(wchar_t *buf, int cap)
{
    int i, len = 0, on = 0;
    buf[0] = 0;
    for (i = 0; i < g_nEnt; i++) {
        const Entry *e = &g_ent[i];
        wchar_t part[48];
        int pl;
        if (!CountsAsOn(e) || e->core == C_PAUSE)
            continue;
        ShortName(e, part, 48);
        pl = lstrlenW(part);
        if (len + pl + 4 >= cap) {
            if (len + 5 < cap)
                lstrcatW(buf, L" ...");
            break;
        }
        if (on++)
            lstrcatW(buf, L" · ");
        lstrcatW(buf, part);
        len = lstrlenW(buf);
    }
    return on;
}

int Menu_Visible(void)
{
    DWORD now = GetTickCount();
    if (g_menuOpen || g_pickFn || g_ws || g_marksFn || g_hud1[0] || g_hud2[0] || now < g_msgUntil || now < g_hintUntil || Lobby_Line() || Lobby_Cover())
        return 1;
    return Playing() && g_nEnt && (ON(C_PAUSE) || (ON(C_STATUS) && ActiveCount() > 0));
}

static void FrameStat(UiFrame *f, const wchar_t *label, const wchar_t *value)
{
    if (!value[0] || f->nstat >= 5)
        return;
    lstrcpynW(f->stat[f->nstat].label, label, 20);
    lstrcpynW(f->stat[f->nstat].value, value, 40);
    f->nstat++;
}

static void FrameBtn(UiFrame *f, int id, const wchar_t *text, const wchar_t *key, DWORD flags)
{
    UiBtn *b = &f->btn[f->nbtn++];
    b->id = id;
    b->flags = flags | (g_hotBtn == id ? UNF_HOT : 0);
    lstrcpynW(b->text, text, 40);
    lstrcpynW(b->key, key, 16);
}

static int PageBadge(int p)
{
    int n = 0;
    if (!g_pages[p]->badge)
        return 0;
    __try {
        n = g_pages[p]->badge();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        PageFault(p, "badge", GetExceptionCode());
    }
    return n;
}

static void FrameOpen(UiFrame *f)
{
    static const wchar_t *const k_sect[UIS_COUNT][2] = { { NULL, NULL }, { L"CHEATS", L"CHEATS" },
                                                         { L"MISSIONS", L"MISSIONEN" }, { L"WICFIX", L"WICFIX" } };
    static const wchar_t *const k_dx[2] = { L"DirectX 9", L"DirectX 10" };
    int i, n = DirtyCount(), e;
    Refresh();
    lstrcpynW(f->title, L"WicFix", 40);
    lstrcpynW(f->sub, g_lanMode ? TR(L"LAN against bots", L"LAN gegen Bots") : g_coop || g_mateIn ? TR(L"Co-op mission", L"Koop-Mission")
                      : g_ctx == CTX_MISSION && g_stat.map[0] ? g_stat.map : TR(L"Cheats and settings", L"Cheats und Einstellungen"), 64);
    f->nstat = 0;
    FrameStat(f, L"Mission", g_stat.map);
    FrameStat(f, TR(L"Side", L"Seite"), g_stat.side);
    FrameStat(f, TR(L"Memory", L"Speicher"), g_stat.mem);
    FrameStat(f, TR(L"Graphics", L"Grafik"), g_dx ? k_dx[g_dx == 10] : L"");
    f->notice[0] = 0;
    if (n) {
        _snwprintf(f->notice, 95, n == 1 ? TR(L"%d change takes effect after a restart", L"%d Änderung wirkt nach einem Neustart")
                                         : TR(L"%d changes take effect after a restart", L"%d Änderungen wirken nach einem Neustart"), n);
        f->notice[95] = 0;
    }
    for (i = 0; i < UIS_COUNT; i++)
        f->section[i] = k_sect[i][g_de];
    f->nnav = 0;
    for (i = 0; i < PG_COUNT; i++) {
        UiNav *v = &f->nav[f->nnav];
        if (!PageShown(i))
            continue;
        f->nnav++;
        v->page = i;
        v->section = g_pages[i]->section;
        v->icon = g_pages[i]->icon;
        v->badge = PageBadge(i);
        v->flags = (i == g_page ? UNF_ACTIVE : 0) | (i == g_hotNav ? UNF_HOT : 0) |
                   (v->section == UIS_CHEATS && !Playing() && g_ctx != CTX_MAIN ? UNF_NA : 0);
        lstrcpynW(v->name, g_pages[i]->name[g_de], 32);
    }
    f->sel = g_sel;
    f->hotRow = g_hotRow < f->nrows ? g_hotRow : -1;
    f->hotPart = f->hotRow >= 0 ? g_hotPart : -1;
    f->nbtn = 0;
    if (g_nEnt && !g_wsBack && g_ctx != CTX_MAIN) {
        e = g_coreEnt[C_PAUSE];
        FrameBtn(f, BT_PAUSE, TR(L"Pause", L"Pause"), g_ent[e].key ? g_ent[e].keyName : L"",
                 (g_ent[e].value ? UNF_ACTIVE : 0) | (EntryWhy(&g_ent[e]) ? UNF_NA : 0));
        e = KeyEntry("QuickSaveKey");
        if (e >= 0)
            FrameBtn(f, BT_SAVE, TR(L"Save", L"Speichern"), g_ent[e].key ? g_ent[e].keyName : L"", EntryWhy(&g_ent[e]) ? UNF_NA : 0);
    }
    if (g_nEnt)
        FrameBtn(f, BT_OFF, TR(L"All cheats off", L"Alle Cheats aus"), L"", ActiveCount() ? 0 : UNF_NA);
    FrameBtn(f, BT_CLOSE, TR(L"Close", L"Schließen"), g_keyName, 0);
    /* rows that wait for something */
    i = g_cap ? FindRow(g_capId) : -1;
    if (i >= 0) {
        f->rows[i].flags |= URF_CAPTURE;
        lstrcpynW(f->rows[i].value, g_cap == CAP_TEXT ? g_text : TR(L"press a key", L"Taste drücken"), 64);
    }
    i = g_armId >= 0 && GetTickCount() < g_armUntil ? FindRow(g_armId) : -1;
    if (i >= 0)
        f->rows[i].flags |= URF_ARMED;
    lstrcpynW(f->help, g_cap == CAP_TEXT ? TR(L"Type the text   Enter: done   Esc: cancel", L"Text eingeben   Enter: fertig   Esc: abbrechen")
              : g_cap ? TR(L"Press the new key   Del: no key   Esc: cancel", L"Neue Taste drücken   Entf: keine Taste   Esc: abbrechen")
              : f->crumb[0] ? TR(L"Arrows: select, change   Enter: run   Backspace: back   Tab: next page   Esc: close",
                                 L"Pfeile: wählen, ändern   Enter: ausführen   Rücktaste: zurück   Tab: nächste Seite   Esc: schließen")
                            : TR(L"Arrows: select, change   Enter: run   Tab: next page   Esc: close",
                                 L"Pfeile: wählen, ändern   Enter: ausführen   Tab: nächste Seite   Esc: schließen"), 160);
    if (g_wantVis) {
        g_wantVis = 0;
        Ui_EnsureVisible(g_sel);
    }
    g_shown = g_hitOk = 1;
}

/* message, start hint, tactical pause: one line, the most important one */
static void FrameToast(UiFrame *f)
{
    DWORD now = GetTickCount();
    const wchar_t *who = g_lanMode ? TR(L"WicFix (LAN vs bots)", L"WicFix (LAN gegen Bots)") : L"WicFix";
    const Entry *pe;
    int on;
    f->toast[0] = 0;
    f->toastWarn = 0;
    f->cover[0][0] = f->cover[1][0] = 0;
    if (!g_menuOpen && Lobby_Cover()) {
        lstrcpynW(f->cover[0], Lobby_Cover(), 96);
        lstrcpynW(f->cover[1], Lobby_Line() ? Lobby_Line() : TR(L"Next mission", L"Nächste Mission"), 96);
        return;
    }
    if (now < g_msgUntil && g_msg[0]) {
        lstrcpynW(f->toast, g_msg, 160);
        f->toastWarn = g_msgWarn;
    } else if (!g_menuOpen && Lobby_Line()) {
        lstrcpynW(f->toast, Lobby_Line(), 160);
    } else if (!g_menuOpen && now < g_hintUntil && g_ctx != CTX_NONE) {
        on = Playing() ? ActiveCount() : 0;
        if (on)
            _snwprintf(f->toast, 159, TR(L"%s: %s opens the menu (%d cheat%s on)", L"%s: %s öffnet das Menü (%d Cheat%s an)"),
                       who, g_keyName, on, on == 1 ? L"" : L"s");
        else
            _snwprintf(f->toast, 159, TR(L"%s: %s opens the menu", L"%s: %s öffnet das Menü"), who, g_keyName);
    } else if (!g_menuOpen && g_inMission && g_nEnt && ON(C_PAUSE) && g_speedEff == 0.0f) {
        pe = &CORE(C_PAUSE);
        f->toastWarn = 1;
        if (pe->key && pe->keyName[0])
            _snwprintf(f->toast, 159, TR(L"TACTICAL PAUSE - give orders, %s continues", L"TAKTISCHE PAUSE - Befehle geben, %s spielt weiter"),
                       pe->keyName);
        else
            lstrcpynW(f->toast, TR(L"TACTICAL PAUSE - give orders", L"TAKTISCHE PAUSE - Befehle geben"), 160);
    }
    f->toast[159] = 0;
}

const UiFrame *Menu_Frame(void)
{
    UiFrame *f = &g_frame;
    int i;
    f->open = g_menuOpen && !g_pickFn && g_ctx != CTX_NONE;
    if (g_drag != DR_SLIDER)
        g_sizeShown = g_size;
    f->scale = (float)g_sizeShown / 100.0f;
    f->opacity = (float)g_opacity / 100.0f;
    f->fx = g_menuFX;
    f->fy = g_menuFY;
    if (f->open)
        FrameOpen(f);
    FrameToast(f);
    FrameFps(f);
    f->status[0] = 0;
    WsBuild(f);
    f->dock = f->open && g_wsBack;
    if (!g_menuOpen && Playing() && g_nEnt && ON(C_STATUS) && !(f->ws.n && f->ws.world)) {
        int paused = ON(C_PAUSE) && g_speedEff == 0.0f;
        wchar_t s[140];
        StatusText(s, 140);
        _snwprintf(f->status, 159, L"%s%s%s", paused ? L"PAUSE" : L"", paused && s[0] ? L" · " : L"", s);
        f->status[159] = 0;
    }
    lstrcpynW(f->pick, g_pickFn ? (g_pickText[0] ? g_pickText : TR(L"Click a point. Right click: cancel", L"Punkt anklicken. Rechtsklick: abbrechen")) : L"", 160);
    f->hud1[0] = f->hud2[0] = 0;
    f->hudBar = -1.0f;
    f->nmarks = 0;
    if (g_ctx == CTX_MISSION && (g_custom || g_mateIn)) {
        lstrcpynW(f->hud1, g_hud1, 64);
        lstrcpynW(f->hud2, g_hud2, 96);
        f->hudBar = g_hudBar;
    }
    if (g_ctx == CTX_MISSION && g_marksFn) {
        __try {
            f->nmarks = IClamp(g_marksFn(f->marks, UI_MAXMARKS), 0, UI_MAXMARKS);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            PageFault(PG_EDITOR, "marks", GetExceptionCode());
            g_marksFn = NULL;
        }
        for (i = 0; i < f->nmarks; i++)
            f->marks[i].text[31] = f->marks[i].sub[39] = 0;
    }
    return f->open || f->toast[0] || f->status[0] || f->pick[0] || f->hud1[0] || f->hud2[0] || f->nmarks || f->fps[0] || f->cover[0][0] || f->ws.n ? f : NULL;
}

static void __stdcall Draw9(void *renderer, void *device)
{
    g_dx = 9;
    Ov_Hook9(renderer, device);
}

static void __stdcall Draw10(void *renderer, void *screen)
{
    g_dx = 10;
    Ov_Hook10(renderer, screen);
}

/* asm stubs */
static DWORD r_input = 0x009FC73C, r_d3d9 = 0x00A2D7DA, r_d3d10 = 0x00A3AAB8, r_god = 0x0071E645;
static DWORD r_drop = 0x00751C01, r_abil = 0x007008D3, r_cload = 0x00B683CA, r_tacl = 0x008D3B13;
static DWORD r_speed = 0x00A003C5, k_regrowth = 0x00742680, r_wm = 0x00B2E2D9;

/* 0x9FC737 in MI_Input::Update: esi = MI_InputDInput* */
static __declspec(naked) void Stub_Input(void)
{
    __asm {
        pushad
        pushfd
        push esi
        call Input_Update
        popfd
        popad
        push 0x00CF2D60
        jmp dword ptr [r_input]
    }
}

/* 0xB2E2D3 in the WndProc 0xB2DFD0, reached for WM_LBUTTONDOWN/UP and WM_RBUTTONDOWN/UP */
static __declspec(naked) void Stub_WmMouse(void)
{
    __asm {
        pushad
        push dword ptr [ebp + 0x14]
        push edi
        push dword ptr [ebp + 8]
        call Mouse_WmButton
        test al, al
        popad                                /* keeps the flags */
        mov esi, dword ptr ds:[0x00E30B60]
        jz wm_back
        xor esi, esi
    wm_back:
        jmp dword ptr [r_wm]
    }
}

/* 0xA2D7D5 in MR_RenderD3D9::EndScene, before device->EndScene: esi = renderer */
static __declspec(naked) void Stub_D3D9(void)
{
    __asm {
        pushad
        pushfd
        push dword ptr ds:[0x00E1F028]
        push esi
        call Draw9
        popfd
        popad
        mov eax, dword ptr ds:[0x00E1F028]
        jmp dword ptr [r_d3d9]
    }
}

/* 0xA3AAB3 in MR_RenderD3D10::EndScene, before swapchain->Present */
static __declspec(naked) void Stub_D3D10(void)
{
    __asm {
        pushad
        pushfd
        push eax
        push esi
        call Draw10
        popfd
        popad
        mov edx, eax
        mov eax, [edx + 4]
        jmp dword ptr [r_d3d10]
    }
}

/* 0x757D3E in EXG_Game::Update */
static __declspec(naked) void Stub_Tick(void)
{
    __asm {
        call dword ptr [k_regrowth]
        pushad
        pushfd
        push ebp
        call CheatTick
        add esp, 4
        popfd
        popad
        ret
    }
}

/* 0x71E640 = EXG_Unit::ApplyDamage entry */
static __declspec(naked) void Stub_God(void)
{
    __asm {
        test eax, eax
        jz god_orig
        push ecx
        mov ecx, [eax + 0xC8]
        test ecx, ecx
        jz god_pop
        cmp ecx, dword ptr ds:[0x00E30B00]
        jne god_mate
        cmp byte ptr [g_godOn], 0
        je god_pop
        jmp god_yes
    god_mate:
        cmp ecx, dword ptr [g_mateP]
        jne god_pop
        cmp byte ptr [g_mGodOn], 0
        je god_pop
    god_yes:
        pop ecx
        ret 0x1C
    god_pop:
        pop ecx
    god_orig:
        mov edx, [esp + 4]
        push ebx
        jmp dword ptr [r_god]
    }
}

/* 0x751BF7 in EXG_Game::SpawnerStartSpawn: eax = spawner, edi = EXG_Player */
static __declspec(naked) void Stub_Drop(void)
{
    __asm {
        movss xmm0, dword ptr [eax + 0x34]
        movss xmm2, dword ptr [eax + 0x30]
        mov ecx, [edi + 0x1C]
        test ecx, ecx
        je drop_back
        cmp ecx, dword ptr ds:[0x00E30B00]
        jne drop_mate
        cmp byte ptr [g_dropOn], 0
        je drop_back
        jmp drop_yes
    drop_mate:
        cmp ecx, dword ptr [g_mateP]
        jne drop_back
        cmp byte ptr [g_mDropOn], 0
        je drop_back
    drop_yes:
        movss xmm0, dword ptr [g_dropBefore]
        movss xmm2, dword ptr [g_dropAfter]
    drop_back:
        jmp dword ptr [r_drop]
    }
}

/* 0x7008CA in WICG_AbstractAbility::StartCooldown */
static __declspec(naked) void Stub_Abil(void)
{
    __asm {
        mulss xmm0, xmm2
        test ecx, ecx
        je abil_done
        mov eax, [ecx + 0xC8]
        test eax, eax
        je abil_done
        cmp eax, dword ptr ds:[0x00E30B00]
        jne abil_mate
        cmp byte ptr [g_cdOn], 0
        je abil_done
        jmp abil_yes
    abil_mate:
        cmp eax, dword ptr [g_mateP]
        jne abil_done
        cmp byte ptr [g_mCdOn], 0
        je abil_done
    abil_yes:
        movss xmm0, dword ptr [g_abilCd]
    abil_done:
        movss dword ptr [esi + 0x2C], xmm0
        jmp dword ptr [r_abil]
    }
}

/* 0xB683C2 in WICG_CloadAbility::StartCooldown */
static __declspec(naked) void Stub_Cload(void)
{
    __asm {
        test ecx, ecx
        je cload_done
        mov eax, [ecx + 0xC8]
        test eax, eax
        je cload_done
        cmp eax, dword ptr ds:[0x00E30B00]
        jne cload_mate
        cmp byte ptr [g_cdOn], 0
        je cload_done
        jmp cload_yes
    cload_mate:
        cmp eax, dword ptr [g_mateP]
        jne cload_done
        cmp byte ptr [g_mCdOn], 0
        je cload_done
    cload_yes:
        movss xmm0, dword ptr [g_abilCd]
    cload_done:
        addss xmm0, dword ptr ds:[0x00E17CE4]
        jmp dword ptr [r_cload]
    }
}

/* 0x8D3B0E in the client TA menu (local player only): recharge time factor -> 0 */
static __declspec(naked) void Stub_TaClient(void)
{
    __asm {
        cmp byte ptr [g_cdOn], 0
        jne tacl_zero
        mulss xmm0, dword ptr [edi + 0x2C]
        jmp dword ptr [r_tacl]
    tacl_zero:
        xorps xmm0, xmm0
        jmp dword ptr [r_tacl]
    }
}

/* 0xA003BF in MI_Time::Update: edi = MI_Time, st0 = real frame delta */
static __declspec(naked) void Stub_Speed(void)
{
    __asm {
        cmp byte ptr [edi + 0x1C], bl
        fmul dword ptr [edi + 0x20]
        fmul dword ptr [g_speedEff]
        jmp dword ptr [r_speed]
    }
}

static DWORD p_cost = 0x0070D180, r_cost = 0x0070D68B;
static DWORD r_dropCr = 0x0070DFDB;
static DWORD r_cartOk = 0x008D7312, r_cartNo = 0x008D73BD, r_cartAdd = 0x008D735C;
static DWORD r_greyOk = 0x008D7494, r_greyNo = 0x008D74B8;

/* 0x70D686 in SetPayload */
static __declspec(naked) void Stub_OrderCost(void)
{
    __asm {
        call dword ptr [p_cost]
        cmp byte ptr [g_cheatActive], 0
        je oc_mate
        cmp byte ptr [g_freeOn], 0
        je oc_mate
        cmp edi, dword ptr ds:[0x00E30B00]
        je oc_free
    oc_mate:
        push ecx
        movzx ecx, byte ptr [edi + 0x0C]
        cmp ecx, 16
        jae oc_none
        test byte ptr [g_mateFree + ecx], 1
        pop ecx
        je oc_back
        jmp oc_free
    oc_none:
        pop ecx
        jmp oc_back
    oc_free:
        cmp byte ptr [esi + 0x76], 0
        jne oc_back
        xor eax, eax
    oc_back:
        jmp dword ptr [r_cost]
    }
}

/* 0x70DFD4 in the spawner delivery 0x70DE50 */
static __declspec(naked) void Stub_DropCredit(void)
{
    __asm {
        push edi
        mov edx, dword ptr [esp + 0x18]
        cmp dword ptr [ebx + 0x38], 0
        jne dc_role
        cmp byte ptr [ebx + 0x76], 0
        jne dc_role
        push eax
        mov eax, dword ptr [ebx + 0x70]
        mov eax, dword ptr [eax + 0x1C]
        cmp eax, dword ptr ds:[0x00E30B00]
        jne dc_mate
        cmp byte ptr [g_cheatActive], 0
        jmp dc_test
    dc_mate:
        movzx eax, byte ptr [eax + 0x0C]
        cmp eax, 16
        jae dc_no
        cmp byte ptr [g_mateFree + eax], 0
    dc_test:
        pop eax
        je dc_role
        push 0
        jmp dword ptr [r_dropCr]
    dc_no:
        pop eax
    dc_role:
        push -1
        jmp dword ptr [r_dropCr]
    }
}

static __declspec(naked) void Stub_CartAp(void)
{
    __asm {
        cmp byte ptr [g_freeTold], 0
        jne ca_ok
        cmp byte ptr [g_freeOn], 0
        je ca_check
        cmp byte ptr [g_cheatActive], 0
        jne ca_ok
    ca_check:
        test edx, edx
        js ca_no
    ca_ok:
        jmp dword ptr [r_cartOk]
    ca_no:
        jmp dword ptr [r_cartNo]
    }
}

/* 0x8D7355: "add [ebp+44h],ecx / add dword [esi+54h],1" */
static __declspec(naked) void Stub_CartAdd(void)
{
    __asm {
        cmp byte ptr [g_freeTold], 0
        jne cd_count
        cmp byte ptr [g_freeOn], 0
        je cd_add
        cmp byte ptr [g_cheatActive], 0
        jne cd_count
    cd_add:
        add dword ptr [ebp + 0x44], ecx
    cd_count:
        add dword ptr [esi + 0x54], 1
        jmp dword ptr [r_cartAdd]
    }
}

static __declspec(naked) void Stub_GreyAp(void)
{
    __asm {
        mov eax, dword ptr [esp + 0x14]
        sub eax, dword ptr [esp + 0x10]
        sub eax, dword ptr [esp + 0x18]
        jns ga_ok
        cmp byte ptr [g_freeTold], 0
        jne ga_ok
        cmp byte ptr [g_freeOn], 0
        je ga_no
        cmp byte ptr [g_cheatActive], 0
        jne ga_ok
    ga_no:
        jmp dword ptr [r_greyNo]
    ga_ok:
        jmp dword ptr [r_greyOk]
    }
}

/* install */
/* page and order of an entry */
static void PlaceEntry(Entry *e)
{
    int i, g = e->it->group;
    e->pl = NULL;
    e->rank = 1000;
    e->page = g == CG_POINTS ? PG_REINF : g == CG_UNITS ? PG_UNITS : g == CG_COMBAT || g == CG_ENEMY ? PG_COMBAT : PG_GAME;
    for (i = 0; i < NPLACE; i++)
        if (ItemIs(e->it, k_place[i].key, k_place[i].enLabel)) {
            e->pl = &k_place[i];
            e->rank = i;
            e->page = k_place[i].page;
            return;
        }
    if (e->core >= C_SPDOWN)
        e->page = PG_MENU;
}

static void OrderEntries(Entry *raw, int nraw)
{
    int idx[MAXENT], i, j, k, n = nraw < MAXENT ? nraw : MAXENT;
    for (i = 0; i < n; i++) {
        PlaceEntry(&raw[i]);
        idx[i] = i;
    }
    for (i = 1; i < n; i++) {   /* insertion sort */
        k = idx[i];
        for (j = i; j > 0; j--) {
            const Entry *a = &raw[k], *b = &raw[idx[j - 1]];
            if (a->page > b->page || (a->page == b->page && a->rank >= b->rank))
                break;
            idx[j] = idx[j - 1];
        }
        idx[j] = k;
    }
    g_nEnt = 0;
    for (i = 0; i < n; i++) {
        g_ent[g_nEnt] = raw[idx[i]];
        if (g_ent[g_nEnt].core >= 0 && g_ent[g_nEnt].core < C_COUNT)
            g_coreEnt[g_ent[g_nEnt].core] = g_nEnt;
        g_ent[g_nEnt].mc = -1;
        for (k = 0; k < MC_COUNT; k++) {
            const char *id = EntryId(&g_ent[g_nEnt]);
            if (id && !lstrcmpA(id, k_mcId[k]))
                g_ent[g_nEnt].mc = k;
        }
        g_nEnt++;
    }
}

static int IsNavKey(DWORD k)
{
    int j;
    for (j = 0; j < (int)sizeof(k_navKeys); j++)
        if (k == k_navKeys[j])
            return 1;
    return 0;
}

static int HotkeyAllowed(DWORD k, int i)
{
    int j;
    if (!k || k == g_menuKey || IsNavKey(k))
        return 0;
    for (j = 0; j < i && j < g_nEnt; j++)
        if (g_ent[j].key == k)
            return 0;
    return 1;
}

static BOOL JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    BYTE r[16];
    SIZE_T i;
    if (n < 5 || n > sizeof(r))
        return FALSE;
    r[0] = 0xE9;
    *(DWORD *)(r + 1) = (DWORD)target - (va + 5);
    for (i = 5; i < n; i++)
        r[i] = 0x90;
    return PatchCode(va, expect, n, r, n, what);
}

BOOL Cheat_JmpPatch(DWORD va, void *target, const BYTE *expect, SIZE_T n, const char *what)
{
    return JmpPatch(va, target, expect, n, what);
}

static void AddMyPages(int cheats)
{
    int i;
    for (i = 0; i < (int)(sizeof(k_myPages) / sizeof(k_myPages[0])); i++)
        if (cheats || k_myPages[i].id == PG_MENU)
            Menu_AddPage(&k_myPages[i]);
}

static void InstallSettings(void)
{
    __try {
        Settings_Install();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("  Module 'settings': exception %08X during install", GetExceptionCode());
    }
}

static void InstallParts(int tickOk)
{
    enum { IP_SETTINGS, IP_PYTHON, IP_WORLD, IP_MAP, IP_SURVIVAL, IP_EDITOR, IP_COOP, IP_COUNT };
    static const char *const k_name[IP_COUNT] = { "settings", "Python", "world", "map start", "survival", "editor", "co-op" };
    int i, ok;
    for (i = 0; i < IP_COUNT; i++) {
        ok = 1;
        __try {
            switch (i) {
            case IP_SETTINGS: InstallSettings(); break;
            case IP_PYTHON:
                ok = Py_Install();
                Gt_Install();
                break;
            case IP_WORLD:    ok = World_Install(); break;
            case IP_MAP:      ok = Map_Install(); break;
            case IP_SURVIVAL: Survival_Install(); break;
            case IP_EDITOR:   Editor_Install(); break;
            case IP_COOP:     ok = Coop_Install(tickOk); break;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log("  Module '%s': exception %08X during install", k_name[i], GetExceptionCode());
            ok = 0;
        }
        if (!ok)
            Log("  [not available] module '%s'", k_name[i]);
    }
}

void Cheats_Install(void)
{
    static const BYTE eInput[] = { 0x68, 0x60, 0x2D, 0xCF, 0x00 };
    static const BYTE eD3D9[] = { 0xA1, 0x28, 0xF0, 0xE1, 0x00 };
    static const BYTE eD3D10[] = { 0x8B, 0xD0, 0x8B, 0x42, 0x04 };
    static const BYTE eTick[] = { 0xE8, 0x3D, 0xA9, 0xFE, 0xFF };
    static const BYTE eGod[] = { 0x8B, 0x54, 0x24, 0x04, 0x53 };
    static const BYTE eDrop[] = { 0xF3, 0x0F, 0x10, 0x40, 0x34, 0xF3, 0x0F, 0x10, 0x50, 0x30 };
    static const BYTE eAbil[] = { 0xF3, 0x0F, 0x59, 0xC2, 0xF3, 0x0F, 0x11, 0x46, 0x2C };
    static const BYTE eCload[] = { 0xF3, 0x0F, 0x58, 0x05, 0xE4, 0x7C, 0xE1, 0x00 };
    static const BYTE eTaCl[] = { 0xF3, 0x0F, 0x59, 0x47, 0x2C };
    static const BYTE eSpeed[] = { 0x38, 0x5F, 0x1C, 0xD8, 0x4F, 0x20 };
    static const BYTE eGameOver[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    static const BYTE eWm[] = { 0x8B, 0x35, 0x60, 0x0B, 0xE3, 0x00 };
    typedef int (*ItemsFn)(const CheatItem **);
    static const ItemsFn k_mods[] = { ModUnits_Items, ModLimits_Items, ModDamage_Items, ModSupport_Items, ModCamera_Items,
                                      ModUnitBoost_Items, ModVision_Items, ModTa_Items, ModSave_Items };
    static const char *const k_modNames[] = { "units", "limits", "damage", "tactical aid", "camera",
                                              "unit boost", "vision", "instant TA", "save" };
    Entry raw[MAXENT];
    int have[C_COUNT] = { 0 };
    int draw, tickOk, nraw = 0, i, j, on = 0, cheats = CheatIniInt("Enabled", 1) != 0;

    lstrcpynW(g_keyName, TR(L"End", L"Ende"), 32);
    LoadGlobals();
    if (IsNavKey(g_menuKey))
        g_menuKey = 0xCF;
    if (!cheats)
        g_lanBots = 0;
    if (memcmp((void *)0x009FC737, eInput, sizeof(eInput)) != 0 ||
        (memcmp((void *)0x00A2D7D5, eD3D9, sizeof(eD3D9)) != 0 && memcmp((void *)0x00A3AAB3, eD3D10, sizeof(eD3D10)) != 0)) {
        Log("  [skipped] Cheat menu: keyboard/display code does not match");
        InstallSettings();
        return;
    }
    draw = JmpPatch(0x00A2D7D5, (void *)Stub_D3D9, eD3D9, sizeof(eD3D9), "Cheat menu: display DirectX 9");
    draw |= JmpPatch(0x00A3AAB3, (void *)Stub_D3D10, eD3D10, sizeof(eD3D10), "Cheat menu: display DirectX 10");
    if (!draw || !JmpPatch(0x009FC737, (void *)Stub_Input, eInput, sizeof(eInput), "Cheat menu: keyboard")) {
        InstallSettings();
        return;
    }
    /* mouse (drag the menu) */
    if (!CheatIniInt("MenuMouse", 1))
        Log("  Cheat menu: mouse off ([Cheats] MenuMouse=0), keyboard only");
    else {
        g_mouseOk = (BYTE)JmpPatch(0x00B2E2D3, (void *)Stub_WmMouse, eWm, sizeof(eWm), "Cheat menu: mouse (game window clicks)");
        if (!g_mouseOk)
            Log("  Cheat menu: mouse stays off, keyboard only");
    }
    if (!cheats) {
        Log("  Cheats: switched off in wicfix.ini ([Cheats] Enabled=0), the menu shows the other pages");
        AddMyPages(0);
        InstallParts(0);
        FavLoad();
        return;
    }

    tickOk = PatchCall(0x00757D3E, (void *)Stub_Tick, eTick, sizeof(eTick), "Cheat: points/TA (server tick)");
    have[C_TA] = tickOk;
    /* free reinforcements */
    {
        static const BYTE eCost[] = { 0xE8, 0xF5, 0xFA, 0xFF, 0xFF };
        static const BYTE eCredit[] = { 0x57, 0x8B, 0x54, 0x24, 0x18, 0x6A, 0xFF };
        static const BYTE eCart[] = { 0x0F, 0x88, 0xAB, 0x00, 0x00, 0x00 };
        static const BYTE eCartAdd[] = { 0x01, 0x4D, 0x44, 0x83, 0x46, 0x54, 0x01 };
        static const BYTE eGrey[] = { 0x8B, 0x44, 0x24, 0x14, 0x2B, 0x44, 0x24, 0x10, 0x2B, 0x44, 0x24, 0x18, 0x78, 0x24 };
        static const BYTE eRefresh[] = { 0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x70, 0x10, 0x01, 0x00 };
        int ok = tickOk &&
                 memcmp((void *)0x0070D686, eCost, sizeof(eCost)) == 0 && memcmp((void *)0x0070DFD4, eCredit, sizeof(eCredit)) == 0 &&
                 memcmp((void *)0x008D730C, eCart, sizeof(eCart)) == 0 && memcmp((void *)0x008D7355, eCartAdd, sizeof(eCartAdd)) == 0 &&
                 memcmp((void *)0x008D7486, eGrey, sizeof(eGrey)) == 0;
        if (!ok)
            Log("  [skipped] Cheat: free reinforcements (code does not match)");
        else
            ok = JmpPatch(0x0070D686, (void *)Stub_OrderCost, eCost, sizeof(eCost), "Cheat: free reinforcements (order cost)") &&
                 JmpPatch(0x0070DFD4, (void *)Stub_DropCredit, eCredit, sizeof(eCredit), "Cheat: free reinforcements (unit credit)") &&
                 JmpPatch(0x008D730C, (void *)Stub_CartAp, eCart, sizeof(eCart), "Cheat: free reinforcements (cart check)") &&
                 JmpPatch(0x008D7355, (void *)Stub_CartAdd, eCartAdd, sizeof(eCartAdd), "Cheat: free reinforcements (cart total)") &&
                 JmpPatch(0x008D7486, (void *)Stub_GreyAp, eGrey, sizeof(eGrey), "Cheat: free reinforcements (buttons)");
        have[C_AP] = ok;
        g_freeHooks = (BYTE)(ok != 0);
        g_freeRefreshOk = (BYTE)(RD(VT_EXP_PLAYER + 0x3DC) == FN_MENUREFRESH && memcmp((void *)FN_MENUREFRESH, eRefresh, sizeof(eRefresh)) == 0);
    }
    have[C_GOD] = JmpPatch(0x0071E640, (void *)Stub_God, eGod, sizeof(eGod), "Cheat: invulnerable (ApplyDamage)");
    have[C_DROP] = JmpPatch(0x00751BF7, (void *)Stub_Drop, eDrop, sizeof(eDrop), "Cheat: instant reinforcements");
    have[C_NOCD] = JmpPatch(0x007008CA, (void *)Stub_Abil, eAbil, sizeof(eAbil), "Cheat: no cooldown (abilities)");
    JmpPatch(0x00B683C2, (void *)Stub_Cload, eCload, sizeof(eCload), "Cheat: no cooldown (smoke/cload)");
    JmpPatch(0x008D3B0E, (void *)Stub_TaClient, eTaCl, sizeof(eTaCl), "Cheat: no cooldown (TA display)");
    have[C_SPEED] = JmpPatch(0x00A003BF, (void *)Stub_Speed, eSpeed, sizeof(eSpeed), "Cheat: game speed (MI_Time)");
    have[C_PAUSE] = have[C_SPEED];   /* same MI_Time hook */
    have[C_SPDOWN] = have[C_SPUP] = have[C_SPNORM] = have[C_SPEED];
    have[C_TAVAL] = have[C_TA];
    have[C_STATUS] = 1;
    have[C_WIN] = memcmp((void *)FN_GAMEOVER, eGameOver, sizeof(eGameOver)) == 0;
    if (!have[C_WIN])
        Log("  [skipped] Cheat: win mission (GameOver bytes do not match)");
    if (!tickOk && have[C_NOCD])
        Log("  Note: without the server tick 'No cooldowns' only affects abilities, not TA");

    memset(raw, 0, sizeof(raw));
    for (i = 0; i < C_COUNT; i++) {
        raw[nraw].it = &k_core[i];
        raw[nraw].core = i;
        raw[nraw].have = have[i];
        raw[nraw].normal = i == C_SPEED ? SPEED_NORMAL : i == C_TAVAL ? NTASTEP - 1 : 0;
        nraw++;
    }
    /* module items */
    for (j = 0; j < (int)(sizeof(k_mods) / sizeof(k_mods[0])); j++) {
        const CheatItem *items = NULL;
        int n = 0;
        __try {
            n = k_mods[j](&items);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            n = 0;
        }
        if (!items || n <= 0)
            continue;
        for (i = 0; i < n && nraw < MAXENT; i++) {
            int ok = 0;
            __try {
                ok = items[i].install ? items[i].install() != 0 : 1;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                Log("  Module %s: exception %08X during install", k_modNames[j], GetExceptionCode());
                ok = 0;
            }
            if (items[i].kind == CK_CHOICE && (!items[i].choices || items[i].nChoices < 2))
                ok = 0;
            if (!tickOk && items[i].tick && items[i].kind != CK_ACTION)
                ok = 0;
            raw[nraw].it = &items[i];
            raw[nraw].core = -1;
            raw[nraw].have = ok;
            nraw++;
            if (!ok)
                Log("  [not available] %s (module %s)", A(items[i].label[0]), k_modNames[j]);
        }
    }
    /* order by page and row (k_place) */
    OrderEntries(raw, nraw);
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        e->value = e->have && (g_restore || IsSetting(e)) ? LoadValue(e) : e->normal;
        if (e->have && e->core < 0 && e->it->set && e->value != e->normal) {
            __try {
                e->it->set(e->value);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                EntryFault(e, "set", GetExceptionCode());
            }
        }
        if (e->have && e->it->iniKey && e->value != e->normal && e->core != C_TAVAL) {
            Log("  saved as on: %s = %d", e->it->iniKey, e->value);
            on++;
        }
    }
    /* hotkeys */
    for (i = 0; i < g_nEnt; i++) {
        Entry *e = &g_ent[i];
        char s[32], def[8];
        DWORD k;
        if (!e->it->keyIni || e->it->kind == CK_CHOICE)
            continue;
        _snprintf(def, sizeof(def), "0x%02X", e->it->keyDef);
        def[sizeof(def) - 1] = 0;
        CheatIniStr(e->it->keyIni, def, s, sizeof(s));
        k = strtoul(s, NULL, 0);
        if (k > 0xFF || !HotkeyAllowed(k, i))
            k = 0;
        if (!k && strtoul(s, NULL, 0) != 0)
            Log("  hotkey %s=%s ignored (menu key, menu navigation or used twice)", e->it->keyIni, s);
        e->key = k;
        if (k)
            _snwprintf(e->keyName, 15, L"DIK %02X", k);
        else
            e->keyName[0] = 0;
        e->keyName[15] = 0;
        if (k)
            Log("  hotkey %s: DIK 0x%02X", e->it->keyIni, k);
    }
    AddMyPages(1);
    InstallParts(tickOk);
    FavLoad();
    Log("  Cheat menu ready (key DIK 0x%02X, %d entries, %d saved as on)", g_menuKey, g_nEnt, on);
    if (g_lanBots)
        Log("  Cheat menu also in a LAN game you host against bots only ([Cheats] LanBots=1)");
}
