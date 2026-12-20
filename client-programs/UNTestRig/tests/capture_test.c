#define RIG_CAPTURE_HOST_TEST 1
#include <assert.h>
#include <stdio.h>
#include "../at_capture.c"
RigResult rig_result;
uint32_t rig_control_baud=115200;
static uint8_t workspace[512],ram[2560],disk[512+64*2560];
static uint32_t clock_ticks,tx_until,due[600];
static uint8_t received[600],transmitted[64],tx_n,active,echo,never_reply,overflow;
static unsigned rn,ri,extra;
static uint32_t last_baud;static unsigned baud_changes,closes;
static uint8_t spi_present=1;
uint8_t *RigWorkspace(void){return workspace;}
uint8_t RigRead(uint32_t off,uint8_t *p){assert(off>=RIG_FIRMWARE&&off-RIG_FIRMWARE<=sizeof disk-512);memcpy(p,disk+off-RIG_FIRMWARE,512);return 1;}
uint8_t RigWrite(uint32_t off,const uint8_t *p){assert(!active);memcpy(disk+off-RIG_FIRMWARE,p,512);return 1;}
uint8_t SpiRamInit(void){return spi_present;}
void SpiRamWriteFrom(uint8_t bank,uint16_t at,void *p,uint16_t n){assert(!bank&&at+n<=sizeof ram);memcpy(ram+at,p,n);if(active)clock_ticks+=20;}
void SpiRamReadInto(uint8_t bank,uint16_t at,void *p,uint16_t n){assert(!bank&&at+n<=sizeof ram);memcpy(p,ram+at,n);}
void SpiRamWriteU8(uint8_t bank,uint16_t at,uint8_t b){SpiRamWriteFrom(bank,at,&b,1);}
uint32_t RigClock(void){clock_ticks+=100;return clock_ticks;}
void RigBenchBegin(uint16_t divisor){assert(!active&&divisor==8);active=1;clock_ticks=tx_until=rn=ri=tx_n=0;rig_result.divisor=8;}
void RigBenchEnd(void){assert(active);active=0;rig_result.ticks=clock_ticks;}
uint8_t CaptureStatus(void){return (clock_ticks+312>=tx_until?_BV(UDRE0):0)|
 (tx_n&&clock_ticks>=tx_until?_BV(TXC0):0)|(ri<rn&&clock_ticks>=due[ri]?_BV(RXC0)|(overflow?_BV(DOR0):0):0);}
uint8_t CaptureRead(void){assert(ri<rn&&clock_ticks>=due[ri]);return received[ri++];}
void CaptureClear(void){}
void CaptureWrite(uint8_t b){
 assert(tx_n<64);transmitted[tx_n++]=b;
 tx_until=(clock_ticks>tx_until?clock_ticks:tx_until)+312;
 if(echo){due[rn]=tx_until+500;received[rn++]=b;}
 if(b=='\n'&&!never_reply){
  uint32_t time=tx_until+2500;
  for(unsigned i=0;i<extra;i++){due[rn]=time;received[rn++]='x';time+=312;}
  const char *ok="\r\nOK\r\n";
  while(*ok){due[rn]=time;received[rn++]=(uint8_t)*ok++;time+=312;}
 }
}
uint8_t RigAt(const char *s,uint16_t t){(void)t;assert(!strcmp(s,"AT+SLEEP=0")||!strcmp(s,"AT+SLEEP=1")||!strcmp(s,"AT+SLEEP=3"));return 1;}
uint8_t RigAtFlash(const char *s,uint16_t t){(void)t;if(!strcmp(s,"AT+CIPCLOSE=0")){closes++;return 1;}echo=!strcmp(s,"ATE1");return 1;}
uint8_t RigUartBaud(uint32_t baud){last_baud=baud;baud_changes++;return 1;}
uint8_t RigConnect(void){return 1;}
uint8_t RigResumeServer(void){return 1;}
void RigStopServer(void){}
void RigDiscovery(uint8_t n){(void)n;}
static uint32_t u32(const uint8_t *p){return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void plan(uint8_t e){
 memset(disk,255,sizeof disk);memset(&rig_result,0,sizeof rig_result);rig_result.running=1;
 memcpy(disk,"UNATPL01",8);disk[8]=1;disk[9]=e;disk[10]=4;wr16(disk+12,2);
 wr16(disk+14,100);wr16(disk+16,20);wr16(disk+18,1000);memcpy(disk+48,"AT\r\n",4);
 extra=never_reply=overflow=0;
 rig_control_baud=115200;last_baud=baud_changes=closes=0;
}
int main(void){
 memset(disk,0,sizeof disk);assert(!RigAtCapture());
 plan(1);assert(RigAtCapture()&&rig_result.passed&&rig_result.samples==2&&!active);
 uint8_t *r=disk+512;assert(!memcmp(r,"UNATREC1",8)&&!r[11]&&rd16(r+14)==10);
 assert(!memcmp(r+112,"AT\r\n\r\nOK\r\n",10));assert(rd16(r+36)==100&&rd16(r+38)==20&&u32(r+20)==115200);
 assert(u32(r+512+256)<u32(r+24)); /* echo begins before TXC */
 for(unsigned i=1;i<10;i++)assert(u32(r+768+4*i)>u32(r+768+4*(i-1)));
 plan(0);extra=420;assert(RigAtCapture()&&!rig_result.passed&&(disk[512+11]&1)&&rd16(disk+512+14)==400);
 plan(0);never_reply=1;assert(RigAtCapture()&&!rig_result.passed&&(disk[512+11]&4));
 plan(0);overflow=1;assert(RigAtCapture()&&!rig_result.passed&&rig_result.uart_errors);
 plan(0);memcpy(disk+48,"AT+RESTORE\r\n",12);disk[10]=12;assert(RigAtCapture()&&!rig_result.passed&&!rig_result.samples);
 plan(0);wr32(disk+20,57600);assert(RigAtCapture()&&rig_result.passed&&baud_changes==2&&last_baud==115200&&rig_control_baud==115200);
 assert(u32(disk+512+20)==57600);
 plan(0);{const char c[]="AT+CIPSTART=0,\"TCP\",\"192.168.0.7\",33334\r\n";memcpy(disk+48,c,sizeof(c)-1);disk[10]=sizeof(c)-1;}
 assert(RigAtCapture()&&rig_result.passed&&closes==2);
 never_reply=1;rig_result.samples=0;rig_result.errors=0;
 assert(RigAtCapture()&&!rig_result.passed&&closes==3); /* timeout still closes the test link */
 spi_present=0;plan(0);assert(RigAtCapture()&&rig_result.passed&&rig_result.samples==2);
 r=disk+512;assert(!memcmp(r,"UNATREC2",8)&&rd16(r+16)==1&&rd16(r+14)==6);
 assert(!memcmp(r+112,"\r\nOK\r\n",6));
 for(unsigned i=1;i<6;i++)assert(u32(r+768+4*i)>u32(r+768+4*(i-1)));
 plan(1);assert(RigAtCapture()&&rig_result.passed&&rd16(disk+512+14)==10);
 assert(!memcmp(disk+512+112,"AT\r\n\r\nOK\r\n",10));
 plan(0);extra=100;assert(RigAtCapture()&&!rig_result.passed&&(disk[512+11]&1)&&rd16(disk+512+14)==64);
 puts("PASS AT capture: exact echo/reply bytes, TXC anchor, RX timestamps, deferred SD writes, overflow, timeout, UART faults and safe query plans");
}
