#include "MgRaster.h"
#include <avr/pgmspace.h>
extern void ArduboyDrawLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color);
static inline void apply(u8 *dst,u8 mask,u8 color){
    if(color==2)*dst^=mask;
    else if(color)*dst|=mask;
    else *dst&=(u8)~mask;
}
void MgRasterHLine(s16 x,s16 y,u8 w,u8 color){
    if((u16)y>=64 || !w || x>=128)return;
    s16 end=x+w;if(end<=0)return;
    if(x<0)x=0;if(end>128)end=128;
    u8 first=x>>3,last=(end-1)>>3;
    u8 left=0xffu>>(x&7),right=0xffu<<(7-((end-1)&7));
    u8 *dst=sBuffer+(u16)y*16+first;
    if(first==last){apply(dst,left&right,color);return;}
    apply(dst++,left,color);
    for(u8 col=first+1;col<last;col++,dst++){
        if(color==2)*dst^=255;else *dst=color?255:0;
    }
    apply(dst,right,color);
}
void MgRasterVLine(s16 x,s16 y,u8 h,u8 color){
    if((u16)x>=128 || !h || y>=64)return;
    s16 end=y+h;if(end<=0)return;
    if(y<0)y=0;if(end>64)end=64;
    u8 *dst=sBuffer+(u16)y*16+(x>>3),mask=0x80u>>(x&7);
    u8 rows=end-y;
    while(rows){
        apply(dst,mask,color);
        /* Keep even the unused final pointer inside the framebuffer. */
        if(!--rows)break;
        dst+=16;
    }
}
static inline void blend(u8 *dst,u8 image,u8 mask){*dst=(*dst&~mask)|(image&mask);}
void MgRasterBlit(s16 x,s16 y,const u8 *image,const u8 *mask,u8 w,u8 h,u8 color){
    if(!w || !h || x>=128 || y>=64 || x<=-(s16)w || y<=-(s16)h)return;
    u8 stride=((u16)w+7)>>3;
    u8 first=x<0?(-x)>>3:0,last=stride;
    u8 visible=((127-x)>>3)+1;if(last>visible)last=visible;
    u8 top=y<0?-y:0,bottom=h;if(y+bottom>64)bottom=64-y;
    u8 shift=(u16)x&7,tail=(w&7)?(u8)(255u<<(8-(w&7))):255;
    for(u8 row=top;row<bottom;row++){
        const u8 *src=image+(u16)row*stride+first;
        const u8 *ms=mask?mask+(u16)row*stride+first:0;
        s16 col=(x>>3)+first;
        u8 *dst=sBuffer+(u16)(y+row)*16;
        for(u8 b=first;b<last;b++,col++){
            u8 bits=pgm_read_byte(src++),coverage=mask?pgm_read_byte(ms++):bits;
            if(b==stride-1)coverage&=tail;
            if(!coverage)continue;
            if(!shift){
                if(mask)blend(dst+col,bits,coverage);else apply(dst+col,coverage,color);
            }else{
                if(col>=0){
                    if(mask)blend(dst+col,bits>>shift,coverage>>shift);
                    else apply(dst+col,coverage>>shift,color);
                }
                if(col+1<16){
                    if(mask)blend(dst+(col+1),bits<<(8-shift),coverage<<(8-shift));
                    else apply(dst+(col+1),coverage<<(8-shift),color);
                }
            }
        }
    }
}
void MgRasterLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color){
    if((x0<0 && x1<0)||(x0>=128 && x1>=128)||(y0<0 && y1<0)||(y0>=64 && y1>=64))return;
    if(y0==y1){
        if(x0>x1){s16 t=x0;x0=x1;x1=t;}
        if(x0<0)x0=0;if(x1>127)x1=127;
        MgRasterHLine(x0,y0,x1-x0+1,color);
    }else if(x0==x1){
        if(y0>y1){s16 t=y0;y0=y1;y1=t;}
        if(y0<0)y0=0;if(y1>63)y1=63;
        MgRasterVLine(x0,y0,y1-y0+1,color);
    }else ArduboyDrawLine(x0,y0,x1,y1,color);
}
