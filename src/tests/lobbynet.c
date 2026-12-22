/* net.c for lobbypeer.dll: only inside this PC, without internet and without a router */
#define _CRT_SECURE_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
unsigned short T_Port(void);
#define NET_PORT      (T_Port() + 4)
#define NET_SVC(i)    ((WORD)(T_Port() + ((i) ? (i) + 1 : 0)))
#define NET_BIND      htonl(INADDR_LOOPBACK)
#define NET_LAN       1
#define NET_SSDP      htonl(INADDR_LOOPBACK), 9
#define T_ANSWER      4000
#define T_KNOCK       4000
#define T_KEEP        500
#define T_SILENT      1500
#define T_DEAD        4000
#define T_UPNP        300
#define T_HALF        60000
#define NET_TEST
#define Test_Stun(i)       0
#define Test_Cards(c, max) 0
#define STUN_PORT(i)       3478
#include "../net.c"
