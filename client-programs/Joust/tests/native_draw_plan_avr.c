#include <stdint.h>
#include <avr/io.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
struct Sprite {u8 type,obj,id,tile,x,y,w,h,flags;};
u8 joust_native_object_plan[8];
volatile u8 gate_result,gate_error;
volatile uint32_t gate_case,gate_cycles;
volatile uint16_t gate_max;
static struct Sprite sprite;
static u8 calls;
extern u8 JoustObjectKey(const struct Sprite *);
extern void JoustDrawPlannedSprite(void *,const struct Sprite *);
void JoustPutSprite(void *context,const struct Sprite *s){
 if(context!=(void *)0xbeef || s!=&sprite)gate_error=3;
 calls++;
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static u8 key(u8 type,u8 obj){
 switch(type){case 0:case 2:case 3:return obj;case 1:return obj<10?255:obj+12;
 case 4:return 45;case 5:return obj+37;case 6:return obj+39;case 7:return obj+46;
 case 8:return obj+61;case 10:return obj+58;default:return 255;}
}
int main(void){
 TCCR1B=1;
 for(u16 type=0;type<256;type++)for(u16 obj=0;obj<256;obj++){
  sprite.type=type;sprite.obj=obj;u8 want=key(type,obj);
  if(JoustObjectKey(&sprite)!=want){gate_error=1;goto fail;}
  for(u8 invert=0;invert<2;invert++){
   memset(joust_native_object_plan,invert?255:0,8);
   if(want<63)joust_native_object_plan[want>>3]^=1u<<(want&7);
   calls=0;
   u16 start=TCNT1;
   JoustDrawPlannedSprite((void *)0xbeef,&sprite);
   u16 elapsed=(u16)(TCNT1-start);
   gate_cycles+=elapsed;
   if(elapsed>gate_max)gate_max=elapsed;
   u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
   if(calls!=(u8)(want<63 && !invert) || zero){gate_error=2;goto fail;}
   if(gate_error)goto fail;gate_case++;
  }
 }
 gate_result=0xa5;for(;;){}
fail:gate_result=0x5a;for(;;){}
}
