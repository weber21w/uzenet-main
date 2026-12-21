#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include "assets.h"

extern unsigned char sfa_palette[],sfa_cache[];
volatile unsigned char sfa_ready,sfa_error;
/* Filesystem state and transfer buffer borrow the inactive pose cache. */
static unsigned char Load(void) {
    FATFS *fs=(FATFS *)sfa_cache;
    unsigned char *buffer=sfa_cache+sizeof(FATFS);
    UINT got; unsigned int address=0;
    if(pf_mount(fs)!=FR_OK)return 1;
    if(!SpiRamInit())return 2;
    if(pf_open("SFA2.UZE")!=FR_OK)return 3;
    /* PackRom pads the application area to 60 KiB after its 512-byte header. */
    if(fs->fsize!=61952UL+SFA_ASSET_BYTES)return 4;
    if(pf_lseek(61952UL)!=FR_OK)return 6;
    while(address<SFA_ASSET_BYTES){
        unsigned int n=SFA_ASSET_BYTES-address;if(n>128)n=128;
        if(pf_read(buffer,n,&got)!=FR_OK||got!=n)return 5;
        SpiRamWriteFrom(0,address,buffer,n);address+=n;
    }
    SpiRamReadInto(0,SFA_PALETTE_OFFSET,sfa_palette,48);
    SpiRamReadInto(0,SFA_CACHE_OFFSET,sfa_cache,SFA_CACHE_BYTES);
    return 0;
}
int main(void){
    sfa_error=Load();
    if(!sfa_error)sfa_ready=1;
    __asm__ __volatile__(".global sfa_assets_ready\nsfa_assets_ready:");
    for(;;)WaitVsync(1);
}
