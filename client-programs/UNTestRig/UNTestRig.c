#include "hardware.h"
#include "benchmark.h"
#include "spi_probe.h"
#include "reconnect.h"
#include "platform_uart.h"
#include "platform_spi.h"
#include <uzebox.h>
#include <spiram.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <stdio.h>
#include <string.h>

const uint8_t rig_identity[] PROGMEM __attribute__((used))={
 'U','Z','R','O','M','I','D','1','U','N','T','E','S','T','0','0',1,0,0,0
};
static uint8_t connected,storage_ok,screen_visible,reconnect_pending;
static uint16_t screen_started;
#define spi_report rig_spi_report.ready
#define spi_timed rig_spi_report.timed
#define spi_fast rig_spi_report.fast
#define spi_slow rig_spi_report.slow
#define spi_original rig_spi_report.original
static uint32_t last_uart_baud;
static RigReconnect lan_retry;
uint16_t RigFrames(void){uint16_t f;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){f=GetVsyncCounter();}return f;}
static void row(uint8_t y,const char *text){
 extern uint8_t vram[];uint16_t p=(uint16_t)y*86;
 for(uint8_t x=0;x<86;x++)vram[p+x]=' ';
 for(uint8_t x=0;x<80&&text[x];x++)vram[p+2+x]=(uint8_t)text[x];
}
static void row_P(uint8_t y,PGM_P text){
 extern uint8_t vram[];uint16_t p=(uint16_t)y*86;
 for(uint8_t x=0;x<86;x++)vram[p+x]=' ';
 for(uint8_t x=0;x<80;x++){uint8_t c=pgm_read_byte(text+x);if(!c)break;vram[p+2+x]=c;}
}
#define ROW(y,text) row_P(y,PSTR(text))
void RigProgress(const char *text,uint16_t current,uint16_t total){
 char line[80];snprintf_P(line,sizeof(line),PSTR("%s  %u/%u"),text,current,total);row(12,line);
}
void RigProgress_P(const char *text,uint16_t current,uint16_t total){
 char line[80];snprintf_P(line,sizeof(line),PSTR("%S  %u/%u"),text,current,total);row(12,line);
}
#ifdef RIG_BENCH_VIDEO
uint8_t rig_video_lines=128,rig_video_hold;
uint8_t RigVideo(uint8_t lines){
 extern uint8_t render_lines_count;
 if(lines){rig_video_lines=lines;rig_video_hold=1;SetRenderingParameters(18,lines);screen_visible=1;}
 return render_lines_count;
}
#define RIG_DISPLAY_LINES rig_video_lines
#define RIG_AUTO_BLANK !rig_video_hold &&
#else
#define RIG_DISPLAY_LINES 128
#define RIG_AUTO_BLANK
#endif
#ifdef RIG_BENCH_INLINE
uint8_t rig_pwm_min=255,rig_pwm_max;
static void bench_audio(void){
 /* Exercise three nonzero wave channels and the LFSR with a quiet test chord.
  * These hooks are absent from the normal storage-capable ROM. */
 for(uint8_t channel=0;channel<3;channel++){
  SetMixerWave(channel,0);SetMixerNote(channel,48+channel*7);SetMixerVolume(channel,16);
 }
 SetMixerNoiseParams(3);SetMixerVolume(3,8);
}
#endif
void RigShow(void){SetRenderingParameters(18,RIG_DISPLAY_LINES);screen_visible=1;screen_started=RigFrames();}
void RigScreen(void){
 char text[80];
 snprintf_P(text,sizeof(text),PSTR("UNTestRig b%lu"),(unsigned long)RIG_BUILD);row(1,text);
 snprintf_P(text,sizeof(text),PSTR("LAN API: %s%s%s"),connected?"http://":"",rig_ip,connected?":8080/v1/status":"offline");row(2,text);
#ifdef RIG_ISP_BENCH
 ROW(3,"ISP bench: SD bypassed; transport tests only");
#else
 snprintf_P(text,sizeof(text),PSTR("SD: %s  UN_TEST.UZE: %lu bytes"),storage_ok?"ready":"no SD / bad size",(unsigned long)RIG_TOTAL);row(3,text);
#endif
 snprintf_P(text,sizeof(text),PSTR("Stage %u: 1UART 2init 3mode 4baud 5IP 6TCP 7ready"),rig_link_step);row(4,text);
 if(spi_report){
  snprintf_P(text,sizeof(text),PSTR("SPI timed %u 14MHz %u 7MHz %u (1 pass 0 fail 2 timeout)"),spi_timed,spi_fast,spi_slow);row(11,text);
  if(!spi_timed){
   snprintf_P(text,sizeof(text),PSTR("Timed %02X:%04X want %02X got %02X SPI %02X"),spi_original[0],(uint16_t)(spi_original[1]|((uint16_t)spi_original[2]<<8)),spi_original[3],spi_original[4],spi_original[5]);row(12,text);
   if(spi_fast!=1&&spi_slow!=1){snprintf_P(text,sizeof(text),PSTR("Polled %05lX want %02X got %02X"),(unsigned long)rig_spi_failure.address,rig_spi_failure.expected,rig_spi_failure.actual);row(13,text);}
  }
 }
 if(!connected&&!spi_report&&!rig_result.running)
  row_P(12,lan_retry.enabled?PSTR("LAN offline; auto retry. A: retry SELECT: stop"):PSTR("LAN stopped; A: retry"));
 if(!spi_report&&!RIG_UART_JOB(rig_result.job)){
  if(rig_link_step>=31&&rig_link_step<=35){
   snprintf_P(text,sizeof text,PSTR("Socket %u: 31 MODE 32 MUX1 33 INFO 34 RX 35 MUX0"),rig_link_step);row(13,text);
  }else if(connected){snprintf_P(text,sizeof text,PSTR("UART: %lu baud"),(unsigned long)rig_control_baud);row(13,text);}
 }
 ROW(5,"A: LAN  X: AT  L: SPI RAM  R: SD");
 ROW(6,"LAN ROM/ESP upload; START retries flash");
 ROW(7,"B: status  SELECT: ESP defaults + stop");
 snprintf_P(text,sizeof(text),PSTR("Run %lu test %u %s err %lu"),(unsigned long)rig_result.run,rig_result.job,
   rig_result.running?"RUN":rig_result.run?(rig_result.passed?"PASS":"FAIL"):"IDLE",(unsigned long)rig_result.errors);row(9,text);
 snprintf_P(text,sizeof(text),PSTR("Ticks %lu/%u bytes %lu n %u"),
   (unsigned long)rig_result.ticks,rig_result.divisor,(unsigned long)rig_result.bytes,rig_result.samples);row(10,text);
 ROW(8,"1024 echoes: Y 223722 RIGHT 230400 LEFT 115200");
 if(RIG_UART_JOB(rig_result.job)&&last_uart_baud){
  uint16_t divider=(28636363UL+4UL*last_uart_baud)/(8UL*last_uart_baud);
  snprintf_P(text,sizeof(text),PSTR("UART ESP %lu AVR %lu baud; IRQs %s"),(unsigned long)last_uart_baud,(unsigned long)(28636363UL/(8UL*divider)),RIG_UART_BUFFERED_JOB(rig_result.job)?"ON":"OFF");row(11,text);
 }
 ROW(14,"Buffered IRQs ON; other IRQs OFF; LAN paused.");
}
void __attribute__((noinline)) RigRunTest(void){
 /* One blank row keeps the kernel frame/UART housekeeping alive until CLI. */
 uint8_t job=rig_result.job;if(RIG_UART_JOB(job)){spi_report=0;row(12,"");row(13,"");}RigScreen();RigDiscovery(0);SetRenderingParameters(18,8);screen_visible=0;
 if(job==RIG_TEST_AT){
  RigBenchBegin(8);rig_result.min_ticks=UINT32_MAX;
  for(uint8_t i=0;i<16;i++){
   uint32_t t=RigClock();
   if(!RigPolledAt(28636363UL/8/4)){rig_result.errors++;break;}
   uint32_t dt=RigClock()-t;
   if(dt<rig_result.min_ticks)rig_result.min_ticks=dt;
   if(dt>rig_result.max_ticks)rig_result.max_ticks=dt;
   rig_result.samples++;
  }
  RigBenchEnd();
 }else if(job==RIG_TEST_DIAGNOSTICS){
  if(!RigReadDiagnostics())rig_result.errors++;
 }else if(job==RIG_SET_FAULTS){
  /* COPROC_CMD_SYS_CTL, COPROC_SYS_FAULT_SET: seed, every, mask, 0, delay. */
  const uint8_t *p=rig_fault_settings;
  const uint8_t set[12]={15,0,p[0],p[1],p[2],p[3],p[4],p[5],p[6],0,p[7],p[8]};
  uint8_t r[2];
  if(!RigBinaryOpen())rig_result.errors++;
  else{if(!RigBinary(0x5a,set,sizeof set,r,2)||r[0]!=15||r[1])rig_result.errors++;RigBinaryClose();}
 }else if(RIG_UART_JOB(job)){
  /* Stop accepting HTTP while binary mode owns the UART. Otherwise PC polling
   * can fill the firmware's deferred AT-event queue during a long test. */
  if(!RIG_UART_BULK_JOB(job))RigStopServer();
  uint32_t baud=(job==RIG_TEST_UART_MATCHED||job==RIG_TEST_UART_BUFFERED_MATCHED||job==RIG_TEST_BULK_MATCHED||RIG_ENDPOINT_JOB(job)||RIG_FLOW_JOB(job)||RIG_GAME_JOB(job))?223722UL:(job==RIG_TEST_UART_230400||job==RIG_TEST_UART_BUFFERED_230400)?230400UL:115200UL;
#ifdef RIG_BENCH_FAST
  if(job==RIG_TEST_BULK_FAST)baud=298295UL;
#endif
  last_uart_baud=baud;
  RigProgress_P(PSTR("UART baud/100"),(uint16_t)(baud/100),0);
  uint8_t ok=RigUartBaud(baud);
#ifdef RIG_BENCH_GAME
  if(ok&&RIG_GAME_JOB(job)){RigShow();ok=RigRoomOpen();}
#endif
  if(ok){
   if(RIG_UART_BULK_JOB(job)){RigShow();ok=RigBulkUart();}
   else if(RIG_UART_BUFFERED_JOB(job)){
#ifdef RIG_BENCH_INLINE
    RigShow(); /* Qualify PA7-framed traffic with the selected render load. */
#endif
    rig_result.divisor=8;ok=RigBinaryUart(RIG_GAME_JOB(job)?RIG_GAME_FRAMES:RIG_FLOW_JOB(job)?128:1024,RIG_GAME_JOB(job)?(job==RIG_TEST_GAME_PUSH?5:4):RIG_FLOW_JOB(job)?3:RIG_ENDPOINT_JOB(job)?2:1);
    rig_result.ticks=rig_result.sample_ticks;
   }else{RigBenchBegin(8);ok=RigBinaryUart(1024,0);RigBenchEnd();}
  }
#ifdef RIG_BENCH_GAME
  if(RIG_GAME_JOB(job)&&!RigRoomClose())ok=0;
#endif
  /* Always restore the normal control rate; reset/reconnect if uncertain. */
  uint8_t control_ok=RigUartBaud(rig_control_baud?rig_control_baud:115200UL);if(!control_ok)ok=0;
  if(!ok)rig_result.errors++;
  if(!ok&&(!RIG_UART_BULK_JOB(job)||!control_ok)){DDRA&=~_BV(PA7);PORTA&=~_BV(PA7);PORTD&=~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=~_BV(PD3);WaitVsync(30);}
  reconnect_pending=1; /* Reconnect after this large test frame is released. */
 }else if(job==RIG_TEST_SPI){
  /* The rig owns this scratch range; restore it even on mismatch/cancel. */
  uint8_t saved[64],pattern[64],got[64],seed=0;
  spi_report=1;spi_timed=SpiRamInit();
  extern uint8_t spiram_probe_failure[6];
  memcpy(spi_original,spiram_probe_failure,sizeof spi_original);
  spi_fast=RigSpiReference(0);spi_slow=RigSpiReference(1);
  if(!storage_ok||!spi_timed||spi_fast!=1||spi_slow!=1)rig_result.errors++;
  else{
   SpiRamReadInto(1,0xd000,saved,64);RigBenchBegin(8);
   do{
    for(uint8_t i=0;i<64;i++)pattern[i]=(uint8_t)(i*13+seed);
    SpiRamWriteFrom(1,0xd000,pattern,64);SpiRamReadInto(1,0xd000,got,64);
    if(memcmp(pattern,got,64)){rig_result.errors++;break;}
    seed++;rig_result.bytes+=128;rig_result.samples++;
   }while(RigClock()<28636363UL/8);
   RigBenchEnd();
   SpiRamWriteFrom(1,0xd000,saved,64);SpiRamReadInto(1,0xd000,got,64);
   if(memcmp(saved,got,64))rig_result.errors++;
  }
 }else if(job==RIG_TEST_SD){
  uint8_t *data=RigWorkspace();uint32_t c=UINT32_MAX;
  if(!storage_ok||!RigStreamStart())rig_result.errors++;
  else{
   RigBenchBegin(1024);
   for(uint32_t off=0;off<RIG_ACTIVE;off+=512){
    if(!RigStreamRead(data)){rig_result.errors++;break;}
    c=RigCrc(c,data,512);rig_result.bytes+=512;rig_result.samples++;RigClock();
   }
   RigBenchEnd();
  }
  rig_result.crc=~c;
 }
 rig_result.passed=rig_result.errors==0&&rig_result.uart_errors==0;rig_result.running=0;RigDiscovery(1);RigShow();RigScreen();
}
int __attribute__((section(".text"))) main(void){
 /* Retain the target marker through LTO/section garbage collection. */
 volatile uint8_t identity=pgm_read_byte(rig_identity);(void)identity;
 extern uint8_t vram[];memset(vram,' ',86*16);RigInit();EspUartInit();
#ifdef RIG_BENCH_INLINE
 bench_audio();
#endif
 DDRA&=~_BV(PA7);PORTA&=~_BV(PA7);DDRD&=~_BV(PD3);PORTD&=~_BV(PD3);
 EspSpiDeselect();
 storage_ok=RigStorage();RigShow();RigScreen();
 if(storage_ok){
  uint8_t pending=RigRecover();
  if(pending){
   for(;;){
    if(pending==1&&RigInstall()&&RigBoot())break;
    row_P(12,pending==1?PSTR("Install interrupted: A retry; keep this card"):PSTR("Damaged update journal: restore full file from PC"));
    while(!(ReadJoypad(0)&BTN_A))WaitVsync(1);
    while(ReadJoypad(0)&BTN_A)WaitVsync(1);
    pending=RigRecover();
    if(!pending)break;
   }
  }
 }
 RigReconnectEnable(&lan_retry);
 RigProgress("Connecting with saved Wi-Fi",0,1);connected=RigConnect();RigReconnectResult(&lan_retry,RigFrames(),connected);RigScreen();
 if(!connected)ROW(12,"LAN offline: automatic retry; A retries now; SELECT stops.");
 uint16_t previous=0,paint=RigFrames();
 for(;;){
#ifdef RIG_BENCH_INLINE
  uint8_t pwm=OCR2A;if(pwm<rig_pwm_min)rig_pwm_min=pwm;if(pwm>rig_pwm_max)rig_pwm_max=pwm;
#endif
  uint16_t pad=ReadJoypad(0);if(pad&0xf000)pad=0;uint16_t pressed=pad&~previous;previous=pad;
  if(pressed&BTN_B)RigShow();
  if((pressed&BTN_A)&&!RigBusy()){RigReconnectEnable(&lan_retry);RigProgress_P(PSTR("Reconnecting"),0,1);connected=RigConnect();RigReconnectResult(&lan_retry,RigFrames(),connected);RigScreen();}
  if(pressed&BTN_X)RigSchedule(RIG_TEST_AT);
  if(pressed&BTN_Y)RigSchedule(RIG_TEST_UART_BUFFERED_MATCHED);
  if(pressed&BTN_RIGHT)RigSchedule(RIG_TEST_UART_BUFFERED_230400);
  if(pressed&BTN_LEFT)RigSchedule(RIG_TEST_UART_BUFFERED);
  if(pressed&BTN_SL)RigSchedule(RIG_TEST_SPI);
  if(pressed&BTN_SR)RigSchedule(RIG_TEST_SD);
  if(pressed&BTN_START)RigSchedule(RIG_FLASH);
  if((pressed&BTN_SELECT)&&!RigBusy()){lan_retry.enabled=0;RigStopServer();(void)RigAt("AT+RST",60);connected=0;rig_ip[0]=0;RigScreen();}
  RigTick();RigNetwork();
  if(connected&&!RigOnline()&&!RigBusy()){
   connected=0;RigReconnectResult(&lan_retry,RigFrames(),0);RigShow();RigScreen();
  }
  if(rig_result.running){
   if(rig_result.job==RIG_INSTALL){
    RigStopServer();
    while(!RigInstall()){
     ROW(12,"Install interrupted: A retry; leave this ROM running");
     while(!(ReadJoypad(0)&BTN_A))WaitVsync(1);
     while(ReadJoypad(0)&BTN_A)WaitVsync(1);
    }
    if(!RigBoot()){ROW(12,"Installed. Bootloader 5.0.6+ needed; reload UN_TEST.UZE.");RigShow();for(;;)WaitVsync(1);}
   }else if(rig_result.job==RIG_FLASH){
    RigStopServer();RigShow();
    uint8_t flashed=RigFlashFirmware();connected=RigConnect();RigReconnectResult(&lan_retry,RigFrames(),connected);
    rig_result.passed=flashed&&connected;rig_result.running=0;
    if(!rig_result.passed)rig_result.errors++;
    else rig_result.flash_phase=9;
    RigShow();RigScreen();
    if(!connected)ROW(12,"LAN offline: A retry AT/Wi-Fi; START retries a pending flash.");
  }else if(rig_result.job==RIG_TEST_AT&&RigAtCapture()){RigShow();RigScreen();}
  else RigRunTest();
  }
  if(reconnect_pending){
   reconnect_pending=0;connected=lan_retry.enabled?RigConnect():0;RigReconnectResult(&lan_retry,RigFrames(),connected);
   if(lan_retry.enabled&&!connected){rig_result.errors++;rig_result.passed=0;}
   RigShow();RigScreen();
  }
  if(RigReconnectDue(&lan_retry,RigFrames(),connected,RigBusy())){
   RigShow();RigProgress_P(PSTR("Reconnecting"),0,1);
   connected=RigConnect();RigReconnectResult(&lan_retry,RigFrames(),connected);RigScreen();
  }
  if((uint16_t)(RigFrames()-paint)>=15){RigScreen();paint=RigFrames();}
  if(RIG_AUTO_BLANK screen_visible&&(uint16_t)(RigFrames()-screen_started)>=300){SetRenderingParameters(18,8);screen_visible=0;}
  WaitVsync(1);
 }
}
