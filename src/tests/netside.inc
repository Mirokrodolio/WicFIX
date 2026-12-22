/* One side for nettest.c: net.c with a network of the test's own */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "netside.h"

/* everything that is taken must be given back */
static void *Count(void *p) { if (p) InterlockedIncrement(&t_blocks); return p; }
static SOCKET CountS(SOCKET s) { if (s != INVALID_SOCKET) InterlockedIncrement(&t_sockets); return s; }
static void Freed(void *p) { if (p) InterlockedDecrement(&t_blocks); free(p); }
static int Closed(SOCKET s) { InterlockedDecrement(&t_sockets); return closesocket(s); }
#define malloc(n)       Count(malloc(n))
#define calloc(a, b)    Count(calloc(a, b))
#define free(p)         Freed(p)
#define socket(a, b, c) CountS(socket(a, b, c))
#define accept(a, b, c) CountS(accept(a, b, c))
#define closesocket(s)  Closed(s)

#define NET_PORT   (t_port + 4)
#define NET_SVC(i) ((WORD)(t_port + (i)))
#define NET_BIND   htonl(INADDR_LOOPBACK)
#define NET_LAN    1
#define NET_SSDP   htonl(INADDR_LOOPBACK), t_ssdp
#define T_ANSWER   t_answer
#define T_KNOCK    t_knock
#define T_KEEP     t_keep
#define T_SILENT   t_silent
#define T_DEAD     t_dead
#define T_UPNP     t_upnp
#define T_HALF     t_half
#define NET_TEST
#define NET_UDP_HOOK
#define STUN_PORT(i) 3478
#define Test_Stun(i) Sim_Stun(SIDE, i)
#define Test_Cards(c, max) Sim_Cards(SIDE, c)
#define UdpSend(s, b, n, to)      Sim_Send(SIDE, s, b, n, (to)->ip, (to)->port)
#define UdpRecv(s, b, cap, from)  Sim_Recv(SIDE, s, b, cap, &(from)->ip, &(from)->port)

#define Net_Invite  N(Invite)
#define Net_IsCode  N(IsCode)
#define Net_Join    N(Join)
#define Net_Accept  N(Accept)
#define Net_Stop    N(Stop)
#define Net_Info    N(Info)
#define Net_Address N(Address)
#define Net_Port    N(Port)
#define Net_Frame   N(Frame)
#include "../net.c"

static int Running(void) { int r; Lock(); r = s_running; Unlock(); return r; }
#if SIDE == 0
#include "netunit.inc"
#else
static void Unit(void) { }
#endif
const NetSide N(side) = { Net_Invite, Net_IsCode, Net_Join, Net_Accept, Net_Stop, Net_Info, Net_Address, Net_Port, Net_Frame, Running, Unit };
