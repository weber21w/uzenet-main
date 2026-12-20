/* SPI RAM stand-in for the actual AVR client in local TLS integration tests. */
#include <stdint.h>
#include <string.h>
#include "rcp_online.h"
static uint8_t frames[2][256][4],side;
void RcpOnlineTestSide(uint8_t value){ side=value; }
unsigned RcpOnlineTestSize(void){ return sizeof(RcpOnline); }
void RcpOnlineStore(uint8_t i,const uint8_t frame[4]){ memcpy(frames[side][i],frame,4); }
void RcpOnlineLoad(uint8_t i,uint8_t frame[4]){ memcpy(frame,frames[side][i],4); }
