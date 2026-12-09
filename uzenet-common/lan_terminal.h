#ifndef UZENET_LAN_TERMINAL_H
#define UZENET_LAN_TERMINAL_H
#include <stdint.h>
#include <string.h>
/* Browser input returns as literal AVR TX bytes; output uses echoed envelopes.
 * SLIP-like framing, CRC16, independent stop-and-wait sequence numbers. */
#define LT_DATA 32
#define LT_FRAME (LT_DATA+6)
#define LT_WIRE (2*LT_FRAME+2)
#define LT_PORT 8077
#define LT_SECONDS 600
#define LT_INPUT 'I'
#define LT_OUTPUT 'O'
#define LT_PEER 'P'
#define LT_APPROVE 'A'
#define LT_END 'X'
typedef struct {uint8_t data[LT_FRAME],used,escape,bad;} LtDecoder;
static inline uint16_t lt_crc(const uint8_t *p,unsigned n){
 uint16_t crc=0xffff;
 while(n--){crc^=(uint16_t)*p++<<8;for(uint8_t k=0;k<8;k++)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;}
 return crc;
}
/* A delimiter resynchronizes even after noise, truncation or overflow. */
static inline uint8_t lt_feed(LtDecoder *d,uint8_t b){
 if(b==0x7e){
  uint8_t n=d->used,ok=!d->bad&&!d->escape&&n>=6&&d->data[3]<=LT_DATA&&n==d->data[3]+6;
  if(ok)ok=lt_crc(d->data,n-2)==((uint16_t)d->data[n-2]|(uint16_t)d->data[n-1]<<8);
  d->used=d->escape=d->bad=0;return ok;
 }
 if(d->bad)return 0;
 if(b==0x7d){if(d->escape)d->bad=1;else d->escape=1;return 0;}
 if(d->escape){b^=0x20;d->escape=0;}
 if(d->used<LT_FRAME)d->data[d->used++]=b;else d->bad=1;
 return 0;
}
static inline uint8_t lt_encode(uint8_t *out,uint8_t type,uint16_t seq,const uint8_t *p,uint8_t n){
 if(n>LT_DATA)return 0;
 uint8_t raw[LT_FRAME],used=0;raw[0]=type;raw[1]=seq;raw[2]=seq>>8;raw[3]=n;
 if(n)memcpy(raw+4,p,n);
 uint16_t crc=lt_crc(raw,n+4);raw[n+4]=crc;raw[n+5]=crc>>8;out[used++]=0x7e;
 for(uint8_t i=0;i<n+6;i++){uint8_t b=raw[i];if(b==0x7e||b==0x7d){out[used++]=0x7d;b^=0x20;}out[used++]=b;}
 out[used++]=0x7e;return used;
}
#endif
