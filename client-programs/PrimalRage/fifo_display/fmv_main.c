/* Standalone streaming experiment. Same scanout/mixer as the fighting game;
 * no battle compositor, and no changes to the published game firmware. */
#include <uzebox.h>
#include <spiram.h>
#include <string.h>
#include <util/atomic.h>
#include <petitfatfs/pff.h>
#include "bus.h"
#include <fmv_assets.h>
#ifdef FMV_RAM128
/* Logical soundtrack addresses stay identical to SFA2's segment directory.
 * Only this hardware test remaps them into the final 16 KB of a 23LC1024. */
#define FMV_AUDIO_LOGICAL 0x280000UL
#define FMV_AUDIO_RING 0x1c000UL
#define FMV_AUDIO_BYTES 16384U
static void FmvAudioRead(u32 address,void *data,u16 n){
    u8 *p=data;
    if(address<FMV_AUDIO_LOGICAL){AudioRead(address,data,n);return;}
    while(n){
        u16 offset=(address-FMV_AUDIO_LOGICAL)&(FMV_AUDIO_BYTES-1);
        u16 take=FMV_AUDIO_BYTES-offset;if(take>n)take=n;
        AudioRead(FMV_AUDIO_RING+offset,p,take);address+=take;p+=take;n-=take;
    }
}
#define AudioRead FmvAudioRead
#endif
#include "audio_stream.h"
#ifdef FMV_RAM128
#undef AudioRead
#define QUEUE_SLOTS 10
#define QUEUE_BASE 512UL
#define REQUIRED_RAM_PAGES 2
#define FMV_FILENAME "INTRO128.UZE"
typedef char FmvVideoFits[(QUEUE_BASE+QUEUE_SLOTS*FMV_FRAME_BYTES<=FMV_AUDIO_RING)?1:-1];
#else
#define QUEUE_SLOTS 64
#define QUEUE_BASE 0x10000UL
#define REQUIRED_RAM_PAGES 64
#define FMV_FILENAME "FMV.UZE"
#endif
volatile u8 walk_ready,walk_error,walk_busy,walk_missed;
u8 bounds[20];
u8 scanrows[2][119*3];
u8 *volatile walk_scanstart=scanrows[0];
extern u8 walk_palette[];
extern volatile u8 sync_phase;
static FATFS fs;
static u8 sector[512],scan_bank,packet_sector;
volatile u16 fmv_loaded,fmv_shown,fmv_presentations,fmv_starved,fmv_dropped,fmv_ticks;
volatile u16 fmv_sd_retries;
/* Emulator fault-injection control: defer SD production until this field.
 * Audio refill and presentation continue. Zero has no effect in this demo. */
volatile u16 fmv_pause_until;
volatile u32 fmv_audio_loaded,fmv_disk_bytes;
volatile u8 fmv_done,fmv_audio_starved;
static u16 start_tick,last_tick;

void FmvRefill(void){
    /* Never feed the decoder bytes the SD producer has not supplied yet. */
    if(music_left&&music_pos+192>0x280000UL+fmv_audio_loaded&&fmv_loaded<FMV_FRAMES){
        fmv_audio_starved=1;return;
    }
    AudioRefill();
}
static void Write(u32 address,const void *data,u16 n){
    const u8 *p=data;
    while(n){u8 take=n>128?128:n;AudioWrite(address>>16,address,p,take);address+=take;p+=take;n-=take;}
}
static void Show(u16 frame){
    u32 base=QUEUE_BASE+(u32)(frame%QUEUE_SLOTS)*FMV_FRAME_BYTES;
    u32 address=base+544;u8 next=scan_bank^1;
    for(u8 y=0;y<119;y++){
        u8 *p=scanrows[next]+(u16)y*3;
        p[0]=address>>16;p[1]=address>>8;p[2]=address;address+=80;
    }
    u8 palette[16];AudioRead(base,palette,16);
    AudioBusWait(512);
    memcpy(walk_palette,palette,16);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){walk_scanstart=scanrows[next];}
    scan_bank=next;fmv_shown=frame;fmv_presentations++;
    __asm__ __volatile__(".global fmv_presented\nfmv_presented:" ::: "memory");
}
static u8 ReadSector(void){
    UINT got;
    if(pf_read(sector,512,&got)!=FR_OK||got!=512)return 1;
    fmv_disk_bytes+=512;
    u32 base=QUEUE_BASE+(u32)(fmv_loaded%QUEUE_SLOTS)*FMV_FRAME_BYTES;
    if(packet_sector<20)Write(base+(u16)packet_sector*512,sector,512);
    if(packet_sector<2){
        u16 n=packet_sector?26:480;
#ifdef FMV_RAM128
        const u8 *p=sector+(packet_sector?0:32);u16 left=n;
        while(left){
            u16 offset=fmv_audio_loaded&(FMV_AUDIO_BYTES-1),take=FMV_AUDIO_BYTES-offset;
            if(take>left)take=left;
            Write(FMV_AUDIO_RING+offset,p,take);p+=take;left-=take;fmv_audio_loaded+=take;
        }
#else
        Write(0x280000UL+fmv_audio_loaded,sector+(packet_sector?0:32),n);
        fmv_audio_loaded+=n;
#endif
    }
    if(++packet_sector==FMV_SECTORS){packet_sector=0;fmv_loaded++;}
    return 0;
}
int main(void){
    SetRenderingParameters(73,0);
    if(SpiRamInitGetSize()<REQUIRED_RAM_PAGES){walk_error=2;goto fail;}
    if(pf_mount(&fs)||pf_open(FMV_FILENAME)||pf_lseek(61952)){walk_error=3;goto fail;}
    UINT got;
    if(pf_read(sector,512,&got)||got!=512){walk_error=4;goto fail;}
    Write(AUDIO_DIRECTORY_SLOT,sector,FMV_DIRECTORY_BYTES);
    while(fmv_loaded<
#ifdef FMV_RAM128
          8
#else
          4
#endif
    )if(ReadSector()){walk_error=5;goto fail;}
    Show(0);AudioSelectTrack(0);AudioStart();
    start_tick=last_tick=GetVsyncCounter();
    while(sync_phase!=0);
    walk_ready=1;SetRenderingParameters(73,118);
    __asm__ __volatile__(".global fmv_started\nfmv_started:" ::: "memory");
    for(;;){
        FmvRefill();
        u16 now=GetVsyncCounter();fmv_ticks=now-start_tick;
        u16 target=fmv_ticks>>2;
        if(target>=FMV_FRAMES){fmv_done=1;AudioStreamsStop();for(;;)WaitVsync(1);}
        if(target>fmv_shown){
            if(target<fmv_loaded){fmv_dropped+=target-fmv_shown-1;Show(target);}
            else if(now!=last_tick)fmv_starved++;
        }
        last_tick=now;
        if((s16)(now-fmv_pause_until)>=0&&fmv_loaded<FMV_FRAMES&&fmv_loaded-fmv_shown<QUEUE_SLOTS-1){
            if(ReadSector()){walk_error=5;break;}
        }else WaitVsync(1);
    }
fail:
    AudioStreamsStop();fmv_done=255;
    memset(bounds,255,sizeof bounds);SetRenderingParameters(132,1);
    for(;;)WaitVsync(1);
}
