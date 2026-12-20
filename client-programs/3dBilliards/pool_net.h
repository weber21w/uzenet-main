#ifndef POOL_NET_H
#define POOL_NET_H
#include <stdint.h>
#ifndef POOL_UZENET
#define POOL_UZENET 0
#endif

enum { PN_OFF, PN_ENTER, PN_MATCH, PN_READY, PN_WAIT, PN_RUN,
       PN_CHECK, PN_FAILED, PN_CLOSING, PN_NAME, PN_BARRIER };
#if POOL_UZENET
void PoolNet_Init(void);
void PoolNet_Start(uint16_t now, uint8_t race);
void PoolNet_Close(uint16_t now);
void PoolNet_Pump(uint16_t now);
uint8_t PoolNet_Phase(void);
uint8_t PoolNet_Seat(void);
uint8_t PoolNet_Error(void);
/* Exactly one grant is consumed per successful call. No prediction. */
uint8_t PoolNet_Input(uint16_t now, uint32_t local, uint32_t pads[2]);
void PoolNet_Check(uint16_t now, uint32_t hash);
/* Read each global seat into caller-owned pre-match scratch, then synchronize
 * both consoles after the name card has been visible. No extra static buffer. */
uint8_t PoolNet_Name(uint16_t now,uint8_t player,char name[21]);
uint8_t PoolNet_Begin(uint16_t now);

/* Bounded, nonblocking platform hooks, also used by host fixtures. */
uint16_t PoolNet_Now(void);
void PoolNet_Uart(uint8_t enabled);
void PoolNet_Reset(void);
int16_t PoolNet_Read(void);
uint8_t PoolNet_Free(void);
uint8_t PoolNet_IoError(void);
#else
#define PoolNet_Init() ((void)0)
#endif
#endif
