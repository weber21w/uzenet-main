#ifndef DOOM_UZENET_H
#define DOOM_UZENET_H
#include <stdint.h>
#include <stdbool.h>
void DoomNetBegin(uint8_t limit);
uint8_t DoomNetPoll(void);
uint8_t DoomNetConnect(uint8_t *seat,uint16_t *seed);
uint8_t DoomNetMask(void);
uint8_t DoomNetJoining(void);
uint8_t DoomNetFailed(void);
uint8_t DoomNetError(void);
uint8_t DoomNetErrorSub(void);
const char *DoomNetStatusText(void);
const uint8_t *DoomNetStatusIcon(void);
const char *DoomNetName(uint8_t seat);
const uint8_t *DoomNetExchange(uint8_t input,uint8_t aux,int8_t pitch);
void DoomNetPreSend(uint8_t input,uint8_t aux,int8_t pitch);
uint16_t DoomNetStateSize(void);
uint8_t DoomNetStateByte(uint16_t offset,uint8_t write,uint8_t value);
void DoomNetStateDone(void);
void SerialLink_Stop(void);
static inline const uint8_t *SerialLink_ReadBotInput(uint16_t f,bool r){
    static const uint8_t zero[3]={0};(void)f;(void)r;return zero;
}
static inline uint8_t SerialLink_GetApproxPingFrames(void){return 0;}
#endif
