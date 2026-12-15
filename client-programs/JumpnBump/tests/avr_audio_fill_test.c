/* Actual AVR audio orchestrator: original production instructions versus the
 * maintained assembly. SPI callbacks model memory, not real bus timing. */
#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
volatile uint16_t timer_high;
ISR(TIMER1_OVF_vect){timer_high++;}
volatile uint8_t jnb_audio_loaded,jnb_audio_write,jnb_music_available;
volatile uint8_t effect_request,song_request,service_busy;
volatile uint8_t jnb_audio_ring[256];
const uint32_t jnb_clip_offsets[8] PROGMEM={0xfffd,0x17fff,0xfffff0,0x70000,0x1ffff,0x80000,0xfff0,0x1000000};
const uint32_t jnb_clip_bytes[8] PROGMEM={1,63,64,65,257,511,3,65537};
typedef struct {uint32_t cursor,end;uint8_t id;} Stream;
typedef struct {Stream music,sfx;uint8_t write,song;} AudioState;
typedef char StateSize[sizeof(AudioState)==20?1:-1];
static AudioState stored,expected_state;
static struct {uint8_t before[4];AudioState s;uint8_t after[4];} workspace;
static uint8_t expected_ring[256],expected_work[28],expected_flags[4];
static uint32_t trace,expected_trace,seq;
static uint16_t calls;
extern void JnbAudioFillBorrow(void *),ReferenceAudioFillBorrow(void *);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
static void fail(uint8_t n){core_result=n;for(;;);}
static void note(uint8_t op,uint8_t bank,uint16_t a,uint16_t n){
 /* A three-byte looping music clip can require over 100 refill blocks. */
 if(++calls>2048)fail(8);
 trace=(trace*33)^op;trace=(trace*33)^bank;trace=(trace*33)^a;trace=(trace*33)^n;
}
static uint8_t sample(uint32_t a){return (uint8_t)(a*13+(a>>8)*7+(a>>16)*3);}
void SpiRamReadInto(uint8_t bank,uint16_t a,void *dst,uint16_t n){
 note(1,bank,a,n);
 if(bank==0 && a==0xd100){if(n!=20)fail(9);memcpy(dst,&stored,20);}
 else {uint8_t *p=dst;uint32_t at=((uint32_t)bank<<16)|a;while(n--)*p++=sample(at++);}
}
void SpiRamWriteFrom(uint8_t bank,uint16_t a,void *src,uint16_t n){
 note(2,bank,a,n);if(bank || a!=0xd100 || n!=20)fail(10);memcpy(&stored,src,20);
}
void SpiRamSeqReadStart(uint8_t bank,uint16_t a){note(3,bank,a,0);seq=((uint32_t)bank<<16)|a;}
void SpiRamSeqReadEnd(void){note(4,0,0,0);}
void JnbMixSfxSamples(volatile uint8_t *p,uint8_t n){
 note(5,0,p-jnb_audio_ring,n);
 while(n--){int16_t v=(int16_t)*p+((int16_t)sample(seq++)-128)*3/4;if(v<0)v=0;if(v>255)v=255;*p++=v;}
}
static void setup(uint16_t n){
 static const uint32_t remain[]={0,1,2,3,63,64,65,255,256,65535,65536,0x1000000UL,0xfffffff0UL};
 memset(&workspace,0xa7,sizeof workspace);
 for(uint16_t i=0;i<256;i++)jnb_audio_ring[i]=(uint8_t)(i*19+n);
 stored.music.cursor=n&32?0xffffff80UL:0xfff0UL;
 stored.music.end=stored.music.cursor+remain[(n>>4)%13];stored.music.id=5+n%3;
 stored.sfx.cursor=n&64?0x100fff0UL:0x17ff8UL;
 stored.sfx.end=stored.sfx.cursor+remain[(n>>7)%13];stored.sfx.id=n%5;
 stored.write=n;stored.song=n%3;
 jnb_audio_loaded=n%53!=0;service_busy=n%59==0;
 jnb_music_available=(n>>8)&1;
 jnb_audio_write=n%61==0?(uint8_t)(n+7):stored.write;
 GPIOR0=(uint8_t)(n+(n>>1)+1);
 effect_request=n%7<5?n%5:255;song_request=n%11<3?n%3:255;
 trace=0x811c9dc5UL;calls=0;seq=0;
}
static uint32_t ticks(void){uint8_t s=SREG;cli();uint16_t hi=timer_high,lo=TCNT1;if(TIFR1&_BV(TOV1)){hi++;lo=TCNT1;}SREG=s;return ((uint32_t)hi<<16)|lo;}
static void invoke(void (*fn)(void *),uint8_t side){
 uint32_t t=ticks();
 if(!JnbCheckCoreAbi((void (*)(void))fn,(uint16_t)&workspace.s,0))fail(1);
 core_clocks[side]+=ticks()-t;
 if(!(SREG&_BV(SREG_I)))fail(2);
}
int main(void){
 TCCR1B=_BV(CS10);TIMSK1=_BV(TOIE1);sei();
 for(uint16_t n=0;n<4096;n++){
  setup(n);invoke(ReferenceAudioFillBorrow,1);
  expected_state=stored;memcpy(expected_ring,(const void *)jnb_audio_ring,256);
  memcpy(expected_work,&workspace,28);expected_trace=trace;
  expected_flags[0]=effect_request;expected_flags[1]=song_request;expected_flags[2]=service_busy;expected_flags[3]=jnb_audio_write;
  setup(n);invoke(JnbAudioFillBorrow,0);
  if(memcmp(&stored,&expected_state,20) || memcmp((const void *)jnb_audio_ring,expected_ring,256) || memcmp(&workspace,expected_work,28))fail(3);
  if(trace!=expected_trace || effect_request!=expected_flags[0] || song_request!=expected_flags[1] || service_busy!=expected_flags[2] || jnb_audio_write!=expected_flags[3])fail(4);
  core_cases++;
 }
 core_clocks[2]=timer_high;core_result=165;for(;;);
}
