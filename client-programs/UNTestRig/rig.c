#include "rig.h"
#include <string.h>
#include <stdio.h>
#include <avr/pgmspace.h>

RigResult rig_result;
uint8_t rig_reboot;
char rig_ip[16];
char rig_id[18];
uint8_t rig_link_step;
static uint8_t block[512];
static char line[96],route[32];
static uint8_t used,state,post,have_length,have_crc,origin,bad,upload,have_offset;
static uint16_t header_bytes,request_at,received_at;
static uint32_t length,body_at,wanted,crc,flash_offset;
uint8_t *RigWorkspace(void){return block;}

static uint32_t get32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t n){for(uint8_t i=0;i<4;i++){p[i]=n;n>>=8;}}
uint32_t RigCrc(uint32_t c,const uint8_t *p,uint16_t n){
#if !defined(RIG_BENCH_FAST) || defined(RIG_BENCH_CRC)
 /* Narrow the saved low bit before shifting; avoids 32-bit temporaries on AVR. */
 while(n--){c^=*p++;for(uint8_t i=0;i<8;i++){
  uint8_t odd=(uint8_t)c&1;c>>=1;if(odd)c^=0xedb88320UL;
 }}
#else
 while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320UL:0);}
#endif
 return c;
}
static uint8_t number(const char *p,uint8_t hex,uint32_t *value){
 uint32_t n=0;uint8_t count=0;
 if(!*p)return 0;
 while(*p){
  uint8_t c=(uint8_t)*p++,d;
  if(c>='0'&&c<='9')d=c-'0';
  else if(hex&&c>='a'&&c<='f')d=c-'a'+10;
  else if(hex&&c>='A'&&c<='F')d=c-'A'+10;
  else return 0;
  if(++count>(hex?8:10)||n>(UINT32_MAX-d)/(hex?16:10))return 0;
  n=n*(hex?16:10)+d;
 }
 *value=n;return !hex||count==8;
}
static uint8_t key(const char *s,const char *p){
 while(*p){uint8_t c=*s++;if(c>='A'&&c<='Z')c+=32;if(c!=(uint8_t)*p++)return 0;}
 return *s==':';
}
static const char *value(void){const char *p=strchr(line,':');if(!p)return "";do{p++;}while(*p==' '||*p=='\t');return p;}
uint8_t rig_fault_settings[9];
uint16_t RigStatus(char *out,uint16_t cap){
 int n=snprintf_P(out,cap,PSTR("{" RIG_BULK_STATUS "\"api\":1,\"build\":%lu,\"ip\":\"%s\",\"id\":\"%s\",\"writes_enabled\":%u,\"running\":%u,\"run\":%lu,\"test\":%u,\"passed\":%u,\"samples\":%u,\"min_ticks\":%lu,\"max_ticks\":%lu,\"ticks\":%lu,\"divisor\":%u,\"cpu_hz\":28636363,\"bytes\":%lu,\"errors\":%lu,\"uart_errors\":%u,\"crc32\":\"%08lx\",\"timer\":\"%s\",\"irq_off\":%u,\"link_step\":%u,\"flash_phase\":%u,\"sample_ticks\":%lu,\"uart_tail\":%u,\"uart_bound\":%u,\"net_poll_failures\":%u,\"net_read_failures\":%u,\"net_uart_faults\":%u}"),
 (unsigned long)RIG_BUILD,rig_ip,rig_id,RIG_WRITES_ENABLED,rig_result.running,(unsigned long)rig_result.run,
 rig_result.job,rig_result.passed,rig_result.samples,(unsigned long)rig_result.min_ticks,(unsigned long)rig_result.max_ticks,
 (unsigned long)rig_result.ticks,rig_result.divisor,(unsigned long)rig_result.bytes,(unsigned long)rig_result.errors,
 rig_result.uart_errors,(unsigned long)rig_result.crc,RIG_UART_BUFFERED_JOB(rig_result.job)?"vsync":"timer1_polled",rig_result.job>=RIG_TEST_AT&&(rig_result.job<=RIG_TEST_SD||RIG_UART_POLLED_JOB(rig_result.job)),rig_link_step,rig_result.flash_phase,(unsigned long)rig_result.sample_ticks,rig_result.uart_tail,rig_result.uart_bound,rig_net_poll_failures,rig_net_read_failures,rig_net_uart_faults);
 return n>0&&(uint16_t)n<cap?(uint16_t)n:0;
}
static void __attribute__((noinline)) respond_P(uint16_t status,PGM_P message){
 state=3;
 /* Write directly to the shared response workspace. An 80-byte stack copy
  * nested beneath RigFeed/RigNetwork left little room for the UART ISR. */
 uint8_t n=0;
 memcpy_P(block,PSTR("{\"message\":\""),12);
 while(n<79){uint8_t c=pgm_read_byte(message+n);if(!c)break;block[12+n++]=c;}
 block[12+n]='"';block[13+n]='}';block[14+n]=0;
 RigReply(status,(char*)block);
}
#define respond(status,message) respond_P(status,PSTR(message))
static void status(void){state=3;RigStatus((char*)block,sizeof(block));RigReply(200,(char*)block);}
void RigRequestBegin(void){
 used=state=post=have_length=have_crc=origin=bad=upload=have_offset=0;
 header_bytes=0;length=body_at=wanted=flash_offset=0;crc=UINT32_MAX;received_at=request_at=RigFrames();route[0]=0;
}
void RigDisconnect(void){state=3;}
void RigInit(void){memset(&rig_result,0,sizeof(rig_result));rig_reboot=0;rig_ip[0]=rig_id[0]=0;RigRequestBegin();state=3;
#ifdef RIG_BENCH_VIDEO
 rig_video_lines=128;rig_video_hold=0;
#endif
}
uint8_t RigBusy(void){return rig_result.running||state==2;}
void RigTick(void){
 if(state<3&&((upload!=2&&(uint16_t)(RigFrames()-request_at)>=(state==2?18000:600))||
             (uint16_t)(RigFrames()-received_at)>=1800))respond(408,"request timeout");
}
uint8_t RigSchedule(uint8_t job){
 if(rig_result.running||state==2)return 0;
 if(job==RIG_FLASH){if(!RigFirmwarePending())return 0;}
 else if((job<RIG_TEST_AT||job>RIG_TEST_SD)&&job!=RIG_TEST_DIAGNOSTICS&&!RIG_UART_JOB(job)&&job!=RIG_SET_FAULTS)return 0;
 uint32_t run=rig_result.run+1;memset(&rig_result,0,sizeof(rig_result));
 rig_result.run=run;rig_result.job=job;rig_result.running=1;return 1;
}
static uint8_t journal(void){
 if(!RigRead(RIG_JOURNAL,block))return 2;
 uint8_t erased=1;for(uint16_t i=0;i<512;i++)if(block[i]!=255){erased=0;break;}
 if(erased)return 0;
 if(memcmp_P(block,PSTR("UNRIG001"),8)||get32(block+12)!=RIG_ACTIVE||get32(block+16)!=~RigCrc(UINT32_MAX,block,16))return 2;
 wanted=get32(block+8);return 1;
}
uint8_t RigRecover(void){return journal();}
static uint8_t firmware_meta(void){
 if(!RigRead(RIG_FW_META,block)||memcmp_P(block,PSTR("UNFW0001"),8)||
    get32(block+24)!=~RigCrc(UINT32_MAX,block,24))return 0;
 uint32_t n=get32(block+8),off=get32(block+12);
 return n&&n<=RIG_FW_CAPACITY&&!(off&4095UL)&&off<=RIG_FW_CAPACITY-((n+4095UL)&~4095UL)&&get32(block+20)<=1;
}
static uint8_t firmware_stage_meta(void){
 if(!RigRead(RIG_FW_META,block)||memcmp_P(block,PSTR("UNFWSTG1"),8)||
    get32(block+24)!=~RigCrc(UINT32_MAX,block,24))return 0;
 uint32_t n=get32(block+8),off=get32(block+12);
 return n&&n<=RIG_FW_CAPACITY&&!(off&4095UL)&&off<=RIG_FW_CAPACITY-((n+4095UL)&~4095UL)&&get32(block+20)<=n;
}
uint8_t RigFirmwarePending(void){return firmware_meta()&&!get32(block+20);}
uint8_t RigFirmwareInfo(uint32_t *size,uint32_t *offset,uint32_t *crc_out){
 if(!firmware_meta())return 0;
 *size=get32(block+8);*offset=get32(block+12);*crc_out=get32(block+16);return 1;
}
uint8_t RigFirmwareDone(void){
 if(!firmware_meta())return 0;
 put32(block+20,1);put32(block+24,~RigCrc(UINT32_MAX,block,24));
 return RigWrite(RIG_FW_META,block)&&firmware_meta()&&get32(block+20)==1;
}
static uint8_t image_crc(uint32_t base,uint32_t expected){
 uint32_t c=UINT32_MAX,pc=UINT32_MAX,remain=0,program_crc=0;uint8_t found=0,match=0;
 for(uint32_t off=0;off<RIG_ACTIVE;off+=512){
  if(!RigRead(base+off,block))return 0;
  if(!off){
   remain=get32(block+8);program_crc=get32(block+0x14e);
   if(memcmp_P(block,PSTR("UZEBOX"),6)||block[6]!=1||block[7]||!remain||remain>61440||get32(block+0x195)!=RIG_TOTAL-RIG_ACTIVE)return 0;
  }else if(remain){
   uint16_t n=remain>512?512:(uint16_t)remain;
   pc=RigCrc(pc,block,n);remain-=n;
   for(uint16_t i=0;i<n;i++){
    uint8_t b=block[i];
    if(b==pgm_read_byte(PSTR("UZROMID1UNTEST00")+match)){if(++match==16){found=1;match=0;}}
    else match=(b=='U');
   }
  }
  c=RigCrc(c,block,512);RigProgress_P(PSTR("Verify"),(uint16_t)(off/512),121);
 }
 return !remain&&found&&~pc==program_crc&&~c==expected;
}
uint8_t RigInstall(void){
 if(journal()!=1||!image_crc(RIG_STAGE,wanted))return 0;
 for(uint32_t off=0;off<RIG_ACTIVE;off+=512){
  if(!RigRead(RIG_STAGE+off,block)||!RigWrite(off,block))return 0;
  RigProgress_P(PSTR("Install"),(uint16_t)(off/512),121);
 }
 if(!image_crc(0,wanted))return 0;
 memset(block,255,sizeof(block));
 if(!RigWrite(RIG_JOURNAL,block)||journal()!=0)return 0;
 rig_reboot=1;return 1;
}
static void complete(void){
 if(upload==6){
  uint32_t n=get32(block),off=get32(block+4),expected=get32(block+8);
  if(!n||n>RIG_FW_CAPACITY||(off&4095UL)||off>RIG_FW_CAPACITY-((n+4095UL)&~4095UL)){
   respond(400,"invalid firmware staging bounds");return;
  }
  memset(block,255,sizeof block);memcpy_P(block,PSTR("UNFWSTG1"),8);
  put32(block+8,n);put32(block+12,off);put32(block+16,expected);put32(block+20,0);
  put32(block+24,~RigCrc(UINT32_MAX,block,24));
  if(!RigWrite(RIG_FW_META,block)){respond(503,"staging journal failed");return;}
  respond(200,"firmware staging begun; ESP unchanged");return;
 }
 if(upload==5){
  if(~crc!=wanted){respond(422,"chunk CRC mismatch");return;}
  if(length%512){memset(block+length%512,255,512-length%512);
   if(!RigWrite(RIG_FIRMWARE+flash_offset+length-length%512,block)){respond(503,"chunk write failed");return;}}
  uint32_t verify=UINT32_MAX;
  for(uint32_t off=0;off<length;off+=512){
   if(!RigRead(RIG_FIRMWARE+flash_offset+off,block)){respond(503,"chunk readback failed");return;}
   verify=RigCrc(verify,block,length-off>512?512:(uint16_t)(length-off));
  }
  if(~verify!=wanted){respond(422,"chunk readback CRC mismatch");return;}
  if(!firmware_stage_meta()){respond(409,"staging journal unavailable");return;}
  if(flash_offset+length>get32(block+20))put32(block+20,flash_offset+length);
  put32(block+24,~RigCrc(UINT32_MAX,block,24));
  if(!RigWrite(RIG_FW_META,block)){respond(503,"chunk journal failed");return;}
  respond(200,"chunk verified; ESP unchanged");return;
 }
 if(upload==4){
  if(length!=9 || block[3]>127 || block[6]>15 || ((uint16_t)block[7]|((uint16_t)block[8]<<8))>2000){respond(400,"invalid fault settings");return;}
  memcpy(rig_fault_settings,block,9);state=3;
  if(!RigSchedule(RIG_SET_FAULTS))respond(409,"job running");else respond(202,"test-only fault settings queued");return;
 }
 if(upload==3){
  if(!RigSetWifi(block,(uint8_t)length))respond(400,"invalid Wi-Fi session settings");
  else respond(200,"Wi-Fi session settings held in volatile SPI RAM");
  return;
 }
 if(upload==2||upload==7){
  if(upload==2&&length%512){memset(block+length%512,255,512-length%512);if(!RigWrite(RIG_FIRMWARE+length-length%512,block)){respond(503,"firmware staging write failed");return;}}
  if(upload==2&&~crc!=wanted){respond(422,"firmware upload CRC mismatch");return;}
  uint32_t verify=UINT32_MAX;
  for(uint32_t off=0;off<length;off+=512){
   if(!RigRead(RIG_FIRMWARE+off,block)){respond(503,"firmware readback failed");return;}
   verify=RigCrc(verify,block,length-off>512?512:(uint16_t)(length-off));
  }
  if(~verify!=wanted){respond(422,"firmware readback CRC mismatch");return;}
  memset(block,255,sizeof(block));memcpy_P(block,PSTR("UNFW0001"),8);
  put32(block+8,length);put32(block+12,flash_offset);put32(block+16,wanted);put32(block+20,0);
  put32(block+24,~RigCrc(UINT32_MAX,block,24));
  if(!RigWrite(RIG_FW_META,block)||!RigFirmwarePending()){respond(503,"firmware journal failed");return;}
  uint32_t run=rig_result.run+1;memset(&rig_result,0,sizeof(rig_result));rig_result.run=run;
  rig_result.job=RIG_FLASH;rig_result.running=1;
  respond(202,"firmware staged; LAN goes offline while flashing");return;
 }
 if(~crc!=wanted||!image_crc(RIG_STAGE,wanted)){respond(422,"image CRC, target or header failed");return;}
 memset(block,255,sizeof(block));memcpy_P(block,PSTR("UNRIG001"),8);
 put32(block+8,wanted);put32(block+12,RIG_ACTIVE);put32(block+16,~RigCrc(UINT32_MAX,block,16));
 if(!RigWrite(RIG_JOURNAL,block)||journal()!=1){respond(503,"journal write failed; do not replace card");return;}
 rig_result.job=RIG_INSTALL;rig_result.running=1;
 respond(202,"verified; installing and rebooting");
}
static void headers_done(void){
 if(bad||origin){respond(400,"invalid or browser-origin request");return;}
 if(!post){
  if(length){respond(400,"GET body rejected");return;}
  if(!strcmp_P(route,PSTR("/v1/status"))||!strcmp_P(route,PSTR("/v1/results")))status();
#ifdef RIG_BENCH_VIDEO
  else if(!strcmp_P(route,PSTR("/v1/video"))){
#ifdef RIG_BENCH_INLINE
   snprintf_P((char*)block,sizeof block,PSTR("{\"requested\":%u,\"actual\":%u,\"held\":%u,\"pwm_min\":%u,\"pwm_max\":%u}"),rig_video_lines,RigVideo(0),rig_video_hold,rig_pwm_min,rig_pwm_max);
#else
   snprintf_P((char*)block,sizeof block,PSTR("{\"requested\":%u,\"actual\":%u,\"held\":%u}"),rig_video_lines,RigVideo(0),rig_video_hold);
#endif
   state=3;RigReply(200,(char*)block);
  }
#endif
  else if(!strcmp_P(route,PSTR("/v1/bulk-error"))){
   state=3;
   if(!RIG_UART_BULK_JOB(rig_result.job)||rig_result.passed){respond(409,"no failed bulk test");return;}
   snprintf_P((char*)block,sizeof block,PSTR("{\"stage\":%u,\"offset\":%lu,\"expected\":%u,\"actual\":%u,\"after_hex\":\"%08lx\"}"),(uint8_t)(rig_result.max_ticks>>24),(unsigned long)rig_result.min_ticks,(uint8_t)(rig_result.max_ticks>>8),(uint8_t)rig_result.max_ticks,(unsigned long)((rig_result.max_ticks>>24)==6?rig_result.crc:0));
   RigReply(200,(char*)block);
  }
  else if(!strcmp_P(route,PSTR("/v1/diagnostics"))){state=3;if(RigDiagnosticsJson((char*)block,sizeof(block)))RigReply(200,(char*)block);else respond(503,"diagnostics unavailable");}
  else if(!strcmp_P(route,PSTR("/v1/spi"))){state=3;if(RigSpiJson((char*)block,sizeof(block)))RigReply(200,(char*)block);else respond(503,"SPI test not run");}
  else if(!strncmp_P(route,PSTR("/v1/capture/"),12)){
   if(rig_result.running||!number(route+12,0,&flash_offset)||flash_offset>=320){respond(400,"invalid capture sector");return;}
   if(!RigRead(RIG_FIRMWARE+512+flash_offset*512,block)){respond(503,"capture read failed");return;}
   state=3;RigReplyBytes(200,block,512);
  }
  else if(!strcmp_P(route,PSTR("/v1/firmware/stage"))){
   if(!firmware_stage_meta()){respond(404,"no partial firmware stage");return;}
   snprintf_P((char*)block,sizeof block,PSTR("{\"size\":%lu,\"offset\":%lu,\"crc32\":\"%08lx\",\"next\":%lu}"),
     (unsigned long)get32(block+8),(unsigned long)get32(block+12),(unsigned long)get32(block+16),(unsigned long)get32(block+20));
   state=3;RigReply(200,(char*)block);
  }
#ifdef RIG_BENCH_READ_WINDOW
  else if(!strcmp_P(route,PSTR("/v1/bulk/window"))){
   snprintf_P((char*)block,sizeof block,PSTR("{\"maximum\":192,\"requested\":%u}"),rig_bulk_window);
   state=3;RigReply(200,(char*)block);
  }
#endif
#ifdef RIG_BENCH_FLOW
  else if(!strcmp_P(route,PSTR("/v1/flow"))){
   snprintf_P((char*)block,sizeof block,PSTR("{\"capacity\":31,\"pause_at\":4,\"peak_queued\":%u,\"stops\":%u,\"armed\":%u}"),rig_flow_peak,rig_flow_stops,uart_rx_pause_level);
   state=3;RigReply(200,(char*)block);
  }
#endif
#ifdef RIG_BENCH_GAME
  else if(!strcmp_P(route,PSTR("/v1/game"))){
   snprintf_P((char*)block,sizeof block,PSTR("{\"stage\":%u,\"status\":%u,\"local_mask\":%u,\"frames\":%u,\"pushes\":%u,\"waits\":%u,\"retries\":%u,\"credit\":%u,\"defer\":%u,\"delay\":%u}"),rig_game.stage,rig_game.status,rig_game.local,rig_game.frames,rig_game.pushes,rig_game.waits,rig_game.retries,rig_game.credit,rig_game_defer,rig_game_delay);
   state=3;RigReply(200,(char*)block);
  }
#endif
  else respond(404,"unknown endpoint");
  return;
 }
 if(!have_length){respond(411,"Content-Length required");return;}
#ifdef RIG_BENCH_GAME
 if(!strncmp_P(route,PSTR("/v1/game/policy/"),16)){
  if(length||strlen(route)!=19||route[16]<'0'||route[16]>'1'||route[17]!='/'||route[18]<'0'||route[18]>'8'){
   respond(400,"invalid game policy or body");return;
  }
  if(rig_result.running){respond(409,"job running");return;}
  rig_game_defer=route[16]-'0';rig_game_delay=route[18]-'0';respond(200,"game policy applied");return;
 }
#endif
#ifdef RIG_BENCH_READ_WINDOW
 if(!strncmp_P(route,PSTR("/v1/bulk/window/"),16)){
  if(length||!number(route+16,0,&flash_offset)||(flash_offset!=128&&flash_offset!=160&&flash_offset!=192)){respond(400,"invalid read window or body");return;}
  if(rig_result.running){respond(409,"job running");return;}
  rig_bulk_window=(uint8_t)flash_offset;respond(200,"read window applied");return;
 }
#endif
#ifdef RIG_BENCH_VIDEO
 if(!strncmp_P(route,PSTR("/v1/video/"),10)){
  if(length||!number(route+10,0,&flash_offset)||(flash_offset!=8&&flash_offset!=128
#ifdef RIG_BENCH_INLINE
   &&flash_offset!=224
#endif
  )){respond(400,"invalid video lines or body");return;}
  if(rig_result.running){respond(409,"job running");return;}
  RigVideo((uint8_t)flash_offset);respond(200,"video setting applied");return;
 }
#endif
 if(!strcmp_P(route,PSTR("/v1/firmware/begin"))){
  if(length!=12||rig_result.running||RigFirmwarePending()){respond(409,"idle rig and 12-byte staging descriptor required");return;}
  upload=6;state=2;return;
 }
 if(!strcmp_P(route,PSTR("/v1/firmware/chunk"))){
  if(rig_result.running||!length||length>4096||!have_crc||!have_offset||flash_offset%512||!firmware_stage_meta()){
   respond(400,"invalid firmware chunk");return;}
  uint32_t next=get32(block+20),size=get32(block+8);
  if(flash_offset>next||flash_offset>size||length>size-flash_offset||
     (flash_offset<next&&length>next-flash_offset)||
     (length%512&&flash_offset+length!=size)){
   respond(409,"noncontiguous firmware chunk");return;}
  upload=5;state=2;return;
 }
 if(!strcmp_P(route,PSTR("/v1/firmware/commit"))){
  if(length||rig_result.running||!firmware_stage_meta()||get32(block+20)!=get32(block+8)){
   respond(409,"complete staged image required");return;}
  length=get32(block+8);flash_offset=get32(block+12);wanted=get32(block+16);
  upload=7;complete();return;
 }
#ifdef RIG_BENCH_FAST
 if(!strcmp_P(route,PSTR("/v1/tests/bulk298295"))){
  if(length||rig_result.running){respond(400,"idle rig and empty bulk request required");return;}
  if(!RigSchedule(RIG_TEST_BULK_FAST))respond(409,"test running");
  else {respond(202,"bulk test queued; send pattern");}
  return;
 }
#endif
 if(!strcmp_P(route,PSTR("/v1/tests/bulk"))||!strcmp_P(route,PSTR("/v1/tests/bulk223722"))){
  if(length||rig_result.running){respond(400,"idle rig and empty bulk request required");return;}
  if(!RigSchedule(!strcmp_P(route,PSTR("/v1/tests/bulk"))?RIG_TEST_BULK:RIG_TEST_BULK_MATCHED))respond(409,"test running");
  else {respond(202,"bulk test queued; send pattern");}
  return;
 }
 if(!strcmp_P(route,PSTR("/v1/faults"))){
  if(length!=9||rig_result.running){respond(400,"idle rig and nine-byte fault settings required");return;}
  upload=4;state=2;return;
 }
 if(!strcmp_P(route,PSTR("/v1/wifi"))){
  if(rig_result.running){respond(409,"job running");return;}
  if(length<3||length>98){respond(400,"invalid Wi-Fi body size");return;}
  upload=3;state=2;return;
 }
 if(!strcmp_P(route,PSTR("/v1/firmware"))){
  if(rig_result.running||RigFirmwarePending()){respond(409,"job running or firmware retry pending");return;}
  if(!length||length>RIG_FW_CAPACITY||!have_crc||!have_offset||flash_offset%4096||
     flash_offset>RIG_FW_CAPACITY-((length+4095UL)&~4095UL)){
   respond(400,"invalid firmware size, sector offset or CRC");return;
  }
  memset(block,255,sizeof(block));
  if(!RigWrite(RIG_FW_META,block)){respond(503,"firmware storage unavailable");return;}
  upload=2;state=2;return;
 }
 if(!strcmp_P(route,PSTR("/v1/firmware/retry"))){
  if(length||rig_result.running||!RigFirmwarePending()){respond(409,"idle rig and pending firmware job required");return;}
  if(!RigSchedule(RIG_FLASH)){respond(409,"cannot retry firmware now");return;}
  respond(202,"retrying staged firmware; LAN goes offline");return;
 }
 if(!strcmp_P(route,PSTR("/v1/firmware/discard"))){
  if(length||rig_result.running){respond(409,"empty request and idle rig required");return;}
  memset(block,255,sizeof(block));
  if(!RigWrite(RIG_FW_META,block))respond(503,"firmware journal clear failed");
  else respond(200,"staged firmware forgotten; ESP flash unchanged");
  return;
 }
 if(!strcmp_P(route,PSTR("/v1/update"))){
  if(rig_result.running){respond(409,"test running");return;}
  if(length!=RIG_ACTIVE||!have_crc){respond(400,"send 61952 active bytes and X-Image-CRC32");return;}
  if(journal()!=0){respond(503,"update recovery required");return;}
  state=2;crc=UINT32_MAX;return;
 }
 if(length){respond(400,"test requests have no body");return;}
 uint8_t job=0;
 if(!strcmp_P(route,PSTR("/v1/tests/at")))job=RIG_TEST_AT;
 if(!strcmp_P(route,PSTR("/v1/tests/spi")))job=RIG_TEST_SPI;
 if(!strcmp_P(route,PSTR("/v1/tests/sd")))job=RIG_TEST_SD;
 if(!strcmp_P(route,PSTR("/v1/tests/diagnostics")))job=RIG_TEST_DIAGNOSTICS;
 if(!strcmp_P(route,PSTR("/v1/tests/uart")))job=RIG_TEST_UART;
 if(!strcmp_P(route,PSTR("/v1/tests/uart223722")))job=RIG_TEST_UART_MATCHED;
 if(!strcmp_P(route,PSTR("/v1/tests/uart230400")))job=RIG_TEST_UART_230400;
 if(!strcmp_P(route,PSTR("/v1/tests/uartbuffered")))job=RIG_TEST_UART_BUFFERED;
 if(!strcmp_P(route,PSTR("/v1/tests/uartbuffered223722")))job=RIG_TEST_UART_BUFFERED_MATCHED;
 if(!strcmp_P(route,PSTR("/v1/tests/uartbuffered230400")))job=RIG_TEST_UART_BUFFERED_230400;
#ifdef RIG_BENCH_ENDPOINT
 if(!strcmp_P(route,PSTR("/v1/tests/endpoint223722")))job=RIG_TEST_ENDPOINT;
#ifdef RIG_BENCH_FLOW
 if(!strcmp_P(route,PSTR("/v1/tests/flow223722")))job=RIG_TEST_FLOW;
#ifdef RIG_BENCH_GAME
 if(!strcmp_P(route,PSTR("/v1/tests/game223722")))job=RIG_TEST_GAME;
 if(!strcmp_P(route,PSTR("/v1/tests/gamepush223722")))job=RIG_TEST_GAME_PUSH;
#endif
#endif
#endif
 if(!job)respond(404,"unknown test");
 else if(!RigSchedule(job))respond(409,"test running");
 else respond(202,"test queued");
}
static void header_line(void){
 line[used]=0;
 if(!state){
  char *p=strchr(line,' '),*end=p?strchr(p+1,' '):0;
  if(!p||!end||end-p>32||strcmp_P(end,PSTR(" HTTP/1.1"))){respond(400,"invalid request line");return;}
  *p=0;*end=0;post=!strcmp_P(line,PSTR("POST"));
  if(!post&&strcmp_P(line,PSTR("GET"))){respond(405,"GET or POST only");return;}
  strcpy(route,p+1);state=1;return;
 }
 if(!used){headers_done();return;}
 if(!strchr(line,':')){bad=1;return;}
 if(key(line,"content-length")){if(have_length++||!number(value(),0,&length))bad=1;}
 if(key(line,"x-image-crc32")){if(have_crc++||!number(value(),1,&wanted))bad=1;}
 if(key(line,"x-flash-offset")){if(have_offset++||!number(value(),0,&flash_offset))bad=1;}
 if(key(line,"transfer-encoding")||key(line,"expect"))bad=1;
 if(key(line,"origin"))origin=1;
}
uint8_t __attribute__((noinline)) RigFeed(const uint8_t *data,uint8_t n){
 if(n)received_at=RigFrames();
 while(n--&&state<3){
  uint8_t c=*data++;
  if(state==2){
   block[body_at%512]=c;crc=RigCrc(crc,&c,1);body_at++;
   if(!(body_at%512)&&upload!=3&&!RigWrite(((upload==2||upload==5)?RIG_FIRMWARE:RIG_STAGE)+(upload==5?flash_offset:0)+body_at-512,block)){respond(503,"staging write failed");break;}
   if(body_at==length){complete();break;}
  }else{
   if(++header_bytes>1024){respond(431,"headers too large");break;}
   if(c=='\n'){header_line();used=0;}
   else if(c!='\r'){
    if(c<32||c>126||used>=sizeof(line)-1){respond(400,"invalid or long header");break;}
    line[used++]=(char)c;
   }
  }
 }
 return state==3;
}
