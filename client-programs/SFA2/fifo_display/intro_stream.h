/* Startup owns the inactive combat bounds cache. No additional video RAM. */
#include "fmv_assets.h"
typedef struct {
    u8 sector[512];
    u16 loaded,shown,start,dropped;
    u32 resident;
    u8 part,skipped;
} IntroScratch;
#define intro (*(IntroScratch *)(void *)bounds)
typedef char IntroScratchFits[(sizeof(IntroScratch)<=sizeof(bounds))?1:-1];
#define INTRO_QUEUE 32
#define INTRO_BASE 0x10000UL
#if SFA2_ASM_LOADER
_Static_assert(sizeof(IntroScratch)==526 && offsetof(IntroScratch,loaded)==512 &&
    offsetof(IntroScratch,shown)==514 && offsetof(IntroScratch,start)==516 &&
    offsetof(IntroScratch,dropped)==518 && offsetof(IntroScratch,resident)==520 &&
    offsetof(IntroScratch,part)==524 && offsetof(IntroScratch,skipped)==525,
    "assembly intro scratch layout");
_Static_assert(FMV_FRAME_BYTES==10240 && FMV_DISK_FRAME_BYTES==12800 &&
    FMV_FRAMES>=766 && FMV_FRAMES<=65535,"assembly intro packet profile");
extern u8 IntroPlay(void);
#else
static __attribute__((noinline)) u32 IntroBase(u16 frame){
    return INTRO_BASE+(u32)(frame%INTRO_QUEUE)*FMV_FRAME_BYTES;
}
static void IntroWrite(u32 address,const u8 *p,u16 n){
    while(n){u8 take=n>128?128:n;AudioWrite(address>>16,address,p,take);address+=take;p+=take;n-=take;}
}
static void IntroShow(u16 frame){
    u32 base=IntroBase(frame);
    Read(base,intro.sector,16);
    /* The guard reserves at least ten scanlines before scanout can start;
     * updating 119 addresses takes less than that on the AVR. */
    AudioBusWait(512);
    memcpy(walk_palette,intro.sector,16);
    u32 address=base+544;
    for(u8 y=0;y<119;y++){
        u8 *p=walk_scanrows+(u16)y*3;
        p[0]=address>>16;p[1]=address>>8;p[2]=address;address+=80;
    }
    walk_scanstart=walk_scanrows;
    intro.shown=frame;
    __asm__ __volatile__(".global intro_presented\nintro_presented:" ::: "memory");
}
static u8 IntroSector(void){
    UINT got;
    /* Once a resident chunk is omitted, defer the remaining contiguous tail.
     * Skipping its sectors reduces SD traffic without holes in boot_loaded. */
    if(intro.part==20){
        if(walk_ready&&(u8)(intro.loaded-intro.shown)<4)intro.skipped|=2;
        if(intro.skipped){
            intro.part=0;intro.loaded++;
            return pf_lseek(((FATFS *)walk_cache)->fptr+5UL*512)?6:0;
        }
    }
    if(pf_read(intro.sector,512,&got)||got!=512)return 5;
    if(intro.part<20){
        u32 base=IntroBase(intro.loaded);
        IntroWrite(base+(u16)intro.part*512,intro.sector,512);
        if(intro.part<2)
            IntroWrite(MUSIC_SLOT+(u32)intro.loaded*506+(intro.part?480:0),intro.sector+(intro.part?0:32),intro.part?26:480);
    }else{
        u32 address;u16 n;
        memcpy(&address,intro.sector,4);memcpy(&n,intro.sector+4,2);
        if(n>506)return 5;
        IntroWrite(address,intro.sector+6,n);intro.resident+=n;
    }
    if(++intro.part==25){intro.part=0;intro.loaded++;}
    return 0;
}
static __attribute__((noinline)) u8 IntroPlay(void){
    memset(&intro,0,sizeof intro);
    if(pf_lseek(61952UL+FMV_DISK))return 6;
    while(intro.loaded<8){u8 error=IntroSector();if(error)return error;}
    IntroShow(0);AudioSelectTrack(20);AudioStart();
    intro.start=VideoTick();
    while(sync_phase!=0);
    walk_error=0;walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,SFA2_VISIBLE_HEIGHT);
    __asm__ __volatile__(".global intro_started\nintro_started:" ::: "memory");
    for(;;){
        AudioRefill();
        u16 target=(u16)(VideoTick()-intro.start)>>2;
        /* The title call is resident: hand control to the live menu as soon
         * as it starts, without waiting for the remaining movie tail. */
        if(target>=765||(ReadJoypad(0)&BTN_START))break;
        if(target>intro.shown&&target<intro.loaded){intro.dropped+=target-intro.shown-1;IntroShow(target);}
        if(intro.loaded<FMV_FRAMES&&intro.loaded-intro.shown<INTRO_QUEUE-1){
            u8 error=IntroSector();if(error)return error;
        }else WaitVsync(1);
    }
    AudioStop();intro.skipped|=1;intro.loaded=FMV_FRAMES-1;intro.part=0;
    if(pf_lseek(61952UL+FMV_DISK+(FMV_FRAMES-1UL)*FMV_DISK_FRAME_BYTES))return 6;
    while(intro.loaded<FMV_FRAMES){u8 error=IntroSector();if(error)return error;}
    IntroShow(FMV_FRAMES-1);
    AudioSelectTrack(21);AudioStart();loaded_music=21;
    /* Scanout repeats this image while the first menu buffer is composed. */
    __asm__ __volatile__(".global intro_finished\nintro_finished:" ::: "memory");
    return 0;
}


#endif /* C intro oracle */
