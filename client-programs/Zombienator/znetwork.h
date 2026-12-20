#ifndef ZNETWORK_H
#define ZNETWORK_H
#include <stdint.h>
enum {ZN_OFF,ZN_ENTRY,ZN_START,ZN_BARRIER,ZN_PLAY,ZN_REPLAY,ZN_FAILED};
typedef struct {
    uint32_t frame,rx_frame;
    uint16_t sent,received;
    uint8_t phase,error,seat,op;
    uint32_t sending;
    uint16_t last_step,last_send,last_rx,retry_at,epoch;
    uint8_t players,inflight,reply,active,host,writing;

} ZNetwork;
extern ZNetwork znet;
extern volatile uint8_t znet_window;
void ZNetworkGame(void);
void ZNetworkBegin(void);
void ZNetworkClose(void);
void ZNetworkStepDone(void);

void ZAuthorityPickupSpawn(uint8_t index);

void ZAuthorityRoster(uint8_t active,uint8_t host,uint16_t epoch);

#endif
