/* Cold full-window build. Incremental camera/dirty-tile updates can reuse
 * TileWrite without rebuilding the lookup dictionary. No static RAM.
 * Logical Y clamps at the native bottom; X wraps exactly as the NES map.
 */
#include <stdint.h>
#include "word-layout.h"
#include "word-compose.h"
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void FullColorWordTileWrite(uint8_t,uint8_t,uint8_t);
extern volatile uint8_t fc_word_address[3],fc_word_row,fc_word_fine;

void FullColorWordCamera(uint16_t x,uint16_t y){
    uint8_t row=FullColorWordPhysicalRow(y);
    uint16_t address=FC_WORD_VIEW_BASE+(uint16_t)row*FC_WORD_VIEW_STRIDE+((x>>3)&31)*3;
    fc_word_address[0]=0;
    fc_word_address[1]=address>>8;
    fc_word_address[2]=address;
    fc_word_row=row;
    fc_word_fine=x&7;
}

void FullColorWordViewBuild(uint16_t x,uint16_t y){
    uint8_t col,row,world_y,start_y=y>>3,start_x=x>>3,last=255;
    for(row=0;row<25;++row){
        world_y=start_y+row;
        if(world_y>=60)world_y=59;
        for(col=0;col<32;++col){
            uint16_t offset=(uint16_t)world_y*64+((start_x+col)&63);
            uint8_t id=SpiRamReadU8(FC_WORD_SCENE_BASE>>16,(uint16_t)FC_WORD_SCENE_BASE+offset);
            FullColorWordTileWrite((start_x+col)&31,(start_y+row)%25,id==last?128:id);
            last=id;
        }
    }
    FullColorWordCamera(x,y);
}

static uint8_t stamp_world(uint8_t x,uint8_t logical_y,uint8_t last,uint8_t opposite){
    uint8_t world_y=logical_y<60?logical_y:59;
    uint16_t offset=(uint16_t)world_y*64+(x&63);
    uint8_t id=SpiRamReadU8(FC_WORD_SCENE_BASE>>16,(uint16_t)FC_WORD_SCENE_BASE+offset);
    /* A horizontal-only step reuses a clean cell from the opposite world
     * half. Identical template IDs already contain the exact needed packets
     * in both copies; keep the last actually loaded template on a skip. */
    if(opposite&&id==SpiRamReadU8(FC_WORD_SCENE_BASE>>16,
        (uint16_t)FC_WORD_SCENE_BASE+(offset^32)))return last;
    FullColorWordTileWrite(x&31,logical_y%25,id==last?128:id);
    return id;
}

/* A one-tile camera step only streams the newly exposed row/column.
 * Larger jumps use the cold full build. Publish the new cursor last.
 */
void FullColorWordViewMove(uint16_t x,uint16_t y,FullColorWordContext *c){
    uint8_t nx=(x>>3)&63,ny=y>>3,ox=(c->camera_x>>3)&63,oy=c->camera_y>>3,n;
    uint8_t dx=(nx-ox)&63,last=255;
    int16_t dy=(int16_t)ny-oy;
    if((dx!=0&&dx!=1&&dx!=63)||dy>1||dy< -1)FullColorWordViewBuild(x,y);
    else{
        if(dx){
            uint8_t column=dx==1?(nx+31)&63:nx;
            for(n=0;n<25;++n)last=stamp_world(column,ny+n,last,!dy);
        }
        if(dy){
            uint8_t row=dy>0?ny+24:ny;
            for(n=0;n<32;++n)last=stamp_world((nx+n)&63,row,last,0);
        }
        FullColorWordCamera(x,y);
    }
    c->camera_x=x;c->camera_y=y;
}
