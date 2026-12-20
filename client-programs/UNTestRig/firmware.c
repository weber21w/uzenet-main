#include "hardware.h"
#include "esp_rom.h"
#include "platform_uart.h"
#include <uzebox.h>
#include <spiram.h>
#include <avr/io.h>
#include <string.h>

static void reset(uint8_t rom){
 /* Open drain: the board's 3.3 V pull-ups provide the high level. */
 DDRA&=~_BV(PA7);PORTA&=~_BV(PA7);DDRD&=~_BV(PD3);PORTD&=~_BV(PD3);
 DDRD|=_BV(PD3);if(rom)DDRA|=_BV(PA7);
 WaitVsync(2);DDRD&=~_BV(PD3);WaitVsync(120);DDRA&=~_BV(PA7);
}
uint8_t RigFlashFirmware(void){
 uint32_t size,offset,expected,crc=UINT32_MAX,id;
 uint8_t *data=RigWorkspace();
 rig_result.flash_phase=1;
 if(!RigFirmwareInfo(&size,&offset,&expected)||!SpiRamInit())return 0;
 RigProgress("Verify experimental firmware",0,(uint16_t)((size+1023)/1024));
 for(uint32_t pos=0;pos<size;pos+=512){
  if(!RigRead(RIG_FIRMWARE+pos,data))return 0;
  crc=RigCrc(crc,data,size-pos>512?512:(uint16_t)(size-pos));
 }
 if(~crc!=expected)return 0;
 rig_result.flash_phase=2;RigProgress("ESP8266 ROM sync",0,1);reset(1);EspUartReopen(115200);
 if(!EspRomSync(115200))goto failed;
 rig_result.flash_phase=3;if(!EspRomFlashId(&id))goto failed;
 uint8_t exponent=(uint8_t)(id>>16);
 rig_result.flash_phase=4;if(exponent<19||exponent>22)goto failed;
 uint32_t capacity=1UL<<exponent,span=(size+4095UL)&~4095UL;
 if(span>capacity||offset>capacity-span)goto failed;
 rig_result.flash_phase=5;
 RigProgress("Erase experimental range",0,(uint16_t)(span/1024));
 if(!EspFlashBegin(offset,size))goto failed;
 rig_result.flash_phase=6;
 for(uint32_t pos=0;pos<size;pos+=1024){
  uint16_t count=size-pos>1024?1024:(uint16_t)(size-pos);
  for(uint16_t half=0;half<count;half+=512){
   uint16_t n=count-half>512?512:count-half;
   if(!RigRead(RIG_FIRMWARE+pos+half,data))goto failed;
   SpiRamWriteFrom(0,half,data,n);
  }
  uint8_t retry;
  for(retry=0;retry<3;retry++)if(EspFlashBlockFromSpi(0,0,count,(uint16_t)(pos/1024)))break;
  if(retry==3)goto failed;
  rig_result.bytes=pos+count;
  RigProgress("Flash KiB (ROM ACK)",(uint16_t)((pos+count+1023)/1024),(uint16_t)((size+1023)/1024));
 }
 /* GPIO reset resamples the boot strap; bare ROM FLASH_END is not required. */
 rig_result.flash_phase=7;if(!RigFirmwareDone())goto failed;
 rig_result.flash_phase=8;RigProgress("Boot experimental firmware",0,1);reset(0);return 1;
failed:
 reset(0);return 0;
}
