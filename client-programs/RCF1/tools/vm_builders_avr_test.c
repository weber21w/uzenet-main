/* Runs the retained C reference and the production assembly on AVR silicon
 * instructions, including mixed ROM/RAM columns and address-wrap cases. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "rcproam_spivram_mode.h"

void RcpReferenceRowAddresses(void);
void RcpReferenceEdgePixels(void);
void RcpReferenceHotRows(void);
void RcpReferenceTileStream(void);
void RcpReferenceCopyTile64(uint8_t *dst,const uint8_t *src);
void RcpCopyTile64(uint8_t *dst,const uint8_t *src);
void RcpCopyTilesFromIds(uint8_t first,uint8_t count,const uint8_t *ids);
extern uint8_t rcproam_car_palette[16];
void RcpBlitParticle4(const uint8_t *frame,const uint8_t *tile_index,uint8_t cols,uint8_t xoff,uint8_t yoff);
#include "vm_probe_particles.inc"
#include "vm_probe_footprints.inc"
#include "vm_probe_expand.inc"
void RcpExpandCar3(uint8_t *dst,const uint8_t *src);
void RcpReferenceExpandCar3(uint8_t *dst,const uint8_t *src);
uint8_t RcpCheckBuilderAbi(void (*fn)(void));
const uint8_t rcp_results_tiles[6] PROGMEM={0,255,19,71,128,239};
const uint8_t rcproam_track_tiles[16384] PROGMEM={
#include "vm_probe_tiles.inc"
};
#define tiles rcproam_track_tiles
static uint8_t expected_edges[RCPROAM_VM_EDGE_BYTES];
static uint16_t expected_rows[RCPROAM_VM_SCAN_ROWS];
volatile uint8_t test_passed,test_failure;
volatile uint16_t test_case;
volatile uint32_t edge_c_cycles,edge_asm_cycles,row_c_cycles,row_asm_cycles;
volatile uint32_t hot_c_cycles,hot_asm_cycles;
volatile uint32_t stream_c_cycles,stream_asm_cycles,copy_old_cycles,copy_asm_cycles;
volatile uint16_t stream_c_max,stream_asm_max;
volatile uint32_t mask_c_cycles,mask_asm_cycles;
volatile uint16_t mask_c_max,mask_asm_max,mask_c_zero,mask_asm_zero;
volatile uint16_t mask_c_far,mask_asm_far;
volatile uint16_t edge_cases,row_cases,hot_cases,publish_cases,stream_cases,copy_cases;
volatile uint16_t mask_cases;
volatile uint16_t claim_cases,claim_c_max,claim_asm_max;
volatile uint32_t claim_c_cycles,claim_asm_cycles;
volatile uint16_t batch_cases,batch_c_max,batch_asm_max;
volatile uint32_t batch_c_cycles,batch_asm_cycles;
static uint8_t batch_first,batch_count;
volatile uint16_t particle_cases,particle_c_max,particle_asm_max;
volatile uint32_t particle_c_cycles,particle_asm_cycles;
static uint8_t part_frame,part_cols,part_x,part_y,part_ink;
volatile uint16_t footprint_cases,footprint_c_max,footprint_asm_max;
volatile uint32_t footprint_c_cycles,footprint_asm_cycles;
static uint8_t footprint_sprites[40];
volatile uint16_t expand_cases,expand_old_max,expand_asm_max,expand_real_cases;
volatile uint32_t expand_old_cycles,expand_asm_cycles,expand_real_old_cycles,expand_real_asm_cycles;
static const uint8_t *expand_source;
static uint8_t *expand_dest;
#define part_ids (rcproam_vm_edge_pixels+32u)
static uint32_t *claim_source;
static uint8_t claim_fc,claim_lc,claim_fr,claim_lr,claim_available,claim_result;
static const uint8_t *copy_src;
static uint8_t *copy_dst;
static const uint32_t *mask_source;
static uint16_t seed=0x5a31;
static uint16_t random16(void){seed^=seed<<7;seed^=seed>>9;seed^=seed<<8;return seed;}
__attribute__((noinline)) void test_done(void){for(;;)__asm__ __volatile__("nop");}
static __attribute__((noinline)) uint16_t measure(void (*fn)(void)){
    TCNT1=0;fn();return TCNT1;
}
static void word(uint8_t *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static __attribute__((noinline)) void copy_old(void){RcpReferenceCopyTile64(copy_dst,copy_src);}
static __attribute__((noinline)) void copy_asm(void){RcpCopyTile64(copy_dst,copy_src);}
static __attribute__((noinline)) void footprint_c(void){RcpReferenceFootprints(footprint_sprites,rcproam_vm.fine_x,rcproam_vm.fine_y);}
static __attribute__((noinline)) void footprint_asm(void){RcpBuildSpriteFootprints(footprint_sprites,rcproam_vm.fine_x,rcproam_vm.fine_y);}
static __attribute__((noinline)) void expand_old(void){RcpReferenceExpandCar3(expand_dest,expand_source);}
static __attribute__((noinline)) void expand_asm(void){RcpExpandCar3(expand_dest,expand_source);}
static uint8_t expand_matches(void){
    uint16_t start=expand_dest-rcproam_vm_ram_tiles;
    for(uint16_t i=0;i<512u;i++)if(rcproam_vm_ram_tiles[i]!=(i>=start && i<start+128u?expected_edges[i-start]:0xa5))return 0;
    for(uint16_t i=0;i<sizeof expected_edges;i++)if(rcproam_vm_edge_pixels[i]!=0x5a)return 0;
    return rcproam_car_palette[0]==0x5b;
}
static __attribute__((noinline)) void particle_c(void){
    RcpReferenceParticle(part_frame,part_ids,part_cols,part_x,part_y,part_ink);
}
static __attribute__((noinline)) void particle_asm(void){
    memcpy_P(rcproam_car_palette,particle_pal,16u);rcproam_car_palette[7]=part_ink;
    RcpBlitParticle4(particle_px[part_frame],part_ids,part_cols,part_x,part_y);
}
static uint8_t part_background(uint16_t i){return (uint8_t)(i*17u)^(i>>5)^(uint8_t)test_case;}
static void part_reset(void){
    for(uint16_t i=0;i<2048u;i++)rcproam_vm_ram_tiles[i]=part_background(i);
}
static uint8_t part_pixels_match(void){
    for(uint8_t t=0;t<32u;t++){
        uint8_t k=0;while(k<4u && part_ids[k]!=t)k++;
        for(uint8_t b=0;b<64u;b++){
            uint8_t expected=k<4u?expected_edges[k*64u+b]:part_background(t*64u+b);
            if(rcproam_vm_ram_tiles[t*64u+b]!=expected)return 0;
        }
    }
    if(memcmp(expected_edges+256u,rcproam_vm_edge_pixels,128u))return 0;
    for(uint8_t i=0;i<16u;i++)if(rcproam_car_palette[i]!=(i==7u?part_ink:pgm_read_byte(particle_pal+i)))return 0;
    return 1;
}
__attribute__((noinline)) void RcpReferenceCopyBatch(void){
    uint8_t *tile_ids=rcproam_vm_edge_pixels+32u;
    for(uint8_t i=batch_first;i<rcproam_vm_ram_tile_used;i++)
        RcpCopyTile64(rcproam_vm_ram_tiles+(uint16_t)i*64u,tiles+(uint16_t)tile_ids[i]*64u);
}
static __attribute__((noinline)) void batch_asm(void){
    RcpCopyTilesFromIds(batch_first,batch_count,rcproam_vm_edge_pixels+32u+batch_first);
}
static uint8_t batch_pixels_match(void){
    for(uint8_t t=0;t<32u;t++)for(uint8_t b=0;b<64u;b++){
        uint8_t expected=(t>=batch_first && t<batch_first+batch_count)?
            pgm_read_byte(tiles+(uint16_t)rcproam_vm_edge_pixels[32u+t]*64u+b):0xa5;
        if(rcproam_vm_ram_tiles[(uint16_t)t*64u+b]!=expected)return 0;
    }
    return !memcmp(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges) &&
        rcproam_car_palette[0]==0x5b;
}
static __attribute__((noinline)) void mask_asm(void){RcProAmVmBuildMaskTileList(mask_source);}
static __attribute__((noinline)) void claim_asm(void){
    claim_result=RcpClaimSpriteRect(claim_source,claim_fc,claim_lc,claim_fr,claim_lr,claim_available);
}
/* Original production allocation, including variable 32-bit span shifts and
 * Kernighan population counts. Failed claims must leave all masks unchanged. */
