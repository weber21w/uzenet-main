#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
#include "videoModeUzeOS/videoModeUzeOS.h"
#include "gfx/uos_gfx.h"

static uint8_t row_cache[UZEOS_FB_STRIDE];
static int16_t row_y = -1;
static uint8_t row_dirty;

static uint16_t row_addr(uint16_t y){
    /* stride*y. The compiler may choose MUL; this is not scanline code. */
    return (uint16_t)(UZEOS_FB_ADDR + (uint16_t)(y * UZEOS_FB_STRIDE));
}

static void flush_row(void){
    if(row_y >= 0 && row_dirty){
        UosSpiWrite(UZEOS_FB_BANK,row_addr((uint16_t)row_y),row_cache,UZEOS_FB_STRIDE);
        row_dirty=0;
    }
}

static uint8_t *load_row(int16_t y){
    if(y < 0 || y >= UZEOS_SCREEN_H) return 0;
    if(row_y != y){
        flush_row();
        UosSpiRead(UZEOS_FB_BANK,row_addr((uint16_t)y),row_cache,UZEOS_FB_STRIDE);
        row_y=y;
        row_dirty=0;
    }
    return row_cache;
}

static void invalidate_cache(void){
    row_y=-1;
    row_dirty=0;
}

static void row_pixel(uint8_t *p, int16_t x, uint8_t black){
#if UZEOS_BPP == 2
    uint8_t shift=(uint8_t)((3u-(x&3u))*2u);
    uint8_t mask=(uint8_t)(3u<<shift);
    p[(uint16_t)x>>2]=(uint8_t)((p[(uint16_t)x>>2]&~mask)|((black&3u)<<shift));
#else
    uint8_t mask=(uint8_t)(0x80u >> (x & 7));
    if(black) p[(uint16_t)x >> 3] |= mask;
    else      p[(uint16_t)x >> 3] &= (uint8_t)~mask;
#endif
}

static void row_xor_pixel(uint8_t *p, int16_t x){
#if UZEOS_BPP == 2
    p[(uint16_t)x>>2]^=(uint8_t)(3u<<((3u-(x&3u))*2u));
#else
    p[(uint16_t)x >> 3] ^= (uint8_t)(0x80u >> (x & 7));
#endif
}

static int16_t clamp_left(int16_t x){ return x < 0 ? 0 : x; }
static int16_t clamp_right(int16_t x){ return x > UZEOS_SCREEN_W ? UZEOS_SCREEN_W : x; }
static int16_t clamp_top(int16_t y){ return y < 0 ? 0 : y; }
static int16_t clamp_bottom(int16_t y){ return y > UZEOS_SCREEN_H ? UZEOS_SCREEN_H : y; }

void UosGfxBegin(void){
    invalidate_cache();
}

void UosGfxFlush(void){
    flush_row();
}

void UosGfxEnd(void){
    flush_row();
    invalidate_cache();
}

void UosGfxClear(uint8_t black){
    uint16_t y;
    flush_row();
#if UZEOS_BPP == 2
    memset(row_cache,(black&3u)*0x55u,sizeof(row_cache));
#else
    memset(row_cache,black ? 0xff : 0x00,sizeof(row_cache));
#endif
    invalidate_cache();

    /* Stream the selected packed stride across all 160 framebuffer rows. */
    {
        UosSpiSeqWriter wr;
        UosSpiSeqWriterInit(&wr,UZEOS_FB_BANK,UZEOS_FB_ADDR);
        for(y=0;y<UZEOS_SCREEN_H;y++)
            UosSpiSeqWriterBytes(&wr,row_cache,UZEOS_FB_STRIDE);
        UosSpiSeqWriterEnd(&wr);
    }
    invalidate_cache();
}

void UosGfxSetPixel(int16_t x, int16_t y, uint8_t black){
    uint8_t *p;
    if(x < 0 || x >= UZEOS_SCREEN_W) return;
    p=load_row(y);
    if(!p) return;
    row_pixel(p,x,black);
    row_dirty=1;
}

