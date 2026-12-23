#ifndef POOL_NET_H
#define POOL_NET_H
#include <stdint.h>
#ifndef POOL_UZENET
#define POOL_UZENET 0
#endif

#define POOL_UBRR_9600   372u
#define POOL_UBRR_115200 30u
#define POOL_UBRR_149148 23u
#define POOL_CHAT_MAX    15u

enum { PN_OFF, PN_ENTER, PN_BAUD, PN_BAUD_WAIT, PN_START, PN_MATCH,
       PN_READY, PN_WAIT, PN_RUN, PN_CHECK, PN_FAIL_STATUS, PN_FAILED,
       PN_CLOSING, PN_NAME, PN_BARRIER };

#if POOL_UZENET
extern char gChatTx[POOL_CHAT_MAX+1], gChatRx[POOL_CHAT_MAX+1];
void PoolNet_Init(void);
void PoolNet_AttachActivePa7(uint16_t ubrr);
void PoolNet_Start(uint16_t now, uint8_t race);
void PoolNet_Close(uint16_t now);
void PoolNet_Pump(uint16_t now);
uint8_t PoolNet_Phase(void);
uint8_t PoolNet_Seat(void);
uint8_t PoolNet_Error(void);
void PoolNet_SetStatusBuf(char *buf);
uint8_t PoolNet_ChatSend(uint8_t len);
uint8_t PoolNet_ChatBusy(void);
uint8_t PoolNet_ChatTake(uint8_t *sender_out);
uint8_t PoolNet_ChatPump(uint16_t now);
/* Exactly one grant is consumed per successful call. No prediction. */
uint8_t PoolNet_Input(uint16_t now, uint32_t local, uint32_t pads[2]);
void PoolNet_Check(uint16_t now, uint32_t hash);
/* Read each global seat into caller-owned pre-match scratch, then synchronize
 * both consoles after the name card has been visible. No extra static buffer. */
uint8_t PoolNet_Name(uint16_t now, uint8_t player, char name[21]);
uint8_t PoolNet_Begin(uint16_t now);

/* Bounded, nonblocking platform hooks, also used by host fixtures. */
uint16_t PoolNet_Now(void);
void PoolNet_UartConfig(uint16_t ubrr, uint8_t enabled);
void PoolNet_Reset(void);
int16_t PoolNet_Read(void);
uint8_t PoolNet_Free(void);
uint8_t PoolNet_IoError(void);
#else
#define PoolNet_Init() ((void)0)
#endif
#endif
