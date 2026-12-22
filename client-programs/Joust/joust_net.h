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
       JNET_SCORE_CAPS,JNET_SCORE_OPEN,JNET_SCORE_IDLE,JNET_SCORE_SEND,JNET_SCORE_QUEUE,
       JNET_SCORE_FETCH,JNET_SCORE_ROW,JNET_SCORE_ROW_NEXT,JNET_CHAT_READ,JNET_CHAT_NEXT=JNET_CHAT_READ,
       JNET_LOBBY_TEXT,JNET_FAIL_STATUS };
#if WITH_UZENET
void JoustScores_Close(void);
void JoustScores_LocalBegin(void);
void JoustScores_Observe(void);
void JoustScores_Board(u8 board);
u8 *JoustScores_Data(void);
void JoustNet_Init(void);
void JoustNet_Start(void);
void JoustNet_Stop(void);
void JoustNet_Pump(void);
/* Read-only queries: preserve the C optimizer's knowledge when implemented
 * in assembly. Both read foreground-owned state and have no side effects. */
u8 JoustNet_Phase(void) __attribute__((pure));
bool JoustNet_Playing(void) __attribute__((pure));
void JoustNet_Begin(void);
bool JoustNet_Inputs(u8 local,u8 *p0,u8 *p1);
void JoustNet_Complete(void);
u8 JoustNet_Preview(u8 live,u8 inputs[2]);
u8 JoustNet_Seat(void);
void JoustNet_End(void);
u8 JoustNet_Players(void);
u8 JoustNet_Status(void);
u8 JoustNet_Reason(void);
const char *JoustNet_StatusText(void);
bool JoustNet_Stalled(void);
const u8 *JoustNet_Name(u8 seat);
/* Last five RAM tiles: borrowed for lobby/transfer, names or score UI.
 * The presenter detaches that tail from the retained image before lending
 * it and caps allocation until the borrower releases it. */
u8 *JoustNet_Workspace(void);
#else
#define JoustScores_Close() ((void)0)
#define JoustScores_LocalBegin() ((void)0)
#define JoustScores_Observe() ((void)0)
#define JoustScores_Board(board) ((void)0)
#define JoustScores_Data() ((u8 *)0)
#define JoustNet_Init() ((void)0)
#define JoustNet_Start() ((void)0)
#define JoustNet_Stop() ((void)0)
#define JoustNet_Pump() ((void)0)
#define JoustNet_Phase() JNET_OFF
#define JoustNet_Playing() false
#define JoustNet_Begin() ((void)0)
#define JoustNet_Inputs(a,b,c) false
#define JoustNet_Complete() ((void)0)
#define JoustNet_Preview(live,inputs) 0
#define JoustNet_Seat() 0
#define JoustNet_End() ((void)0)
#define JoustNet_Status() 0
#define JoustNet_Reason() 0
#define JoustNet_StatusText() ((const char *)0)
#define JoustNet_Stalled() false
#endif
#endif
