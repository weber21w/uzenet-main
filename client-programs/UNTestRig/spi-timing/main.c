#include "probe.h"
#include "probes.h"
#include "restore.h"
#include "hardware.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/boot.h>
#include <avr/wdt.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#define ACTIVE 61952UL
const uint8_t identity[] PROGMEM __attribute__((used))="UZROMID1UNTEST00";
static uint8_t sector[512];
static uint16_t record;
static uint8_t online;
uint8_t *RigWorkspace(void){return sector;}
uint32_t RigCrc(uint32_t c,const uint8_t *p,uint16_t n){while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=c&1?(c>>1)^0xedb88320UL:c>>1;}return c;}
void WaitUs(unsigned int us){while(us--)__builtin_avr_delay_cycles(29);}
static uint16_t ticks_ms(uint16_t ms){return (uint32_t)ms*(F_CPU/1024)/1000;}
static void pause_ms(uint16_t ms){uint16_t start=TCNT1;while((uint16_t)(TCNT1-start)<ticks_ms(ms)){};}
static uint8_t put(uint8_t b){uint16_t start=TCNT1;while(!(UCSR0A&_BV(UDRE0)))if((uint16_t)(TCNT1-start)>ticks_ms(1000))return 0;UCSR0A=_BV(U2X0)|_BV(TXC0);UDR0=b;return 1;}
static void text(const char *s){while(*s)if(!put(*s++))break;}
static void drain(void){uint16_t start=TCNT1;while(!(UCSR0A&_BV(TXC0)))if((uint16_t)(TCNT1-start)>ticks_ms(1000))break;}
static void baud(uint32_t rate){uint16_t div=(F_CPU+4UL*rate)/(8UL*rate)-1;UCSR0B=0;UCSR0A=_BV(U2X0)|_BV(TXC0);UBRR0=div;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);}
static uint8_t at(const char *s,const char *want,uint16_t ms){
 while(UCSR0A&_BV(RXC0)){volatile uint8_t b=UDR0;(void)b;}
 text(s);uint16_t start=TCNT1;uint8_t n=0;
 while((uint16_t)(TCNT1-start)<ticks_ms(ms))if(UCSR0A&_BV(RXC0)){uint8_t b=UDR0;if(b==(uint8_t)want[n]){if(!want[++n])return 1;}else n=b==(uint8_t)want[0];}
 return 0;
}
static void connect_log(void){
 baud(115200);pause_ms(1100);text("+++");drain();pause_ms(1100);
 if(!at("AT\r\n","OK\r\n",250)&&!at("AT\r\n","OK\r\n",250)){
  baud(9600);if(!at("AT\r\n","OK\r\n",500))return;
  (void)at("AT+UART_CUR=115200,8,1,0,0\r\n","OK\r\n",500);pause_ms(100);baud(115200);
 }
 (void)at("ATE0\r\n","OK\r\n",500);(void)at("AT+SLEEP=0\r\n","OK\r\n",500);
 (void)at("AT+CIPSERVER=0\r\n","OK\r\n",500);(void)at("AT+CIPCLOSE=5\r\n","OK\r\n",500);
 (void)at("AT+CIPMUX=0\r\n","OK\r\n",500);(void)at("AT+CIPMODE=1\r\n","OK\r\n",500);
 if(!at("AT+CIPSTART=\"TCP\",\"192.168.0.7\",33336\r\n","OK\r\n",2000))return;
 online=at("AT+CIPSEND\r\n",">",500);drain();
}
static uint32_t u32(const uint8_t*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void p32(uint8_t*p,uint32_t v){for(uint8_t i=0;i<4;i++){p[i]=v;v>>=8;}}
static uint8_t normal_crc(uint32_t base){uint32_t c=UINT32_MAX;for(uint32_t off=0;off<ACTIVE;off+=512){if(!RigRead(base+off,sector))return 0;c=RigCrc(c,sector,512);}return ~c==NORMAL_CRC;}
static void log_sector(void){
 if(online){text((char*)sector);drain();}
 if(record<1024)(void)RigWrite(RESULTS+(uint32_t)record++*512,sector);
 spi_setup();
}
void emit_result(void){
 memset(sector,0,512);
 snprintf_P((char*)sector,512,PSTR("%u,%u,%u,%u,%lu,%lu,%lu,%lu,%lu,%lu,%u,%u,%u,%u\n"),
 probe_result.phase,probe_result.gap,probe_result.spacing,probe_result.length,(unsigned long)probe_result.trials,(unsigned long)probe_result.wcol,(unsigned long)probe_result.mismatch,(unsigned long)probe_result.timeouts,(unsigned long)probe_result.reference_faults,(unsigned long)probe_result.first_address,probe_result.expected,probe_result.actual,probe_result.spsr,probe_result.spcr);
 log_sector();
}
void emit_ram_diag(uint8_t divider,uint8_t mode,uint8_t a,uint8_t b){
 uint8_t control=SPCR,status=SPSR;
 memset(sector,0,512);snprintf_P((char*)sector,512,PSTR("#RAM_DIAG,divider=%u,mode=%02x,addr0_expected=aa,addr0_actual=%02x,addr1_expected=55,addr1_actual=%02x,SPCR=%02x,SPSR=%02x,timeouts=%lu,reference_faults=%lu\n"),divider,mode,a,b,control,status,(unsigned long)probe_result.timeouts,(unsigned long)probe_result.reference_faults);log_sector();
}
static void restore_normal(void){
 if(normal_crc(BACKUP)){
  for(uint32_t off=0;off<ACTIVE;off+=512)if(!RigRead(BACKUP+off,sector)||!RigWrite(off,sector))for(;;){}
  if(normal_crc(0)){if(online){text("#RESTORED\n");drain();}(void)RigBoot();}
 }
 for(;;){}
}
int main(void){
 cli();MCUSR=0;wdt_disable();TIMSK0=TIMSK1=TIMSK2=0;TCCR0B=TCCR2B=0;
 TCCR1A=0;TCCR1B=_BV(CS12)|_BV(CS10);PORTC=0;DDRC=255;
 spi_setup();volatile uint8_t tag=pgm_read_byte(identity);(void)tag;
 if(!RigStorage()||!normal_crc(BACKUP))for(;;){}
 if(!RigRead(PLAN,sector)||memcmp_P(sector,PSTR("UNSPIP01"),8)||u32(sector+28)!=~RigCrc(UINT32_MAX,sector,28)||sector[11])restore_normal();
 uint8_t flags=sector[8],lo=sector[9],hi=sector[10];uint32_t trials=u32(sector+12),streams=u32(sector+16);
 if(lo<12||hi>24||lo>hi||!trials||trials>1000000||!streams||streams>1000000)restore_normal();
 sector[11]=1;p32(sector+28,~RigCrc(UINT32_MAX,sector,28));if(!RigWrite(PLAN,sector))restore_normal();
 connect_log();spi_setup();
 memset(sector,0,512);snprintf_P((char*)sector,512,PSTR("#SPI_PROBE_V2,target=atmega644,signature=%02x%02x%02x,F_CPU_nominal=%lu,part=unknown,board=unknown,configured_bytes=131072,interrupts=off,video=off,mode=0,divider=2,CS=PA4,SS=PB4_output,SPCR=%02x,SPSR=%02x,DDRB=%02x,flags=%u,trials=%lu,streams=%lu\n"),boot_signature_byte_get(0),boot_signature_byte_get(2),boot_signature_byte_get(4),(unsigned long)F_CPU,SPCR,SPSR,DDRB,flags,(unsigned long)trials,(unsigned long)streams);log_sector();
 uint8_t ram=reference_check();emit_result();
 if(!ram&&(flags&64))reference_diagnose();
 for(uint8_t gap=lo;gap<=hi;gap++)if(flags&1)run_controller(gap,trials);
 if(ram)for(uint8_t gap=lo;gap<=hi;gap++){
  if(flags&2)run_ram(2,gap,2,trials);
  if(flags&4)for(uint8_t k=0;k<3;k++){static const uint16_t sizes[] PROGMEM={32,256,2304};run_ram(3,gap,pgm_read_word(sizes+k),streams);}
  if(flags&8)run_ram(4,gap,2,trials);
  if(flags&16)for(uint8_t spacing=16;spacing<=24;spacing++)if(pgm_read_word(&read_stream_probes[gap-12][spacing-12])){probe_spacing=spacing;run_ram(5,gap,32,streams);}
  if(flags&32)for(uint8_t k=0;k<6;k++){static const uint16_t sizes[] PROGMEM={1,2,3,32,256,2304};run_ram(6,gap,pgm_read_word(sizes+k),trials);}
 }
 memset(sector,0,512);strcpy_P((char*)sector,ram?PSTR("#DONE,RAM=verified128KiB\n"):PSTR("#DONE,RAM=reference_failed;RAM_timing_phases_skipped\n"));log_sector();
 restore_normal();
}
