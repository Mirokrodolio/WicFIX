/* internet connection with an invitation code */
#pragma once
#include <windows.h>
enum { NI_OFF, NI_WORKING,      /* looking for the way through the router */
       NI_CODE,                 /* host: code[] can be passed on */
       NI_LINKING,
       NI_ANSWER,
       NI_LINKED,               /* the two PCs talk to each other */
       NI_FAILED };             /* text says why and what helps */
typedef struct NetInfo {
    int state, host;            /* NI_*; 1 = this side has invited */
    wchar_t code[40];           /* NI_CODE / NI_ANSWER */
    wchar_t text[200];          /* one sentence for the player in the menu language */
    int ping;                   /* ms, -1 = unknown */
} NetInfo;
void Net_Invite(void);
int  Net_IsCode(const wchar_t *text);                  /* 1 = an invitation, 2 = an answer, 0 = neither */
void Net_Join(const wchar_t *code);
void Net_Accept(const wchar_t *answer);
void Net_Stop(void);
void Net_Info(NetInfo *n);                             /* cheap, every frame */
const char *Net_Address(void);                         /* partner, NI_LINKED: "127.x.y.z"; else NULL */
int  Net_Port(int port);                               /* partner: where 48020 */
void Net_Frame(void);                                  /* every frame from the input hook */
