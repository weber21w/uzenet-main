/* Direct flash/RAM tile drawing from current live scene cells. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "config.h"
#include "audio.h"
#include "spi_terrain.h"
#include "archive.h"
#include "load_context.h"
#include "campaign.h"
#include "net.h"
#include "online.h"
#if DIRECT_COURSE == 3
#include "spring_cells.h"
extern uint8_t direct_pose_limits[];

#endif
#include <spiram.h>
#if DIRECT_COURSE == 4
#include "presentation.h"
#endif
extern const uint8_t direct_background_tiles[] PROGMEM,direct_world_map[] PROGMEM,
 direct_background_upper[] PROGMEM,direct_background_lower[] PROGMEM,direct_pair_colors[] PROGMEM;

extern uint8_t ram_tiles[],direct_pair_lut[];
#ifdef DIRECT_TILE_COW
extern uint8_t direct_tile_refs[],direct_shadow_ids[];
extern volatile uint8_t direct_pair_count;
extern volatile uint8_t direct_shared_merges,direct_cow_copies;
extern uint8_t MmDirectCompact(void);
extern void MmDirectDetach(uint8_t,uint16_t);
#endif
#ifdef DIRECT_COMPACT_KEYS
/* Low byte is the union, high byte the intersection of the source rows. */
extern uint16_t MmDirectMaskSpan(const uint8_t *,uint8_t);
#endif
#ifdef MM_SPRITES_SPI
#ifdef DIRECT_COMPACT_KEYS
extern uint8_t direct_original_low[],direct_original_high[];
extern void MmDirectRestoreMap(void);
extern void MmDirectScrollMapForward(void),MmDirectScrollMapBackward(void);
static void remember_tile(uint8_t tile,uint8_t value){if(tile<28)direct_original_low[tile]=value;else direct_original_high[tile-28]=value;}
#else
extern uint16_t direct_dirty_cells[];
#endif
extern uint8_t direct_pair_keys[];
uint8_t direct_map_coarse=255;
static const uint8_t clip_masks[64] PROGMEM={
 1,3,7,15,31,63,127,255,2,6,14,30,62,126,254,0,
 4,12,28,60,124,252,0,0,8,24,56,120,248,0,0,0,
 16,48,112,240,0,0,0,0,32,96,224,0,0,0,0,0,
 64,192,0,0,0,0,0,0,128,0,0,0,0,0,0,0};
