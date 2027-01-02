#pragma once
#include <stdint.h>
extern volatile uint16_t nhl_fields,nhl_logic_ticks,nhl_vm_steps,nhl_poll_busy;
extern volatile uint8_t nhl_error,nhl_ready,nhl_running,nhl_online,nhl_latest;
extern uint8_t nhl_snapshot[2][280];
extern volatile uint8_t nhl_uart_faults;
int16_t NhlReceiveByte(void);
void NhlSendByte(uint8_t b);
uint8_t NhlTrySendByte(uint8_t b);
uint8_t NhlStorage(void);
uint8_t NhlReadData(uint32_t offset,void *p,uint16_t n);
typedef struct{
    uint8_t home,away,perlen,pen,line,goalie,icon_pass,shootout;
} NhlMatchConfig;
uint8_t NhlCoprocBoot(uint8_t online,uint8_t humans,uint32_t seed,const NhlMatchConfig *cfg);
void NhlField(void);
void NhlWaitFields(uint8_t n);
void NhlLobby(uint8_t mask,uint8_t ready);

extern volatile uint8_t nhl_stats_page;
extern volatile uint32_t nhl_model_fault;

typedef struct __attribute__((packed)){uint32_t offset;uint8_t x,y,width,height;} NhlPoseCrop;
uint8_t NhlPoseBegin(uint16_t frame,NhlPoseCrop *crop);
uint8_t NhlPoseRows(const NhlPoseCrop *crop,uint8_t row,uint8_t count,uint8_t *out);
void NhlPoseEnd(void);
