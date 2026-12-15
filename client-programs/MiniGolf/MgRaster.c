#include "MgRaster.h"
#include <avr/pgmspace.h>
extern void ArduboyDrawLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color);
static inline __attribute__((always_inline)) void apply(u8 *dst,u8 mask,u8 color){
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
    }else{
        /* Game geometry is byte-sized. Retain the kernel path for unrelated
         * callers with very large coordinates; keep signed arithmetic bounded. */
        if(x0<-512 || x0>512 || x1<-512 || x1>512 || y0<-512 || y0>512 || y1<-512 || y1>512){
            ArduboyDrawLine(x0,y0,x1,y1,color);return;
        }
        s16 dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y0-y1:y1-y0;
        s16 sx=x0<x1?1:-1,sy=y0<y1?1:-1,error=dx+dy;
        s16 offset=y0*16+(x0>>3);u8 mask=128u>>(x0&7);
        for(;;){
            if((u16)x0<128 && (u16)y0<64)apply(sBuffer+offset,mask,color);
            if(x0==x1 && y0==y1)break;
            s16 e2=2*error;
            if(e2>=dy){
                error+=dy;x0+=sx;
                if(sx>0){if(mask==1){mask=128;offset++;}else mask>>=1;}
                else{if(mask==128){mask=1;offset--;}else mask<<=1;}
            }
            if(e2<=dx){error+=dx;y0+=sy;offset+=sy*16;}
        }
    }
}

/* Repeated 8x8 transparent pattern. Match the old tile loops, including the
 * final whole tile for non-multiple dimensions. No per-tile setup or buffer. */
void MgRasterTileRect(s16 x,s16 y,u8 w,u8 h,const u8 *tile){
    u16 width=((u16)w+7)&~7u,height=((u16)h+7)&~7u;
    if(!w || !h || x>=128 || y>=64 || x<=-(s16)width || y<=-(s16)height)return;
    s16 left=x<0?0:x,right=x+width;if(right>128)right=128;
    s16 top=y<0?0:y,bottom=y+height;if(bottom>64)bottom=64;
    u8 first=left>>3,last=(right-1)>>3,shift=(u16)x&7;
    u8 lm=255u>>(left&7),rm=255u<<(7-((right-1)&7));
    for(s16 row=top;row<bottom;row++){
        u8 bits=pgm_read_byte(tile+((row-y)&7));
        if(!bits)continue;
        u8 pattern=(bits>>shift)|((u16)bits<<(8-shift));
        u8 *dst=sBuffer+(u16)row*16+first;
        if(first==last){*dst|=pattern&lm&rm;continue;}
        *dst++|=pattern&lm;
        for(u8 col=first+1;col<last;col++)*dst++|=pattern;
        *dst|=pattern&rm;
    }
}

#include "circle_rows.inc"
extern void ArduboyFillCircle(s16 x,s16 y,u8 r,u8 color);
extern void ArduboyDrawCircle(s16 x,s16 y,u8 r,u8 color);
/* Clear the disk interior and set its outline exactly as the old midpoint
 * renderer, but visit only visible rows. Tables live in flash, not SRAM. */
void MgRasterCircle(s16 x,s16 y,u8 radius){
    if(radius>30){ArduboyFillCircle(x,y,radius,0);ArduboyDrawCircle(x,y,radius,1);return;}
    if(x<-(s16)radius || x>=128+(s16)radius || y<-(s16)radius || y>=64+(s16)radius)return;
    s16 top=y-radius,bottom=y+radius;if(top<0)top=0;if(bottom>63)bottom=63;
    const u8 *table=circleRows+(u16)radius*(radius+1);
    for(s16 row=top;row<=bottom;row++){
        u8 dy=row>=y?row-y:y-row;
        u8 outer=pgm_read_byte(table+(u16)dy*2),inner=pgm_read_byte(table+(u16)dy*2+1);
        s16 left=x-outer,right=x+outer;
        if(left<0)left=0;if(right>127)right=127;if(left>right)continue;
        static const u8 fromBit[9] PROGMEM={255,127,63,31,15,7,3,1,0};
        u8 first=left>>3,last=right>>3;
        u8 lm=pgm_read_byte(fromBit+(left&7)),rm=(u8)~pgm_read_byte(fromBit+(right&7)+1);
        s16 bl=x-inner+1,br=x+inner-1;
        if(bl<left)bl=left;if(br>right)br=right;
        u8 bf=255,bt=0,bm=0,bn=0;
        if(inner && bl<=br){
            bf=bl>>3;bt=br>>3;
            bm=pgm_read_byte(fromBit+(bl&7));bn=(u8)~pgm_read_byte(fromBit+(br&7)+1);
        }
        u8 *dst=sBuffer+(u16)row*16+first;
        for(u8 col=first;col<=last;col++,dst++){
            u8 coverage=255,black=0;
            if(col==first)coverage&=lm;if(col==last)coverage&=rm;
            if(col>=bf && col<=bt){black=255;if(col==bf)black&=bm;if(col==bt)black&=bn;}
            *dst=(*dst&~coverage)|(coverage&~black);
        }
    }
}

/* Five ink columns in a six-column cell. All banner/matchup glyphs fit this
 * fast path; the general blitter retains clipping for other callers. */
void MgRasterGlyph6x8(s16 x,s16 y,const u8 *glyph){
    if(x<0 || x>123 || y<0 || y>56){MgRasterBlit(x,y,glyph,0,5,8,1);return;}
    u16 offset=(u16)y*16+(x>>3);u8 shift=x&7;
    if(shift<=3){
        for(u8 row=0;row<8;row++,offset+=16){u8 bits=pgm_read_byte(glyph+row)&248;if(bits)sBuffer[offset]|=bits>>shift;}
    }else{
        u8 left=8-shift;
        for(u8 row=0;row<8;row++,offset+=16){
            u8 bits=pgm_read_byte(glyph+row)&248;
            if(bits){u16 mask=(u16)bits<<left;sBuffer[offset]|=mask>>8;sBuffer[offset+1]|=mask;}
        }
    }
}
