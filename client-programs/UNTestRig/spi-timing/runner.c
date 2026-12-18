#include "probe.h"
#include "probes.h"
#include <avr/io.h>
#include <string.h>
volatile ProbeResult probe_result;
uint8_t sample_data[2305];
static uint32_t random_state=0x91e10da5;
uint8_t probe_spacing;
static uint32_t rnd(void){random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state;}
void settle(void){asm volatile(".rept 32\n nop\n .endr":::"memory");}
void clear_flags(void){volatile uint8_t s=SPSR,b=SPDR;(void)s;(void)b;}
void spi_setup(void){
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 PORTB|=_BV(PB4)|_BV(PB6);DDRB=(DDRB|_BV(PB4)|_BV(PB5)|_BV(PB7))&~_BV(PB6);
 SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);clear_flags();settle();
}
uint16_t ref_byte(uint8_t b){
 SPDR=b;settle();uint16_t n=65535;
 while(!(SPSR&_BV(SPIF))&&--n){}
 uint8_t status=SPSR,value=SPDR;
 if(!n)probe_result.timeouts++;
 if((status&_BV(WCOL))||!(SPCR&_BV(MSTR)))probe_result.reference_faults++;
 return ((uint16_t)status<<8)|value;
}
static void select_ram(void){PORTA&=~_BV(PA4);settle();}
static void release_ram(void){settle();PORTA|=_BV(PA4);settle();}
static void address(uint8_t command,uint32_t at){select_ram();ref_byte(command);ref_byte(at>>16);ref_byte(at>>8);ref_byte(at);}
static void fill(uint16_t n,uint32_t seed,uint8_t pattern){
 for(uint16_t i=0;i<n;i++){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;sample_data[i]=pattern==0?(i&1?0x55:0xaa):pattern==1?(1u<<(i&7)):(uint8_t)seed;if(i&&sample_data[i]==sample_data[i-1])sample_data[i]^=1;}
 sample_data[n]=0;
}
static void failure(uint32_t at,uint8_t want,uint8_t got,uint8_t status){
 if(!probe_result.mismatch){probe_result.first_address=at;probe_result.expected=want;probe_result.actual=got;probe_result.spsr=status;probe_result.spcr=SPCR;}
 probe_result.mismatch++;
}
static void ref_write(uint32_t at,uint16_t n){address(2,at);for(uint16_t i=0;i<n;i++)ref_byte(sample_data[i]);release_ram();}
static void ref_check(uint32_t at,uint16_t n){address(3,at);for(uint16_t i=0;i<n;i++){uint16_t r=ref_byte(255);if((uint8_t)r!=sample_data[i])failure((at+i)&131071,sample_data[i],r,r>>8);}release_ram();}
void reference_diagnose(void){
 /* Separate diagnostic only: never substitute slow clocks for measured gaps. */
 static const uint8_t divs[] PROGMEM={2,4,8,16,32,64,128};
 static const uint8_t prescale[] PROGMEM={0,0,_BV(SPR0),_BV(SPR0),_BV(SPR1),_BV(SPR1),_BV(SPR1)|_BV(SPR0)};
 for(uint8_t i=0;i<7;i++){
  spi_setup();SPCR=_BV(SPE)|_BV(MSTR)|pgm_read_byte(prescale+i);SPSR=i%2==0&&i!=6?_BV(SPI2X):0;clear_flags();settle();
  select_ram();ref_byte(255);release_ram();select_ram();ref_byte(1);ref_byte(0x40);release_ram();
  select_ram();ref_byte(5);uint8_t mode=ref_byte(255);release_ram();
  sample_data[0]=0xaa;ref_write(0,1);sample_data[0]=0x55;ref_write(1,1);
  address(3,0);uint8_t a=ref_byte(255);release_ram();address(3,1);uint8_t b=ref_byte(255);release_ram();
  emit_ram_diag(pgm_read_byte(divs+i),mode,a,b);
 }
 spi_setup();
}
uint8_t reference_check(void){
 memset((void*)&probe_result,0,sizeof probe_result);probe_result.phase=0;spi_setup();
 select_ram();ref_byte(255);release_ram();select_ram();ref_byte(1);ref_byte(0x40);release_ram();
 select_ram();ref_byte(5);uint8_t mode=ref_byte(255);release_ram();
 if((mode&0xc0)!=0x40){failure(0xffffffff,0x40,mode,SPSR);return 0;}
 /* Adjacent, page, and 64 KiB alias checks precede the full-array passes. */
 static const uint32_t boundary[] PROGMEM={0,1,31,32,65535,65536,131071};
 for(uint8_t i=0;i<7;i++){sample_data[0]=0x31+i*17;ref_write(pgm_read_dword(boundary+i),1);}
 for(uint8_t i=0;i<7;i++){sample_data[0]=0x31+i*17;ref_check(pgm_read_dword(boundary+i),1);}
 if(probe_result.mismatch||probe_result.timeouts||probe_result.reference_faults)return 0;
 for(uint8_t pattern=0;pattern<3;pattern++)for(uint32_t at=0;at<131072;at+=2304){
  uint16_t n=131072-at>2304?2304:131072-at;fill(n,at+0x51f234ab,pattern);ref_write(at,n);ref_check(at,n);
  if(probe_result.mismatch||probe_result.timeouts||probe_result.reference_faults)return 0;
 }
 return 1;
}
static void begin(uint8_t phase,uint8_t gap,uint16_t n){memset((void*)&probe_result,0,sizeof probe_result);probe_result.phase=phase;probe_result.gap=gap;probe_result.length=n;spi_setup();}
void run_controller(uint8_t gap,uint32_t trials){
 begin(1,gap,2);pair_fn f=(pair_fn)pgm_read_word(pair_probes+gap-12);
 for(uint32_t t=0;t<trials;t++){
  uint32_t v=rnd();uint8_t idle=v&7;while(idle--)asm volatile("nop");clear_flags();
  uint16_t status=f(v,v>>8);if(status&_BV(WCOL)<<8){
   if(!probe_result.wcol&&!probe_result.mismatch){probe_result.first_address=t;probe_result.expected=0;probe_result.actual=status>>8;probe_result.spsr=status>>8;probe_result.spcr=SPCR;}
   probe_result.wcol++;
  }
  if(!(SPCR&_BV(MSTR)))failure(t,1,0,status>>8);probe_result.trials++;
 }
 emit_result();
}
void run_ram(uint8_t phase,uint8_t gap,uint16_t n,uint32_t trials){
 begin(phase,gap,n);
 probe_result.spacing=phase==5?probe_spacing:gap;
 pair_fn pair=(pair_fn)pgm_read_word(pair_probes+gap-12),hold=(pair_fn)pgm_read_word(hold_probes+gap-12);
 read_fn read=(read_fn)pgm_read_word(read_probes+gap-12);stream_fn write=(stream_fn)pgm_read_word(write_probes+gap-12);
 static const uint32_t bases[] PROGMEM={0,31,65535,65536,128768};
 for(uint32_t t=0;t<trials;t++){
  uint32_t seed=rnd(),at=pgm_read_dword(bases+t%5);if(at+n>131072)at=131072-n;
  fill(n,seed,2);sample_data[n-1]=(sample_data[n-1]&254)|(t&1);clear_flags();uint16_t status=0;
  if(phase==2){address(2,at);status=pair(sample_data[0],sample_data[1]);release_ram();ref_check(at,2);}
  else if(phase==3){address(2,at);status=write(sample_data,n);release_ram();ref_check(at,n);}
  else if(phase==4){ref_write(at,n);address(3,at);status=read(255);release_ram();if((uint8_t)status!=sample_data[0])failure(at,sample_data[0],status,status>>8);}
  else if(phase==5){
   ref_write(at,n);memcpy(sample_data+64,sample_data,n);address(3,at);
   stream_fn f=(stream_fn)pgm_read_word(&read_stream_probes[gap-12][probe_spacing-12]);status=f(sample_data,n);release_ram();
   for(uint16_t i=0;i<n;i++)if(sample_data[i+1]!=sample_data[64+i])failure(at+i,sample_data[64+i],sample_data[i+1],status>>8);
  }else if(phase==6){address(2,at);for(uint16_t i=0;i+1<n;i++)ref_byte(sample_data[i]);status=hold(sample_data[n-1],0);settle();ref_check(at,n);}
  if(status&_BV(WCOL)<<8)probe_result.wcol++;probe_result.trials++;
  if(probe_result.timeouts||probe_result.reference_faults)break;
 }
 emit_result();
}
