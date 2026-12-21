/* General transparent atlas compositor for streamed-color world pixels.
 * Page five is the entire working set: 128B source frame
 * and small packet/word/hash buffers. No BSS, tile-slot or sprite limit.
 * Pixel keys, merging, dictionary lookup/allocation and DAC expansion run
 * in assembly. C batches viewport transactions and records opaque footprints.
 */
#include <stdint.h>
#include "word-compose.h"
#include "word-layout.h"
#include "word-scratch.h"
#define FRAME ((uint8_t *)FC_WORD_SOURCE)
#define PACKETS ((uint8_t *)FC_WORD_PACKETS)
extern uint8_t FullColorWordRowKeys(const uint8_t *,uint8_t);
extern uint8_t FullColorWordBlendKeys(FullColorWordContext *,uint8_t,uint8_t,uint8_t);
extern void FullColorWordRowRead(FullColorWordContext *,uint8_t,uint8_t,uint8_t);
extern void FullColorWordRowWrite(void);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);

void FullColorWordComposeReset(FullColorWordContext *c){
#if FC_WORD_GAME
    /* Remember pages touched by a failed/retired epoch before clearing it. */
    extern void FullColorWordCacheMark(FullColorWordContext *);
    FullColorWordCacheMark(c);
#endif
    uint16_t start=c->sweep;
    uint8_t remaining=FC_WORD_SWEEP_SLOTS,count,k;
    /* Tags1..15 distinguish this picture's dynamic codes from stale ones.
     * Sweep 137 consecutive slots each reset: 15*137 >2048, so every old
     * tag is removed before it can be reused. Static entries have tag0.
     * Footprints must already be restored before any code is reclaimed. */
    while(remaining){
        count=remaining>32?32:remaining;
        if(count>2048-start)count=2048-start;
        SpiRamReadInto(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET+start*4,FRAME,count*4);
        for(k=0;k<count;++k){
            uint8_t page=FRAME[k*4+2];
            if(page!=255&&(page&240))
                SpiRamWriteU8(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_HASH_OFFSET+(start+k)*4+2,255);
        }
        remaining-=count;start=(start+count)&2047;
    }
    c->sweep=start;
    c->generation=c->generation==240?16:c->generation+16;
    c->used=0;c->last_valid&=48;c->next_code=0;c->page=c->first_page;
#if FC_WORD_GAME
    /* Cached packet codes belong to this dictionary epoch only. */
    extern void FullColorWordHeroCacheReset(void);
    FullColorWordHeroCacheReset();
#endif
}

uint8_t FullColorWordOverlay(uint16_t x,uint16_t y,uint16_t frame,FullColorWordContext *c){
    uint8_t row,group,status=0,visible=0,bit,active;
    uint8_t top=0,middle=0,bottom=0,row_mask;
    uint8_t count=(x&3)?5:4,head=(x>>2)&1,tile=(x>>3)&31,tiles=(x&7)?3:2;
    uint8_t physical_row,first,second,end_row;
    uint16_t gx,destination,clip_top,clip_bottom;
    uint16_t patch=511;
    uint32_t source;
    if(frame>=616)return 3;
    /* Cull before fetching atlas/palette bytes. Negative coordinates retain
     * their wrapped top-edge fragment, matching the per-row test below. */
    if((y>=480&&y<65521U)||(uint16_t)(y+15)<(c->camera_y&~7U)||
       (y<480&&y>=((c->camera_y>>3)+25)*8))return 0;
    for(group=0,bit=1;group<count;++group,bit<<=1){
        gx=((x&~3U)+group*4)&511;
        if((((gx>>3)-(c->camera_x>>3))&63)<32)visible|=bit;
    }
    if(!visible)return 0;
    if(c->last_valid&128){
        patch=(c->last_valid&64)?*(uint16_t *)(void *)FC_WORD_ACTOR_BITS:FullColorWordPatchFootprint(x,y);
        if(!patch)return 0;
    }
    /* Clip in sprite-relative rows so patch/footprint bits keep their
     * original meaning. Wrapped negative Y becomes nonnegative at row. */
    clip_top=c->camera_y&~7U;
    clip_bottom=clip_top+200;
    if(clip_bottom>480)clip_bottom=480;
    row=(int16_t)y<(int16_t)clip_top?clip_top-y:0;
    end_row=(int16_t)(y+16)>(int16_t)clip_bottom?clip_bottom-y:16;
    source=131072UL+(uint32_t)frame*128+(uint16_t)row*8;
    SpiRamReadInto(source>>16,source,FRAME+(uint16_t)row*8,(uint16_t)(end_row-row)*8);
    physical_row=FullColorWordPhysicalRow(y+row);
    first=32-tile;
    if(first>tiles)first=tiles;
    second=tiles-first;
    for(;row<end_row;++row){
        active=visible&FullColorWordRowKeys(FRAME+row*8,x&3);
        if(c->last_valid&128){
            uint8_t cells=(patch>>((((y&7)+row)>>3)*3))&7;
            uint8_t allowed=head?((cells&1)?1:0)|((cells&2)?6:0)|((cells&4)?24:0):
                                 ((cells&1)?3:0)|((cells&2)?12:0)|((cells&4)?16:0);
            active&=allowed;
        }
        if(active){
            row_mask=head?((active&1)?1:0)|((active&6)?2:0)|((active&24)?4:0):
                          ((active&3)?1:0)|((active&12)?2:0)|((active&16)?4:0);
            if(c->last_valid&32){
                /* Select only the copy addressed by this camera. Active
                 * cells lie within its contiguous 32-column window, even
                 * for a sprite clipped at either world/circular seam. */
                FullColorWordRowRead(c,physical_row,tile,row_mask);
                status=FullColorWordBlendKeys(c,active,head,count);
                if(status)goto finished;
                FullColorWordRowWrite();
            }else{
            destination=FC_WORD_VIEW_BASE+(uint16_t)physical_row*189+(uint16_t)tile*3;
            /* The mirrored columns make the entire read contiguous even
             * at tile31. Writes are split at either end of each copy. */
            SpiRamReadInto(0,destination,PACKETS,tiles*3);
            status=FullColorWordBlendKeys(c,active,head,count);
            if(status)goto finished;
            SpiRamWriteFrom(0,destination,PACKETS,first*3);
            if(tile<31){
                uint8_t mirror=31-tile;
                if(mirror>first)mirror=first;
                SpiRamWriteFrom(0,destination+96,PACKETS,mirror*3);
            }
            if(second){
                destination-=tile*3;
                SpiRamWriteFrom(0,destination,PACKETS+first*3,second*3);
                SpiRamWriteFrom(0,destination+96,PACKETS+first*3,second*3);
            }
            }
            switch(((y&7)+row)>>3){
                case 0:top|=row_mask;break;
                case 1:middle|=row_mask;break;
                default:bottom|=row_mask;break;
            }
        }
        if(++physical_row==200)physical_row=0;
    }
finished:
#if FC_WORD_GAME
    /* Row transfer state is dead. Hero packet caching captures the exact
     * opaque footprint without borrowing actor-group eligibility bytes. */
    *(uint16_t *)(void *)FC_WORD_ROW_SPAN=(uint16_t)top|((uint16_t)middle<<3)|((uint16_t)bottom<<6);
#endif
    FullColorWordRememberFootprint(x,y,(uint16_t)top|((uint16_t)middle<<3)|((uint16_t)bottom<<6));
    return status;
}