__attribute__((noinline)) void RcpReferenceClaimRect(void){
    uint8_t need=0;
    uint32_t span=(((uint32_t)2u<<(claim_lc-claim_fc))-1u)<<claim_fc;
    for(uint8_t r=claim_fr;r<=claim_lr;r++){
        uint32_t nw=span&~claim_source[r];
        while(nw){need++;nw&=nw-1u;}
    }
    claim_result=255;
    if(need>claim_available)return;
    for(uint8_t r=claim_fr;r<=claim_lr;r++)claim_source[r]|=span;
    claim_result=need;
}
/* Original ProcessSpritesCustom mask/list loop and overlay publication. This
 * independent C reference includes the full 32-bit scan and uint8_t bounds. */
__attribute__((noinline)) void RcpReferenceMaskList(void){
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint32_t m=mask_source[row];
        rcproam_vm_row_start[row]=rcproam_vm_ram_tile_used;
        for(uint8_t c=0;m;c++,m>>=1)
            if(m&1u)rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used++]=((uint16_t)row<<8)|c;
    }
    if(rcproam_vm_ram_tile_used){
        rcproam_vm_overlay_first_row=(uint8_t)(rcproam_vm_ram_tile_cell[0]>>8);
        rcproam_vm_overlay_row_count=(uint8_t)((uint8_t)(rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used-1u]>>8)
            -rcproam_vm_overlay_first_row+1u);
    }else{
        rcproam_vm_overlay_first_row=0;rcproam_vm_overlay_row_count=0;
    }
}
static void mask_prefix(uint8_t count){
    memset(rcproam_vm_ram_tiles_list,0xa5,sizeof rcproam_vm_ram_tiles_list);
    for(uint8_t i=0;i<count;i++)rcproam_vm_ram_tiles_list[i]=((uint16_t)(i%25u)<<8)|i;
    rcproam_vm_ram_tile_used=count;
    memset(rcproam_vm_row_start,0xa5,RCPROAM_VM_SCAN_ROWS);
    rcproam_vm_overlay_first_row=0xa6;rcproam_vm_overlay_row_count=0x5b;
}
int main(void){
    TCCR1A=0;TCCR1B=_BV(CS10);
    for(uint16_t i=0;i<RCPROAM_VM_RAM_TILES*64u;i++)rcproam_vm_ram_tiles[i]=(uint8_t)random16();
    for(test_case=0;test_case<256;test_case++){
        rcproam_vm_analysis=0;
        for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
            uint8_t combo=test_case<4?test_case:(uint8_t)((test_case+r)&3u);
            uint8_t fine=(test_case+r)&7u;
            uint8_t *d=rcproam_vm_hot_rows+(uint16_t)r*RCPROAM_VM_HOT_ROW_BYTES;
            uint16_t p0=(uint16_t)(uintptr_t)((combo&1u)?
                rcproam_vm_ram_tiles+(random16()&31u)*64u:tiles+(random16()&127u)*64u);
            uint16_t p1=(uint16_t)(uintptr_t)((combo&2u)?
                rcproam_vm_ram_tiles+(random16()&31u)*64u:tiles+(random16()&127u)*64u);
            word(d+RCPROAM_VM_HOT_TILE0PTR_LO,p0+fine+1u);
            word(d+RCPROAM_VM_HOT_TILE1PTR_LO,p1+1u);d[RCPROAM_VM_HOT_COMBO]=combo;
        }
        edge_c_cycles+=measure(RcpReferenceEdgePixels);
        memcpy(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges);
        memset(rcproam_vm_edge_pixels,0x5a,sizeof expected_edges);
        edge_asm_cycles+=measure(RcProAmVmBuildEdgePixels);
        if(memcmp(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges)){test_failure=1;test_done();}
        if(!RcpCheckBuilderAbi(RcProAmVmBuildEdgePixels)){test_failure=2;test_done();}
        edge_cases++;
    }
    /* Intermission uses the same retained C path, including RAM-backed cards. */
    rcproam_vm_analysis=1;
    for(uint8_t i=0;i<50;i++)rcproam_vm_row_head[i]=(i&1u)?(uint8_t)(128u+(i&31u)):i%6u;
    RcpReferenceEdgePixels();memcpy(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges);
    memset(rcproam_vm_edge_pixels,0x5a,sizeof expected_edges);RcProAmVmBuildEdgePixels();
    if(memcmp(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges) ||
       !RcpCheckBuilderAbi(RcProAmVmBuildEdgePixels)){test_failure=3;test_done();}
    for(test_case=0;test_case<2048;test_case++){
        rcproam_vm.spi_base=((uint32_t)random16()<<16)|random16();
        rcproam_vm.width=random16();rcproam_vm.height=test_case<128?test_case:random16();
        rcproam_vm.camera_x_px=random16();rcproam_vm.camera_y_px=random16();
        rcproam_vm_band_rows=test_case%6u==0?0:test_case%6u==1?1:test_case%6u==2?24:test_case%6u==3?25:255;
        rcproam_vm_band_stride=random16();rcproam_vm_band_addr=random16();
        row_c_cycles+=measure(RcpReferenceRowAddresses);
        memcpy(expected_rows,rcproam_vm_row_addr,sizeof expected_rows);
        memset(rcproam_vm_row_addr,0x5a,sizeof expected_rows);
        row_asm_cycles+=measure(RcProAmVmBuildRowAddresses);
        if(memcmp(expected_rows,rcproam_vm_row_addr,sizeof expected_rows)){test_failure=4;test_done();}
        if(!RcpCheckBuilderAbi(RcProAmVmBuildRowAddresses)){test_failure=5;test_done();}
        row_cases++;
    }
    for(test_case=0;test_case<2048;test_case++){
        rcproam_vm_analysis=test_case>=1984;
        rcproam_vm.fine_x=test_case&7u;
        rcproam_vm_scan_fine_x=rcproam_vm.fine_x;
        rcproam_vm_hud_fine_x=(test_case>>3)&7u;
        rcproam_vm_hud_active=test_case%3u;
        rcproam_vm_band_rows=test_case%5u==0?0:test_case%5u==1?1:test_case%5u==2?24:test_case%5u==3?25:255;
        rcproam_vm_map_bank=random16();rcproam_vm_flash_tiles_base=random16();
        rcproam_vm_overlay_first_row=test_case<256?test_case:random16()%26u;
        rcproam_vm_overlay_row_count=test_case<256?test_case:random16()%26u;
        for(uint8_t r=0;r<25;r++){
            /* Include first/second edge overlays, skipped first tiles, end
             * sentinels, 8-bit interval wrapping and 16-bit address wrapping. */
            uint8_t pos=r*4u;
            rcproam_vm_row_start[r]=pos;
            rcproam_vm_row_stream[pos]=test_case%6u==0?0:test_case%6u==1?1:test_case%6u==2?2:test_case%6u==3?255:random16();
            rcproam_vm_row_stream[pos+1]=random16()&31u;
            rcproam_vm_row_stream[pos+2]=(test_case+r)&1u?0:255;
            rcproam_vm_row_stream[pos+3]=random16()&31u;
            rcproam_vm_row_addr[r]=(r&1u)?65535u:random16();
            for(uint8_t k=0;k<2;k++)rcproam_vm_row_head[r*2u+k]=random16();
        }
        memset(rcproam_vm_hot_rows,0xa5,RCPROAM_VM_HOT_ROWS_BYTES);
        hot_c_cycles+=measure(RcpReferenceHotRows);
        memcpy(expected_edges,rcproam_vm_hot_rows,RCPROAM_VM_HOT_ROWS_BYTES);
        memset(rcproam_vm_hot_rows,0xa5,RCPROAM_VM_HOT_ROWS_BYTES);
        hot_asm_cycles+=measure(RcProAmVmBuildHotRows);
        if(memcmp(expected_edges,rcproam_vm_hot_rows,RCPROAM_VM_HOT_ROWS_BYTES)){test_failure=7;test_done();}
        if(!RcpCheckBuilderAbi(RcProAmVmBuildHotRows)){test_failure=8;test_done();}
        hot_cases++;
    }
    for(test_case=0;test_case<256;test_case++){
        uint16_t address=(test_case&1u)?65535u:random16();
        rcproam_vm_row_addr[0]=address;
        rcproam_vm.fine_x=random16();rcproam_vm.fine_y=random16();
        if(test_case&1u)sei();else cli();
        if(!RcpCheckBuilderAbi(RcProAmVmPublishFrame) ||
           !!(SREG&_BV(SREG_I))!=!!(test_case&1u)){cli();test_failure=9;test_done();}
        cli();
        if(rcproam_vm_test_camera_base!=(uint16_t)(address+1u) ||
           rcproam_vm_test_fine_x!=rcproam_vm.fine_x || rcproam_vm_test_fine_y!=rcproam_vm.fine_y){test_failure=10;test_done();}
        publish_cases++;
    }
    for(test_case=0;test_case<1024;test_case++){
        uint8_t count=test_case<=RCPROAM_VM_RAM_TILES?test_case:random16()%(RCPROAM_VM_RAM_TILES+1u);
        if(test_case==RCPROAM_VM_RAM_TILES+1u || test_case==RCPROAM_VM_RAM_TILES+2u)count=RCPROAM_VM_RAM_TILES;
        rcproam_vm_ram_tile_used=count;
        for(uint8_t i=0;i<count;i++){
            uint16_t cell;
            if(test_case<=RCPROAM_VM_RAM_TILES)cell=((uint16_t)(i/29u+(test_case%24u))<<8)|(i%29u);
            else if(test_case==RCPROAM_VM_RAM_TILES+1u)cell=((uint16_t)((uint16_t)i*25u/count)<<8)|(i%29u);
            else if(test_case==RCPROAM_VM_RAM_TILES+2u)cell=((uint16_t)(23u+i/29u)<<8)|(i%29u);
            else cell=((uint16_t)(random16()%30u)<<8)|(random16()%29u);
            rcproam_vm_ram_tiles_list[i]=cell;
        }
        /* Most cases are valid row-major lists. Others deliberately include
         * stale/out-of-order rows and duplicate columns to check C semantics. */
        if(test_case&3u)for(uint8_t i=1;i<count;i++){
            uint16_t cell=rcproam_vm_ram_tiles_list[i];uint8_t j=i;
            while(j && rcproam_vm_ram_tiles_list[j-1u]>cell){
                rcproam_vm_ram_tiles_list[j]=rcproam_vm_ram_tiles_list[j-1u];j--;
            }
            rcproam_vm_ram_tiles_list[j]=cell;
        }
        memset(rcproam_vm_row_stream,0xa5,RCPROAM_VM_STREAM_BYTES);
        uint16_t elapsed=measure(RcpReferenceTileStream);
        stream_c_cycles+=elapsed;if(elapsed>stream_c_max)stream_c_max=elapsed;
        memcpy(expected_edges,rcproam_vm_row_stream,RCPROAM_VM_STREAM_BYTES);
        memcpy(expected_rows,rcproam_vm_row_start,RCPROAM_VM_SCAN_ROWS);
        memcpy(expected_edges+RCPROAM_VM_STREAM_BYTES,rcproam_vm_ram_tiles_list,count*2u);
        memset(rcproam_vm_row_stream,0xa5,RCPROAM_VM_STREAM_BYTES);
        memset(rcproam_vm_row_start,0x5a,RCPROAM_VM_SCAN_ROWS);
        elapsed=measure(RcProAmVmBuildRamTileStreamSorted);
        stream_asm_cycles+=elapsed;if(elapsed>stream_asm_max)stream_asm_max=elapsed;
        if(memcmp(expected_edges,rcproam_vm_row_stream,RCPROAM_VM_STREAM_BYTES) ||
           memcmp(expected_rows,rcproam_vm_row_start,RCPROAM_VM_SCAN_ROWS) ||
           memcmp(expected_edges+RCPROAM_VM_STREAM_BYTES,rcproam_vm_ram_tiles_list,count*2u) ||
           count!=rcproam_vm_ram_tile_used){test_failure=11;test_done();}
        if(!RcpCheckBuilderAbi(RcProAmVmBuildRamTileStreamSorted)){test_failure=12;test_done();}
        stream_cases++;
    }
    for(test_case=0;test_case<256;test_case++){
        uint16_t offset=random16()%(sizeof tiles-63u);
        copy_src=tiles+offset;
        /* Exercise aligned and unaligned destinations, including page carry.
         * The surrounding scratch bytes must survive the full 64-byte copy. */
        uint16_t dest=(test_case&1u)?(uint16_t)(240u+(test_case&15u)):(uint16_t)(test_case&63u);
        copy_dst=rcproam_vm_ram_tiles+dest;
        memset(rcproam_vm_ram_tiles,0xa5,384u);
        copy_old_cycles+=measure(copy_old);
        memcpy(expected_edges,rcproam_vm_ram_tiles,384u);
        memset(rcproam_vm_ram_tiles,0xa5,384u);
        copy_asm_cycles+=measure(copy_asm);
        if(memcmp(expected_edges,rcproam_vm_ram_tiles,384u)){test_failure=13;test_done();}
        if(!RcpCheckBuilderAbi(copy_asm)){test_failure=14;test_done();}
        copy_cases++;
    }
    for(test_case=0;test_case<2048;test_case++){
        uint32_t *masks=(uint32_t *)(rcproam_vm_ram_tiles+((test_case&1u)?16u:
            RCPROAM_VM_RAM_TILES*64u-RCPROAM_VM_SCAN_ROWS*4u));
        uint8_t prefix=(test_case>=896 && test_case%7u==0)?random16()%9u:0;
        uint8_t count=test_case<800?1:test_case<=832?test_case-800u:test_case<=864?
            RCPROAM_VM_RAM_TILES:random16()%(RCPROAM_VM_RAM_TILES-prefix+1u);
        if(test_case==865 || test_case==866)count=RCPROAM_VM_RAM_TILES;
        mask_source=masks;memset(masks,0,RCPROAM_VM_SCAN_ROWS*4u);
        for(uint8_t i=0;i<count;){
            uint8_t row=test_case<800?test_case/32u:test_case<=832?24:test_case<=864?test_case%25u:random16()%25u;
            uint8_t col=test_case<800?test_case%32u:test_case<=864?i:random16()&31u;
            if(test_case==865 || test_case==866){row=i%25u;col=(test_case==865?31u:28u)-(i>=25u);}
            uint32_t bit=(uint32_t)1u<<col;
            if(!(masks[row]&bit)){masks[row]|=bit;i++;}
        }
        mask_prefix(prefix);
        uint16_t elapsed=measure(RcpReferenceMaskList);
        mask_c_cycles+=elapsed;if(elapsed>mask_c_max)mask_c_max=elapsed;
        if(test_case==800)mask_c_zero=elapsed;
        if(test_case==866)mask_c_far=elapsed;
        memcpy(expected_edges,rcproam_vm_ram_tiles_list,sizeof rcproam_vm_ram_tiles_list);
        memcpy(expected_edges+sizeof rcproam_vm_ram_tiles_list,masks,RCPROAM_VM_SCAN_ROWS*4u);
        memcpy(expected_rows,rcproam_vm_row_start,RCPROAM_VM_SCAN_ROWS);
        uint8_t used=rcproam_vm_ram_tile_used,first=rcproam_vm_overlay_first_row,rows=rcproam_vm_overlay_row_count;
        mask_prefix(prefix);
        elapsed=measure(mask_asm);
        mask_asm_cycles+=elapsed;if(elapsed>mask_asm_max)mask_asm_max=elapsed;
        if(test_case==800)mask_asm_zero=elapsed;
        if(test_case==866)mask_asm_far=elapsed;
        if(memcmp(expected_edges,rcproam_vm_ram_tiles_list,sizeof rcproam_vm_ram_tiles_list) ||
           memcmp(expected_edges+sizeof rcproam_vm_ram_tiles_list,masks,RCPROAM_VM_SCAN_ROWS*4u) ||
           memcmp(expected_rows,rcproam_vm_row_start,RCPROAM_VM_SCAN_ROWS) ||
           used!=rcproam_vm_ram_tile_used || first!=rcproam_vm_overlay_first_row || rows!=rcproam_vm_overlay_row_count){
            test_failure=15;test_done();
        }
        /* The builder appends, so restore its initial count before the ABI call. */
        rcproam_vm_ram_tile_used=prefix;
        if(!RcpCheckBuilderAbi(mask_asm)){test_failure=16;test_done();}
        mask_cases++;
    }
    /* Every 1..3 cell rectangle origin, both byte/page crossings, all-empty,
     * all-occupied, random, insufficient and exact remaining capacity. */
    for(test_case=0;test_case<36000;test_case++){
        uint8_t *guard=rcproam_vm_ram_tiles+((test_case&1u)?15u:
            RCPROAM_VM_RAM_TILES*64u-102u);
        claim_source=(uint32_t *)(guard+1u);
        claim_fc=test_case%32u;claim_fr=(test_case/32u)%25u;
        claim_lc=claim_fc+(test_case/800u)%3u;
        if(claim_lc>31u)claim_lc=31u;
        claim_lr=claim_fr+(test_case/2400u)%3u;
        if(claim_lr>24u)claim_lr=24u;
        uint8_t group=test_case/7200u;
        guard[0]=0xa6;guard[101]=0x5b;
        for(uint8_t r=0;r<25;r++)claim_source[r]=group==0?0:group==1?
            0xffffffffUL:((uint32_t)random16()<<16)|random16();
        memcpy(expected_edges+128,guard,102);
        claim_available=32;
        RcpReferenceClaimRect();
        uint8_t need=claim_result;
        memcpy(guard,expected_edges+128,102);
        claim_available=group==0?32:group==1?0:group==2?random16()%10u:
            group==3?(need?need-1u:0):need;
        uint16_t elapsed=measure(RcpReferenceClaimRect);
        claim_c_cycles+=elapsed;if(elapsed>claim_c_max)claim_c_max=elapsed;
        uint8_t result=claim_result;
        memcpy(expected_edges,guard,102);
        memcpy(guard,expected_edges+128,102);
        elapsed=measure(claim_asm);
        claim_asm_cycles+=elapsed;if(elapsed>claim_asm_max)claim_asm_max=elapsed;
        if(result!=claim_result || memcmp(expected_edges,guard,102)){
            test_failure=17;test_done();
        }
        if(!RcpCheckBuilderAbi(claim_asm)){test_failure=18;test_done();}
        claim_cases++;
    }
    for(test_case=0;test_case<4096;test_case++){
        batch_first=test_case%33u;batch_count=(test_case/33u)%33u;
        if(batch_first+batch_count>32u)batch_count=32u-batch_first;
        rcproam_vm_ram_tile_used=batch_first+batch_count;
        memset(rcproam_vm_edge_pixels,0x5a,sizeof expected_edges);
        for(uint8_t i=0;i<32u;i++)rcproam_vm_edge_pixels[32u+i]=(uint8_t)(test_case+73u*i);
        memcpy(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges);
        memset(rcproam_vm_ram_tiles,0xa5,32u*64u);rcproam_car_palette[0]=0x5b;
        uint16_t elapsed=measure(RcpReferenceCopyBatch);
        batch_c_cycles+=elapsed;if(elapsed>batch_c_max)batch_c_max=elapsed;
        if(!batch_pixels_match()){test_failure=19;test_done();}
        memset(rcproam_vm_ram_tiles,0xa5,32u*64u);
        elapsed=measure(batch_asm);
        batch_asm_cycles+=elapsed;if(elapsed>batch_asm_max)batch_asm_max=elapsed;
        if(!batch_pixels_match()){test_failure=20;test_done();}
        if(!RcpCheckBuilderAbi(batch_asm) || !batch_pixels_match()){test_failure=21;test_done();}
        batch_cases++;
    }
    /* 12 frames x all 64 X/Y phases x eight ink/background/tile permutations.
     * Compare every RAM tile, including transparent pixels and unused tiles. */
    for(test_case=0;test_case<6144;test_case++){
        part_x=test_case&7u;part_y=(test_case>>3)&7u;part_frame=(test_case>>6)%12u;
        part_cols=part_x?2u:1u;part_ink=(test_case/768u)*37u;
        memset(rcproam_vm_edge_pixels,0x5a,128u);
        for(uint8_t i=0;i<4u;i++)part_ids[i]=(test_case*7u+i*11u)&31u;
        memcpy(expected_edges+256u,rcproam_vm_edge_pixels,128u);
        part_reset();uint16_t elapsed=measure(particle_c);
        particle_c_cycles+=elapsed;if(elapsed>particle_c_max)particle_c_max=elapsed;
        for(uint8_t i=0;i<4u;i++)memcpy(expected_edges+i*64u,rcproam_vm_ram_tiles+part_ids[i]*64u,64u);
        part_reset();elapsed=measure(particle_asm);
        particle_asm_cycles+=elapsed;if(elapsed>particle_asm_max)particle_asm_max=elapsed;
        if(!part_pixels_match()){test_failure=22;test_done();}
        if(!RcpCheckBuilderAbi(particle_asm) || !part_pixels_match()){test_failure=23;test_done();}
        particle_cases++;
    }
    for(test_case=0;test_case<8192;test_case++){
        rcproam_vm.fine_x=test_case<1024?test_case&7u:random16();
        rcproam_vm.fine_y=test_case<1024?(test_case>>3)&7u:random16();
        rcproam_vm_band_rows=test_case%5u==0?0:test_case%5u==1?1:test_case%5u==2?24:test_case%5u==3?25:255;
        rcproam_vm_band_sprites=test_case%3u;
        for(uint8_t i=0;i<40u;i++)footprint_sprites[i]=random16();
        for(uint8_t i=0;i<8u;i++)footprint_sprites[i*5u+2u]=(test_case+i)%3u;
        memset(rcproam_vm_edge_pixels,0xa5,sizeof expected_edges);
        uint16_t elapsed=measure(footprint_c);
        footprint_c_cycles+=elapsed;if(elapsed>footprint_c_max)footprint_c_max=elapsed;
        memcpy(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges);
        memcpy(expected_rows,footprint_sprites,sizeof footprint_sprites);
        memset(rcproam_vm_edge_pixels,0xa5,sizeof expected_edges);
        elapsed=measure(footprint_asm);
        footprint_asm_cycles+=elapsed;if(elapsed>footprint_asm_max)footprint_asm_max=elapsed;
        if(memcmp(expected_edges,rcproam_vm_edge_pixels,sizeof expected_edges) ||
           memcmp(expected_rows,footprint_sprites,sizeof footprint_sprites)){test_failure=24;test_done();}
        if(!RcpCheckBuilderAbi(footprint_asm)){test_failure=25;test_done();}
        footprint_cases++;
    }
    for(test_case=0;test_case<EXPAND_SOURCE_COUNT*8u;test_case++){
        uint16_t source=test_case/8u;
        expand_source=expand_blob+pgm_read_word(expand_offsets+source);
        const uint8_t *src=expand_source;uint8_t n=0;
        /* Independent byte decoder plus exact uncompressed production art. */
        while(n<128u){
            uint8_t token=pgm_read_byte(src++);
            if(token<128u)expected_edges[n++]=token;
            else{
                uint8_t distance=(token&127u)+1u,length=pgm_read_byte(src++);
                if(length<3u || distance>n || (uint16_t)n+length>128u){test_failure=26;test_done();}
                while(length--){expected_edges[n]=expected_edges[n-distance];n++;}
            }
        }
        if(source<17u)for(uint8_t i=0;i<128u;i++)if(expected_edges[i]!=pgm_read_byte(expand_car_pixels+source*128u+i)){
            test_failure=27;test_done();
        }
        static const uint8_t offsets[8]={0,1,7,63,64,127,191,255};
        expand_dest=rcproam_vm_ram_tiles+offsets[test_case&7u];
        memset(rcproam_vm_ram_tiles,0xa5,512u);memset(rcproam_vm_edge_pixels,0x5a,sizeof expected_edges);
        rcproam_car_palette[0]=0x5b;uint16_t elapsed=measure(expand_old);
        expand_old_cycles+=elapsed;if(elapsed>expand_old_max)expand_old_max=elapsed;
        if(source<17u)expand_real_old_cycles+=elapsed;
        if(!expand_matches()){test_failure=28;test_done();}
        memset(rcproam_vm_ram_tiles,0xa5,512u);elapsed=measure(expand_asm);
        expand_asm_cycles+=elapsed;if(elapsed>expand_asm_max)expand_asm_max=elapsed;
        if(source<17u){expand_real_asm_cycles+=elapsed;expand_real_cases++;}
        if(!expand_matches()){test_failure=29;test_done();}
        if(!RcpCheckBuilderAbi(expand_asm) || !expand_matches()){test_failure=30;test_done();}
        expand_cases++;
    }
    if(!edge_asm_cycles || edge_asm_cycles>=edge_c_cycles || !row_asm_cycles || row_asm_cycles>=row_c_cycles ||
       !hot_asm_cycles || hot_asm_cycles>=hot_c_cycles || !stream_asm_cycles || stream_asm_cycles>=stream_c_cycles ||
       !copy_asm_cycles || copy_asm_cycles>=copy_old_cycles || !mask_asm_cycles || mask_asm_cycles>=mask_c_cycles ||
       !claim_asm_cycles || claim_asm_cycles>=claim_c_cycles || !batch_asm_cycles || batch_asm_cycles>=batch_c_cycles ||
       !particle_asm_cycles || particle_asm_cycles>=particle_c_cycles ||
       !footprint_asm_cycles || footprint_asm_cycles>=footprint_c_cycles ||
       !expand_asm_cycles || expand_asm_cycles>=expand_old_cycles){test_failure=6;test_done();}
    test_passed=1;test_done();
}
