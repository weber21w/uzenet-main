#include "../Qbert.h"
#include "NativeRaster.h"
#ifndef __AVR__
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#include "../data/QbertCoprocAssets.h"
#include <string.h>
static s16 Word(const u8 *p){return (s16)((u16)p[0]|((u16)p[1]<<8));}
static u16 Address(u8 x,u8 y){return ((u16)(y>>3)<<9)+((u16)(x>>3)<<5)+((y&7)<<2)+((x&7)>>1);}
static void Pixel(NativeCanvas *c,s16 x,s16 y,u8 colour){
    if(x<0||x>=128||y<c->top||y>=c->top+c->height)return;
    u8 *p=c->pixels+Address(x,y-c->top),v=*p;
    *p=(x&1)?(v&240)|(colour&15):(v&15)|(colour<<4);
}
u8 NativeRasterByte(const NativeCanvas *c,u8 y,u8 x){return c->pixels[Address(x*2,y-c->top)];}
u8 NativePalette(u8 index){return pgm_read_byte(cp_palette+(index&15));}
static const u8 *Slot(u8 slot,u16 *size){
    switch(slot){
    case 0:*size=sizeof(cp_art);return cp_art;
    case 1:*size=sizeof(cp_font);return cp_font;
    case 2:*size=sizeof(cp_cube_masks);return cp_cube_masks;
    case 3:*size=sizeof(cp_long_masks);return cp_long_masks;
    default:*size=0;return 0;
    }
}
void NativeRasterCommand(NativeCanvas *c,const void *packet,u8 n){
    const u8 *p=packet;u8 op=p[0];
    if(op==1 && n==2){memset(c->pixels,(p[1]&15)*17,(u16)c->height*64);return;}
    if(op==2 && n==10){
        s16 x0=Word(p+2),y0=Word(p+4),x1=x0+Word(p+6),y1=y0+Word(p+8);
        if(x0<0)x0=0;if(x1>128)x1=128;if(y0<c->top)y0=c->top;if(y1>c->top+c->height)y1=c->top+c->height;
        for(s16 y=y0;y<y1;y++)for(s16 x=x0;x<x1;x++)Pixel(c,x,y,p[1]);return;
    }
    if(op==5 && n==16){
        s16 x=Word(p+4),y=Word(p+6),w=Word(p+8),h=Word(p+10);u16 off=Word(p+12),stride=Word(p+14),size;
        const u8 *source=Slot(p[1],&size);if(!source||w<=0||h<=0||off+(h-1)*stride+(w+1)/2>size){c->error=5;return;}
        if(x>=128||x+w<=0||y>=c->top+c->height||y+h<=c->top)return;
        s16 y0=y<c->top?c->top:y,y1=y+h>c->top+c->height?c->top+c->height:y+h;
        s16 x0=x<0?0:x,x1=x+w>128?128:x+w;
        for(s16 yy=y0;yy<y1;yy++)for(s16 xx=x0;xx<x1;xx++){
            u8 sx=(p[2]&2)?(u8)(w-1-(xx-x)):(u8)(xx-x);
            u8 b=pgm_read_byte(source+off+(yy-y)*stride+sx/2),colour=(b>>(sx&1?0:4))&15;
            if(colour||!(p[2]&1))Pixel(c,xx,yy,colour);
        }
        return;
    }
    if(op==15 && n>=15 && n==15+p[14]){
        u16 size;const u8 *source=Slot(p[1],&size);if(!source){c->error=15;return;}
        s16 x=Word(p+10),y=Word(p+12);u8 w=p[4],h=p[5],row_bytes=(w+7)/8;
        if(y>=c->top+c->height||y+h<=c->top)return;
        for(u8 ci=0;ci<p[14];ci++,x+=p[6]){
            u8 ch=p[15+ci],id=ch>=p[7]?ch-p[7]:0;u16 off=(u16)id*p[8];
            if(off+p[8]>size)continue;
            for(u8 yy=0;yy<h;yy++){
                if(y+yy<c->top||y+yy>=c->top+c->height)continue;
                for(u8 xx=0;xx<w;xx++){
                    if(x+xx<0||x+xx>=128)continue;
                    u16 at=(p[9]&2)?xx:(u16)yy*row_bytes+(xx>>3);
                    u8 on=at<p[8]?((pgm_read_byte(source+off+at)>>((p[9]&2)?yy:7-(xx&7)))&1):0;
                    if(on)Pixel(c,x+xx,y+yy,p[2]);else if(p[9]&1)Pixel(c,x+xx,y+yy,p[3]);
                }
            }
        }
        return;
    }
    if(op==9 && n==8 && p[2]==0){
        s16 cx=Word(p+4),cy=Word(p+6),r=p[3],y0=cy-r,y1=cy+r,x0=cx-r,x1=cx+r;
        if(y0<c->top)y0=c->top;if(y1>=c->top+c->height)y1=c->top+c->height-1;if(x0<0)x0=0;if(x1>=128)x1=127;
        s32 r2=(s32)r*r;
        for(s16 y=y0;y<=y1;y++)for(s16 x=x0;x<=x1;x++)if((s32)(x-cx)*(x-cx)+(s32)(y-cy)*(y-cy)<=r2)Pixel(c,x,y,p[1]);
        return;
    }
    c->error=op?op:255;
}
