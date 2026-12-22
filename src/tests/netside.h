/* the three copies of net.c in one exe (neta.c, netb.c, netc.c) and the network that is played between them */
#pragma once
#include <winsock2.h>
#include <windows.h>
#include "../net.h"
typedef struct NetSide {
    void (*invite)(void);
    int (*isCode)(const wchar_t *);
    void (*join)(const wchar_t *), (*accept)(const wchar_t *);
    void (*stop)(void);
    void (*info)(NetInfo *);
    const char *(*address)(void);
    int (*port)(int);
    void (*frame)(void);
    int (*running)(void);
    void (*unit)(void);
} NetSide;
extern const NetSide A_side, B_side, C_side;
extern int t_port, t_ssdp;
extern int t_answer, t_knock, t_keep, t_silent, t_dead, t_upnp, t_half;
extern volatile LONG t_blocks, t_sockets;                    /* memory and sockets that are still held */
void Check(int ok, const char *what);
void Log(const char *fmt, ...);
int Sim_Send(int side, SOCKET s, const BYTE *b, int n, DWORD ip, WORD port);
int Sim_Recv(int side, SOCKET s, BYTE *b, int cap, DWORD *ip, WORD *port);
DWORD Sim_Stun(int side, int i);
int Sim_Cards(int side, DWORD *ipMask);