#ifdef DIRECT_ODD_GLYPHS
/* Clip the shifted ten-pixel cell against its original eight opacity bits. */
static const uint8_t odd_clip_masks[20] PROGMEM={1,7,31,127,6,30,126,254,24,120,248,248,96,224,224,224,128,128,128,128};
extern const uint8_t direct_odd_glyphs[] PROGMEM;
#endif
#endif
extern const uint8_t direct_glyph_masks_a[],direct_glyph_masks_b[] PROGMEM;
#ifdef MM_SPRITES_SPI
extern void MmDirectBlitPart(uint8_t,uint8_t *,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern const uint8_t direct_glyph_masks[] PROGMEM;
#if defined(DIRECT_MIRRORED_MASKS) || defined(DIRECT_SHARED_MASKS)
extern const uint8_t direct_glyph_mask_map[],direct_reverse_nibble[] PROGMEM;
#endif
#else
extern void MmDirectBlitPart(const uint8_t *,uint8_t *,uint8_t,uint8_t,const uint8_t *,uint8_t);
#endif
extern const uint8_t direct_glyph_rows_a[],direct_glyph_rows_b[],direct_glyph_row_map[];
#ifdef DIRECT_FLASH_GLYPHS
extern const uint8_t direct_flash_glyph_map[],direct_flash_glyphs[] PROGMEM;
#endif
#ifdef DIRECT_ENCODED_GLYPHS
extern void MmDirectBlitEncodedPart(uint8_t,uint8_t *,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern void MmDirectDecodeTile(uint8_t *);
#endif
#ifdef DIRECT_RAW_FIRST
extern const uint8_t direct_flat_raw_glyphs[] PROGMEM;
#endif
#ifdef DIRECT_FLASH_RAW_ROWS
extern void MmDirectBlitFlashRowsPart(uint8_t,uint8_t *,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern const uint8_t direct_flash_glyph_row_map[] PROGMEM;
#endif
extern void MmDirectCopyTile(uint8_t *,const uint8_t *);
extern void MmDirectCopyMap(const uint8_t *);
uint8_t direct_cells[10*3];
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
extern ScenePose direct_poses[8];
extern volatile uint8_t direct_pose_count;
extern const uint8_t direct_pose_cells[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
extern void MmDirectEmitPose(const uint8_t *,uint8_t *,const ScenePose *,uint8_t);
extern void MmDirectEmitFlatPose(uint8_t *,const ScenePose *);
volatile uint8_t direct_cell_count,direct_used,direct_overflow,direct_run=1,direct_paused;
volatile uint16_t direct_frame,direct_draws,direct_missed;
volatile uint16_t direct_view_top=656;
volatile uint8_t direct_fine_y,direct_view_limited,direct_bank_rows;

extern uint8_t MmDirectLiveTick(void);
extern void MmDirectBuildScene(void),MmDirectResults(void),MmDirectHud(void);
volatile uint8_t direct_hud_enabled,direct_hud_digits[4];
volatile uint8_t direct_results;
extern volatile uint8_t direct_arena;
extern uint8_t MmDirectBoot(uint8_t);
extern uint8_t MmCampaignLeave(uint8_t);
extern volatile uint8_t direct_live_enabled,direct_pad_override;
extern volatile uint16_t direct_live_pads[2];

#if DIRECT_COURSE == 0
extern const uint8_t direct_rail_patches[] PROGMEM;
static void rails(uint8_t coarse){
    uint8_t mask=0;
    for(uint8_t i=0;i<direct_pose_count;++i){
        uint8_t pose=direct_poses[i].pose;
        if(pose==DIRECT_RAIL_FIRST)mask|=1;
        if(pose==DIRECT_RAIL_FIRST+1)mask|=2;
    }
    if(!mask)return;
    const uint8_t *p=direct_rail_patches;uint8_t count=pgm_read_byte(p++);
    while(count--){
        uint8_t row=pgm_read_byte(p++)-coarse,col=pgm_read_byte(p++);
        if(row<25)vram[(uint16_t)row*28+col]=pgm_read_byte(p+mask);
        p+=4;
    }
}
#endif

extern void MmDirectPairsReset(void);
void MmDirectRender(void){
    MmDirectPairsReset();
#ifdef MM_SPRITES_SPI
    /* Restore the previous composite cells before dynamic map patches update
       the retained viewport. Simulation scratch is refetched below. */
    if(
#ifdef DIRECT_TILE_COW
       direct_map_coarse==(direct_view_top>>3)
#else
       direct_map_coarse!=255
#endif
    ){
#if defined(DIRECT_COMPACT_KEYS)
        /* The prefix is retired scratch and will be refetched. Retain only
           background cells in the cache tail; no per-tile address list. */
        MmDirectRestoreMap();
#elif !defined(DIRECT_TILE_COW)
        for(uint8_t i=0;i<direct_used;++i)vram[direct_dirty_cells[i]]=direct_pair_keys[i*2+1];
#endif
    }
#endif
#if DIRECT_COURSE == 3 || DIRECT_COURSE == 5
    extern void MmDirectBackgroundEffects(void);
    MmDirectBackgroundEffects();
#endif
    uint8_t fine=direct_fine_y,clip=DIRECT_VIEW_HEIGHT+fine;
    uint8_t coarse=direct_view_top>>3,edge=coarse<DIRECT_BANK_CUT?DIRECT_BANK_CUT-coarse:0;
#ifndef MM_SPRITES_SPI
    const uint8_t *map=direct_world_map+(uint16_t)coarse*28;
#endif
    direct_bank_rows=edge?edge:255;
    SetTileTable((const char *)(coarse<DIRECT_BANK_CUT?direct_background_upper:direct_background_lower));
#ifdef MM_SPRITES_SPI
    uint16_t map=DIRECT_WORLD_MAP_SPI+(uint16_t)coarse*28;
#ifdef DIRECT_TILE_COW
    if(direct_map_coarse==coarse)SpiRamReadInto(0,map,vram,249);
    else SpiRamReadInto(0,map,vram,DIRECT_VRAM_BYTES);
#else
    if(direct_map_coarse!=255 && (uint8_t)(coarse-direct_map_coarse+1)<3){
        if(coarse==direct_map_coarse)SpiRamReadInto(0,map,vram,249);
        else if(coarse>direct_map_coarse){
#ifdef DIRECT_COMPACT_KEYS
            MmDirectScrollMapForward();
#else
            memmove(vram+249,vram+277,DIRECT_VRAM_BYTES-277);
#endif
            SpiRamReadInto(0,map,vram,249);SpiRamReadInto(0,map+DIRECT_VRAM_BYTES-28,vram+DIRECT_VRAM_BYTES-28,28);
        }else{
#ifdef DIRECT_COMPACT_KEYS
            MmDirectScrollMapBackward();
#else
            memmove(vram+277,vram+249,DIRECT_VRAM_BYTES-277);
#endif
            SpiRamReadInto(0,map,vram,277);
        }
    }else SpiRamReadInto(0,map,vram,DIRECT_VRAM_BYTES);
#endif
    direct_map_coarse=coarse;
#else
    MmDirectCopyMap(map);
#endif
    direct_used=0;direct_overflow=0;
#ifdef DIRECT_TILE_COW
    direct_shared_merges=0;direct_cow_copies=0;
#endif

#if DIRECT_COURSE == 0
    rails(coarse);
#endif
#ifdef MM_SPRITES_SPI
#ifndef DIRECT_RAW_FLASH_CACHE
    uint8_t rowdata[32],last_glyph=255;
#endif
#if defined(DIRECT_ENCODED_GLYPHS) && !defined(DIRECT_ODD_GLYPHS)
    uint8_t last_encoded=0;
#endif
#endif
    for(uint8_t pose=direct_pose_count;pose;){
        const ScenePose *p=direct_poses+--pose;
#if DIRECT_COURSE == 0
        uint8_t railing=p->pose==DIRECT_RAIL_FIRST || p->pose==DIRECT_RAIL_FIRST+1;
#endif
#if DIRECT_COURSE == 3
        uint8_t chunks=1;
        if(p->pose==254){
            chunks=(p->x+9)/10;
        }
        for(uint8_t chunk=chunks;chunk--;){
#endif
        uint8_t n;
        if(p->pose==251){
            extern uint8_t MmDirectShatterCells(uint8_t *,const ScenePose *);
            n=MmDirectShatterCells(direct_cells,p);
        }else
#if DIRECT_COURSE == 3
        if(p->pose==254){
            uint8_t last=(chunk+1)*10;if(last>p->x)last=p->x;
            n=MmDirectSpringCells(direct_cells,chunk*10,last,p->owner,p->y);
        }else if(p->pose>=128){n=(p->pose&7)+1;MmDirectEmitFlatPose(direct_cells,p);}else
#endif
#if DIRECT_COURSE == 4
        if(p->pose==254){n=MmParticlesEmit(direct_cells,p->owner,direct_particles.clock);}else
#endif
        {
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 5
            if(p->pose==252){
                extern uint8_t MmDirectBlackCells(uint8_t *,const ScenePose *);
                n=MmDirectBlackCells(direct_cells,p);
            }else
#endif
            {
            const uint8_t *data=direct_pose_cells+pgm_read_word(direct_pose_offsets+p->pose);
            n=pgm_read_byte(data);MmDirectEmitPose(data+2,direct_cells,p,n);
            }
        }
#if DIRECT_COURSE == 3
        if(p->pose!=254 && n>direct_pose_limits[pose])n=direct_pose_limits[pose];
#endif
        for(uint8_t i=n;i;){
        const uint8_t *c=direct_cells+(uint8_t)(--i*3);
#ifdef DIRECT_RGB_REVERSE
        uint8_t x=c[0],glyph=c[2];int16_t y=(int16_t)c[1]-7;
#define CELL_GLYPH glyph
#else
        int16_t x=c[0],y=(int16_t)c[1]-7;
#define CELL_GLYPH (c[2])
#endif
#ifdef MM_SPRITES_SPI
        if(x>=224 || y>=DIRECT_VIEW_HEIGHT)continue;
#endif
#ifdef DIRECT_FLASH_GLYPHS
        uint8_t cached=
#ifdef DIRECT_FLASH_GLYPH_COUNT
            CELL_GLYPH>=DIRECT_FLASH_GLYPH_COUNT?255:
#endif
            pgm_read_byte(direct_flash_glyph_map+CELL_GLYPH);
#endif
#ifdef DIRECT_ENCODED_GLYPHS
#ifdef DIRECT_SPI_ENCODED_GLYPHS
#ifdef DIRECT_FLASH_RAW_ROWS
        uint8_t flash_rows=cached!=255;
        uint8_t encoded=!flash_rows && !(x&1);
#else
        uint8_t encoded=!(x&1);
#endif
#else
        uint8_t encoded=cached!=255 && !(x&1);
#endif
#ifdef DIRECT_ODD_GLYPHS
        uint8_t odd_index=CELL_GLYPH-DIRECT_ODD_FIRST;
        if(odd_index>=8){
            odd_index=CELL_GLYPH-DIRECT_ODD_SECOND;
            odd_index=odd_index<8?odd_index+8:255;
        }
        uint8_t shifted=(x&1) && odd_index<16;
        if(odd_index>=16)encoded=0;
        if(shifted){--x;encoded=2;}
        if(cached==255){direct_overflow=1;return;}
        uint8_t span=shifted?10:8;
#endif
#ifdef DIRECT_RAW_FIRST
        uint8_t raw_flat=!encoded && (uint8_t)(CELL_GLYPH-DIRECT_RAW_FIRST)<DIRECT_RAW_COUNT;
#endif
#endif
        uint16_t row_offset=(uint16_t)CELL_GLYPH*8;
#ifdef MM_SPRITES_SPI
#ifdef DIRECT_RAW_FLASH_CACHE
        if(cached==255){direct_overflow=1;return;}
        const uint8_t *rows=direct_flash_glyphs+(uint16_t)cached*32;
#else
        const uint8_t *rows=rowdata;
#ifdef DIRECT_ENCODED_GLYPHS
#if DIRECT_COURSE == 2
        uint8_t flash_encoded=encoded;
        if(flash_encoded)rows=direct_flash_glyphs+(uint16_t)cached*32;
#elif defined(DIRECT_FLASH_RAW_ROWS)
        uint8_t flash_encoded=0;
        if(flash_rows)rows=direct_flash_glyph_row_map+(uint16_t)cached*8;
#elif DIRECT_COURSE == 3 || DIRECT_COURSE == 5
        extern const uint8_t direct_flash_raw_prefix[] PROGMEM;
        uint8_t flash_encoded=encoded && cached<
#if DIRECT_COURSE == 3
            DIRECT_FLASH_ROW_CACHE;
#else
            DIRECT_FLASH_RAW_PREFIX;
#endif
        if(flash_encoded)rows=direct_flash_raw_prefix+(uint16_t)cached*32;
#else
        uint8_t flash_encoded=0;
#endif
#endif
#endif
#ifdef DIRECT_ODD_GLYPHS
        if(cached!=255)rows=shifted?direct_odd_glyphs+(uint16_t)odd_index*40:direct_flash_glyphs+(uint16_t)cached*32;
#endif
#if defined(DIRECT_MIRRORED_MASKS) || defined(DIRECT_SHARED_MASKS)
        uint8_t mask_id=pgm_read_byte(direct_glyph_mask_map+CELL_GLYPH);
        const uint8_t *mask=direct_glyph_masks+(uint16_t)(mask_id&127)*8;
#else
        const uint8_t *mask=direct_glyph_masks+row_offset;
#endif
#else
        const uint8_t *glyph=direct_glyph_row_map+row_offset;
        const uint8_t *rows=CELL_GLYPH<DIRECT_GLYPH_SPLIT?direct_glyph_rows_a:direct_glyph_rows_b;
        const uint8_t *mask=CELL_GLYPH<DIRECT_GLYPH_SPLIT?direct_glyph_masks_a:direct_glyph_masks_b;
#endif
        uint8_t sy=y<0?-y:0;y+=fine;
        while(sy<8){
#ifdef DIRECT_RGB_REVERSE
            /* sy already clips negative Y. Both sums fit in one byte. */
            uint8_t py=y+sy;if(py>=clip)break;
#else
            int16_t py=y+sy;if(py>=clip)break;
#endif
            uint8_t line=(uint8_t)py;
            uint8_t h=8-(line&7);if(h>8-sy)h=8-sy;if(h>clip-py)h=clip-py;
            uint8_t bits=0;
#ifdef MM_SPRITES_SPI
            uint8_t solid=255;
#endif
#ifdef DIRECT_COMPACT_KEYS
            uint16_t opacity=MmDirectMaskSpan(mask+sy,h);
            bits=(uint8_t)opacity;solid=(uint8_t)(opacity>>8);
#else
            for(uint8_t r=0;r<h;++r)
#ifdef MM_SPRITES_SPI
            {
             uint8_t m=pgm_read_byte(mask+sy+r);
             bits|=m;solid&=m;}
#else
                bits|=pgm_read_byte(mask+pgm_read_byte(glyph+sy+r));
#endif
#endif
#ifdef DIRECT_MIRRORED_MASKS
            /* Reversal distributes over both OR and AND: reverse the two
               aggregates once instead of reversing every source row. */
            if(mask_id&128){
                bits=(pgm_read_byte(direct_reverse_nibble+(bits&15))<<4)|pgm_read_byte(direct_reverse_nibble+(bits>>4));
                solid=(pgm_read_byte(direct_reverse_nibble+(solid&15))<<4)|pgm_read_byte(direct_reverse_nibble+(solid>>4));
            }
#endif
            uint8_t sx=x<0?-x:0;
            while(sx<
#ifdef DIRECT_ODD_GLYPHS
            span
#else
            8
#endif
            ){
#ifdef DIRECT_RGB_REVERSE
                uint8_t px=x+sx;if(px>=224)break;
#else
                int16_t px=x+sx;if(px>=224)break;
#endif
                uint8_t column=(uint8_t)px;
                uint8_t w=8-(column&7);
#ifdef DIRECT_ODD_GLYPHS
                if(w>span-sx)w=span-sx;
                uint8_t keep=shifted?pgm_read_byte(odd_clip_masks+(sx>>1)*4+(w>>1)-1):pgm_read_byte(clip_masks+sx*8+w-1);
#else
                if(w>8-sx)w=8-sx;
#ifdef MM_SPRITES_SPI
                uint8_t keep=pgm_read_byte(clip_masks+sx*8+w-1);
#endif
#endif
#ifdef MM_SPRITES_SPI
                if(bits&keep){
#else
                uint8_t keep=(1u<<w)-1;
                if((bits>>sx)&keep){
#endif
#if defined(MM_SPRITES_SPI) && !defined(DIRECT_RAW_FLASH_CACHE)
                    if(
#ifdef DIRECT_FLASH_RAW_ROWS
                       !flash_rows &&
#endif
#ifdef DIRECT_ENCODED_GLYPHS
                       !flash_encoded &&
#endif
                       (last_glyph!=CELL_GLYPH
#ifdef DIRECT_ENCODED_GLYPHS
                       || last_encoded!=encoded
#endif
                    )){
#ifdef DIRECT_FLASH_GLYPHS
#ifdef DIRECT_RAW_FIRST
                        if(raw_flat)MmDirectCopyTile(rowdata,direct_flat_raw_glyphs+(uint16_t)(CELL_GLYPH-DIRECT_RAW_FIRST)*32);
                        else
#endif
                        if(cached!=255){
#ifdef DIRECT_FLASH_RAW_ROWS
                            /* All cached cells take the direct flash-row path. */
#elif defined(DIRECT_FLASH_ROW_CACHE)
                            extern void MmDirectCopyCachedTile(uint8_t *,uint8_t);
                            MmDirectCopyCachedTile(rowdata,cached);
#else
                            MmDirectCopyTile(rowdata,direct_flash_glyphs+(uint16_t)cached*32);
#endif
                        }
                        else
#endif
                        {
#ifdef DIRECT_SPI_GLYPH_ROWS
                            uint16_t at=DIRECT_SPRITE_GLYPHS_SPI+(uint16_t)CELL_GLYPH*16;
                            uint16_t ids[8];SpiRamReadInto(0,at,ids,16);
                            for(uint8_t r=0;r<8;++r)SpiRamReadInto(0,DIRECT_SPI_GLYPH_ROWS+ids[r]*4,rowdata+r*4,4);
#else
                            SpiRamReadInto(0,DIRECT_SPRITE_GLYPHS_SPI+(uint16_t)CELL_GLYPH*32,rowdata,32);
#endif
                        }
#ifdef DIRECT_ENCODED_GLYPHS
                        if(
#ifndef DIRECT_SPI_ENCODED_GLYPHS
                           cached!=255 &&
#endif
                           !encoded
#ifdef DIRECT_RAW_FIRST
                           && !raw_flat
#endif
                        )MmDirectDecodeTile(rowdata);
                        last_encoded=encoded;
#endif
                        last_glyph=CELL_GLYPH;
                    }
#endif
                    uint8_t row=line>>3;uint16_t cell=(uint16_t)row*28+(column>>3);uint8_t tile=vram[cell];
#if DIRECT_COURSE == 0
                    /* Static rail pixels are already present in ROM. Reapply
                       them only over sprites drawn behind this rail, preserving
                       native occlusion without allocating railing RAM tiles. */
                    if(!railing || tile<DIRECT_TILES){
#endif
                    if(tile>=DIRECT_TILES
#ifdef DIRECT_TILE_COW
                       || (direct_tile_refs[tile]&3)==3
#endif
                    ){
#ifdef DIRECT_TILE_COW
                        const uint8_t *bank=(row<edge)?direct_background_upper:direct_background_lower;
                        if(direct_used==DIRECT_TILES){if(!MmDirectCompact()){direct_overflow=1;return;}tile=vram[cell];}
                        uint8_t fresh=direct_used++;
                        uint8_t original=tile<DIRECT_TILES?direct_shadow_ids[tile]:tile;
                        if(tile<DIRECT_TILES){
                            MmDirectDetach(tile,cell);memcpy(ram_tiles+(uint16_t)fresh*32,ram_tiles+(uint16_t)tile*32,32);
                        }else MmDirectCopyTile(ram_tiles+(uint16_t)fresh*32,bank+(uint16_t)(tile-DIRECT_TILES)*32);
                        remember_tile(fresh,cell);direct_tile_refs[fresh]=cell>>8;
                        direct_shadow_ids[fresh]=original;
                        vram[cell]=fresh;tile=fresh;
#else
                        if(direct_used==DIRECT_TILES){direct_overflow=1;return;}
                        uint8_t fresh=direct_used++;
#ifdef MM_SPRITES_SPI
                        /* Pair reverse keys occupy even bytes only. Odd
                           bytes retain original ROM tile IDs; the unused
                           RAM-tile alignment gap holds39 cell indices. */
#ifdef DIRECT_COMPACT_KEYS
                        remember_tile(fresh,tile);
#else
                        direct_dirty_cells[fresh]=cell;direct_pair_keys[fresh*2+1]=tile;
#endif
#endif
                        const uint8_t *bank=(row<edge)?direct_background_upper:direct_background_lower;
                        MmDirectCopyTile(ram_tiles+(uint16_t)fresh*32,bank+(uint16_t)(tile-DIRECT_TILES)*32);
                        vram[cell]=fresh;tile=fresh;
#endif
                    }
#ifdef DIRECT_ENCODED_GLYPHS
                    if(encoded)MmDirectBlitEncodedPart(sy,ram_tiles+(uint16_t)tile*32+(line&7)*4+((column&7)>>1),w|(flash_encoded?128:0)|((solid&keep)==keep
#ifdef DIRECT_ODD_GLYPHS
                        && !shifted
#endif
                        ?64:0)
#ifdef DIRECT_ODD_GLYPHS
                        |(shifted?32:0)
#endif
                        ,h,rows,sx);
                    else
#endif
#ifdef DIRECT_FLASH_RAW_ROWS
                    if(flash_rows)MmDirectBlitFlashRowsPart(sy,ram_tiles+(uint16_t)tile*32+(line&7)*4+((column&7)>>1),w|((column&1)<<7)|((solid&keep)==keep?64:0)|(cached>=DIRECT_FLASH_ROW_CACHE?32:0),h,rows,sx);
                    else
#endif
                    MmDirectBlitPart(
#ifdef MM_SPRITES_SPI
                        sy,
#else
                        glyph+sy,
#endif
                        ram_tiles+(uint16_t)tile*32+(line&7)*4+((column&7)>>1),w|((column&1)<<7)
#ifdef MM_SPRITES_SPI
                        |((solid&keep)==keep?64:0)
#endif
                        ,h,rows,sx);
#if DIRECT_COURSE == 0
                    }
#endif
                }
                sx+=w;
            }
            sy+=h;
        }
    }
#if DIRECT_COURSE == 3
    }
#endif
    }

#undef CELL_GLYPH
    ++direct_draws;
}
extern void MmDirectBootMessage(uint8_t);
__attribute__((noinline,noclone)) static void start_game(uint8_t allow_arena){
    MmAudioStop();
    direct_hud_enabled=0;direct_results=0;direct_cell_count=0;MmDirectBootMessage(0);
    __asm__ volatile(".global mm_direct_boot_begin\nmm_direct_boot_begin:":::"memory");
    uint8_t loaded=MmDirectBoot(allow_arena);
    if(loaded){MmDirectBuildScene();SetTileTable((const char *)direct_background_tiles);MmDirectRender();MmDirectHud();}
    if(!loaded){extern volatile uint8_t direct_load_status;MmDirectBootMessage(direct_load_status);}
    uint16_t boundary=GetVsyncCounter();
    while(GetVsyncCounter()==boundary){}
    SetRenderingParameters(DIRECT_VIEW_LINE,DIRECT_VIEW_HEIGHT);ClearVsyncFlag();
    if(loaded){
        extern void MmAudioPreparePitch(void);MmAudioPreparePitch();
        MmAudioStart(7);
        for(uint8_t intro=0;intro<113;++intro){WaitVsync(1);MmAudioFrame();MmDirectBuildScene();MmDirectRender();MmDirectHud();}
        MmAudioStart(DIRECT_COURSE);MmDirectBuildScene();MmDirectRender();MmDirectHud();ClearVsyncFlag();
    }
    __asm__ volatile(".global mm_direct_boot_end\nmm_direct_boot_end:":::"memory");
    direct_run=1; /* Keep completion observable after SetRenderingParameters. */
}
static uint8_t manager_return_pending;
__attribute__((noinline,noclone)) static void return_manager(void){
    extern uint8_t ram_tiles[];extern volatile uint8_t direct_load_status;
    MmAudioStop();direct_hud_enabled=0;direct_live_enabled=0;manager_return_pending=1;
    MmDirectBootMessage(0);direct_load_status=MmStorageReturnManager(ram_tiles);
    MmDirectBootMessage(direct_load_status);
}
int main(void){
    memcpy_P(direct_pair_lut,direct_pair_colors,DIRECT_PAIR_BYTES);
    extern void MmDirectPairsInit(void);MmDirectPairsInit();
#if DIRECT_VIEW_HEIGHT % 8
    SetRenderingParameters(DIRECT_VIEW_LINE,DIRECT_VIEW_HEIGHT);
#endif
    SetTileTable((const char *)direct_background_tiles);
    WaitVsync(1);start_game(1);
    uint8_t network_screen=direct_online;
    if(direct_online && !MmOnlineStart(GetVsyncCounter()*17u))NetStop(17);
    uint16_t initial_ui=ReadJoypad(0);
    uint8_t start_held=!!(initial_ui&BTN_START);
    uint8_t restart_held=(initial_ui&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
    for(;;){
        if(direct_online){
            while(!GetVsyncFlag())NetPump(GetVsyncCounter()*17u);
            ClearVsyncFlag();NetPump(GetVsyncCounter()*17u);
        }else WaitVsync(1);
        __asm__ volatile(".global mm_direct_field_begin\nmm_direct_field_begin:":::"memory");
        uint16_t ui_pad=ReadJoypad(0);
        uint8_t start=!!(ui_pad&BTN_START);
        uint8_t restart=(ui_pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
        if(direct_online && direct_live_enabled){
            uint8_t action=MmOnlineFrame(ui_pad,GetVsyncCounter()*17u);
            if(action==MM_ONLINE_LOAD || action==MM_ONLINE_MENU){
                uint8_t saved=action==MM_ONLINE_LOAD?MmCampaignLeave(1):MmCampaignNetworkExit();
                if(saved)return_manager();
                else NetStop(19);
                goto field_done;
            }
            if(action==MM_ONLINE_WAIT){
                extern void MmDirectNetworkMessage(uint8_t);
                MmAudioStop();direct_hud_enabled=0;MmDirectNetworkMessage(net_error);network_screen=1;
                goto field_done;
            }
            if(network_screen){
#ifdef MM_SPRITES_SPI
                direct_map_coarse=255;
#endif
                MmAudioStart(DIRECT_COURSE);network_screen=0;
            }
            MmAudioFrame();
            if(SimComplete(&game)){
                if(!direct_results){extern void MmAudioResult(void);MmAudioResult();}
                direct_hud_enabled=0;MmDirectResults();direct_results=1;
            }else{direct_results=0;MmDirectBuildScene();MmDirectRender();MmDirectHud();}
            goto field_done;
        }
        if((restart && !restart_held && direct_live_enabled) || (direct_results && start && !start_held)){
            restart_held=restart;
            if(MmCampaignLeave(!restart))return_manager();
            start_held=1;continue;
        }
        restart_held=restart;
        if(!direct_live_enabled){
            uint8_t held=!!(ReadJoypad(0)&BTN_START);
            if(held && !start_held){if(manager_return_pending)return_manager();else start_game(1);start_held=1;continue;}
            start_held=held;
        }else if(direct_results){
            MmAudioFrame();MmDirectResults();
            start_held=start;
        }else if(direct_run){
            if(!direct_pad_override){direct_live_pads[0]=ReadJoypad(0);direct_live_pads[1]=ReadJoypad(1);}
            uint8_t complete=MmDirectLiveTick();
            if(mm_terrain_status){
                extern volatile uint8_t direct_load_status;
                MmAudioStop();direct_live_enabled=0;direct_hud_enabled=0;
                direct_load_status=MM_ARCHIVE_SOURCE;MmDirectBootMessage(direct_load_status);
                continue;
            }
            MmAudioFrame();
            if(complete && !direct_arena){
                extern void MmAudioResult(void);
                MmAudioResult();direct_hud_enabled=0;MmDirectResults();direct_results=1;start_held=!!(ReadJoypad(0)&BTN_START);
            }else{MmDirectBuildScene();MmDirectRender();MmDirectHud();}
        }
field_done:
        if(GetVsyncFlag())++direct_missed;
        __asm__ volatile(".global mm_direct_field_end\nmm_direct_field_end:":::"memory");
    }
}
