#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "rcproam_spivram_mode.h"
#include "frame_lists.h"
volatile uint8_t core_result,frame_return;
volatile uint32_t core_cases,core_clocks[54];
static volatile uint16_t timer_high;
ISR(TIMER1_OVF_vect){timer_high++;}
volatile uint8_t jnb_audio_write;
extern uint8_t FrameReference(const M18Sprite *,uint8_t);
extern uint8_t CheckFrameAbi(const M18Sprite *,uint8_t);
static uint32_t trace;
static uint16_t calls;
static uint8_t call_bytes[512],expected_bytes[512];
static uint16_t call_bytes_n,expected_bytes_n;
static uint32_t rng=0x53a8813d;
static uint16_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void b(uint8_t v){if(call_bytes_n<512)call_bytes[call_bytes_n]=v;call_bytes_n++;trace=(trace*33u)^v;}
static void w(uint16_t v){b(v);b(v>>8);}
void FrameAudioMock(void *p){
 b(1);calls++;memset(p,0x6d,31);jnb_audio_write+=17;
}
void FrameRestoreMock(uint16_t y,uint16_t x,const uint8_t *c,uint8_t n,const uint8_t *m,uint8_t py,uint8_t rows){
 b(2);calls++;w(y);w(x);b(n);b(py);b(rows);
 for(uint8_t k=0;k<n;k++){b(c[k]);b(m[c[k]]);}
}
void FrameCompositeMock(const M18Sprite *s,uint8_t line,uint8_t n,uint8_t py,uint8_t fine,const uint8_t *map){
 (void)map;b(3);calls++;w((uint16_t)s);b(line);b(n);b(py);b(fine);
}
void FrameHotMock(uint8_t run,uint8_t stream,uint16_t y,uint16_t x,uint8_t fine,uint8_t py,uint8_t line,uint8_t rows){
 b(4);calls++;b(run);b(stream);w(y);w(x);b(fine);b(py);b(line);b(rows);
 uint8_t *p=rcproam_vm_hot_rows+run*11;
 p[0]=stream;p[1]=y;p[2]=y>>8;p[3]=x;p[4]=x>>8;
 p[5]=fine;p[6]=py;p[7]=line;p[8]=rows;p[9]=run;p[10]=0x5a;
}
void FrameFinalizeMock(void){b(5);b(m18_raster_run_count);b(m18_raster_run_index);calls++;}
void FramePublishMock(void){b(6);calls++;}
static M18Sprite sprites[4],saved_sprites[4];
static uint8_t expected[440],saved_audio,audio_initial,reader_initial,count,use_null,expected_return;
static uint32_t expected_trace;
static uint16_t expected_calls;
static void fail(uint8_t status){core_result=status;for(;;);}
static void reset(void){
 memset((void *)rcproam_vm_row_start,0xa5,RCPROAM_VM_ROW_START_STORAGE);
 memset(rcproam_vm_row_stream,0xb6,RCPROAM_VM_STREAM_STORAGE);
 memset(rcproam_vm_hot_rows,0xc7,RCPROAM_VM_HOT_ROWS_STORAGE);
 rcproam_vm_ram_tile_used=219;m18_sprite_overflow=177;
 m18_raster_run_count=33;m18_raster_run_index=99;
 jnb_audio_write=audio_initial;GPIOR0=reader_initial;trace=2166136261u;calls=0;call_bytes_n=0;
}
static uint16_t state(uint8_t *p,uint8_t save){
 uint16_t at=0;
#define STATE(ptr,n) do{if(save)memcpy(p+at,(const void *)(ptr),n);else if(memcmp(p+at,(const void *)(ptr),n))fail(3);at+=n;}while(0)
 STATE(rcproam_vm_row_start,RCPROAM_VM_ROW_START_STORAGE);
 STATE(rcproam_vm_row_stream,RCPROAM_VM_STREAM_STORAGE);
 STATE(rcproam_vm_hot_rows,RCPROAM_VM_HOT_ROWS_STORAGE);
 STATE(&rcproam_vm_ram_tile_used,1);STATE(&m18_sprite_overflow,1);
 STATE(&m18_raster_run_count,1);STATE(&m18_raster_run_index,1);
 return at;
}
static void one(void){
 RcProAmVmState saved_vm=rcproam_vm;memcpy(saved_sprites,sprites,sizeof sprites);
 reset();expected_return=FrameReference(use_null?0:sprites,count);
 state(expected,1);expected_trace=trace;expected_calls=calls;saved_audio=jnb_audio_write;
 memcpy(expected_bytes,call_bytes,512);expected_bytes_n=call_bytes_n;
 reset();if(!CheckFrameAbi(use_null?0:sprites,count))fail(1);
 if(frame_return!=expected_return || trace!=expected_trace || calls!=expected_calls || jnb_audio_write!=saved_audio || call_bytes_n!=expected_bytes_n || memcmp(call_bytes,expected_bytes,call_bytes_n<512?call_bytes_n:512)){
  core_clocks[10]=trace;core_clocks[11]=expected_trace;core_clocks[12]=calls;core_clocks[13]=expected_calls;
  core_clocks[14]=jnb_audio_write;core_clocks[15]=saved_audio;core_clocks[16]=((uint16_t)frame_return<<8)|expected_return;
  for(uint16_t k=0;k<512 && k<call_bytes_n;k++)if(call_bytes[k]!=expected_bytes[k]){core_clocks[17]=((uint32_t)k<<16)|((uint16_t)expected_bytes[k]<<8)|call_bytes[k];break;}
  core_clocks[18]=((uint32_t)call_bytes_n<<16)|expected_bytes_n;fail(2);
 }
 state(expected,0);
 if(memcmp(sprites,saved_sprites,sizeof sprites) || memcmp(&rcproam_vm,&saved_vm,sizeof saved_vm))fail(4);
 core_cases++;
}
static void setup(uint32_t n){
 static const uint16_t edges[]={0,1,20,21,30,31,32,33,44,255,256,8191,8192,8193,65535};
 rcproam_vm.width=n<16384?44:edges[(n>>1)%15];
 rcproam_vm.height=n<16384?33:edges[(n>>5)%15];
 rcproam_vm.camera_x_px=n<16384?n%113:next();rcproam_vm.camera_y_px=n<16384?(n/113)%97:next();
 rcproam_vm.fine_x=next();rcproam_vm.fine_y=next();rcproam_vm.spi_base=((uint32_t)next()<<16)|next();
 audio_initial=next();reader_initial=next();count=n%8==0?next():4;use_null=(n%37)==0;
 for(uint8_t k=0;k<4;k++){
  M18Sprite *s=sprites+k;memset(s,0,sizeof *s);
  s->x=n<16384?((n*7+k*53)%256)-8:(int16_t)next();
  s->y=n<16384?((n*11+k*29)%180)-10:(int16_t)next();
  s->width=n%17==0?next():16;s->height=n%19==0?next():16;
  s->pixels=n%31==0?0:(const uint8_t *)0x1234;s->mask=(const uint8_t *)0x2345;
  s->palette=(const uint8_t *)0x3456;s->flags=next();s->view_mask=next();
 }
 M18SetDisplayList(n%513==512?0:frame_lists[n%512]);
}
static uint32_t ticks(void){
 uint8_t saved=SREG;cli();uint16_t hi=timer_high,lo=TCNT1;
 if(TIFR1&_BV(TOV1)){hi++;lo=TCNT1;}
 SREG=saved;return ((uint32_t)hi<<16)|lo;
}
static uint32_t timed(uint8_t (*fn)(const M18Sprite *,uint8_t)){
 uint32_t start=ticks();fn(use_null?0:sprites,count);return ticks()-start;
}
int main(void){
 TCCR1B=_BV(CS10);TIMSK1=_BV(TOIE1);sei();
 for(uint32_t n=0;n<32768;n++){setup(n);one();}
 for(uint16_t n=0;n<256;n++){
  setup(n);reset();core_clocks[0]+=timed(M18ProcessSprites);
  reset();core_clocks[1]+=timed(FrameReference);
  core_cases++;
 }
 core_result=165;for(;;);
}
