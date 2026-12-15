#ifndef QUADRAPONG_UZENET_H
#define QUADRAPONG_UZENET_H
#include <stdint.h>
enum {QN_OFF,QN_ENTER,QN_MATCH,QN_ROOM,QN_PLAY,QN_FINISHED,QN_FAILED};
#define QN_CHANNEL 81
#define QN_TX_BASE 0x1000
#define QN_RX_BASE 0x1080
void Uzenet_Init(void);
void Uzenet_Begin(uint8_t local_count);
void Uzenet_Poll(void);
void Uzenet_Play(void);
void Uzenet_Finish(void);
uint8_t Uzenet_Phase(void);
uint8_t Uzenet_Error(void);
uint8_t Uzenet_LocalMask(void);
uint32_t Uzenet_Seed(void);
void Uzenet_Close(void);
uint8_t *Uzenet_Workspace(void);
void Uzenet_TxWrite(uint8_t offset,const void *data,uint8_t size);
void Uzenet_RxRead(uint8_t offset,void *data,uint8_t size);
/* Message builders write a complete immutable batch into the SPI TX capsule.
 * Receive callbacks run only after a complete validated batch is stored. */
uint8_t QuadraNetBuild(void);
void QuadraNetReceive(uint8_t source_mask,uint8_t size);
#endif
