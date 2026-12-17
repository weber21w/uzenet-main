/* Direct flash/RAM tile drawing from current live scene cells. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "config.h"
#include "audio.h"
#include "spi_terrain.h"
#include "archive.h"
extern const uint8_t direct_background_tiles[] PROGMEM,direct_world_map[] PROGMEM,
 direct_background_upper[] PROGMEM,direct_background_lower[] PROGMEM,direct_pair_colors[] PROGMEM;

extern uint8_t ram_tiles[],direct_pair_lut[];
extern const uint8_t direct_glyph_masks_a[],direct_glyph_masks_b[] PROGMEM;
extern void MmDirectBlitPart(const uint8_t *,uint8_t *,uint8_t,uint8_t,const uint8_t *,uint8_t);
extern const uint8_t direct_glyph_rows_a[],direct_glyph_rows_b[],direct_glyph_row_map[];
extern void MmDirectCopyTile(uint8_t *,const uint8_t *);
extern void MmDirectCopyMap(const uint8_t *);
uint8_t direct_cells[10*3];
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
extern ScenePose direct_poses[8];
extern volatile uint8_t direct_pose_count;
extern const uint8_t direct_pose_cells[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
extern void MmDirectEmitPose(const uint8_t *,uint8_t *,const ScenePose *,uint8_t);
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
    uint8_t fine=direct_fine_y,clip=192+fine;
    uint8_t coarse=direct_view_top>>3,edge=coarse<DIRECT_BANK_CUT?DIRECT_BANK_CUT-coarse:0;
    const uint8_t *map=direct_world_map+(uint16_t)coarse*28;
    direct_bank_rows=edge?edge:255;
    SetTileTable((const char *)(coarse<DIRECT_BANK_CUT?direct_background_upper:direct_background_lower));
    MmDirectCopyMap(map);direct_used=0;direct_overflow=0;
#if DIRECT_COURSE == 0
    rails(coarse);
#endif
    for(uint8_t pose=direct_pose_count;pose;){
        const ScenePose *p=direct_poses+--pose;
#if DIRECT_COURSE == 0
        uint8_t railing=p->pose==DIRECT_RAIL_FIRST || p->pose==DIRECT_RAIL_FIRST+1;
#endif
        const uint8_t *data=direct_pose_cells+pgm_read_word(direct_pose_offsets+p->pose);
        uint8_t n=pgm_read_byte(data);MmDirectEmitPose(data+2,direct_cells,p,n);
        for(uint8_t i=n;i;){
        const uint8_t *c=direct_cells+(uint8_t)(--i*3);
        int16_t x=c[0],y=(int16_t)c[1]-7;
        uint16_t row_offset=(uint16_t)c[2]*8;
        const uint8_t *glyph=direct_glyph_row_map+row_offset;
        const uint8_t *rows=c[2]<DIRECT_GLYPH_SPLIT?direct_glyph_rows_a:direct_glyph_rows_b;
        const uint8_t *mask=c[2]<DIRECT_GLYPH_SPLIT?direct_glyph_masks_a:direct_glyph_masks_b;
        uint8_t sy=y<0?-y:0;y+=fine;
        while(sy<8){
            int16_t py=y+sy;if(py>=clip)break;
            uint8_t line=(uint8_t)py;
            uint8_t h=8-(line&7);if(h>8-sy)h=8-sy;if(h>clip-py)h=clip-py;
            uint8_t bits=0;
            for(uint8_t r=0;r<h;++r)bits|=pgm_read_byte(mask+pgm_read_byte(glyph+sy+r));
            uint8_t sx=x<0?-x:0;
            while(sx<8){
                int16_t px=x+sx;if(px>=224)break;
                uint8_t column=(uint8_t)px;
                uint8_t w=8-(column&7);if(w>8-sx)w=8-sx;
                uint8_t keep=(1u<<w)-1;
                if((bits>>sx)&keep){
                    uint8_t row=line>>3;uint16_t cell=(uint16_t)row*28+(column>>3);uint8_t tile=vram[cell];
#if DIRECT_COURSE == 0
                    /* Static rail pixels are already present in ROM. Reapply
                       them only over sprites drawn behind this rail, preserving
                       native occlusion without allocating railing RAM tiles. */
                    if(!railing || tile<DIRECT_TILES){
#endif
                    if(tile>=DIRECT_TILES){
                        if(direct_used==DIRECT_TILES){direct_overflow=1;return;}
                        uint8_t fresh=direct_used++;
                        const uint8_t *bank=(row<edge)?direct_background_upper:direct_background_lower;
                        MmDirectCopyTile(ram_tiles+(uint16_t)fresh*32,bank+(uint16_t)(tile-DIRECT_TILES)*32);
                        vram[cell]=fresh;tile=fresh;
                    }
                    MmDirectBlitPart(glyph+sy,ram_tiles+(uint16_t)tile*32+(line&7)*4+((column&7)>>1),w|((column&1)<<7),h,rows,sx);
#if DIRECT_COURSE == 0
                    }
#endif
                }
                sx+=w;
            }
            sy+=h;
        }
    }
    }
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
    SetRenderingParameters(36,192);ClearVsyncFlag();
    if(loaded){
        extern void MmAudioPreparePitch(void);MmAudioPreparePitch();
        MmAudioStart(7);
        for(uint8_t intro=0;intro<113;++intro){WaitVsync(1);MmAudioFrame();MmDirectBuildScene();MmDirectRender();MmDirectHud();}
        MmAudioStart(DIRECT_COURSE);MmDirectBuildScene();MmDirectRender();MmDirectHud();ClearVsyncFlag();
    }
    __asm__ volatile(".global mm_direct_boot_end\nmm_direct_boot_end:":::"memory");
    direct_run=1; /* Keep completion observable after SetRenderingParameters. */
}
int main(void){
    memcpy_P(direct_pair_lut,direct_pair_colors,DIRECT_PAIR_BYTES);
    extern void MmDirectPairsInit(void);MmDirectPairsInit();
    SetTileTable((const char *)direct_background_tiles);
    WaitVsync(1);start_game(1);
    uint16_t initial_ui=ReadJoypad(0);
    uint8_t start_held=!!(initial_ui&BTN_START);
    uint8_t restart_held=(initial_ui&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
    for(;;){
        WaitVsync(1);
        __asm__ volatile(".global mm_direct_field_begin\nmm_direct_field_begin:":::"memory");
        uint16_t ui_pad=ReadJoypad(0);
        uint8_t start=!!(ui_pad&BTN_START);
        uint8_t restart=(ui_pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
        if((restart && !restart_held && direct_live_enabled) || (direct_results && start && !start_held)){
            restart_held=restart;
            if(MmCampaignLeave(!restart)){start_game(restart);}
            start_held=1;continue;
        }
        restart_held=restart;
        if(!direct_live_enabled){
            uint8_t held=!!(ReadJoypad(0)&BTN_START);
            if(held && !start_held){start_game(1);start_held=1;continue;}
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
        if(GetVsyncFlag())++direct_missed;
        __asm__ volatile(".global mm_direct_field_end\nmm_direct_field_end:":::"memory");
    }
}
