#ifndef UN_OOB_CLIENT_H
#define UN_OOB_CLIENT_H
#include "un_wire.h"
/* Optional UART helpers. Check CAPS bit 0x80. No static storage or message
 * buffer: stream up to 18 bytes/write and read up to 14 bytes at a time.
 * One outstanding command; retry immutable commands until a valid response.
 * Increment the upload ID (initial 1) only for a new message. Busy is normal
 * backpressure. Do not acknowledge reception until the whole message is used. */
static inline uint8_t UnOobWaiting(uint8_t flags){return (flags&UN_FRAME_OOB)!=0;}
static inline uint8_t UnOobWrite(uint16_t id,uint8_t destinations,uint8_t channel,
        uint8_t total,uint8_t offset,const uint8_t *data,uint8_t count){
    uint8_t p[24]={(uint8_t)id,(uint8_t)(id>>8),destinations,channel,total,offset};
    if(!count || count>18)return 0;
    for(uint8_t i=0;i<count;i++)p[6+i]=data[i];
    return un_send(UN_OOB_WRITE,p,6+count);
}
static inline uint8_t UnOobRead(uint8_t source,uint8_t offset,uint8_t max_bytes){
    uint8_t p[3]={source,offset,max_bytes};
    return source<=4 && max_bytes && max_bytes<=14 && un_send(UN_OOB_READ,p,3);
}
static inline uint8_t UnOobAck(uint8_t source,uint32_t id){
    uint8_t p[5]={source,(uint8_t)id,(uint8_t)(id>>8),(uint8_t)(id>>16),(uint8_t)(id>>24)};
    return source<4 && un_send(UN_OOB_ACK,p,5);
}
static inline uint8_t UnOobStatus(void){return un_send(UN_OOB_STATUS,0,0);}
#endif
