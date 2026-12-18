/* GPL-3.0-or-later. SFA2 alternating scanline banner entrance/exit. */
#include "sequence_assets.h"
volatile u8 mk_banner,mk_banner_slide,mk_banner_shown,mk_slide_shown;
static u8 history_banner[2],history_slide[2],banner_dirty;
static u32 banner_address;
static void BannerPrepare(void){
    u8 cue=RoundCue();
    if(cue){if(cue!=mk_banner)mk_banner_slide=160;else if(mk_banner_slide)mk_banner_slide-=20;mk_banner=cue;}
    else if(mk_banner&&mk_banner_slide<160)mk_banner_slide+=20;
    else mk_banner=0;
    banner_dirty=history_banner[back-61]!=mk_banner||history_slide[back-61]!=mk_banner_slide;
    if(mk_banner)banner_address=mk_banner==19?MK_REPTILE_BANNER:mk_banner>=17?MK_BOSS_BANNERS+(u16)(mk_banner-17)*1536UL:mk_banner==16?MK_FATALITY_BANNER_OFFSET:MK_BANNER_OFFSETS_AT(mk_banner-1);
}
/* As in SFA2 BannerX: odd/even raster rows approach from opposite sides. */
static s16 BannerX(void){return 16+((line&1)?(s16)mk_banner_slide:-(s16)mk_banner_slide);}
static void __attribute__((noinline)) BannerBlit(u8 lo,u8 hi){
    if(!mk_banner||line<52||line>=76)return;
    s16 x=BannerX(),left=x>lo?x:lo,right=x+128<hi?x+128:hi;
    if(right>left){
        u8 n=(right-left)/2,*dst=row+(left-lo)/2;
        u32 a=banner_address+(u16)(line-52)*64+(left-x)/2;
        /* Palette zero is the bright blood red. Source zero still means transparent. */
        WalkSpiMask(a>>16,(u16)a,dst,n);
    }
}
