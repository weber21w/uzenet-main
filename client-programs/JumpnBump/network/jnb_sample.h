#ifndef JNB_NET_SAMPLE_H
#define JNB_NET_SAMPLE_H
#include <stdint.h>
#if defined(__AVR__) && JNB_ASM_GAME && !defined(JNB_SAMPLE_REFERENCE)
typedef char JnbSampleButtons[(BTN_LEFT==64 && BTN_RIGHT==128 && BTN_UP==16 && BTN_B==1)?1:-1];
uint16_t JnbNetSample(uint8_t *pads,uint8_t *ages,uint8_t advance,uint8_t pad);
#define jnb_net_sample JnbNetSample
#else
static inline uint16_t jnb_net_sample(uint8_t *pads,uint8_t *ages,uint8_t advance,uint8_t pad){
 uint8_t compact=0;
 if(pad&BTN_LEFT)compact|=1;
 if(pad&BTN_RIGHT)compact|=2;
 if(pad&(BTN_UP|BTN_B))compact|=4;
 pads[0]=compact;
 uint16_t output=0;
 for(uint8_t i=0;i<4;i++){
  if(i && (advance&2u) && ages[i]<120)ages[i]++;
  uint8_t p=(i && ages[i]>=120)?0:pads[i];
  output|=(uint16_t)(p&7u)<<(i*4);
 }
 return output;
}
#endif
#endif
