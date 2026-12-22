#ifndef JOUST_NET_H
#define JOUST_NET_H
#include "joust7800_types.h"
#ifndef WITH_UZENET
#define WITH_UZENET 0
#endif
enum { JNET_OFF,JNET_CONNECT,JNET_WAITING,JNET_ROOM,JNET_BARRIER,
       JNET_NEXT,JNET_WAIT,JNET_RUN,JNET_STEP,JNET_CHECK,JNET_END,JNET_ERROR,
       JNET_HASH,JNET_FINISH,JNET_FINISH_NEXT,JNET_UPLOAD,JNET_DOWNLOAD,JNET_JOIN_COMMIT,
       JNET_INFO,JNET_FORMAT,JNET_MAP,JNET_POLICY,JNET_START,
       JNET_STATUS_LOBBY,JNET_POLL,JNET_STATUS_INPUT,JNET_RETRY_INPUT,
       JNET_NAME0,JNET_NAME1,JNET_SETUP_NEXT,JNET_NAME_NEXT,
       JNET_LOBBY_TEXT,JNET_FAIL_STATUS };
#if WITH_UZENET
void JoustNet_Init(void);
void JoustNet_Start(u8 setup[25]);
void JoustNet_Stop(void);
void JoustNet_Pump(void);
u8 JoustNet_Phase(void);
bool JoustNet_Playing(void);
void JoustNet_Begin(void);
bool JoustNet_Inputs(u8 local,u8 *p0,u8 *p1);
void JoustNet_Complete(void);
void JoustNet_End(void);
u8 JoustNet_Players(void);
u8 JoustNet_Status(void);
u8 JoustNet_Reason(void);
const char *JoustNet_StatusText(void);
bool JoustNet_Stalled(void);
const u8 *JoustNet_Name(u8 seat);
/* Native command pool: borrowed only in lobby/transfer or its final 16
 * bytes while paused. The presenter protects this lifetime. */
u8 *JoustNet_Workspace(void);
#else
#define JoustNet_Init() ((void)0)
#define JoustNet_Start(p) ((void)0)
#define JoustNet_Stop() ((void)0)
#define JoustNet_Pump() ((void)0)
#define JoustNet_Phase() JNET_OFF
#define JoustNet_Playing() false
#define JoustNet_Begin() ((void)0)
#define JoustNet_Inputs(a,b,c) false
#define JoustNet_Complete() ((void)0)
#define JoustNet_End() ((void)0)
#define JoustNet_Status() 0
#define JoustNet_Reason() 0
#define JoustNet_StatusText() ((const char *)0)
#define JoustNet_Stalled() false
#endif
#endif
