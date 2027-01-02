#include "BoardCache.h"
#include <string.h>
#ifndef __AVR__
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif

static u8 Wrap(s16 v){
    while(v<0)v+=M74_BOARD_SIDE;
    while(v>=M74_BOARD_SIDE)v-=M74_BOARD_SIDE;
    return v;
}
static s16 Align(s16 v){return v&~7;}
static void Dirty(M74BoardCache *c,u8 x,u8 y){
    u16 cell=(u16)y*M74_BOARD_SIDE+x;
    c->dirty[cell>>3]|=(u8)1<<(cell&7);
}
static void All(M74BoardCache *c){
    memset(c->dirty,255,sizeof(c->dirty));
    c->dirty[sizeof(c->dirty)-1]=1; /* 289 cells, not the padding bits. */
}
void Mode74CacheReset(M74BoardCache *c){memset(c,0,sizeof(*c));}
u16 Mode74CacheAddress(const M74BoardCache *c,u8 x,u8 y){
    return ((u16)Wrap(y+c->origin_y)*M74_BOARD_SIDE+Wrap(x+c->origin_x))*32;
}
void Mode74CacheReadTile(const M74BoardCache *c,const M74CacheIO *io,
                        u8 x,u8 y,u8 out[32]){
    io->read(io->context,Mode74CacheAddress(c,x,y),out,32);
}
static void Cube(M74BoardCache *c,s16 x,s16 y){
    /* Every changed cube can affect its entire 16x16 rectangle, including
     * pixels it uncovers. Re-rendering the intersecting world cells restores
     * overlap in the original painter order. */
    s16 left=Align(x),top=Align(y);
    for(s16 yy=top;yy<y+16;yy+=8)for(s16 xx=left;xx<x+16;xx+=8){
        s16 tx=(xx-c->x)/8,ty=(yy-c->y)/8;
        if(tx>=0&&tx<M74_BOARD_SIDE&&ty>=0&&ty<M74_BOARD_SIDE)Dirty(c,tx,ty);
    }
}
void Mode74CachePrepare(M74BoardCache *c,const M74CacheIO *io,
                        const QbertGame *g,M74TileLookup lookup){
    Mode74CachePrepareKnown(c,io,g,lookup,1);
}
void Mode74CachePrepareKnown(M74BoardCache *c,const M74CacheIO *io,
                        const QbertGame *g,M74TileLookup lookup,u8 changed){
    s16 x=Align(g->camerax),y=Align(g->cameray);
    u8 reset=!c->ready||c->heights!=g->heights||c->layout!=g->layout_index||
             c->level!=g->level||c->round!=g->round||g->frame<c->frame;
    s16 dx=(x-c->x)/8,dy=(y-c->y)/8;
    if(dx<=-M74_BOARD_SIDE||dx>=M74_BOARD_SIDE||dy<=-M74_BOARD_SIDE||dy>=M74_BOARD_SIDE)reset=1;
    if(reset){
        c->origin_x=c->origin_y=0;All(c);
    }else if(dx||dy){
        /* Move the dirty bits in logical coordinates. Retained tile bytes stay
         * in place in the external ring; only exposed edge cells are built. */
        u8 shifted[sizeof(c->dirty)];memset(shifted,0,sizeof(shifted));
        u8 pending=0;
        for(u8 i=0;i<sizeof(c->dirty);i++)pending|=c->dirty[i];
        for(u8 yy=0;yy<M74_BOARD_SIDE;yy++)for(u8 xx=0;xx<M74_BOARD_SIDE;xx++){
            s16 oldx=xx+dx,oldy=yy+dy;u8 dirty=1;
            if(oldx>=0&&oldx<M74_BOARD_SIDE&&oldy>=0&&oldy<M74_BOARD_SIDE){
                if(!pending)continue;
                u16 old=(u16)oldy*M74_BOARD_SIDE+oldx;
                dirty=!!(c->dirty[old>>3]&((u8)1<<(old&7)));
            }else{
                /* The wrapped physical cell can already contain the exact
                 * empty template needed by this newly exposed world cell.
                 * Reuse it only if its previous contents were complete and
                 * both positions are provably outside all cube rectangles. */
                u8 previous_x=Wrap(oldx),previous_y=Wrap(oldy);
                u16 old=(u16)previous_y*M74_BOARD_SIDE+previous_x;
                if((!pending||!(c->dirty[old>>3]&((u8)1<<(old&7))))&&
                   Mode74BoardEmpty(g,x+xx*8,y+yy*8)&&
                   Mode74BoardEmpty(g,c->x+previous_x*8,c->y+previous_y*8))dirty=0;
            }
            u16 cell=(u16)yy*M74_BOARD_SIDE+xx;
            if(dirty)shifted[cell>>3]|=(u8)1<<(cell&7);
        }
        memcpy(c->dirty,shifted,sizeof(shifted));
        c->origin_x=Wrap(c->origin_x+dx);c->origin_y=Wrap(c->origin_y+dy);
    }
    c->x=x;c->y=y;
    if(g->heights&&(reset||changed))for(u8 yy=0;yy<16;yy++){
        /* One row-sized snapshot read avoids one SPI command per cube. */
        u8 previous[16],next[16];
        io->read(io->context,M74_BOARD_PIXELS+(u16)yy*16,previous,16);
        for(u8 xx=0;xx<16;xx++){
            u8 d=pgm_read_byte(&g->heights[yy][xx/2]);d=(xx&1)?d&15:d>>4;
            next[xx]=d?*(const u8 *)lookup(xx,yy):0;
            if(!reset&&d&&next[xx]!=previous[xx])Cube(c,(xx-yy)*8-8,(xx+yy)*4-4-d*9);
        }
        if(reset||memcmp(previous,next,16))io->write(io->context,M74_BOARD_PIXELS+(u16)yy*16,next,16);
    }
    c->layout=g->layout_index;c->level=g->level;c->round=g->round;
    c->heights=g->heights;c->frame=g->frame;c->ready=1;
}
u16 Mode74CacheRebuild(M74BoardCache *c,const M74CacheIO *io,
                      const QbertGame *g,M74TileLookup lookup,u16 budget,u8 scratch[32]){
    u16 done=0;
    for(u8 byte=0;byte<sizeof(c->dirty)&&done<budget;byte++){
        u8 bits=c->dirty[byte];if(!bits)continue;
        u16 cell=(u16)byte*8;
        for(u8 mask=1;mask&&done<budget;mask<<=1,cell++){
            if(!(bits&mask))continue;
            u8 x=cell%M74_BOARD_SIDE,y=cell/M74_BOARD_SIDE;
            Mode74BoardTemplate(g,lookup,c->x+x*8,c->y+y*8,scratch);
            io->write(io->context,Mode74CacheAddress(c,x,y),scratch,32);
            c->dirty[byte]&=~mask;done++;
        }
    }
    return done;
}
u16 Mode74CachePending(const M74BoardCache *c){
    u16 n=0;
    for(u8 i=0;i<sizeof(c->dirty);i++)for(u8 v=c->dirty[i];v;v&=v-1)n++;
    return n;
}
