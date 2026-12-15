/* Lossless Jump'n Bump state in the existing eleven-byte snapshot envelope.
 * Whole-pixel X/Y occupy its bounded 10-bit coordinates; fractional position,
 * spring phase, animation, state, score and host tick occupy its opaque bytes.
 * The JB/1 match option selects host authority plus separate input slots. */
#ifndef JNB_STREAM_H
#define JNB_STREAM_H
#include <stdint.h>
#include <string.h>
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_STREAM_REFERENCE)
uint8_t JnbApplyWorld(void *players,const uint8_t *world,uint16_t epoch,uint8_t mask);
void JnbCaptureWorld(uint8_t *world,const void *players,uint16_t epoch,uint8_t frame,uint8_t spring);
void JnbStreamPack(uint8_t *v,uint8_t car,const uint8_t *state,uint8_t spring,uint8_t frame);
#define jnb_stream_pack JnbStreamPack
#else
static inline void jnb_stream_pack(uint8_t *v,uint8_t car,const uint8_t *state,uint8_t spring,uint8_t frame){
    uint16_t x;int16_t y;memcpy(&x,state,2);memcpy(&y,state+2,2);
    uint16_t py=(y>>6)+512u;
    v[0]=car;v[1]=x>>6;v[2]=(x>>14)|((py&63u)<<2);v[3]=py>>6;
    v[4]=(x&63u)|((y&3u)<<6);v[5]=((y&63u)>>2)|(spring<<4);
    v[6]=state[6];v[7]=state[5];v[8]=state[4];v[9]=state[7];v[10]=frame;
}
#endif
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_STREAM_REFERENCE)
uint8_t JnbStreamUnpack(uint8_t *state,const uint8_t *v);
#define jnb_stream_unpack JnbStreamUnpack
#else
static inline uint8_t jnb_stream_unpack(uint8_t *state,const uint8_t *v){
    if(v[0]>3 || v[3]>15 || (v[5]>>4)>=6 || (v[6]&7u)>6 || (v[6]>>4)>3)return 0;
    uint16_t x=((uint16_t)v[1]|((uint16_t)(v[2]&3u)<<8))*64u+(v[4]&63u);
    int32_t y=((int32_t)((v[2]>>2)|((uint16_t)v[3]<<6))-512)*64+(v[4]>>6)+((v[5]&15u)<<2);
    if(x>21567u || y>17408 || y< -32768)return 0;
    int16_t py=y;memcpy(state,&x,2);memcpy(state+2,&py,2);
    state[4]=v[8];state[5]=v[7];state[6]=v[6];state[7]=v[9];return 1;
}
#endif
#endif
