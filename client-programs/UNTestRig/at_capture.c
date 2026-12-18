/* Wire observations: Timer1 /8, IRQs off, UART RXC/UDRE/TXC polled. SPI RAM
 * holds traces while measuring; SD writes happen only after restoring IRQs. */
#include "rig.h"
#include "benchmark.h"
#ifndef RIG_CAPTURE_HOST_TEST
#include <uzebox.h>
#include <spiram.h>
#include <avr/io.h>
#define AT_STATUS() UCSR0A
#define AT_RX() UDR0
#define AT_TX(b) (UDR0=(b))
#define AT_CLEAR_TX() (UCSR0A|=_BV(TXC0))
#else
#include "tests/capture_boundary.h"
#endif
#include <avr/pgmspace.h>
#include <string.h>
#include <stdio.h>
#define MS (28636363UL/8/1000)
static uint16_t rd16(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static void wr16(uint8_t *p,uint16_t n){p[0]=n;p[1]=n>>8;}
static void wr32(uint8_t *p,uint32_t n){for(uint8_t i=0;i<4;i++){p[i]=n;n>>=8;}}
extern uint8_t RigConnect(void);
extern uint8_t RigAt(const char*,uint16_t);
extern uint8_t RigAtFlash(const char*,uint16_t);
extern uint8_t RigUartBaud(uint32_t);
extern void RigStopServer(void),RigDiscovery(uint8_t);
static uint8_t __attribute__((noinline)) exchange(uint8_t index,uint8_t spi){
 uint8_t *p=RigWorkspace(),sent=0,flags=0;
 uint16_t got=0;uint32_t txend=0,last=0,first=0;
 if(spi)SpiRamWriteFrom(0,0,p,512);
 RigBenchBegin(8);
 while(RigClock()<(uint32_t)rd16(p+14)*MS){
  if(AT_STATUS()&_BV(RXC0)){volatile uint8_t ignored=AT_RX();(void)ignored;flags|=8;}
 }
 uint32_t start=RigClock(),now=0;
 AT_CLEAR_TX();
 for(;;){
  now=RigClock()-start;
  uint8_t status=AT_STATUS();
  if(status&_BV(RXC0)){
   uint8_t b=AT_RX();
   if(status&(_BV(DOR0)|_BV(FE0)|_BV(UPE0))){flags|=2;rig_result.uart_errors++;}
   if(got<(spi?400:64)){
    if(spi){SpiRamWriteU8(0,112+got,b);SpiRamWriteFrom(0,768+got*4,&now,4);}
    else{p[112+got]=b;memcpy(p+176+got*4,&now,4);}
    got++;
   }
   else flags|=1;
   rig_result.bytes++;last=now;
  }
  if(sent<p[10]&&(AT_STATUS()&_BV(UDRE0))){
   if(!sent)first=now;
   AT_TX(p[48+sent]);if(spi)SpiRamWriteFrom(0,512+sent*4,&now,4);sent++;
  }
  if(sent==p[10]&&!txend&&(AT_STATUS()&_BV(TXC0)))txend=now;
  if(txend&&got&&now-last>=(uint32_t)rd16(p+16)*MS)break;
  if(now>=(uint32_t)rd16(p+18)*MS){flags|=4;break;}
 }
 RigBenchEnd();
 if(spi)SpiRamReadInto(0,0,p,512);
 memcpy_P(p,PSTR("UNATREC1"),8);p[11]=flags;
 wr16(p+36,rd16(p+14));wr16(p+38,rd16(p+16));wr16(p+40,rd16(p+18));
 wr16(p+12,index);wr16(p+14,got);wr32(p+20,rig_control_baud);
 wr32(p+24,txend);wr32(p+28,now);wr32(p+32,28636363UL);
 wr16(p+42,rig_result.uart_errors);
 if(!spi){p[7]='2';wr16(p+16,1);}
 for(uint8_t part=0;part<(spi?5:2);part++){
  if(part){
   if(spi)SpiRamReadInto(0,(uint16_t)part*512,p,512);
   else{
    for(uint16_t j=got*4;j;j--)p[255+j]=p[175+j];
    memset(p,0,256);memcpy(p,&first,4);
   }
  }
  if(!RigWrite(RIG_FIRMWARE+512+(uint32_t)index*2560+(uint16_t)part*512,p))return 0;
 }
 return !(flags&7);
}
uint8_t RigAtCapture(void){
 uint8_t *p=RigWorkspace();
 if(!RigRead(RIG_FIRMWARE,p)||memcmp_P(p,PSTR("UNATPL01"),8))return 0;
 uint8_t n=rd16(p+12),mode=p[8],echo=p[9];char command[16];
 static const char ping[] PROGMEM="AT+PING=\"192.168.0.1\"\r\n";
 uint8_t is_ping=p[10]==sizeof(ping)-1&&!memcmp_P(p+48,ping,sizeof(ping)-1);
 uint8_t connect=!memcmp_P(p+48,PSTR("AT+CIPSTART=0,\"TCP\","),20);
 if((mode!=0&&mode!=1&&mode!=3)||echo>1||!n||n>64||rd16(p+12)!=n||p[10]<4||p[10]>64||
    rd16(p+14)>2000||rd16(p+16)<10||rd16(p+16)>1000||rd16(p+18)<100||rd16(p+18)>5000||
    p[48+p[10]-2]!='\r'||p[48+p[10]-1]!='\n')goto fail;
 /* Queries, fixed ping and link-0 TCP setup only. Each TCP attempt is
  * closed before another sample. Echo/sleep/baud are restored below. */
 if(!is_ping&&!connect&&p[48+p[10]-3]!='?'&&memcmp_P(p+48,PSTR("AT\r\n"),4)&&
    memcmp_P(p+48,PSTR("AT+GMR\r\n"),8)&&memcmp_P(p+48,PSTR("AT+UNTESTINVALID\r\n"),18))goto fail;
 for(uint8_t i=0;i<p[10]-2;i++)if(p[48+i]<32||p[48+i]>126||(!is_ping&&!connect&&p[48+i]=='='))goto fail;
 uint8_t spi=SpiRamInit();RigStopServer();
 uint32_t baud;memcpy(&baud,p+20,4);
 if(baud>=9600&&baud<=230400&&baud!=rig_control_baud){
  rig_control_baud=baud;if(!RigUartBaud(baud))goto restore;
 }
 snprintf_P(command,sizeof command,PSTR("AT+SLEEP=%u"),mode);
 if(!RigAt(command,60))goto restore;
 if(!RigAtFlash(echo?PSTR("ATE1"):PSTR("ATE0"),60))goto restore;
 for(uint8_t i=0;i<n;i++){
  if(!RigRead(RIG_FIRMWARE,p)){rig_result.errors++;break;}
  uint8_t ok=exchange(i,spi);
  if(connect)(void)RigAtFlash(PSTR("AT+CIPCLOSE=0"),60);
  if(!ok){rig_result.errors++;break;}
  rig_result.samples++;
 }
restore:
 if(rig_control_baud!=115200){
  if(!RigUartBaud(115200)){rig_result.errors++;(void)RigConnect();goto done;}
  rig_control_baud=115200;
 }
 if(!RigAtFlash(PSTR("ATE0"),60)||!RigAtFlash(PSTR("AT+SLEEP=0"),60))rig_result.errors++;
 if(!RigResumeServer()&&!RigConnect())rig_result.errors++;
 if(rig_result.samples!=n)rig_result.errors++;
 goto done;
fail:rig_result.errors++;
done:
 rig_result.passed=!rig_result.errors&&!rig_result.uart_errors;rig_result.running=0;RigDiscovery(1);
 return 1;
}
