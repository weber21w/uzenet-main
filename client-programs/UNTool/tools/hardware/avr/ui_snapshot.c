/* Instrumentation only: retain the production screen/installer paths and
 * snapshot their stable result instead of waiting for a physical keypress. */
#include "ui_snapshot.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "esp_recovery.h"
#include "esp_hw.h"
#include "untool_version.h"
#include "video_sync.h"
#include <avr/io.h>
#include <avr/eeprom.h>
#include <string.h>
extern u8 vram[];
static void byte_write(u16 address,u8 value){
 while(EECR&_BV(EEPE)){}
 EEAR=address;EEDR=value;
 __asm__ __volatile__("cli\n\tsbi %0,%1\n\tsbi %0,%2\n\tsei"::
  "I"(_SFR_IO_ADDR(EECR)),"I"(EEMPE),"I"(EEPE):"memory");
}
void BenchStart(void){
 EspHwInit();
 VideoSyncSetRendering(20,192);VideoSyncSetCallback(0);
 if(eeprom_read_byte((u8*)2047)!=0xa5)for(;;)WaitVsync(1);
 byte_write(2047,0);
}
u16 BenchConfirm(void){return BTN_A;}
u16 BenchCancelAB(void){return BTN_B;}
u8 BenchHelpDisabled(void){return 0;}
void BenchSnapshot(void){
 u8 meta[64]={0};u16 crc=0xffff;
 for(u16 i=0;i<23*SCREEN_TILES_H;i++){
  u8 c=vram[i];byte_write(i,c);crc^=(u16)c<<8;
  for(u8 b=0;b<8;b++)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;
 }
 memcpy_P(meta,PSTR("UZSNAP01"),8);meta[8]=BENCH_UI_KIND;
 memcpy(meta+9,&g_cfg.at_baud,4);memcpy(meta+13,esp_at_version,32);
 u32 build=UNTOOL_BUILD;memcpy(meta+45,&build,4);
 meta[49]=esp_recovery_report.layout;meta[50]=esp_recovery_report.id_read;
 meta[51]=esp_recovery_report.erase_sent;meta[52]=esp_recovery_report.erase_acked;
 meta[53]=esp_recovery_report.data_sent;meta[54]=esp_recovery_report.stage;
 memcpy(meta+55,&esp_recovery_report.blocks_acked,2);memcpy(meta+57,&crc,2);
 u16 size=23*SCREEN_TILES_H;memcpy(meta+59,&size,2);
 for(u8 i=0;i<64;i++)byte_write(1984+i,meta[i]);
 EspHwInit();DDRD|=_BV(PD3);WaitVsync(30);DDRD&=~_BV(PD3);
 for(;;)WaitVsync(1);
}
