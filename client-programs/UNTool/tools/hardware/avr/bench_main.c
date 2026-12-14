/* Physical bench fixture, never part of the public UNTool binary.
 * Assets and private recovery area are appended to HWTEST.UZE by packrom.
 * EEPROM mailbox is written by the ISP while AVR reset is asserted.
 */
#include "uzebox.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "esp_tools.h"
#include "platform_spi.h"
#include "esp_hw.h"
#include "esp_rom.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "video_sync.h"
#include "ui_log.h"
#include "bench_rom.h"
#include "bench_md5.h"
#include "bench_assets.h"
#include <avr/io.h>
#include <avr/eeprom.h>
#include <string.h>
#include <stdio.h>
#ifndef BENCH_FILENAME
#define BENCH_FILENAME "HWTEST.UZE"
#endif
extern u8 vram[];
/* Render only the first 12 rows. Borrow the last 1032 VRAM bytes rather
 * than allocating another 1 KiB and exceeding SRAM's stack reserve. */
#define BUFFER (vram+12*SCREEN_TILES_H)
#define MAILBOX ((u8*)0x700)
static u32 chip[4],flash_id;
static u8 result_code,stage;
static u8 recovery_file_open;
static u8 reset_profile;
u8 bench_uart_idle_high;
static char line[70];
static u32 done_bytes;
static u8 restore_sectors[128];
static void eeprom_byte(u16 addr,u8 value){
 while(EECR&_BV(EEPE)){}
 EEAR=addr;EEDR=value;
 /* The build's assembler wrapper inserts the fresh-HSYNC fence before CLI.
  * Only EEMPE/EEPE's four-cycle authorization window is masked. */
 __asm__ __volatile__("cli\n\tsbi %0,%1\n\tsbi %0,%2\n\tsei"::
  "I"(_SFR_IO_ADDR(EECR)),"I"(EEMPE),"I"(EEPE):"memory");
}
extern u8 bench_sd_init_status;
extern u8 bench_sd_trace[65];
void BenchMountLog(u8 result){
 eeprom_byte(0x71b,result);eeprom_byte(0x790,bench_sd_init_status);
 eeprom_byte(0x791,SPCR);eeprom_byte(0x792,SPSR);
 for(u8 i=0;i<65;i++)eeprom_byte(0x7a0+i,bench_sd_trace[i]);
 eeprom_byte(0x7e8,DDRB);eeprom_byte(0x7e9,PORTB);eeprom_byte(0x7ea,PINB);
 eeprom_byte(0x7eb,DDRD);eeprom_byte(0x7ec,PORTD);eeprom_byte(0x7ed,PIND);
 eeprom_byte(0x7ee,DDRA);eeprom_byte(0x7ef,PORTA);eeprom_byte(0x7f0,PINA);
}
static void status(u8 phase,u8 result){
 stage=phase;result_code=result;
 for(u8 i=0;i<4;i++)eeprom_byte(0x710+i,(u8)(done_bytes>>(8*i)));
 eeprom_byte(0x715,result);eeprom_byte(0x714,phase);
 sprintf_P(line,PSTR("Stage %u  result %u  %lu KiB       "),phase,result,(unsigned long)(done_bytes>>10));
 UiPrint(2,8,line);
}
static u8 open_file(void){
 /* Preserve the file cursor so ascending seeks can reuse the current FAT
  * cluster. Reopening each 1 KiB block retraverses the entire chain. */
 if(recovery_file_open)return 1;
 if(!EspSdMount()){eeprom_byte(0x716,10);return 0;}
 if(!EspSdOpen(BENCH_FILENAME)){eeprom_byte(0x716,11);return 0;}
 if(!EspSdHasExactSize(BENCH_TOTAL)){
  u32 actual=EspSdFileSizeByRead(BENCH_FILENAME);for(u8 i=0;i<4;i++)eeprom_byte(0x71c+i,(u8)(actual>>(8*i)));
  eeprom_byte(0x716,12);return 0;
 }
 recovery_file_open=1;return 1;
}
static u8 read_at(u32 offset,u16 bytes){return open_file()&&EspSdSeek(offset)&&EspSdRead(BUFFER,bytes)==bytes;}
static u8 write_current(void){UINT n=0;return pf_write(BUFFER,512,&n)==FR_OK&&n==512&&pf_write(0,0,&n)==FR_OK;}
static u8 write_at(u32 offset){return open_file()&&EspSdSeek(offset)&&write_current();}
static u8 sd_digest(u32 offset,u32 bytes,u8 digest[16]){
 BenchMd5 m;u32 pos=0;u8 map=(offset==BENCH_BACKUP&&bytes==0x400000UL);
 if(map)memset(restore_sectors,0,sizeof(restore_sectors));
 bench_md5_init(&m);if(!open_file()||!EspSdSeek(offset))return 0;
 while(bytes){
  u16 n=bytes>512?512:bytes;if(EspSdRead(BUFFER,n)!=n)return 0;
  bench_md5_add(&m,BUFFER,n);
  if(map)for(u16 i=0;i<n;i++)if(BUFFER[i]!=0xff){u16 sector=pos>>12;restore_sectors[sector>>3]|=1u<<(sector&7);break;}
  bytes-=n;pos+=n;
  if(map&&!(pos&65535UL)){sprintf_P(line,PSTR("SD checksum %lu / 4096 KiB   "),(unsigned long)(pos>>10));UiPrint(2,6,line);}
 }
 bench_md5_end(&m,digest);return 1;
}
static u8 identify_chip(void){
 eeprom_byte(0x716,0);eeprom_byte(0x717,2);
 if(!EspRomFlashId(&flash_id)||((flash_id>>16)&255u)!=22){eeprom_byte(0x716,2);return 0;}
 eeprom_byte(0x717,3);
 for(u8 i=0;i<4;i++)if(!EspRomReadReg(0x3ff00050UL+4*i,chip+i))return 0;
 return 1;
}
static u8 boot_rom(void){
 if(reset_profile){
  eeprom_byte(0x793,255);eeprom_byte(0x797,0);eeprom_byte(0x717,1);
  if(!EspBootFlash()){eeprom_byte(0x716,1);return 0;}
  return identify_chip();
 }
 for(u8 attempt=0;attempt<2;attempt++){
 EspHwInit();DDRD|=_BV(PD3);WaitVsync(6);
 DDRA|=_BV(PA7);WaitVsync(attempt?180:90);
 EspUartReopen(74880UL);
 eeprom_byte(0x794,PINA);eeprom_byte(0x795,PIND);eeprom_byte(0x797,attempt);
 DDRD&=~_BV(PD3);
 /* Record only the public ROM boot-mode digit; never retain raw boot/UART
  * text. This distinguishes a strap/reset failure from protocol sync. */
 u8 matched=0,mode=255;
 for(u8 frame=0;frame<120;frame++){
  s16 value;while((value=EspUartGet())>=0){
   u8 c=(u8)value;
   if(matched==11){if(c>='0'&&c<='7')mode=c-'0';matched=0;}
   else if(c==pgm_read_byte(PSTR("boot mode:(")+matched))matched++;
   else matched=c=='b'?1:0;
  }
  WaitVsync(1);
 }
 eeprom_byte(0x793,mode);eeprom_byte(0x796,PINA);
 /* Keep the strap low throughout ROM/stub work, including unexpected resets.
  * Normal boot and the completion reset explicitly release it. */
 EspUartReopen(115200UL);eeprom_byte(0x717,1);
 if(!EspRomSync(115200UL)){eeprom_byte(0x716,1);continue;}
 return identify_chip();
 }
 return 0;
}
static u8 backup_info(u8 digest[16]){
 if(!read_at(BENCH_METADATA,512)||memcmp_P(BUFFER,PSTR("ESPBACK1"),8)||
   memcmp(BUFFER+8,chip,16)||memcmp(BUFFER+24,&flash_id,4))return 0;
 memcpy(digest,BUFFER+32,16);return 1;
}
static u8 backup(void){
 u8 expected[17],actual[16];BenchMd5 m;
 /* Never overwrite the only valid recovery image on a repeated run. */
 if(backup_info(expected)){
  /* A reusable file is safe only if it still represents this chip's current
   * complete flash, not merely a valid older configuration for the same chip. */
  if(!sd_digest(BENCH_BACKUP,0x400000UL,actual)||memcmp(actual,expected,16))return 0;
  if(!BenchStubStart(BUFFER)||!BenchFlashDigest(0,0x400000UL,actual))return 0;
  if(memcmp(actual,expected,16)){
   eeprom_byte(0x716,14);UiPrint_P(2,6,PSTR("ESP differs from saved backup; no install"));return 0;
  }
  return 1;
 }
 if(!BenchStubStart(BUFFER))return 0;
 status(2,0);
 /* Explicitly initialize SPI geometry before reading; no erase command. */
 if(!BenchReadStart(0,0x400000UL)||!open_file()||!EspSdSeek(BENCH_BACKUP))return 0;
 bench_md5_init(&m);
 for(u32 offset=0;offset<0x400000UL;offset+=128){
  u16 pos=(u16)offset&511u;
  if(!BenchReadPacket(BUFFER+pos,128))return 0;
  bench_md5_add(&m,BUFFER+pos,128);
  if(pos==384&&!write_current())return 0;
  BenchReadAck(offset+128);done_bytes=offset+128;
  if(!(done_bytes&65535UL))status(2,0);
 }
 if(!BenchReadPacket(expected,16))return 0;
 bench_md5_end(&m,actual);
 if(memcmp(actual,expected,16))return 0;
 status(3,0);
 /* Independently reread the SD bytes before committing the backup marker. */
 if(!sd_digest(BENCH_BACKUP,0x400000UL,actual)||memcmp(actual,expected,16))return 0;
 memset(BUFFER,0xff,512);memcpy_P(BUFFER,PSTR("ESPBACK1"),8);
 memcpy(BUFFER+8,chip,16);memcpy(BUFFER+24,&flash_id,4);memcpy(BUFFER+32,actual,16);
 if(!write_at(BENCH_METADATA)||!backup_info(expected)||memcmp(expected,actual,16))return 0;
 return 1;
}
/* The stock NonOS binary registers layout 5 even on a physical 4 MiB chip.
 * Support the first staged fixture's data without changing its backup area. */
