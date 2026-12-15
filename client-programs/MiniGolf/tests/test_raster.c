#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../MgRaster.c"
u8 sBuffer[1024];
static u8 reference[1024],image[8192],coverage[8192];
static unsigned seed=0x230d;
static u8 randomByte(void){seed=seed*1664525u+1013904223u;return seed>>24;}
static void pixel(s16 x,s16 y,u8 color){
    if((u16)x>=128 || (u16)y>=64)return;
    u8 *p=reference+(u16)y*16+(x>>3),mask=128>>(x&7);
    if(color==2)*p^=mask;else if(color)*p|=mask;else *p&=~mask;
}
void ArduboyDrawLine(s16 x0,s16 y0,s16 x1,s16 y1,u8 color){
    s16 dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y0-y1:y1-y0;
    s16 sx=x0<x1?1:-1,sy=y0<y1?1:-1,error=dx+dy;
    for(;;){pixel(x0,y0,color);if(x0==x1 && y0==y1)break;
        s16 e2=2*error;if(e2>=dy){error+=dy;x0+=sx;}if(e2<=dx){error+=dx;y0+=sy;}}
}
void ArduboyFillCircle(s16 x,s16 y,u8 r,u8 c){(void)x;(void)y;(void)r;(void)c;assert(!"unexpected large circle fallback");}
void ArduboyDrawCircle(s16 x,s16 y,u8 r,u8 c){(void)x;(void)y;(void)r;(void)c;assert(!"unexpected large circle fallback");}
static void circleReference(s16 cx,s16 cy,u8 radius){
    for(u8 fill=0;fill<2;fill++){
        s16 x=0,y=radius;s8 d=3-2*radius;
        while(y>=x){
            if(!fill){
                for(s16 xx=-y;xx<=y;xx++){pixel(cx+xx,cy+x,0);pixel(cx+xx,cy-x,0);}
                for(s16 xx=-x;xx<=x;xx++){pixel(cx+xx,cy+y,0);pixel(cx+xx,cy-y,0);}
            }else{
                pixel(cx+x,cy+y,1);pixel(cx-x,cy+y,1);pixel(cx+x,cy-y,1);pixel(cx-x,cy-y,1);
                pixel(cx+y,cy+x,1);pixel(cx-y,cy+x,1);pixel(cx+y,cy-x,1);pixel(cx-y,cy-x,1);
            }
            if(d<0)d=(s8)(d+4*x+6);else{d=(s8)(d+4*(x-y)+10);y--;}x++;
        }
    }
}
static void reset(void){for(u16 i=0;i<1024;i++)sBuffer[i]=reference[i]=randomByte();}
static void blitReference(s16 x,s16 y,u8 w,u8 h,u8 masked,u8 color){
    u8 stride=((u16)w+7)>>3;
    for(u16 yy=0;yy<h;yy++)for(u16 xx=0;xx<w;xx++){
        u8 bit=128>>(xx&7),value=image[yy*stride+(xx>>3)]&bit;
        if(masked){if(coverage[yy*stride+(xx>>3)]&bit)pixel(x+xx,y+yy,!!value);}
        else if(value)pixel(x+xx,y+yy,color);
    }
}
int main(void){
    for(u16 i=0;i<sizeof image;i++){image[i]=randomByte();coverage[i]=randomByte();}
    const s16 xs[]={-260,-255,-129,-128,-33,-9,-8,-7,-1,0,1,7,8,63,120,127,128,256};
    const s16 ys[]={-256,-65,-64,-9,-8,-1,0,1,7,8,32,63,64,128};
    const u8 widths[]={0,1,7,8,9,16,18,127,128,129,255},heights[]={0,1,7,8,16,64,65,255};
    unsigned count=0;
    for(u8 xi=0;xi<sizeof xs/sizeof *xs;xi++)for(u8 yi=0;yi<sizeof ys/sizeof *ys;yi++)
    for(u8 wi=0;wi<sizeof widths;wi++)for(u8 hi=0;hi<sizeof heights;hi++)
    for(u8 mode=0;mode<4;mode++){
        reset();u8 masked=mode==3,color=mode%3;
        blitReference(xs[xi],ys[yi],widths[wi],heights[hi],masked,color);
        MgRasterBlit(xs[xi],ys[yi],image,masked?coverage:0,widths[wi],heights[hi],color);
        assert(!memcmp(sBuffer,reference,sizeof reference));count++;
    }
    for(u8 xi=0;xi<sizeof xs/sizeof *xs;xi++)for(u8 yi=0;yi<sizeof ys/sizeof *ys;yi++)
    for(u8 wi=0;wi<sizeof widths;wi++)for(u8 hi=0;hi<sizeof heights;hi++){
        reset();u16 w=widths[wi]?((u16)widths[wi]+7)&~7u:0,h=heights[hi]?((u16)heights[hi]+7)&~7u:0;
        for(u16 yy=0;yy<h;yy++)for(u16 xx=0;xx<w;xx++)if(image[yy&7]&(128>>(xx&7)))pixel(xs[xi]+xx,ys[yi]+yy,1);
        MgRasterTileRect(xs[xi],ys[yi],widths[wi],heights[hi],image);
        assert(!memcmp(sBuffer,reference,sizeof reference));
    }
    puts("PASS: repeated 8x8 regions match per-pixel reference at every tested phase, clip edge and partial dimension");
    for(u8 xi=0;xi<sizeof xs/sizeof *xs;xi++)for(u8 yi=0;yi<sizeof ys/sizeof *ys;yi++)
    for(u16 len=0;len<256;len++)for(u8 color=0;color<3;color++){
        reset();for(u16 i=0;i<len;i++)pixel(xs[xi]+i,ys[yi],color);
        MgRasterHLine(xs[xi],ys[yi],len,color);assert(!memcmp(sBuffer,reference,sizeof reference));
        reset();for(u16 i=0;i<len;i++)pixel(xs[xi],ys[yi]+i,color);
        MgRasterVLine(xs[xi],ys[yi],len,color);assert(!memcmp(sBuffer,reference,sizeof reference));
    }
    for(u8 color=0;color<3;color++)for(s16 start=-20;start<150;start++){
        reset();ArduboyDrawLine(start,10,100,10,color);MgRasterLine(start,10,100,10,color);assert(!memcmp(sBuffer,reference,1024));
        reset();ArduboyDrawLine(20,start,20,40,color);MgRasterLine(20,start,20,40,color);assert(!memcmp(sBuffer,reference,1024));
    }
    for(u8 radius=0;radius<=30;radius++)for(s16 y=-31;y<96;y+=5)for(s16 x=-31;x<160;x+=5){
        reset();circleReference(x,y,radius);MgRasterCircle(x,y,radius);assert(!memcmp(sBuffer,reference,1024));
    }
    puts("PASS: flash circle rows match the original 8-bit filled/outline pixels for all radii 0..30 and clipped positions");
    for(u16 sample=0;sample<20000;sample++){
        s16 x0=(s16)(randomByte()*2)-192,y0=(s16)(randomByte()*2)-192;
        s16 x1=(s16)(randomByte()*2)-192,y1=(s16)(randomByte()*2)-192;u8 color=sample%3;
        reset();ArduboyDrawLine(x0,y0,x1,y1,color);MgRasterLine(x0,y0,x1,y1,color);assert(!memcmp(sBuffer,reference,1024));
    }
    puts("PASS: incremental diagonal raster matches the original Bresenham pixels for 20,000 clipped/reversed lines and all colors");
    for(s16 y=-9;y<67;y+=3)for(s16 x=-6;x<133;x++){
        reset();blitReference(x,y,5,8,0,1);MgRasterGlyph6x8(x,y,image);assert(!memcmp(sBuffer,reference,1024));
    }
    puts("PASS: 6x8 fast glyphs match the clipped five-ink-column reference at every horizontal phase");
    printf("PASS: %u clipped/aligned/partial-byte masked and transparent blits, all line lengths/colors, reversed axis lines; exact pixel-reference agreement\n",count);
}
