#include "untool_version.h"
#include "serial_dump.h"
#include "esp_target.h"
#include "update.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "esp_tools.h"
#include "esp_validate.h"
#include "uzenet_config.h"
#include "uzenet_ca.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "spiram.h"
#include "esp_mode.h"
#include <string.h>
#include <stdio.h>

#define IMAGE ESP_FW_ACTIVE_UZE_BYTES
#define STAGE ESP_FW_UPDATE_OFFSET
#define JOURNAL ESP_FW_JOURNAL_OFFSET
#define TOTAL ESP_FW_TOTAL_UZE_BYTES
#define TARGET "UN_TOOL.UZE"
#define WINDOW 16384u
static u8 *sector, *frame;
static u32 build, expected;
static u8 linked,held,touched;
static PGM_P failure;
static u32 received_bytes,written_bytes;
static const char* last_stage;
static void update_stage(const char* text){last_stage=text;UiProgressUpdate(text);}
static u16 keepalive;

static u32 rd32(const u8 *p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void wr32(u8 *p,u32 v){for(u8 n=0;n<4;n++){p[n]=(u8)v;v>>=8;}}
static const u32 crc_table[16] PROGMEM={
 0,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
 0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL};
static u32 crc_add(u32 c,const u8 *p,u16 n){while(n--){c^=*p++;c=(c>>4)^pgm_read_dword(crc_table+(c&15));c=(c>>4)^pgm_read_dword(crc_table+(c&15));}return c;}
static u16 update_ticks(void){
 u16 value;
 /* ISR updates two bytes separately; retry torn reads without masking HSYNC. */
 do{value=GetVsyncCounter();}while(value!=GetVsyncCounter());
 return value;
}
static u8 failed(PGM_P reason){failure=reason;return 0;}
static void tick(void){
 if(linked && (u16)(update_ticks()-keepalive)>=180){EspUartPut(0x37);keepalive=update_ticks();}
}
static u8 open_size(const char *name,u32 size){return EspSdOpen(name)&&EspSdHasExactSize(size);}
static u8 write_current(void){
 UINT n=0;
 return pf_write(sector,512,&n)==FR_OK&&n==512&&pf_write(0,0,&n)==FR_OK;
}
static u8 write_sector(u32 offset){
 return open_size(TARGET,TOTAL)&&EspSdSeek(offset)&&write_current();
}
static u8 read_sector(u32 offset){
 return open_size(TARGET,TOTAL)&&EspSdSeek(offset)&&EspSdRead(sector,512)==512;
}
static u8 header_ok(void){
 return !memcmp_P(sector,PSTR("UZEBOX"),6)&&sector[6]==1&&sector[7]==0&&rd32(sector+8)>0&&rd32(sector+8)<=61440UL&&
        rd32(sector+0x195)==ESP_FW_APPENDED_BYTES;
}
/* Published releases have an erased staging area and journal. */
static u32 release_crc(u32 crc){
 memset(sector,0xff,512);
 for(u32 offset=IMAGE;offset<TOTAL;offset+=512){crc=crc_add(crc,sector,512);tick();}
 return ~crc;
}
static u8 file_crc(u32 base,u32 *out){
 u32 crc=~(u32)0,program_crc=~(u32)0,program_expected=0,remaining=0;
 if(!open_size(TARGET,TOTAL)||!EspSdSeek(base)) return 0;
 for(u32 offset=0;offset<IMAGE;offset+=512){
  if(EspSdRead(sector,512)!=512 || (!offset&&!header_ok())) return 0;
  if(!offset){remaining=rd32(sector+8);program_expected=rd32(sector+0x14e);}
  else if(remaining){
   u16 count=remaining>512?512:(u16)remaining;
   program_crc=crc_add(program_crc,sector,count);remaining-=count;
  }
  crc=crc_add(crc,sector,512);tick();
  if(!(offset&16383UL)) UiProgressStats((u16)(offset>>10),(u16)(IMAGE>>10));
 }
 *out=release_crc(crc);return !remaining && ~program_crc==program_expected;
}
/* The footer is committed and read back before touching the target. */
static u8 journal_read(void){
 if(!read_sector(JOURNAL)) return 2;
 if(memcmp_P(sector,PSTR("UNUPD002"),8)||rd32(sector+16)!=IMAGE||rd32(sector+20)!=~crc_add(~(u32)0,sector,20)) return 0;
 build=rd32(sector+8);expected=rd32(sector+12);return build!=0;
}
/* Reads the journal into the progress workspace (hidden screen rows), as
 * UpdateRun does, rather than a 512-byte sector on the stack. */
u8 UpdatePending(void){
 UiProgressBegin();sector=UiProgressWorkspace();
 u8 pending=journal_read()==1;
 UiProgressEnd();
 return pending;
}
static u8 journal_store(void){
 memset(sector,0xff,512);memcpy_P(sector,PSTR("UNUPD002"),8);
 wr32(sector+8,build);wr32(sector+12,expected);wr32(sector+16,IMAGE);
 wr32(sector+20,~crc_add(~(u32)0,sector,20));
 u32 wanted_build=build,wanted_crc=expected;
 return write_sector(JOURNAL)&&journal_read()==1&&build==wanted_build&&expected==wanted_crc;
}
static u8 commit(void){
 u32 crc;
 if(journal_read()!=1) return 0;
 update_stage("Verify staged update");
 if(!file_crc(STAGE,&crc)||crc!=expected) return 0;
 if(!open_size(TARGET,TOTAL)) return 0;
 update_stage("Install verified update");
 for(u32 offset=0;offset<IMAGE;offset+=WINDOW){
  u16 count=IMAGE-offset>WINDOW?WINDOW:(u16)(IMAGE-offset);
  if(!open_size(TARGET,TOTAL)||!EspSdSeek(STAGE+offset))return 0;
  for(u16 pos=0;pos<count;pos+=512){
   if(EspSdRead(sector,512)!=512)return 0;
   SpiRamWriteFrom(0,pos,sector,512);
  }
  if(!open_size(TARGET,TOTAL)||!EspSdSeek(offset))return 0;
  for(u16 pos=0;pos<count;pos+=512){
   SpiRamReadInto(0,pos,sector,512);
   if(!write_current())return 0;
  }
  UiProgressStats((u16)(offset>>10),(u16)(IMAGE>>10));
 }
 update_stage("Verify installed update");
 if(!file_crc(0,&crc)||crc!=expected) return 0;
 memset(sector,0xff,512);
 return write_sector(JOURNAL);
}
static s16 byte(u16 start,u16 timeout){
 while((u16)(update_ticks()-start)<timeout){s16 c=EspUartGet();if(c>=0)return c;tick();}
 return -1;
}
static u8 wait_byte(u8 wanted,u16 timeout){
 u16 start=update_ticks();s16 c;
 while((c=byte(start,timeout))>=0)if(c==wanted){ESP_MODE(ESP_MODE_TUNNEL);return 1;}
 return 0;
}
static u8 send(u8 n){
 u16 start=update_ticks();
 while(held){
  s16 c=byte(start,600);
  if(c==0xfe)held=0;
  else if(c!=0xff&&c!=0x38)return 0;
 }
 EspUartPut(0xf5);EspUartPut(n);for(u8 i=0;i<n;i++)EspUartPut(frame[i]);return EspUartDrain(120);
}
static u8 receive(void){
 u16 start=update_ticks();
 for(;;){
  s16 c=byte(start,600);if(c<0)return failed(PSTR("UART reply timeout"));
  if(c==0xff){held=1;continue;}if(c==0xfe){held=0;continue;}if(c==0x38)continue;
  if(c<0xf0||c>0xfd)return failed(PSTR("Unexpected UART byte"));
  u8 channel=(u8)c; s16 n=byte(start,600);if(n<0)return failed(PSTR("UART frame timeout"));
  for(u16 i=0;i<(u16)n;i++){c=byte(start,600);if(c<0)return failed(PSTR("UART frame timeout"));if(channel==0xf5 && i<80)frame[i]=(u8)c;}
  if(channel==0xf5)return n<=80?(u8)n:failed(PSTR("UART frame too large"));
 }
}
/* connect() runs in steps with their own frames, so the AT result, the CA
 * installer and the command buffer are not all on the stack under the TLS
 * connect (the console's deepest chain). */
static u8 __attribute__((noinline)) run_two_P(PGM_P a,PGM_P b,PGM_P c){
 EspAtResult r;
 if(!EspAtRun_P(a,120,&r))return 0;
 if(b && !EspAtRun_P(b,120,&r))return 0;
 return !c || EspAtRun_P(c,120,&r);
}
static u8 __attribute__((noinline)) close_socket(void){
 EspAtResult r;(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&r);return 1;
}
static u8 __attribute__((noinline)) connect_setup(void){
 u32 ca_size=0;
 if(!run_two_P(PSTR("AT+SYSSTORE=0"),0,0))return 0;
 close_socket();
 /* Public server trust roots are bundled with UNTool. No client certificate,
  * account, guest registration, or persistent transport change is needed. */
 if(UzenetCaValidate(UZENET_CA_PATH,&ca_size)!=UZCA_OK ||
    UzenetCaInstall(UZENET_CA_PATH,(u16)ca_size,0)!=UZCA_OK)return 0;
 return run_two_P(PSTR("AT+CIPMUX=0"),PSTR("AT+CIPMODE=1"),PSTR("AT+CIPSSLCCONF=2,0,0"));
}
/* Longest: AT+CIPSSLCSNI with a 29-character host, 47 bytes. */
static u8 __attribute__((noinline)) connect_names(const char* host){
 EspAtResult r;char cmd[48];
 sprintf_P(cmd,PSTR("AT+CIPSSLCCN=\"%s\""),host);if(!EspAtRun(cmd,120,&r))return 0;
 sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);return EspAtRun(cmd,120,&r);
}
/* After the TLS connect: raise the UART rate and open the tool channel. */
static u8 __attribute__((noinline)) connect_finish(void){
 EspAtResult r;
 EspUartWrite_P(PSTR("AT+UART_CUR=115200,8,1,0,0\r\n"));if(!EspUartDrain(120))return 0;
 WaitVsync(10);EspUartReopen(115200);g_cfg.at_baud=115200;
 if(!EspAtRun_P(PSTR("AT"),120,&r))return 0;
 EspUartFlushRx();EspUartWrite_P(PSTR("AT+CIPSEND\r\n"));if(!EspUartDrain(120)||!wait_byte('>',120))return 0;
 EspUartWrite_P(PSTR("UZTOOL1 " ESP_UPDATE_ID "\n"));
 if(!EspUartDrain(120))return 0;
 static const char ready[] PROGMEM="UZTOOL1 OK\n";
 u16 start=update_ticks();
 for(u8 i=0;i<sizeof(ready)-1;i++)if(byte(start,600)!=pgm_read_byte(ready+i))return 0;
 linked=1;keepalive=update_ticks();return 1;
}
/* The host name is needed only from here; connect_setup runs without it. */
static u8 __attribute__((noinline)) connect_tls(void){
 char host[UZENET_HOST_BYTES];
 if(!UzenetConfigLoadHost(host))strcpy_P(host,PSTR("uzenet.us"));
 if(!connect_names(host))return 0;
 return EspAtConnectTls(host,34568,1800)||EspAtConnectTls(host,34569,1800);
}
static u8 connect(void){
 linked=0;held=0;
 if(!EspAtEnsureCommandMode())return 0;
 touched=1;
 return connect_setup() && connect_tls() && connect_finish();
}
static u8 restore_link(void){
 linked=0;
 if(!touched)return 1;
 touched=0;
 if(!EspAtEnsureCommandMode())return 0;
 EspUartWrite_P(PSTR("AT+RST\r\n"));
 if(!EspUartDrain(120))return 0;
 WaitVsync(180);EspUartReopen(9600);g_cfg.at_baud=9600;
 return 1;
}
static u8 catalog(void){
 u8 found=0;frame[0]=2;if(!send(1))return 0;
 for(u16 entries=0;entries<1024;entries++){
  u8 n=receive();if(!n)return 0;
  if(frame[0]=='L')return found;
  if(frame[0]=='S'&&n>1&&frame[1]==1)return 0;
  if(frame[0]!='E')continue;
  u8 base=0;
  if(n>=26&&!memcmp_P(frame+4,PSTR(ESP_UPDATE_ID),8))base=4;
  else if(n>=25&&!memcmp_P(frame+3,PSTR(ESP_UPDATE_ID),8))base=3;
  if(!base)continue;
  if(found||frame[base+20]!=11||frame[base+21]>32||n!=base+22+frame[base+20]+frame[base+21]||
     memcmp_P(frame+base+22,PSTR("UN_TOOL.UZE"),11)||rd32(frame+base+12)!=TOTAL)return 0;
  build=rd32(frame+base+8);expected=rd32(frame+base+16);found=build!=0;
 }
 return 0;
}
static u8 download(void){
 u32 offset=0,crc=~(u32)0;received_bytes=written_bytes=0;
 while(offset<IMAGE){
  u16 window=IMAGE-offset>WINDOW?WINDOW:(u16)(IMAGE-offset),got=0;
  frame[0]=3;memcpy_P(frame+1,PSTR(ESP_UPDATE_ID),8);wr32(frame+9,build);wr32(frame+13,offset);
  wr32(frame+17,window);wr32(frame+21,6000);if(!send(25))return failed(PSTR("GET send failed"));
  u16 started=update_ticks();
  for(;;){
   if((u16)(update_ticks()-started)>=1800)return failed(PSTR("Download window timeout"));
   u8 n=receive();if(!n)return 0;
   if(frame[0]=='D'){
    if(n<6)return failed(PSTR("Short data frame"));
    u8 count=frame[5];if(!count||count>64||n!=6+count||rd32(frame+1)!=offset+got||count>window-got)return failed(PSTR("Data offset/length mismatch"));
    SpiRamWriteFrom(0,got,frame+6,count);crc=crc_add(crc,frame+6,count);got+=count;received_bytes+=count;
   }else if(frame[0]=='W'){
    if(n!=5||got!=window||rd32(frame+1)!=offset+got||offset+got>IMAGE)return failed(PSTR("Window end mismatch"));
    break;
   }else if(frame[0]=='S'&&n>1&&frame[1]==1)return failed(PSTR("Server rejected download"));
  }
  if(!open_size(TARGET,TOTAL)||!EspSdSeek(STAGE+offset))return failed(PSTR("SD staging seek failed"));
  for(u16 pos=0;pos<window;pos+=512){
   SpiRamReadInto(0,pos,sector,512);
   if(!offset&&!pos&&!header_ok())return failed(PSTR("Downloaded header invalid"));
   if(!write_current())return failed(PSTR("SD staging write failed"));
   written_bytes+=512;
   tick();
  }
  offset+=window;UiProgressStats((u16)(offset>>10),(u16)(IMAGE>>10));
 }
 return release_crc(crc)==expected?1:failed(PSTR("Download CRC mismatch"));
}
/* Message lines have their own frames, keeping 40 bytes off UpdateRun's
 * frame, which is live under both TLS connects. */
