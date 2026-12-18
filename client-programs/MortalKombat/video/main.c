/* GPL-3.0-or-later. MK ROM animation study using SFA2's SPI scanout. */
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include "assets.h"

extern u8 walk_palette[],walk_cache[];
volatile u8 walk_ready,walk_error,walk_busy,walk_missed;
volatile u16 mk_frame;
volatile u8 mk_paused;
u8 walk_scanrows[WALK_HEIGHT*3+3];

static u8 Load(void){
    FATFS *fs=(FATFS *)walk_cache;
    u8 *buffer=walk_cache+sizeof(FATFS);
    UINT got;
    u32 address=0;
    if(pf_mount(fs)!=FR_OK)return 1;
    if(SpiRamInitGetSize()<64)return 2;
    if(pf_open("MK.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+MK_ASSET_BYTES)return 4;
    if(pf_lseek(61952UL)!=FR_OK)return 6;
    while(address<MK_ASSET_BYTES){
        u16 n=MK_ASSET_BYTES-address>128?128:MK_ASSET_BYTES-address;
        if(pf_read(buffer,n,&got)!=FR_OK||got!=n)return 5;
        SpiRamWriteFrom(address>>16,(u16)address,buffer,n);
        address+=n;
    }
    SpiRamReadInto(0,0,walk_palette,16);
    return 0;
}

static void Present(u16 frame){
    u32 address=256UL+(u32)frame*MK_FRAME_BYTES;
    u8 *p=walk_scanrows;
    for(u8 y=0;y<WALK_HEIGHT;y++){
        *p++=address>>16;*p++=address>>8;*p++=address;
        address+=80;
    }
    *p++=0;*p++=0;*p=0;
    mk_frame=frame;
    __asm__ __volatile__(".global mk_presented\nmk_presented:");
}

int main(void){
    walk_error=Load();
    if(walk_error)for(;;)WaitVsync(1);
    Present(0);
    walk_ready=1;
    u16 frame=0,previous=0;

    for(;;){
        WaitVsync(1);
        u16 keys=ReadJoypad(0),edge=keys&~previous;
        previous=keys;
        if(edge&BTN_START)mk_paused^=1;
        if(edge&BTN_SELECT)frame=0;
        else if(!mk_paused||(edge&BTN_RIGHT)){
            if(++frame==MK_FRAME_COUNT)frame=0;
        }
        Present(frame);
    }
}

