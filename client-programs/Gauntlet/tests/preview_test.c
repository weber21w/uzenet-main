#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
#include "../preview.h"
#define BTN_A 256
#define BTN_B 1
#define BTN_X 512
#define BTN_START 8
#define BTN_SELECT 4
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
volatile u8 player_attack,player_exit,player_teleport;
u8 player_upgrades,player_effects[4],link_state,monster_paused,player_transition,player_class,input_latched;
u16 player_health,local_input,preview_pad,preview_confirm,clock_now;
const u8 hero_speed[8] PROGMEM={1,2,2,3,2,3,3,4};
const u8 hero_diagonal[8] PROGMEM={1,1,1,2,1,2,2,3};
u16 GetVsyncCounter(void){return clock_now;}
u8 Facing(s8 x,s8 y){return x<0?(y<0?5:y>0?7:6):x>0?(y<0?3:y>0?1:2):y<0?4:0;}
static u8 terrain,trace[200];static u16 used;
u16 PreviewObstruction(s16 x,s16 y){
 trace[used++]=x;trace[used++]=x>>8;trace[used++]=y;trace[used++]=y>>8;
 if((u16)y>=465)return 1;
 x&=511;
 return terrain==1?1:terrain==2?(x>=104&&x<120):terrain==3?(y>=104&&y<120):terrain==4?((x+y)&3)==0:0;
}
#define PreviewLocal PreviewReference
#include "../preview.inc"
#undef PreviewLocal
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 rng=71;
static u16 random16(void){rng=rng*25173+13849;return rng;}
int main(void){
 for(u16 i=0;i<32768;++i){
  u16 r=random16();link_state=(i%11==0)?2:3;clock_now=random16();preview_confirm=clock_now-(i%12);
  monster_paused=i%37==0;player_transition=i%41==0;player_exit=i%43==0;player_teleport=i%47==0;player_attack=i%53==0?17:0;player_health=i%59==0?0:900;
  player_effects[0]=i%61==0?64:0;player_class=i&3;player_upgrades=i&4;input_latched=(i>>3)&1;
  preview_pad=(r&240)|((i%19==0)?256:(i%23==0)?1:(i%29==0)?512:(i%31==0)?8:0);local_input=(random16()&240)|((i%17==0)?4:0);
  terrain=i%5;HeroPreview actual={i%3?100:510,i%7?100:464,i%67==0?255:0},expected=actual;
  used=0;PreviewReference(&expected);u16 n=used;u8 saved[200];memcpy(saved,trace,n);
  used=0;PreviewLocal(&actual);
  CHECK(!memcmp(&actual,&expected,sizeof actual));CHECK(n==used);CHECK(!memcmp(saved,trace,n));++cases;
 }
 passed=1;test_done();for(;;);
}