static void __attribute__((noinline)) log_build(void){
 char text[40];sprintf_P(text,PSTR("Server build: %lu"),(unsigned long)build);UiLogAdd(text);
}
static void __attribute__((noinline)) log_installed(void){
 char text[40];sprintf_P(text,PSTR("Installed build: %lu"),(unsigned long)UNTOOL_BUILD);UiLogAdd(text);
 if(build==UNTOOL_BUILD)UI_LOG_ADD("Same build, different file (test copy?)");
 else UI_LOG_ADD("Installed build is newer than server");
 UI_LOG_ADD("(A)[1] replace with server copy  (B)[2] keep installed");
}
static void __attribute__((noinline)) log_bytes(void){
 char text[40];sprintf_P(text,PSTR("RX %lu / SD %lu bytes"),(unsigned long)received_bytes,(unsigned long)written_bytes);UiLogAdd(text);
}
void UpdateRun(u8 recovery){
retry:;
 u8 done=0,active=0;u32 crc;
 failure=0;received_bytes=written_bytes=0;
 UiProgressBegin();sector=UiProgressWorkspace();frame=sector+512;linked=0;touched=0;
 update_stage("Check update journal");
 u8 pending=journal_read();
 if(pending==2){active=recovery;goto finish;}
 if(pending==1){active=1;if(SerialDumpRamInit())done=commit();goto finish;}
 if(recovery){done=3;goto finish;}
 update_stage("Check update storage");
 if(!open_size(TARGET,TOTAL))goto finish;
 if(!SerialDumpRamInit())goto finish;
 update_stage("Connect to UzeNet");
 if(!connect())goto finish;
 update_stage("Read official catalog");
 if(!catalog())goto finish;
 update_stage("Check installed version");
 if(!file_crc(0,&crc))goto finish;
 if(crc==expected){done=2;goto finish;}
 UiProgressEnd();UI_LOG_CLEAR("UNTool update");
 log_build();
 /* A test or newer build on the card is not replaced by accident. */
 if(build<=UNTOOL_BUILD){
  log_installed();
 }else
 UI_LOG_ADD("(A)[1] download/install  (B)[2] cancel");
 if(InputChooseAB()&BTN_B){done=3;goto finish;}
 UiProgressBegin();sector=UiProgressWorkspace();frame=sector+512;
 update_stage("Reconnect for download");
 if(!connect())goto finish;
 update_stage("Download UNTool");
 if(!download())goto finish;
 update_stage("Verify staged update");
 if(!file_crc(STAGE,&crc)||crc!=expected)goto finish;
 linked=0;(void)EspAtExitPassthrough();
 if(!journal_store())goto finish;
 active=1;done=commit();
finish:;
 u8 restored=restore_link();
 UiProgressEnd();
 if(done==1){EspToolLaunch(ESP_TOOL_RETURN);}
 UI_LOG_CLEAR("UNTool update");
 if(done==2)UI_LOG_ADD("Already current");
 else if(done==1)UI_LOG_ADD("Installed; could not boot new file");
 else if(done==3)UI_LOG_ADD("Update cancelled");
 else if(active)UI_LOG_ADD("Install interrupted: A to retry");
 else UI_LOG_ADD("Update failed; installed file kept");
 if(!restored)UI_LOG_ADD("ESP link: reset module before use");
 if(!done&&!active){
  UiLogAdd(last_stage);
  if(failure)UiLogAdd_P(failure);
  log_bytes();
 }
 UiLogWait();
 /* An active journal owns the target until recovery has verified it. */
 if(active&&!done)goto retry;
}
