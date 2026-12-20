#ifndef RTS_WIRE_H
#define RTS_WIRE_H
#include <stdint.h>
#include "roster.h"
#include "buildings.h"
#include <string.h>
enum {R_PROFILE=5,R_WIDTH=128,R_HEIGHT=128,R_UNITS=16,R_BUILDINGS=14,R_STATE_SIZE=176,R_MAP_SIZE=70,R_FRAME_MAX=176};
enum {R_HELLO=1,R_WELCOME,R_MAP,R_STATE,R_ORDER,R_POLL,R_RESYNC,R_BYE,R_ERROR,R_VIEW};
enum {R_MOVE=1,R_CHOP,R_BUILD,R_ATTACK,R_STOP,R_REMATCH,R_FILL,R_TRAIN,R_FARM,R_BARRACKS,R_RANGE,R_STABLE,R_WORKSHOP,R_CANCEL,R_DOCK};
/* Type bit 3 occupies metadata bit 7; team and order retain their positions. */
static uint8_t rUnitType(uint8_t meta){return (meta&7)|((meta>>4)&8);}
static uint8_t rUnitMeta(uint8_t type,uint8_t team,uint8_t order){return (type&7)|((type&8)<<4)|(team<<3)|(order<<4);}
static uint16_t rWord(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t rQOffset(uint8_t team,uint8_t lane){return (lane?164:100)+team*4;}
static const uint8_t *rBRecord(const uint8_t *s,uint8_t i){return s+108+i*4;}
static uint8_t rStateValid(const uint8_t *s){
    uint8_t i;const uint8_t *p;
    if(s[0]!=R_PROFILE || s[1]>3 || s[2]>1 || (s[3]!=255 && s[3]>1) || s[9]>1 || s[10]>3 || s[11]>3 || (s[10]&s[11]))return 0;
    for(i=0;i<R_UNITS;i++){p=s+20+i*5;if(p[0]>=128 || p[1]>=128 || rUnitType(p[2])>=R_TYPES || ((p[2]>>4)&7)>5 || p[3]>rHp(rUnitType(p[2])) || (p[4]!=255 && p[4]>=16 && (p[4]<128 || p[4]>=142)))return 0;}
    for(i=0;i<R_BUILDINGS;i++){p=rBRecord(s,i);if(p[3] && ((((p[2]>>3)&1)!=(i==2 || i==3 || i>=9)) || ((i==0 || i==3)!=((p[2]&7)==B_HALL)) || ((i==1 || i==2) && (p[2]&7)!=B_HOUSE)))return 0;if(p[0]>=128 || p[1]>=128 || (p[2]&240) || (p[2]&7)>=B_TYPES || p[3]>rBHp(p[2]&7) || (p[3] && (p[0]+rBWidth(p[2]&7)>128 || p[1]+2>128)))return 0;}
    for(i=0;i<4;i++){
        uint8_t j;const uint8_t *b,*q;p=s+rQOffset(i&1,i>>1);
        if(p[0]==255){if(p[1] || p[2] || p[3]!=255)return 0;continue;}
        if(p[0]>=R_TYPES || !p[1] || p[1]>p[2] || p[2]!=rTrainTime(p[0]) || (p[3]&15)<(i&1)*8 || (p[3]&15)>=(i&1)*8+8 || (p[3]>>4)>=R_BUILDINGS)return 0;
        b=rBRecord(s,p[3]>>4);if(!b[3] || ((b[2]>>3)&1)!=(i&1) || (b[2]&7)!=rTrainSite(p[0]))return 0;
        for(j=0;j<i;j++){q=s+rQOffset(j&1,j>>1);if(q[0]!=255 && ((q[3]&15)==(p[3]&15) || (q[3]>>4)==(p[3]>>4)))return 0;}
    }
    if((s[172]&204) || s[173]>=128 || s[174]>=128 || s[175]>2)return 0;
    return 1;
}
/* One cache holds a 32x32 window; origin is aligned to eight world cells. */
static uint8_t rViewValid(uint8_t x,uint8_t y){return x<=96 && y<=96 && !(x&7) && !(y&7);}
static uint8_t rMapValid(const uint8_t *p){uint8_t i;if(p[0]>=16 || !rViewValid(p[3],p[4]))return 0;for(i=6;i<R_MAP_SIZE;i++)if(p[i]>17)return 0;return 1;}
/* Byte-stream framing used unchanged by Atari and the bridge: lenLE,type,seq,payload. */
typedef struct {uint8_t data[R_FRAME_MAX],type,seq,stage,low;uint16_t length,count;} RDecoder;
static void rDecoderInit(RDecoder *d){memset(d,0,sizeof(*d));}
/* 1 complete, 0 incomplete, -1 invalid length; caller closes on -1. */
static int8_t rFeed(RDecoder *d,uint8_t byte){
    if(!d->stage){d->low=byte;d->stage=1;return 0;}
    if(d->stage==1){d->length=d->low|((uint16_t)byte<<8);if(d->length>R_FRAME_MAX){d->stage=0;return -1;}d->count=0;d->stage=2;return 0;}
    if(d->stage==2){d->type=byte;d->stage=3;return 0;}
    if(d->stage==3){d->seq=byte;if(!d->length){d->stage=0;return 1;}d->stage=4;return 0;}
    d->data[d->count++]=byte;if(d->count==d->length){d->stage=0;return 1;}return 0;
}
/* Consume a bounded read block, stopping at one complete frame. The caller
 * handles that frame, then resumes with the unconsumed suffix. */
static int8_t rFeedBlock(RDecoder *d,const uint8_t *src,uint16_t n,uint16_t *used){
    int8_t result;uint16_t amount;*used=0;
    while(*used<n){
        if(d->stage!=4){result=rFeed(d,src[(*used)++]);if(result)return result;}
        else{amount=d->length-d->count;if(amount>n-*used)amount=n-*used;memcpy(d->data+d->count,src+*used,amount);d->count+=amount;*used+=amount;if(d->count==d->length){d->stage=0;return 1;}}
    }return 0;
}
#endif
