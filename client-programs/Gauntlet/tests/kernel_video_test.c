#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
extern u8 fadeStep,fadeSpeed,currFadeFrame,fadeDir,fadeActive;
extern const u8 fader[] PROGMEM;
extern void FadeIn(u8,u8),FadeOut(u8,u8),ProcessFading(void),WaitVsync(int);
volatile u8 sync_flags,cleared,again;
/* Synthetic fields for a bounded wait test. Preserve the real helper's
 * registers; no timer/raster is running in this AVR instruction simulator. */
void __attribute__((naked)) ClearVsyncFlag(void){asm volatile(
 "lds r18,sync_flags\nandi r18,254\nsts sync_flags,r18\n"
 "lds r18,cleared\ninc r18\nsts cleared,r18\n"
 "lds r18,again\ntst r18\nbreq 1f\n"
 "lds r18,sync_flags\nori r18,1\nsts sync_flags,r18\n1: ret\n");}
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
 for(u16 speed=0;speed<256;++speed)for(u8 out=0;out<2;++out){
  fadeStep=5;fadeDir=2;fadeActive=0;currFadeFrame=17;fadeSpeed=19;DDRC=90;
  if(out)FadeOut(speed,0);else FadeIn(speed,0);
  if(!speed){CHECK(DDRC==(out?0:255));CHECK(fadeStep==5&&fadeDir==2&&fadeActive==0&&currFadeFrame==17&&fadeSpeed==19);}
  else{CHECK(DDRC==90);CHECK(fadeStep==(out?12:1)&&fadeDir==(out?255:1)&&fadeActive==1&&currFadeFrame==0&&fadeSpeed==speed);}
  ++cases;
 }
 for(u16 speed=0;speed<256;++speed)for(u8 out=0;out<2;++out)for(u8 step=1;step<=12;++step)for(u8 f=0;f<3;++f)for(u8 active=0;active<2;++active){
  u8 frame=f==2?255:f,dir=out?255:1,expected_step=step,expected_frame=frame,expected_active=active,dac=90;
  if(active){if(!frame){expected_frame=speed;dac=pgm_read_byte(fader+step-1);expected_step+=dir;if(!expected_step||expected_step==13)expected_active=0;}else --expected_frame;}
  fadeStep=step;fadeDir=dir;fadeActive=active;currFadeFrame=frame;fadeSpeed=speed;DDRC=90;
  ProcessFading();CHECK(DDRC==dac&&fadeStep==expected_step&&currFadeFrame==expected_frame&&fadeActive==expected_active&&fadeSpeed==speed&&fadeDir==dir);
  ++cases;
 }
 for(int count=-2;count<=5;++count){sync_flags=129;again=count>1;cleared=0;WaitVsync(count);CHECK(cleared==(count>0?count:0));CHECK(sync_flags&128);++cases;}
 passed=1;test_done();for(;;);
}
