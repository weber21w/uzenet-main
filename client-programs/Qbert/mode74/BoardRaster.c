#include "BoardRaster.h"
#include <string.h>
#ifndef __AVR__
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(const u16 *)(p))
#endif
#include "BoardSprites.inc"
#include "BoardGeometry.inc"
static void Render(const QbertGame *g,M74TileLookup lookup,s16 wx,s16 wy,
                     u8 clear,const u8 *map,u8 semantic,u8 out[32]){
    if(map)clear=map[clear&15];
    memset(out,(clear&15)*17,32);
    if(!g->heights)return;
    s16 first=wx/8;if(wx<0 && wx%8)first--;
    for(u8 y=0;y<16;y++)for(u8 part=0;part<3;part++){
        s16 x=y+first+part;
        if(x<0||x>=16)continue;
        s16 cx=(x-y)*8-8;
        if(cx>=wx+8||cx+16<=wx)continue;
        u8 depth=pgm_read_byte(&g->heights[y][x/2]);
        depth=(x&1)?depth&15:depth>>4;if(!depth)continue;
        s16 cy=(x+y)*4-4-depth*9;
        if(cy>=wy+8||cy+16<=wy)continue;
        const QbertTileState *t=lookup(x,y);
        u8 frame=t->fromcolour==t->colour?0:1+((u16)t->transition_ticks*102>>8);
        u8 from=semantic?1+t->fromcolour:g->colours[t->fromcolour];
        u8 to=semantic?1+t->colour:g->colours[t->colour];
        if(map){from=map[from];to=map[to];}
        for(u8 dy=0;dy<8;dy++){
            s16 sy=wy+dy-cy;if(sy<0||sy>=16)continue;
            for(u8 dx=0;dx<8;dx++){
                s16 sx=wx+dx-cx;if(sx<0||sx>=16)continue;
                u8 v=pgm_read_byte(board_sprites+(u16)frame*128+sy*8+sx/2);
                u8 c=(v>>(sx&1?0:4))&15;
                if(!c)continue;
                c=c==8?from:c==11?to:map?map[c]:c;
                u8 *p=out+dy*4+dx/2;
                *p=(dx&1)?(*p&240)|c:(*p&15)|(c<<4);
            }
        }
    }
}

void Mode74BoardTile(const QbertGame *g,M74TileLookup lookup,s16 x,s16 y,u8 clear,const u8 *map,u8 out[32]){
    Render(g,lookup,x,y,clear,map,0,out);
}
u8 Mode74BoardEmpty(const QbertGame *g,s16 x,s16 y){
    if(!g->heights)return 1;
    if((x&7)||g->layout_index>=13)return 0;
    s16 strip=x/8+16;if(strip<0||strip>=32)return 1;
    u16 first=pgm_read_word(&board_strips[g->layout_index][strip]);
    u16 end=pgm_read_word(&board_strips[g->layout_index][strip+1]);
    for(u16 i=first;i<end;i++){
        s16 cy=(s16)pgm_read_byte(&board_cubes[i][1])-128;
        if(cy<y+8&&cy+16>y)return 0;
    }
    return 1;
}
void Mode74BoardTemplate(const QbertGame *g,M74TileLookup lookup,s16 x,s16 y,u8 out[32]){
    if((x&7)||g->layout_index>=13){Render(g,lookup,x,y,0,0,1,out);return;}
    memset(out,0,32);
    s16 strip=x/8+16;if(!g->heights||strip<0||strip>=32)return;
    u16 first=pgm_read_word(&board_strips[g->layout_index][strip]);
    u16 end=pgm_read_word(&board_strips[g->layout_index][strip+1]);
    for(u16 i=first;i<end;i++){
        u8 xy=pgm_read_byte(&board_cubes[i][0]);
        s16 cy=(s16)pgm_read_byte(&board_cubes[i][1])-128;
        if(cy>=y+8||cy+16<=y)continue;
        const QbertTileState *t=lookup(xy&15,xy>>4);
        u8 frame=t->fromcolour==t->colour?0:1+((u16)t->transition_ticks*102>>8);
        u8 from=1+t->fromcolour,to=1+t->colour;
        u8 half=strip-16-((xy&15)-(xy>>4)-1);
        u8 sy=y>cy?y-cy:0,limit=cy+16>y+8?y+8-cy:16;
        const u8 *src=board_sprites+(u16)frame*128+sy*8+half*4;
        u8 *dst=out+(cy+sy-y)*4;
        for(;sy<limit;sy++,src+=4)for(u8 b=0;b<4;b++,dst++){
            u8 v=pgm_read_byte(src++),hi=v>>4,lo=v&15;
            if(hi){hi=hi==8?from:hi==11?to:hi;*dst=(*dst&15)|(hi<<4);}
            if(lo){lo=lo==8?from:lo==11?to:lo;*dst=(*dst&240)|lo;}
        }
    }
}
