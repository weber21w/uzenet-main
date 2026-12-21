/* Build twice, against the saved pre-change world.c and the current one.
 * Compare each slice's complete SPI image and descriptor, while checking that
 * the published HUD and unused back-page tail remain unchanged. */
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#ifndef HAZARD_WORLD_SOURCE
#define HAZARD_WORLD_SOURCE "../world.c"
#endif
#include HAZARD_WORLD_SOURCE

static unsigned long seed=105;
static unsigned nextByte(void){seed=(seed*1664525u+1013904223u)&0xffffffffUL;return (unsigned)(seed>>24);}
static unsigned long digest(const u8 *p,unsigned long n){
    unsigned long h=2166136261UL;
    while(n--) h=((h^*p++)*16777619UL)&0xffffffffUL;
    return h;
}
int main(void){
    unsigned test,i,slice;
    for(test=0;test<192;test++){
        u16 width=(test%6==0)?7u:((test%6==1)?97u:608u);
        u16 height=(test%7==0)?9u:200u,cx,cy;
        /* Native u16 alignment pads this workspace to 36 bytes; AVR's
         * compile-time layout check requires exactly 34 there. */
        u8 flags=(u8)(test&3u),front[HUD_PAGE_BYTES],tail[HUD_PAGE_BYTES-36];
        HUD_Init();
        memset(hudVram,0x5a,sizeof(hudVram));
        memcpy(front,hudVram[hudFrontPage],sizeof(front));
        memcpy(tail,HUD_BackScratch()+36,sizeof(tail));
        for(i=0;i<65536u;i++){
            hostSpi[0][i]=(u8)nextByte();hostSpi[1][i]=(u8)nextByte();
        }
        memset(hostSpi[1]+UL_TRIGGER_OCC_ADDR,0,238);
        for(i=0;i<UL_TRIGGER_BYTES;i++){
            u8 v=(u8)nextByte();
            if(test%8==0)v=0;
            if(test%8==1){v&=0x55u;v|=(u8)(v<<1);} /* empty/exit only */
            if(test%8==2)v=0x55;
            if(test%8==3)v=0xaa;
            if(test%8==4)v=0x66; /* overflows the run cache */
            hostSpi[0][UL_WORLD_TRIGGER_ADDR+i]=v;
            if(v)hostSpi[1][UL_TRIGGER_OCC_ADDR+(i/16u)/8u]|=(u8)(1u<<((i/16u)&7u));
        }
        loadChunk[0]=(u8)width;loadChunk[1]=(u8)(width>>8);
        loadChunk[2]=(u8)height;loadChunk[3]=(u8)(height>>8);
        loadChunk[4]=(u8)(flags|DESC_HAS_HAZARDS);
        loadChunk[5]=255;loadChunk[6]=loadChunk[7]=0;
        cx=(test%4==0)?(u16)(width-3u):(u16)(test*13u);
        cy=(test%5==0)?(u16)(height-2u):(u16)(test*7u);
        memset(hostSpi[1]+UL_HAZARD_ANIM_ADDR,0,UL_HAZARD_ANIM_HEADER);
        if(test>=160){
            u8 *hdr=hostSpi[1]+UL_HAZARD_ANIM_ADDR;
            hdr[0]=(test%3==0)?0xa7u:((test%3==1)?0xa5u:0xa6u);
            hdr[1]=(u8)(cx&~1u);hdr[2]=(u8)(cx>>8);hdr[3]=(u8)cy;
            hdr[4]=(test&1u)?0xf2u:0u;hdr[5]=(test&1u)?1u:0u;
            hdr[6]=(test&2u)?65u:64u;
        }
        for(slice=0;slice<65;slice++){
            u8 done=World_PrepareHazardAnimationStep(cx,cy);
            assert(!memcmp(front,hudVram[hudFrontPage],sizeof(front)));
            assert(!memcmp(tail,HUD_BackScratch()+36,sizeof(tail)));
            printf("%u %u %u %08lx %08lx %08lx\n",test,slice,done,
                digest(hostSpi[0],65536),digest(hostSpi[1],65536),digest(loadChunk,8));
            if(done)break;
        }
        assert(slice<65);
    }
    return 0;
}
