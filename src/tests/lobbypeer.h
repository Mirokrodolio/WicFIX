/* what lobbytest.c sees of one copy of lobbypeer.dll */
#pragma once
typedef struct Peer {
    char log[60000], version[24], hosted[32], joined[32], expect[32], clip[40];
    wchar_t msg[200], name[24];
    int inMenu, hosts, joins, hostDiff, refuseHost, closed, sessions, tanks, points, alone, side, mateRules, mateRuns, ended;
    DWORD role;
    CoopRules rules;
    CoopInfo ci;
    BYTE want[MC_COUNT];
    DWORD briefed; int hostCover, mateCover;     /* cobrief.c, coop.c, costory.c */
    int hasFilms, movies, filmOn; char film[32];      /* comovie.c */
    int ownSessions, ownHosts, ownMode, mateOwn, badMission;     /* survival and own missions */
} Peer;
