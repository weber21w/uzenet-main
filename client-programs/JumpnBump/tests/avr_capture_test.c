#include <stdint.h>
#include <string.h>
#include <avr/io.h>
/* Independent C player layout and the original capture semantics. */
typedef struct {
 int16_t x,y,x_add,y_add;
 uint8_t pad;
#if !JNB_AUDIO
 uint8_t last_pad;
#endif
 uint8_t state,respawn_timer,bumps;
#if !JNB_AUDIO
 uint8_t bumped[4];
#endif
 uint8_t anim,anim_tick;
} Player;
typedef char PlayerSize[sizeof(Player)==(JNB_AUDIO?14:19)?1:-1];
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern void JnbCaptureWorld(uint8_t *,const void *,uint16_t,uint8_t,uint8_t);
extern uint8_t JnbCheckCoreAbi5(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
extern uint16_t JnbMeasureCoreCall5(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
static uint8_t source[sizeof(Player)*4+260] __attribute__((aligned(256)));
static uint8_t actual[298] __attribute__((aligned(256))),expected[298],saved[sizeof(source)];
static uint8_t *players,*world;
static uint16_t epoch;
static uint8_t frame,spring,offset;
static uint32_t rng=0x47ac731d;
static uint8_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static __attribute__((noinline)) void ReferenceCapture(uint8_t *dst,const Player *p,uint16_t e,uint8_t f,uint8_t s){
 dst[0]=e;dst[1]=e>>8;dst[2]=f;dst[3]=s;
 for(uint8_t i=0;i<4;i++){
  uint8_t *v=dst+4+8*i;
  memcpy(v,&p[i].x,4);v[4]=p[i].bumps;v[5]=p[i].state;v[6]=p[i].anim;v[7]=p[i].anim_tick;
 }
}
static void randomize(void){
 uint8_t salt=next();
 for(uint16_t i=0;i<sizeof(source);i++)source[i]=(i*33u+salt)^(i>>2);
 salt=next();
 for(uint16_t i=0;i<sizeof(actual);i++)actual[i]=expected[i]=(i*13u+salt)^(i>>3);
 offset=next();players=source+2+next();world=actual+2+offset;
 epoch=(uint16_t)next()|((uint16_t)next()<<8);frame=next();spring=next();
}
static void check(void){
 memcpy(saved,source,sizeof(source));
 ReferenceCapture(expected+2+offset,(const Player *)players,epoch,frame,spring);
 uint8_t abi=JnbCheckCoreAbi5((void (*)(void))JnbCaptureWorld,(uint16_t)world,(uint16_t)players,epoch,frame,spring);
 if(!abi || memcmp(actual,expected,sizeof(actual)) || memcmp(source,saved,sizeof(source))){core_result=1;for(;;);}
 core_cases++;
}
int main(void){
 TCCR1B=_BV(CS10);
 uint16_t value=0;
 do{randomize();epoch=value;check();}while(++value);
 /* Every byte of every field, including non-wire fields, with randomized
  * surrounding players and all 256 pointer alignments/page carries. */
 for(uint8_t field=0;field<sizeof(Player)*4;field++)for(uint16_t v=0;v<256;v++){
  randomize();players[field]=v;offset=v;world=actual+2+offset;check();
 }
 for(uint32_t n=0;n<10000UL;n++){randomize();frame=n;spring=n>>8;check();}
 for(uint16_t n=0;n<4096;n++){
  randomize();
  core_clocks[0]+=JnbMeasureCoreCall5((void (*)(void))JnbCaptureWorld,(uint16_t)world,(uint16_t)players,epoch,frame,spring);
  core_clocks[1]+=JnbMeasureCoreCall5((void (*)(void))ReferenceCapture,(uint16_t)(expected+2+offset),(uint16_t)players,epoch,frame,spring);
  if(memcmp(actual,expected,sizeof(actual))){core_result=2;for(;;);}
  core_cases++;
 }
 core_result=165;for(;;);
}