void UosGfxHLine(int16_t x, int16_t y, int16_t w, uint8_t black){
    uint8_t *p;
    int16_t x0,x1;
#if UZEOS_BPP == 1
    uint16_t b0,b1,b;
    uint8_t lm,rm;
#endif

    if(w <= 0 || y < 0 || y >= UZEOS_SCREEN_H) return;
    x0=clamp_left(x);
    x1=clamp_right((int16_t)(x+w));
    if(x0 >= x1) return;
    p=load_row(y);
    if(!p) return;

#if UZEOS_BPP == 2
    { int16_t xx; for(xx=x0;xx<x1;xx++)row_pixel(p,xx,black); }
#else
    b0=(uint16_t)x0 >> 3;
    b1=(uint16_t)(x1-1) >> 3;
    lm=(uint8_t)(0xffu >> (x0 & 7));
    rm=(uint8_t)(0xffu << (7 - ((x1-1) & 7)));

    if(b0==b1){
        uint8_t mask=(uint8_t)(lm & rm);
        if(black) p[b0]|=mask; else p[b0]&=(uint8_t)~mask;
    }else{
        if(black) p[b0]|=lm; else p[b0]&=(uint8_t)~lm;
        for(b=b0+1;b<b1;b++) p[b]=black ? 0xffu : 0x00u;
        if(black) p[b1]|=rm; else p[b1]&=(uint8_t)~rm;
    }
#endif
    row_dirty=1;
}

void UosGfxVLine(int16_t x, int16_t y, int16_t h, uint8_t black){
    int16_t yy,y0,y1;
    if(h <= 0 || x < 0 || x >= UZEOS_SCREEN_W) return;
    y0=clamp_top(y);
    y1=clamp_bottom((int16_t)(y+h));
    if(y0>=y1) return;
    for(yy=y0;yy<y1;yy++) UosGfxSetPixel(x,yy,black);
}

void UosGfxLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t black){
    int16_t dx=(x1>x0)?(x1-x0):(x0-x1);
    int16_t sx=(x0<x1)?1:-1;
    int16_t dy=(y1>y0)?(y0-y1):(y1-y0); /* negative abs */
    int16_t sy=(y0<y1)?1:-1;
    int16_t err=(int16_t)(dx+dy);
    for(;;){
        UosGfxSetPixel(x0,y0,black);
        if(x0==x1 && y0==y1) break;
        {
            int16_t e2=(int16_t)(err*2);
            if(e2>=dy){ err=(int16_t)(err+dy); x0=(int16_t)(x0+sx); }
            if(e2<=dx){ err=(int16_t)(err+dx); y0=(int16_t)(y0+sy); }
        }
    }
}

void UosGfxFillRect(const UosRect *r, uint8_t black){
    int16_t y0,y1,yy,x0,x1;
    if(!r) return;
    x0=clamp_left(r->left); x1=clamp_right(r->right);
    y0=clamp_top(r->top);   y1=clamp_bottom(r->bottom);
    if(x0>=x1 || y0>=y1) return;
    for(yy=y0;yy<y1;yy++) UosGfxHLine(x0,yy,(int16_t)(x1-x0),black);
}

void UosGfxFrameRect(const UosRect *r, uint8_t black){
    int16_t w,h;
    if(!r) return;
    w=(int16_t)(r->right-r->left);
    h=(int16_t)(r->bottom-r->top);
    if(w<=0 || h<=0) return;
    UosGfxHLine(r->left,r->top,w,black);
    if(h>1) UosGfxHLine(r->left,(int16_t)(r->bottom-1),w,black);
    if(h>2){
        UosGfxVLine(r->left,(int16_t)(r->top+1),(int16_t)(h-2),black);
        if(w>1) UosGfxVLine((int16_t)(r->right-1),(int16_t)(r->top+1),(int16_t)(h-2),black);
    }
}

void UosGfxInvertRect(const UosRect *r){
    int16_t x0,x1,y0,y1,yy,xx;
    uint8_t *p;
    if(!r) return;
    x0=clamp_left(r->left); x1=clamp_right(r->right);
    y0=clamp_top(r->top); y1=clamp_bottom(r->bottom);
    for(yy=y0;yy<y1;yy++){
        p=load_row(yy);
        for(xx=x0;xx<x1;xx++) row_xor_pixel(p,xx);
        row_dirty=1;
    }
}

