/* Foreground-only lossless decode into the existing SPI render domain.
 * Both facing images and row bounds are cached, keeping all span fast paths.
 * walk_cache[0,165) is disposable here; selected banks at 200 remain intact. */
#include "primalrage_motion_assets.h"
#define PRIMAL_SPRITE_CACHE 0x340000UL
#define PRIMAL_SPRITE_CACHE_SLOT 0x8000UL
static const u8 primal_freeze_remap[7][16] PROGMEM=PRIMAL_FREEZE_REMAP;
typedef struct {__uint24 source;u8 cursor;} PrimalPackedInput;
static u8 PrimalPackedByte(PrimalPackedInput *p){
    if(p->cursor==32){AudioRefill();Read(p->source,walk_cache+128,32);p->source+=32;p->cursor=0;}
    return walk_cache[128+p->cursor++];
}
__attribute__((optimize("tree-forwprop","tree-loop-optimize","move-loop-invariants"))) static u8 PrimalSpriteCache(u8 slot,FrameDescriptor *d){
    __uint24 source=(__uint24)d->graphics[0]|((__uint24)d->graphics[1]<<8)|((__uint24)d->graphics[2]<<16);
    if((slot&1)&&!GamePrimalFinishing())source+=ALTERNATE_GRAPHICS_DELTA;
    PrimalPackedInput *input=(PrimalPackedInput *)(walk_cache+160);
    input->source=source;input->cursor=32;
    u16 length=PrimalPackedByte(input);length|=(u16)PrimalPackedByte(input)<<8;
    u16 pixels=(u16)d->width*d->height;
    u16 bounds_at=(pixels+15)&~15;
    u16 expected=bounds_at+((d->height+7)>>3)*32;
    if(length!=expected||length>PRIMAL_SPRITE_CACHE_SLOT){walk_error=20;return 0;}
    typedef char PrimalCacheAddressLayout[PRIMAL_SPRITE_CACHE==0x340000UL&&PRIMAL_SPRITE_CACHE_SLOT==32768UL&&(WALK_BOUNDS_OFFSET&15)==0?1:-1];
    u8 target_bank=0x34+(slot>>1);u16 target=(u16)(slot&1)<<15;
    /* Simulation and composition are serial. Refills never change the
     * selected identities or frame IDs during this foreground decode. */
    const u8 *remap=0;
    if(slot<2&&(GAME_SLOT(frame_ids,slot)&PRIMAL_POSE_FROZEN))remap=primal_freeze_remap[FighterIdentity(slot)];
    u16 done=0;
    while(done<length){
        u8 token=PrimalPackedByte(input),count=token<128?token+1:(token&127)+3;
        u8 distance=token<128?0:PrimalPackedByte(input)+1;
        if((u16)done+count>length||(token>=128&&(!distance||distance>128||distance>done))){walk_error=20;return 0;}
        while(count--){
            walk_cache[done&127]=token<128?PrimalPackedByte(input):walk_cache[(done-distance)&127];
            done++;
            if(!(done&63)||done==length){
                u8 n=done&63;if(!n)n=64;
                u8 *data=walk_cache+((done-n)&127);
                if(remap&&done-n<pixels){
                    u8 *tinted=(u8 *)bounds[2][slot];
                    for(u8 k=0;k<n;k++){
                        u8 value=data[k];
                        tinted[k]=done-n+k>=pixels?value:(pgm_read_byte(remap+(value>>4))<<4)|pgm_read_byte(remap+(value&15));
                    }
                    data=tinted;
                }
                AudioRefill();AudioWrite(target_bank,target+done-n,data,n);
            }
        }
    }
    d->graphics[0]=target;d->graphics[1]=target>>8;d->graphics[2]=target_bank;
    d->bounds_index=((u16)target_bank<<12)+(target>>4)+(bounds_at>>4)-(u16)(WALK_BOUNDS_OFFSET>>4);
    return 1;
}
