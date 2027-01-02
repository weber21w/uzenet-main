/* GPL-3.0-or-later. SFA2 alternating scanline banner entrance/exit. */
#include "sequence_assets.h"
#include "psx_combo_message.h"
static u8 span_left,span_right;
static void PauseWrite(u16 address);
/* Clip one packed source row (even x and width) to the span being composed. */
/* frozen&2: a fighter picture (one stored orientation) drawn mirrored. */
static __attribute__((noinline)) void RowBlit(SpiAddress a,s16 x,u8 width,u8 frozen){
    u8 lo=span_left,hi=span_right;
    s16 l=x>lo?x:lo,r=x+width<hi?x+width:hi;
    if(r<=l)return;
    a+=(frozen&2?x+width-r:l-x)/2;u8 *dst=row+(l-lo)/2,n=(r-l)/2;
    void (*blit)(u8,u16,u8 *,u8)=frozen&2?WalkSpiBlitMirror:WalkSpiBlit;
    blit(a>>16,(u16)a,dst,n);
}
/* Bank63 holds the raw pause plane below10240 and frozen pictures above
   32768. Both copies use the same bounded, raster-guarded transactions. */
/* Fixed64-byte chunks fit the shared raster guard and avoid variable-count
   copy overhead. Rounded picture tails remain inside the resident asset bank;
   they are never drawn. Each cache slot reserves a complete4096 bytes. */
SIZE_TUNED("tree-loop-optimize,tree-loop-im") static __attribute__((noinline)) void Bank63Copy(SpiAddress source,u16 dst,u8 blocks){
    while(blocks--){
        AudioService();Read(source,row,64);
        if(dst&32768){
            /* Native freeze keeps transparent0, white1 and black15;
               every other exported palette index becomes ice blue3. */
            for(u8 j=0;j<64;j++){
                u8 b=row[j],hi=b>>4,lo=b&15;
                if(hi>1&&hi<15)hi=3;
                if(lo>1&&lo<15)lo=3;
                row[j]=(hi<<4)|lo;
            }
        }
        PauseWrite(dst);source+=64;dst+=64;
    }
}
/* Convert each captured frozen picture once; compose it with SPI blitters. */
static __attribute__((noinline)) void IcePicture(u8 slot,MkCombatPose *restrict picture){
    /* The exporter gives every native picture a unique nonzero start page.
       This identity is independent of facing and survives roster changes. */
    SpiAddress source=picture->offset;
    u16 key=source>>8;
    u16 base=0x8000+((u16)slot<<12);
    picture->offset=((SpiAddress)63<<16)|base;
    if(ice_keys[slot]!=key){
        /* Only the foreground captures pictures. Publish the identity before
           this synchronous copy so no registers need survive a final call. */
        ice_keys[slot]=key;
        Bank63Copy(source,base,((u16)(picture->width/2)*picture->height+63)/64);
    }
}
/* Native projectiles and foreground effects share the same9-byte image
 * directory. Rendering borrows the idle FATFS prefix, clear of saved velocity. */
static __attribute__((noinline,noclone)) void SpriteRead(SpiAddress address,s16 x,s16 y,u8 face){
    typedef struct __attribute__((packed)){PsxShotDraw draw;s16 x;s8 y;} NativeSprite;
    NativeSprite *source=(NativeSprite *)walk_cache;
    SpriteDraw *d=(SpriteDraw *)walk_cache;
    Read(address,source,9);
    s16 dx=face?-source->x-(s16)source->draw.width*2:source->x;
    s16 top=114+ProjectY(y)+source->y;
    d->x=((x+dx)>>1)&~1;d->y=top;
}
/* Captured projectile and effect pictures use the same clipped row path. */
static __attribute__((noinline)) void SpriteBlit(const SpriteDraw *d,u8 flags,u8 skip){
    u16 dy=(u16)line-(u16)d->y;if(dy>=d->draw.height)return;
    u8 width=d->draw.width;
    RowBlit(d->draw.offset+(u16)(u8)dy*(width/2)+skip/2,d->x+((flags&2)?0:skip),width-skip,flags);
}
/* MKFX fx_combo: "n HITS" and, ten fields later, "n% DAMAGE" slide in from
 * the attacker's side. The message borrows the banner rows and redraw history;
 * banner IDs 64/65 select it. Round cues take priority. */
