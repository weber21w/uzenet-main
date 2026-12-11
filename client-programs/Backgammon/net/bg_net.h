#ifndef BG_NET_H
#define BG_NET_H
#include <stdint.h>
#define BG_NET_VERSION 9
#define BG_NET_STATE_BYTES 71
enum { NET_STATE=1,NET_ROLL,NET_TURN,NET_DOUBLE,NET_LEAVE,NET_ACCEPT,NET_DROP,NET_REMATCH };
typedef struct {
    uint8_t enabled,joined,seat,table,busy,queued,error,ready,lastCommand,queuedCommand,replyCommand;
    uint16_t revision;
    uint8_t data[BG_NET_STATE_BYTES];
} BGNetwork;
extern BGNetwork bgNet;
uint8_t BGNet_Connect(void);
uint8_t BGNet_Request(uint8_t command,uint8_t count,const uint8_t *moves);
void BGNet_Tick(void);
#endif
