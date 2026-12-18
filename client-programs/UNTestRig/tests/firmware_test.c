#include "hardware.h"
#include "esp_rom.h"
#include <uzebox.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
uint8_t PORTA,DDRA,PORTD,DDRD;
RigResult rig_result;
static uint8_t image[8192],workspace[512],ram[1024];
static uint32_t size=1267,offset=0,flash_id=0x140000,expected;
static unsigned begins,blocks,completed,fail_block;
uint32_t RigCrc(uint32_t c,const uint8_t *p,uint16_t n){while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320UL:0);}return c;}
uint8_t RigFirmwareInfo(uint32_t *n,uint32_t *off,uint32_t *crc){*n=size;*off=offset;*crc=expected;return 1;}
uint8_t RigFirmwareDone(void){completed++;return 1;}
uint8_t *RigWorkspace(void){return workspace;}
uint8_t RigRead(uint32_t off,uint8_t *data){assert(off>=RIG_FIRMWARE&&off-RIG_FIRMWARE<sizeof(image));memcpy(data,image+off-RIG_FIRMWARE,512);return 1;}
void RigProgress(const char *text,uint16_t a,uint16_t b){(void)text;(void)a;(void)b;}
void WaitVsync(int n){(void)n;}
void EspUartReopen(uint32_t baud){assert(baud==115200);}
uint8_t SpiRamInit(void){return 1;}
void SpiRamWriteFrom(uint8_t bank,uint16_t address,void *data,uint16_t n){assert(!bank&&address+n<=1024);memcpy(ram+address,data,n);}
uint8_t EspRomSync(uint32_t baud){assert(baud==115200);return 1;}
uint8_t EspRomFlashId(uint32_t *id){*id=flash_id;return 1;}
uint8_t EspFlashBegin(uint32_t off,uint32_t n){assert(off==offset&&n==size);begins++;return 1;}
uint8_t EspFlashBlockFromSpi(uint8_t bank,uint16_t address,uint16_t count,uint16_t sequence){
 assert(!bank&&!address&&count<=1024&&sequence==blocks);
 if(fail_block)return 0;
 assert(!memcmp(ram,image+(uint32_t)sequence*1024,count));blocks++;return 1;
}
static void reset(void){begins=blocks=completed=fail_block=0;offset=0;size=1267;flash_id=0x140000;expected=~RigCrc(UINT32_MAX,image,(uint16_t)size);}
int main(void){
 for(unsigned i=0;i<sizeof(image);i++)image[i]=(uint8_t)(i*17);
 reset();assert(RigFlashFirmware()&&begins==1&&blocks==2&&completed==1);assert(!(DDRA&(1<<7))&&!(DDRD&(1<<3)));
 reset();expected^=1;assert(!RigFlashFirmware()&&!begins&&!blocks&&!completed);
 reset();flash_id=0x120000;assert(!RigFlashFirmware()&&!begins);
 reset();offset=(1UL<<20)-4096;assert(RigFlashFirmware()&&blocks==2);
 reset();offset=(1UL<<20)-4096;size=5000;expected=~RigCrc(UINT32_MAX,image,(uint16_t)size);assert(!RigFlashFirmware()&&!begins);
 reset();fail_block=1;assert(!RigFlashFirmware()&&begins==1&&!blocks&&!completed);
 puts("PASS: firmware CRC before erase, physical flash capacity, block contents, partial tails and ACK failures");
}