static void ComboReset(u8 i){
    if(mk_combo_hits[i]>=2&&!mk_no_combos){
        mk_combo_message[0]=mk_combo_hits[i];
        u8 percent=(u16)mk_combo_damage[i]*100/166;mk_combo_message[1]=percent>99?99:percent;
        combo_side=64|i;mk_combo_message_age=1;
    }
    mk_combo_hits[i]=mk_combo_damage[i]=mk_damage_scale[i]=mk_react_blocks[i]=mk_no_block[i]=0;
}
u8 mk_banner,mk_banner_slide;
volatile u8 mk_banner_shown,mk_slide_shown;
static u8 history_banner[2],history_slide[2],banner_dirty;
static u32 banner_address;
static u8 draw_banner,draw_slide;
static void BannerStep(void){
    u8 cue=RoundCue();
    if(cue){mk_combo_message_age=0;if(cue!=mk_banner)mk_banner_slide=160;else if(mk_banner_slide)mk_banner_slide-=20;mk_banner=cue;}
    else if(mk_combo_message_age){
        u8 age=mk_combo_message_age;
        mk_banner=combo_side;mk_banner_slide=age>PSX_COMBO_REST+10&&age<PSX_COMBO_EXIT?PSX_COMBO_REST+10:age;
        if(++mk_combo_message_age>PSX_COMBO_TIME)mk_combo_message_age=0;
    }else if(mk_banner&64)mk_banner=0;
    else if(mk_banner&&mk_banner_slide<160)mk_banner_slide+=20;
    else mk_banner=0;
}
static void BannerPrepare(void){
    draw_banner=mk_banner;draw_slide=mk_banner_slide;
    banner_dirty=history_banner[back-61]!=mk_banner||history_slide[back-61]!=mk_banner_slide;
    draw_combo[0]=mk_combo_message[0];draw_combo[1]=mk_combo_message[1];
    if(mk_banner&&!(mk_banner&64)){u16 offset=(u16)(mk_banner-1)*6;banner_address=MK_BANNER_BASE+((u32)offset<<8);}
}
/* As in SFA2 BannerX: odd/even raster rows approach from opposite sides. */
static s16 BannerX(void){return 16+((line&1)?(s16)draw_slide:-(s16)draw_slide);}
static void ComboBlit(void){
    u8 y=line-52,second=y>=12,age=draw_slide,n=draw_combo[second];
    if(second){if(age<=10)return;age-=10;if(y>=24)return;}
    u8 off=age<PSX_COMBO_REST?psx_combo_slide[age]:age<=PSX_COMBO_EXIT?0:(u8)(age-PSX_COMBO_EXIT)*8;
    s16 x=draw_banner&1?4-(s16)off:PSX_COMBO_RIGHT+(s16)off;
    RowBlit(PSX_COMBO_WORDS+(u16)y*32,x+16,64,0);
    if(second)y-=12;
    if(n>9)RowBlit(PSX_COMBO_DIGITS+(u16)(n/10*12+y)*4,x,8,0);
    RowBlit(PSX_COMBO_DIGITS+(u16)(n%10*12+y)*4,x+8,8,0);
}
static void BannerBlit(u8 lo,u8 hi){
    if(!draw_banner||line<52||line>=76)return;
    if(draw_banner&64){ComboBlit();return;}
    s16 x=BannerX(),left=x>lo?x:lo,right=x+128<hi?x+128:hi;
    if(right>left){
        /* Span calls banners after frozen/projectile blits. Their shared
           loader scratch is idle here; keep the row blend off the stack. */
        _Static_assert(sizeof(FATFS)+64<=128,"Banner ink overlaps persistent render cache");
        u8 *ink=walk_cache+sizeof(FATFS),n=(right-left)/2,*dst=row+(left-lo)/2;
        u32 a=banner_address+(u16)(line-52)*64+(left-x)/2;Read(a,ink,n);
        /* Palette zero is the bright blood red. Source zero still means transparent. */
        while(n--){
            u8 b=*ink++,mask=255;
            if(b&0xf0)mask&=0x0f;
            if(b&0x0f)mask&=0xf0;
            *dst++&=mask;
        }
    }
}