void UosGfxPatternRect(const UosRect *r, const uint8_t pattern[8]){
    int16_t x0,x1,y0,y1,yy,xx;
    uint8_t *p,pat;
    if(!r || !pattern) return;
    x0=clamp_left(r->left); x1=clamp_right(r->right);
    y0=clamp_top(r->top); y1=clamp_bottom(r->bottom);
    for(yy=y0;yy<y1;yy++){
        p=load_row(yy);
        pat=pattern[(uint8_t)yy & 7u];
        for(xx=x0;xx<x1;xx++){
            uint8_t black=(uint8_t)((pat >> (7-(xx&7))) & 1u);
            row_pixel(p,xx,black);
        }
        row_dirty=1;
    }
}

/* Shared column-major 5x7 ASCII font; native remote text uses the same set. */
static const uint8_t glyphs[95][5] PROGMEM={
#include "font5x7.inc"
};
void UosGfxGlyph(char c,uint8_t out[5]){
    uint8_t j,index=(uint8_t)c;
    if(index<32 || index>126)index='?';
    for(j=0;j<5;j++)out[j]=pgm_read_byte(&glyphs[index-32][j]);
}

uint16_t UosGfxMeasureString(const char *s){
    uint16_t n=0;
    if(!s) return 0;
    while(*s++){ n=(uint16_t)(n+6u); }
    return n ? (uint16_t)(n-1u) : 0;
}

void UosGfxDrawString(int16_t x, int16_t y, const char *s, uint8_t opaque){
    uint8_t gy,glyph[5];
    const char *q;
    int16_t cx;
    uint8_t *p;
    if(!s) return;

    /* Row-major text rendering: one framebuffer row transaction per glyph row,
     * irrespective of string length. */
    for(gy=0;gy<7;gy++){
        int16_t yy=(int16_t)(y+gy);
        if(yy<0 || yy>=UZEOS_SCREEN_H) continue;
        p=load_row(yy);
        cx=x;
        for(q=s;*q;q++,cx=(int16_t)(cx+6)){
            uint8_t gx;
            UosGfxGlyph(*q,glyph);
            for(gx=0;gx<5;gx++){
                int16_t xx=(int16_t)(cx+gx);
                if(xx>=0 && xx<UZEOS_SCREEN_W){
                    uint8_t black=(uint8_t)((glyph[gx]>>gy)&1u);
                    if(black || opaque) row_pixel(p,xx,black);
                }
            }
            if(opaque && cx+5>=0 && cx+5<UZEOS_SCREEN_W) row_pixel(p,(int16_t)(cx+5),0);
        }
        row_dirty=1;
    }
}

void UosGfxBlitP(int16_t x, int16_t y, uint8_t w, uint8_t h,
                 const uint8_t *bitmap, uint8_t src_stride, uint8_t mode){
    uint8_t yy;
    if(!bitmap || !w || !h || !src_stride) return;
    for(yy=0;yy<h;yy++){
        int16_t dy=(int16_t)(y+yy);
        uint8_t *p;
        uint8_t xx;
        if(dy<0 || dy>=UZEOS_SCREEN_H) continue;
        p=load_row(dy);
        for(xx=0;xx<w;xx++){
            int16_t dx=(int16_t)(x+xx);
            uint8_t src;
            if(dx<0 || dx>=UZEOS_SCREEN_W) continue;
            src=pgm_read_byte(bitmap + (uint16_t)yy*src_stride + (xx>>3));
            src=(uint8_t)((src>>(7-(xx&7)))&1u);
            if(mode==UOS_GFX_COPY) row_pixel(p,dx,src);
            else if(mode==UOS_GFX_OR){ if(src) row_pixel(p,dx,1); }
            else if(mode==UOS_GFX_XOR){ if(src) row_xor_pixel(p,dx); }
            else if(mode==UOS_GFX_BIC){ if(src) row_pixel(p,dx,0); }
        }
        row_dirty=1;
    }
}
