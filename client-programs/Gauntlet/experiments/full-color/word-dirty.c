/* Per-frame foreground ownership in a 100-byte SPI bitmap. Restore dirty
 * cells from the live clean grid before reusing any dynamic word codes.
 * Four adjacent background templates share row writes, avoiding one set of
 * sixteen SPI transactions per cell. Only page-five scratch is borrowed.
 */
#include <stdint.h>
#include <string.h>
#include "word-compose.h"
#include "word-layout.h"
#include "word-scratch.h"
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
extern void FullColorWordRestoreRows(uint8_t,uint8_t,uint8_t,uint8_t);
extern uint16_t FullColorWordRestoreSpan(uint8_t,uint8_t);
extern uint8_t FullColorWordRestoreIntersectRelease(uint8_t);
#define TEMPLATES ((uint8_t *)FC_WORD_SOURCE)
#define LINE ((uint8_t *)FC_WORD_RESTORE_LINE)
#define BITS ((uint8_t *)FC_WORD_RESTORE_BITS)
#define IDS ((uint8_t *)FC_WORD_RESTORE_IDS)
#define OFFSETS ((uint8_t *)FC_WORD_RESTORE_OFFSETS)

static uint8_t physical_y(uint8_t y){
    while(y>=25)y-=25;
    return y;
}

void FullColorWordFrameInit(void){
    memset(TEMPLATES,0,100);
    SpiRamWriteFrom(0,FC_WORD_DIRTY_BASE,TEMPLATES,100);
}

uint8_t FullColorWordOccupied(uint8_t x,uint8_t y){
    uint16_t address=FC_WORD_DIRTY_BASE+(uint16_t)physical_y(y)*4+((x>>3)&3);
    return SpiRamReadU8(0,address)&(1<<(x&7));
}

static void mark_byte(uint16_t address,uint8_t mask){
    uint8_t previous=SpiRamReadU8(0,address);
    if((previous&mask)!=mask)SpiRamWriteU8(0,address,previous|mask);
}

void FullColorWordRememberFootprint(uint16_t x,uint16_t y,uint16_t mask){
    uint8_t column=(x>>3)&31,dy;
    int16_t row=(int16_t)y>>3;
    for(dy=0;dy<3;++dy,mask>>=3){
        uint8_t bits=mask&7;
        if(bits&&row+dy>=0&&row+dy<60){
            uint16_t shifted=(uint16_t)bits<<(column&7);
            uint16_t base=FC_WORD_DIRTY_BASE+(uint16_t)physical_y(row+dy)*4;
            mark_byte(base+(column>>3),shifted);
            if(shifted>>8)mark_byte(base+(((column>>3)+1)&3),shifted>>8);
        }
    }
}

/* During comparison, the two command buffers occupy 0x500..0x55f and the
 * eligibility bitmap occupies 0x570..0x57f. Accumulate in restore scratch,
 * then commit one burst before restoration/atlas drawing borrow it. */
void FullColorWordPatchClear(void){
    memset(BITS,0,100);
}

/* One-cell camera steps replace the departing physical edge with clean
 * newly exposed terrain. Restore its old ownership before ViewMove stamps
 * that edge, then redraw foreground intersecting the same physical region. */
uint8_t FullColorWordPatchCamera(uint16_t x,uint16_t y,FullColorWordContext *c){
    uint8_t nx=x>>3,ny=y>>3,dx=(nx-(c->camera_x>>3))&63;
    int8_t dy=ny-(c->camera_y>>3);
    if((dx&&dx!=1&&dx!=63)||dy>1||dy< -1)return 0;
    /* Crossing a 32-column copy boundary switches the selected mirror for
     * the entire window, so its foreground must still be rebuilt in full. */
    if((dx==1&&!(nx&31))||(dx==63&&(nx&31)==31))return 0;
    FullColorWordPatchClear();
    if(dx){
        uint8_t column=(dx==1?nx+31:nx)&31;
        uint8_t mask=1<<(column&7);
        for(uint8_t row=0;row<25;++row)BITS[row*4+(column>>3)]|=mask;
    }
    if(dy)memset(BITS+physical_y(dy>0?ny+24:ny)*4,255,4);
    return 1;
}

void FullColorWordPatchCommit(void){
    SpiRamWriteFrom(3,(uint16_t)FC_WORD_PATCH_BASE,BITS,100);
}

void FullColorWordPatchMark(uint8_t x,uint8_t y,FullColorWordContext *c){
    uint8_t cx=c->camera_x>>3,cy=c->camera_y>>3;
    for(uint8_t dy=0;dy<2;++dy){
        uint8_t wy=y+dy;
        if(wy>=60||wy<cy||wy-cy>=25)continue;
        for(uint8_t dx=0;dx<2;++dx){
            uint8_t wx=(x+dx)&63;
            if(((wx-cx)&63)>=32)continue;
            BITS[physical_y(wy)*4+((wx>>3)&3)]|=1<<(wx&7);
        }
    }
}

