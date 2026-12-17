#pragma once
#include <stdint.h>
#include "../party_state.h"
/* Saved TLS passthrough at 9600 baud; no AT commands or provisioning. */
enum { OREGON_NET_OFF, OREGON_NET_PROBE, OREGON_NET_IDENTIFY,
       OREGON_NET_SERVICE, OREGON_NET_CONNECTED };
enum { OREGON_NET_PHRASES=4 };
typedef struct {
    uint16_t peer;
    char name[10];
    uint8_t status, phrase, received, changed;
} OregonOnlineView;
extern volatile OregonOnlineView oregon_online;
void OregonOnlineInit(uint8_t enabled);
void OregonOnlineTick(const OregonPartyState *party);
void OregonOnlineEnable(uint8_t enabled);
uint8_t OregonOnlineSay(uint8_t phrase);
/* Platform hooks are bounded and never wait for a byte or frame. */
int16_t OregonOnlineRead(void);
uint8_t OregonOnlineWrite(uint8_t byte);
void OregonOnlinePort(uint8_t enabled);
uint8_t OregonOnlineFault(void);
/* Protocol-2 exchange mailbox. Foreground consumes complete immutable views. */
typedef struct __attribute__((packed)) {
    uint32_t id;uint16_t peer;uint8_t decision,flags;
    uint8_t give;uint16_t give_count;uint8_t take;uint16_t take_count;
} OregonExchangeReply;
extern volatile OregonExchangeReply oregon_exchange_reply;
extern volatile uint8_t oregon_exchange_ready;
uint8_t OregonOnlineExchangeSend(uint8_t op,const uint8_t *body,uint8_t length);
uint8_t OregonOnlineExchangeReceive(OregonExchangeReply *out);