static const u8 stock_boot_digest[16] PROGMEM={231,81,205,243,105,88,139,6,221,84,151,20,155,251,252,221};
static u32 stock_address(u32 address){
 if(address==0x3fc000UL)return 0x1fc000UL;
 if(address==0x3fe000UL)return 0x1fe000UL;
 return address;
}
static u8 write_range(u32 address,u32 offset,u32 bytes,u8 stock){
 if(!BenchFlashBeginLong(address,bytes))return 0;
 for(u32 pos=0;pos<bytes;pos+=1024){
  u16 n=bytes-pos>1024?1024:bytes-pos;
  if(!read_at(offset+pos,n))return 0;
  memset(BUFFER+n,0xff,1024-n);
  if(stock && !address && !pos)BUFFER[3]=0x50;
  if(!EspFlashBlock(BUFFER,1024,(u16)(pos/1024)))return 0;
  done_bytes+=n;if(!(pos&16383UL))status(stage,0);
 }
 return 1;
}
static u8 install_stock(u8 which){
 u8 expected[16],actual[16];
 if(!backup_info(expected)||!sd_digest(BENCH_BACKUP,0x400000UL,actual)||memcmp(actual,expected,16))return 0;
 /* Verify every source range against its pinned digest before the FIRST erase. */
 for(u8 i=0;i<BENCH_SEGMENT_COUNT;i++){
  const BenchSegment *s=bench_segments+i;BenchSegment item;memcpy_P(&item,s,sizeof(item));
  if(item.profile!=which)continue;
  if(!sd_digest(item.offset,item.bytes,actual)||memcmp(actual,item.digest,16))return 0;
 }
 status(4,0);done_bytes=0;
 for(u8 i=0;i<BENCH_SEGMENT_COUNT;i++){
  BenchSegment item;memcpy_P(&item,bench_segments+i,sizeof(item));if(item.profile!=which)continue;
  if(!write_range(stock_address(item.address),item.offset,item.bytes,1))return 0;
 }
 /* Reset back to ROM, load the read-only stub, and verify every written range. */
 status(5,0);if(!boot_rom())return 0;
 if(!BenchStubStart(BUFFER)){eeprom_byte(0x716,3);return 0;}
 for(u8 i=0;i<BENCH_SEGMENT_COUNT;i++){
  BenchSegment item;memcpy_P(&item,bench_segments+i,sizeof(item));if(item.profile!=which)continue;
  eeprom_byte(0x71a,i);
  if(!BenchFlashDigest(stock_address(item.address),item.bytes,actual)){eeprom_byte(0x716,4);return 0;}
  if(!item.address)memcpy_P(item.digest,stock_boot_digest,16);
  if(memcmp(actual,item.digest,16)){
   for(u8 n=0;n<16;n++){eeprom_byte(0x750+n,actual[n]);eeprom_byte(0x760+n,item.digest[n]);}
   eeprom_byte(0x716,5);return 0;
  }
 }
 EspHwResetNormal();return 1;
}
static u8 restore(void){
 u8 expected[16],actual[16];
 if(!backup_info(expected)||!sd_digest(BENCH_BACKUP,0x400000UL,actual)||memcmp(actual,expected,16))return 0;
 status(6,0);done_bytes=0;
 /* Erase the complete device, including sectors that must become FF.
  * Reuse the production installer's addressed-sector write strategy. */
 if(!BenchFlashBeginLong(0,0x400000UL))return 0;
 for(u16 sector=0;sector<1024;sector++)if(restore_sectors[sector>>3]&(1u<<(sector&7))){
  u32 offset=(u32)sector<<12;
  if(!write_range(offset,BENCH_BACKUP+offset,4096,0))return 0;
 }
 status(7,0);if(!boot_rom()||!BenchStubStart(BUFFER)||!BenchFlashDigest(0,0x400000UL,actual)||memcmp(actual,expected,16))return 0;
 done_bytes=0x400000UL;EspHwResetNormal();return 1;
}
#ifdef BENCH_LOCAL_STOCK_TEST
static u16 local_button(u16 mask){
 while(ReadJoypad(0)&mask)WaitVsync(1);
 u16 key;do{WaitVsync(1);key=ReadJoypad(0)&mask;}while(!key);
 while(ReadJoypad(0)&mask)WaitVsync(1);
 return key;
}
static void local_stock_test(void){
 for(;;){
  UiClear();UiPrint_P(2,1,PSTR("Stock ESP8266 AT 1.7.4 test - private backup"));
  UiPrint_P(2,3,PSTR("ISP must be disconnected; keep SD and power on"));
  UiPrint_P(2,4,PSTR("(A)[1] Prepare backup, then confirm stock install"));
  UiPrint_P(2,5,PSTR("(Y)[4] Restore backup  (X)[3] Read-only ROM probe"));
  UiPrint_P(2,6,PSTR("(B)[2] Load UN_TOOL.UZE"));
  u16 key=local_button(BTN_A|BTN_B|BTN_X|BTN_Y);
  if(key&BTN_B){
   recovery_file_open=0;EspHwResetNormal();
   if(!EspSdBootAt(0,0)){UiPrint_P(2,8,PSTR("UN_TOOL.UZE could not load; (A)[1] Continue"));local_button(BTN_A);}
   continue;
  }
  UiClear();UiPrint_P(2,1,PSTR("Stock AT test / full-flash recovery"));
  done_bytes=0;status(1,0);u8 ok=0,cancelled=0;
  if((key&BTN_X) || open_file()){
   if(boot_rom()){
    if(key&BTN_A){
     UiPrint_P(2,4,PSTR("Preparing and verifying current full-flash backup"));
     ok=backup();
     if(ok){
      EspHwResetNormal();
      UiClearRow(4);UiPrint_P(2,4,PSTR("Full 4 MiB backup verified on SD"));
      UiPrint_P(2,5,PSTR("Install stock 1.7.4? WiFi / TLS will be replaced"));
      UiPrint_P(2,6,PSTR("(A)[1] Flash stock  (B)[2] Cancel; keep current ESP"));
      if(local_button(BTN_A|BTN_B)&BTN_B){cancelled=1;ok=1;}
      else{
       UiClearRow(5);UiClearRow(6);
       ok=boot_rom()&&install_stock(1);
       if(ok){
        status(10,0);EspUartReopen(115200UL);
        ok=EspAtEnsureCommandMode()&&EspAtReadVersion()&&!strncmp_P(esp_at_version,PSTR("1.7.4"),5);
        if(ok){UiPrint_P(2,4,PSTR("Stock AT runtime verified at 115200"));UiPrint(2,5,esp_at_version);}
        else UiPrint_P(2,4,PSTR("Image verified; stock AT runtime check failed"));
       }
      }
     }
    }else if(key&BTN_Y){
     UiPrint_P(2,4,PSTR("Restore full ESP backup? Replaces current firmware"));
     UiPrint_P(2,5,PSTR("(A)[1] Restore  (B)[2] Cancel"));
     if(local_button(BTN_A|BTN_B)&BTN_B){cancelled=1;ok=1;}
     else{UiClearRow(4);UiClearRow(5);ok=restore();}
    }else{
     u8 digest[16];status(9,0);ok=BenchStubStart(BUFFER)&&BenchFlashDigest(0,4096,digest);
    }
   }
  }
  u8 failed=stage;status(ok?0x80:0xff,ok?1:failed);EspHwResetNormal();
  UiPrint_P(2,10,cancelled?PSTR("Cancelled; ESP flash unchanged - (A)[1] Menu"):ok?PSTR("Complete - (A)[1] Menu; (B)[2] Load UNTool"):PSTR("Stopped; keep recovery file - (A)[1] Menu"));
  if(local_button(ok&&!cancelled?BTN_A|BTN_B:BTN_A)&BTN_B){
   recovery_file_open=0;
   if(!EspSdBootAt(0,0)){UiPrint_P(2,10,PSTR("Could not load UN_TOOL.UZE - (A)[1] Menu"));local_button(BTN_A);}
  }
 }
}
#endif
int __attribute__((section(".text"))) main(void){
 EspUartInit();EspHwInit();EspSpiDeselect();EspCfgDefaults();VideoSyncSetRendering(20,12*8);VideoSyncSetCallback(0);UiClear();
#ifdef BENCH_LOCAL_STOCK_TEST
 local_stock_test();
#endif
 UiPrint_P(2,1,PSTR("UzeNet hardware bench - private recovery data"));
 UiPrint_P(2,3,PSTR("Keep power and SD connected during operations"));
 u8 command[12];eeprom_read_block(command,MAILBOX,sizeof(command));
 reset_profile=command[10]==1;
 bench_uart_idle_high=command[11]==1;
 if(memcmp_P(command,PSTR("UZBENCH"),7)||command[7]<1||command[7]>6||(u8)(command[7]^command[8])!=255||command[9]!=0xa7){
  /* An unarmed/local button must never erase or restore flash. */
  UiPrint_P(2,8,PSTR("Read-only bench: (A)[1] ROM probe"));
  while(ReadJoypad(0)&BTN_A)WaitVsync(1);
  while(!(ReadJoypad(0)&BTN_A))WaitVsync(1);
  command[7]=5;reset_profile=bench_uart_idle_high=0;
 }
 eeprom_byte(0x707,0);
 eeprom_byte(0x798,reset_profile);
 eeprom_byte(0x799,bench_uart_idle_high);
 status(1,0);
 u8 ok=0;
 if((command[7]>=5||open_file())&&boot_rom()){
  for(u8 i=0;i<4;i++)eeprom_byte(0x720+i,(u8)(flash_id>>(8*i)));
  for(u8 i=0;i<16;i++)eeprom_byte(0x724+i,((u8*)chip)[i]);
  if(command[7]==1)ok=backup();
  else if(command[7]==2||command[7]==3)ok=install_stock(command[7]-1);
  else if(command[7]==4)ok=restore();
  else{
   u8 digest[16];status(9,0);
   ok=BenchStubStart(BUFFER)&&BenchFlashDigest(0,command[7]==6?0x400000UL:4096UL,digest);
   if(ok)for(u8 i=0;i<16;i++)eeprom_byte(0x734+i,digest[i]);
   if(ok && command[7]==6)done_bytes=0x400000UL;
   EspHwResetNormal();
  }
 }
 u8 failed_stage=stage;eeprom_byte(0x718,EspRomLastStatus());eeprom_byte(0x719,EspRomLastError());status(ok?0x80:0xff,ok?1:failed_stage);
 UiPrint_P(2,10,ok?PSTR("Complete - host may read results"):PSTR("Stopped - inspect stage; recovery image kept"));
 /* A 0.5 s reset pulse is distinct from the 2-frame ROM-entry reset.
  * Keep GPIO0 released so completion always returns to normal boot. */
 EspHwInit();DDRD|=_BV(PD3);WaitVsync(30);DDRD&=~_BV(PD3);
 for(;;)WaitVsync(1);
}