/* A pixel-aligned 16x16 sprite can cover three cells along either axis.
 * Mark both old/new footprints before restoration, retaining native wrap
 * and viewport clipping. The two cells of ordinary actors use PatchMark. */
void FullColorWordPatchSprite(uint16_t x,uint16_t y,FullColorWordContext *c){
    uint8_t columns=2+!!(x&7),rows=2+!!(y&7);
    uint8_t cx=c->camera_x>>3,cy=c->camera_y>>3;
    uint8_t tx=(x>>3)&63;
    int16_t ty=(int16_t)y>>3;
    for(uint8_t dy=0;dy<rows;++dy){
        int16_t wy=ty+dy;
        if(wy<0||wy>=60||wy<cy||wy-cy>=25)continue;
        for(uint8_t dx=0;dx<columns;++dx){
            uint8_t wx=(tx+dx)&63;
            if(((wx-cx)&63)>=32)continue;
            BITS[physical_y(wy)*4+((wx>>3)&3)]|=1<<(wx&7);
        }
    }
}

uint16_t FullColorWordPatchFootprint(uint16_t x,uint16_t y){
    uint8_t column=(x>>3)&31;
    int16_t row=(int16_t)y>>3;
    uint16_t mask=0;
    for(uint8_t dy=0;dy<3;++dy){
        if(row+dy<0||row+dy>=60)continue;
        uint16_t base=(uint16_t)FC_WORD_PATCH_BASE+(uint16_t)physical_y(row+dy)*4;
        uint16_t bits=SpiRamReadU8(3,base+(column>>3));
        if((column&7)>5)bits|=(uint16_t)SpiRamReadU8(3,base+(((column>>3)+1)&3))<<8;
        mask|=((bits>>(column&7))&7)<<(dy*3);
    }
    return mask;
}

static void restore_mask(FullColorWordContext *c,uint8_t partial){
    uint8_t row,column,start,width,n,world_y,world_x,k,split,previous;
    uint8_t selected=partial&&(c->last_valid&32);
    uint8_t coarse_x=(c->camera_x>>3)&63,coarse_y=c->camera_y>>3;
    uint16_t source;
    uint16_t span;
    SpiRamReadInto(partial?3:0,partial?(uint16_t)FC_WORD_PATCH_BASE:FC_WORD_DIRTY_BASE,BITS,100);
    for(row=0;row<25;++row){
        if(!(BITS[row*4]|BITS[row*4+1]|BITS[row*4+2]|BITS[row*4+3]))continue;
        if(partial){
            /* New positions may already contain clean background. The SPI
             * region stays intact for redrawing; only old foreground cells
             * require restoration and removal from the ownership bitmap. */
            if(!FullColorWordRestoreIntersectRelease(row))continue;
        }
        world_y=row;
        while(world_y<coarse_y)world_y+=25;
        if(world_y>=60)world_y=59;
        column=0;
        while(column<32){
            span=FullColorWordRestoreSpan(row,column);
            width=span>>8;
            if(!width)break;
            start=span;
            /* Partial updates retain the dictionary and only touch the
             * current camera copy. Split at its physical column cut so a
             * row burst never crosses into the unused mirror. Full restores
             * still clean both copies before codes can be retired. */
            split=coarse_x&31;
            if(selected&&start<split&&start+width>split)width=split-start;
            column=start+width;
            /* Physical columns can cross the camera's world-half boundary.
             * Read each contiguous run of clean IDs in one transaction. */
            world_x=start;
            if(((world_x-coarse_x)&63)>=32)world_x+=32;
            source=(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)world_y*64+world_x;
            split=coarse_x&31;
            split=start<split&&start+width>split?split-start:width;
            if(width==1)IDS[0]=SpiRamReadU8(3,source);
            else SpiRamReadInto(3,source,IDS,split);
            if(split<width){
                world_x=start+split;
                if(((world_x-coarse_x)&63)>=32)world_x+=32;
                source=(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)world_y*64+world_x;
                SpiRamReadInto(3,source,IDS+split,width-split);
            }
            for(n=0;n<width;++n){
                k=IDS[n];
                for(previous=0;previous<n&&IDS[previous]!=k;++previous);
                OFFSETS[n]=previous<n?OFFSETS[previous]:n*24;
                if(previous==n){
                    source=(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_TILES_OFFSET+(uint16_t)k*24;
                    SpiRamReadInto(3,source,TEMPLATES+n*24,24);
                }
            }
            FullColorWordRestoreRows(start,row,width,selected?coarse_x+1:0);
        }
    }
    /* Partial restoration released each intersected ownership row before
     * borrowing source scratch for templates. A failed later composition
     * can still retry through full restoration without retiring live cells. */
    if(!partial)FullColorWordFrameInit();
}

void FullColorWordFrameRestore(FullColorWordContext *c){restore_mask(c,0);}
void FullColorWordPatchRestore(FullColorWordContext *c){restore_mask(c,1);}
