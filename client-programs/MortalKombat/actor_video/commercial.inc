/* GPL-3.0-or-later. Adapted from SFA2/fifo_display/intro_stream.h.
 * Reuse inactive combat bounds for sector storage; no extra video SRAM.
 */
/* commercial_assets.h is shared with the ADPCM producer. */
typedef struct {
    u8 sector[512];
    u16 loaded,shown,start,dropped;
    u32 resident;
    u8 part,skipped;
} CommercialScratch;
#define commercial (*(CommercialScratch *)(void *)bounds)
typedef char CommercialFits[(sizeof(CommercialScratch)<=sizeof(bounds))?1:-1];
#define COMMERCIAL_QUEUE MK_COMMERCIAL_QUEUE
#define COMMERCIAL_BASE MK_COMMERCIAL_QUEUE_BASE
static u32 boot_loaded;
static u32 CommercialBase(u16 frame){return COMMERCIAL_BASE+(u32)(frame%COMMERCIAL_QUEUE)*MK_COMMERCIAL_FRAME_BYTES;}
static void CommercialWrite(u32 address,const u8 *p,u16 n){
    while(n){
        u8 take=n>128?128:n;AudioBusWait(take);walk_busy=1;
        SpiRamWriteFrom(address>>16,address,p,take);walk_busy=0;
        address+=take;p+=take;n-=take;
    }
}
static void CommercialShow(u16 frame){
    u32 base=CommercialBase(frame);AudioRead(base,commercial.sector,16);
    AudioBusWait(512);walk_busy=1;memcpy(walk_palette,commercial.sector,16);
    u8 *p=walk_scanrows;
    for(u8 y=0;y<128;y++){
        u32 address=base+((y<4||y>=124)?10112:512+(u16)(y-4)*80);
        *p++=address>>16;*p++=address>>8;*p++=address;
    }
    *p++=0;*p++=0;*p=0;walk_busy=0;commercial.shown=frame;
    __asm__ __volatile__(".global commercial_presented\ncommercial_presented:" ::: "memory");
}
static u8 CommercialSector(void){
    UINT got;
    /* Defer a contiguous boot-data tail if playback gets close to the reader. */
    if(commercial.part==20){
        if(walk_ready&&commercial.loaded-commercial.shown<4)commercial.skipped|=2;
        if(commercial.skipped&2){
            commercial.part=0;commercial.loaded++;
            return pf_lseek(((FATFS *)walk_cache)->fptr+(MK_COMMERCIAL_SECTORS-20UL)*512)?6:0;
        }
    }
    if(pf_read(commercial.sector,512,&got)||got!=512)return 5;
    if(commercial.part<20){
        CommercialWrite(CommercialBase(commercial.loaded)+(u16)commercial.part*512,commercial.sector,512);
        if(commercial.part==0)CommercialWrite(MK_COMMERCIAL_AUDIO_SLOT+(u32)commercial.loaded*506,commercial.sector+32,480);
        if(commercial.part==19)CommercialWrite(MK_COMMERCIAL_AUDIO_SLOT+(u32)commercial.loaded*506+480,commercial.sector+464,26);
    }
    else{
        u32 address;u16 n;memcpy(&address,commercial.sector,4);memcpy(&n,commercial.sector+4,2);
        if(n>506)return 5;
        CommercialWrite(address,commercial.sector+6,n);commercial.resident+=n;
    }
    if(++commercial.part==MK_COMMERCIAL_SECTORS){commercial.part=0;commercial.loaded++;}
    return 0;
}
static u8 CommercialPlay(void){
    memset(&commercial,0,sizeof commercial);SetRenderingParameters(FIRST_RENDER_LINE,0);
    if(pf_mount((FATFS *)walk_cache))return 1;
    if(SpiRamInitGetSize()<64)return 2;
    if(pf_open("MORTALK1.UZE"))return 3;
    if(((FATFS *)walk_cache)->fsize!=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_FATALITY_BYTES+MK_BOSS_BYTES+MK_COMMERCIAL_BYTES+MK_REPTILE_BYTES+MK_LOAD_MAP_BYTES)return 4;
    if(pf_lseek(61952UL+MK_COMMERCIAL_DISK))return 6;
    while(commercial.loaded<8){u8 error=CommercialSector();if(error)return error;}
    CommercialShow(0);
    while(sync_phase!=0);
    audio_commercial=1;music_first=0;music_end=MK_COMMERCIAL_SEGMENTS;music_loop=255;AudioStart();AudioClearUnderflows();
    commercial.start=ClockField();walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);
    __asm__ __volatile__(".global commercial_started\ncommercial_started:" ::: "memory");
    for(;;){
        AudioRefill();
        u16 target=(u16)(ClockField()-commercial.start)>>2;
        if(target>=MK_COMMERCIAL_FRAMES)break;
        if((ReadJoypad(0)|ReadJoypad(1))&BTN_START){commercial.skipped|=1;break;}
        if(target>commercial.shown&&target<commercial.loaded){commercial.dropped+=target-commercial.shown-1;CommercialShow(target);}
        if(commercial.loaded<MK_COMMERCIAL_FRAMES&&commercial.loaded-commercial.shown<COMMERCIAL_QUEUE-1){
            u8 error=CommercialSector();if(error)return error;
        }else WaitVsync(1);
    }
    while(sync_phase!=0);
    AudioStop();
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_ready=0;boot_loaded=commercial.resident;
    __asm__ __volatile__(".global commercial_finished\ncommercial_finished:" ::: "memory");
    return 0;
}
