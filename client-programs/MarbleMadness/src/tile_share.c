/* Exact composites share storage. Same-background aliases retain the map;
 * other aliases invalidate it. Copy before any overlapping write. */
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "config.h"
extern uint8_t ram_tiles[],direct_pair_lut[],direct_tile_refs[],direct_tile_heads[];
/* Refs low2 bits are the unique owning cell high bits, or3 for shared.
 * High6 bits are a temporary bucket link. Original ROM IDs occupy the
 * unused map tail beyond the visible viewport, leaving all128 colors live. */
extern uint8_t direct_original_low[],direct_original_high[];
extern volatile uint8_t direct_used,direct_overflow,direct_pair_count;
extern uint8_t direct_map_coarse,direct_shadow_ids[];
#define originals direct_shadow_ids
extern volatile uint8_t direct_shared_merges,direct_cow_copies;
extern void MmDirectCopyTile(uint8_t *,const uint8_t *);
extern uint8_t MmDirectTileHash(const uint8_t *);
static uint8_t low(uint8_t tile){return tile<28?direct_original_low[tile]:direct_original_high[tile-28];}
static void set_low(uint8_t tile,uint8_t value){if(tile<28)direct_original_low[tile]=value;else direct_original_high[tile-28]=value;}
static uint16_t first(uint8_t tile){return low(tile)|((uint16_t)(direct_tile_refs[tile]&3)<<8);}
static uint8_t same(uint8_t a,uint8_t b){
    const uint8_t *left=ram_tiles+(uint16_t)a*32,*right=ram_tiles+(uint16_t)b*32;
    for(uint8_t k=0;k<32;++k){
        uint8_t x=left[k],y=right[k];
        if(x!=y && (direct_pair_lut[x]!=direct_pair_lut[y] || direct_pair_lut[x+1]!=direct_pair_lut[y+1]))return 0;
    }
    return 1;
}
static void retarget(uint8_t from,uint8_t to){
    if((direct_tile_refs[from]&3)!=3){vram[first(from)]=to;return;}
    for(uint16_t cell=0;cell<DIRECT_VRAM_BYTES;++cell)if(vram[cell]==from)vram[cell]=to;
}
uint8_t __attribute__((noinline)) MmDirectCompact(void){
    uint8_t freed=0;
    memset(direct_tile_heads,63,16);
    for(uint8_t j=0;j<direct_used;){
        uint8_t bucket=MmDirectTileHash(ram_tiles+(uint16_t)j*32)&15;
        uint8_t prior=direct_tile_heads[bucket],i;
        for(i=prior;i!=63;i=direct_tile_refs[i]>>2){
            if(same(i,j))break;
        }
        if(i!=63){
            if(originals[i]!=originals[j])direct_map_coarse=255;
            uint8_t last=direct_used-1;retarget(j,i);direct_tile_refs[i]|=3;
            if(j!=last){
                memcpy(ram_tiles+(uint16_t)j*32,ram_tiles+(uint16_t)last*32,32);
                retarget(last,j);set_low(j,low(last));direct_tile_refs[j]=direct_tile_refs[last];
                originals[j]=originals[last];
            }
            --direct_used;++direct_shared_merges;
            /* Free a bounded batch instead of scanning for every possible
             * alias when the caller only needs room for its next cell. */
            if(++freed==6)return 1;
            continue;
        }
        direct_tile_refs[j]=(direct_tile_refs[j]&3)|(prior<<2);
        direct_tile_heads[bucket]=j;++j;
    }
    return freed;
}

void __attribute__((noinline)) MmDirectDetach(uint8_t tile,uint16_t cell){
        uint8_t count=0;uint16_t head=0;
        for(uint16_t at=0;at<DIRECT_VRAM_BYTES;++at)if(at!=cell && vram[at]==tile){
            if(!count)head=at;if(++count==2)break;
        }
        set_low(tile,head);direct_tile_refs[tile]=(count==2?3:(head>>8));
        ++direct_cow_copies;
}
