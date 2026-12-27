#include <stdint.h>
#include <spiram.h>
#include "videoMode.h"
#include "oregon_ui.h"

#include "../data/generated/sd/runtime_cache.inc"
#include "../data/generated/runtime/runtime_blob.inc"
#include "../resource_cache.h"

static uint16_t runtime_blob_abs(uint16_t rel){
    return (uint16_t)(OTCACHE_UZEBLOB_OFFSET + rel);
}

static uint8_t cache_blob_u8(uint16_t rel){
    uint8_t v;
    OregonCacheRead(runtime_blob_abs(rel),&v,1u);
    return v;
}

void OregonUiCopyC(char *dst,uint8_t cap,uint16_t rel){
    uint8_t used=0u;
    if(!cap) return;
    while(used<(uint8_t)(cap-1u)){
        uint8_t chunk[16];
        uint8_t n=(uint8_t)((cap-1u-used)>16u?16u:(cap-1u-used));
        OregonCacheRead((uint16_t)(runtime_blob_abs(rel)+used),chunk,n);
        for(uint8_t i=0u;i<n && used<(uint8_t)(cap-1u);i++){
            dst[used++]=(char)chunk[i];
            if(chunk[i]==0u){ dst[used-1u]=0; return; }
        }
    }
    dst[used]=0;
}

static uint16_t fb_addr(uint8_t y, uint8_t col){
    return (uint16_t)(A2HgrFramebufferAddress() + (uint16_t)y*A2HGR_BYTES_PER_ROW + col);
}

void OregonUiClear(void){
    uint8_t row[A2HGR_BYTES_PER_ROW];
    for(uint8_t x=0;x<A2HGR_BYTES_PER_ROW;x++) row[x]=0;
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    for(uint8_t y=0;y<A2HGR_HEIGHT;y++){
        SpiRamWriteFrom(bank,(uint16_t)(base+(uint16_t)y*A2HGR_BYTES_PER_ROW),row,A2HGR_BYTES_PER_ROW);
    }
    SpiRamWriteU8(bank,(uint16_t)(base+A2HGR_LINEAR_BYTES+0),0);
    SpiRamWriteU8(bank,(uint16_t)(base+A2HGR_LINEAR_BYTES+1),0);
}

static void write_cache_rows(uint8_t y,uint8_t rows,uint16_t src){
    uint8_t row[A2HGR_BYTES_PER_ROW];
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    while(rows-- && y<A2HGR_HEIGHT){
        OregonCacheRead(src,row,A2HGR_BYTES_PER_ROW);
        SpiRamWriteFrom(bank,(uint16_t)(base+(uint16_t)y*A2HGR_BYTES_PER_ROW),row,A2HGR_BYTES_PER_ROW);
        src=(uint16_t)(src+A2HGR_BYTES_PER_ROW);
        y++;
    }
}

void OregonUiDrawFirstTitle(uint8_t y){ write_cache_rows(y,24,OTCACHE_FIRSTTITLE_OFFSET); }
void OregonUiDrawFlourish(uint8_t y){ write_cache_rows(y,14,OTCACHE_FIRSTFLRSH_OFFSET); }
void OregonUiDrawTopTenTitle(uint8_t y){ write_cache_rows(y,12,OTCACHE_FIRSTTOP10_OFFSET); }

void OregonUiPutChar(uint8_t col, uint8_t y, uint8_t ch, uint8_t inverse){
    if(col>=A2HGR_BYTES_PER_ROW || y>A2HGR_HEIGHT-8) return;
    ch &= 0x7f;
    uint8_t bank=A2HgrFramebufferBank();
    for(uint8_t gy=0;gy<8;gy++){
        uint8_t raw=0u;
        if(ch>=0x20u && ch<=0x7fu)
            raw=cache_blob_u8((uint16_t)(OTBLOB_MECC_FONT_ROWS_OFFSET +
                              (uint16_t)(ch-0x20u)*8u + gy)) & 0x7fu;
        if(inverse) raw=(uint8_t)(~raw)&0x7fu;
        SpiRamWriteU8(bank,fb_addr((uint8_t)(y+gy),col),raw);
    }
}

void OregonUiClearChars(uint8_t col, uint8_t y, uint8_t count){
    if(col>=A2HGR_BYTES_PER_ROW || y>A2HGR_HEIGHT-8) return;
    if((uint16_t)col+count>A2HGR_BYTES_PER_ROW) count=A2HGR_BYTES_PER_ROW-col;
    uint8_t bank=A2HgrFramebufferBank();
    while(count--){
        for(uint8_t gy=0;gy<8;gy++) SpiRamWriteU8(bank,fb_addr((uint8_t)(y+gy),col),0);
        col++;
    }
}

void OregonUiPrint(uint8_t col, uint8_t y, const char *s, uint8_t inverse){
    while(*s && col<A2HGR_BYTES_PER_ROW){ OregonUiPutChar(col++,y,(uint8_t)*s++,inverse); }
}

void OregonUiPrintCentered(uint8_t y, const char *s, uint8_t inverse){
    uint8_t n=0;
    while(s[n] && n<A2HGR_BYTES_PER_ROW) n++;
    OregonUiPrint((uint8_t)((A2HGR_BYTES_PER_ROW-n)/2u),y,s,inverse);
}

uint8_t OregonUiPrintWrapped(uint8_t col, uint8_t y, uint8_t width,
                          const char *s, uint8_t line_step){
    if(width==0 || col>=A2HGR_BYTES_PER_ROW) return y;
    if((uint16_t)col+width>A2HGR_BYTES_PER_ROW) width=A2HGR_BYTES_PER_ROW-col;
    while(*s && y<=A2HGR_HEIGHT-8){
        while(*s==' ') s++;
        if(!*s) break;
        const char *line=s;
        uint8_t used=0,last_space=0;
        while(s[used] && s[used]!='\n' && used<width){
            if(s[used]==' ') last_space=used;
            used++;
        }
        uint8_t n=used;
        if(s[used] && s[used]!='\n' && used==width && last_space) n=last_space;
        for(uint8_t i=0;i<n;i++) OregonUiPutChar((uint8_t)(col+i),y,(uint8_t)line[i],0);
        s=line+n;
        if(*s=='\n') s++;
        y=(uint8_t)(y+line_step);
    }
    return y;
}

void OregonUiPrintC(uint8_t col,uint8_t y,uint16_t rel,uint8_t inverse){
    char text[56]; OregonUiCopyC(text,sizeof(text),rel);
    OregonUiPrint(col,y,text,inverse);
}

void OregonUiPrintCenteredC(uint8_t y,uint16_t rel,uint8_t inverse){
    char text[56]; OregonUiCopyC(text,sizeof(text),rel);
    OregonUiPrintCentered(y,text,inverse);
}

void OregonUiFillByteRect(uint8_t byte_x, uint8_t y, uint8_t byte_w, uint8_t h, uint8_t raw){
    if(byte_x>=A2HGR_BYTES_PER_ROW || y>=A2HGR_HEIGHT || !byte_w || !h) return;
    if((uint16_t)byte_x+byte_w>A2HGR_BYTES_PER_ROW) byte_w=A2HGR_BYTES_PER_ROW-byte_x;
    if((uint16_t)y+h>A2HGR_HEIGHT) h=A2HGR_HEIGHT-y;
    uint8_t row[A2HGR_BYTES_PER_ROW];
    for(uint8_t i=0;i<byte_w;i++) row[i]=raw;
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    for(uint8_t yy=0;yy<h;yy++){
        SpiRamWriteFrom(bank,(uint16_t)(base+(uint16_t)(y+yy)*A2HGR_BYTES_PER_ROW+byte_x),row,byte_w);
    }
}

void OregonUiFillArtifactBand(uint8_t y, uint8_t h, uint8_t phase, uint8_t odd_color){
    /* Alternating isolated bits make a stable artifact-color fill. odd_color=1
     * selects global odd-pixel color (green/orange), 0 selects even (purple/blue). */
    uint8_t row[A2HGR_BYTES_PER_ROW];
    for(uint8_t bx=0;bx<A2HGR_BYTES_PER_ROW;bx++){
        uint8_t want_local_odd=(uint8_t)(odd_color ^ (bx&1u));
        uint8_t v=want_local_odd ? 0x2au : 0x55u;
        if(phase) v|=0x80u;
        row[bx]=v;
    }
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    for(uint8_t yy=0;yy<h && (uint16_t)y+yy<A2HGR_HEIGHT;yy++){
        SpiRamWriteFrom(bank,(uint16_t)(base+(uint16_t)(y+yy)*A2HGR_BYTES_PER_ROW),row,A2HGR_BYTES_PER_ROW);
    }
}


void OregonUiBlitLinearRowsC(uint8_t byte_x,uint8_t y,uint8_t byte_w,uint8_t h,
                             uint16_t rel,uint8_t transparent_or){
    if(byte_x>=A2HGR_BYTES_PER_ROW || y>=A2HGR_HEIGHT || !byte_w || !h) return;
    if((uint16_t)byte_x+byte_w>A2HGR_BYTES_PER_ROW) byte_w=(uint8_t)(A2HGR_BYTES_PER_ROW-byte_x);
    uint8_t src[40],dst[40];
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    uint16_t p=runtime_blob_abs(rel);
    for(uint8_t yy=0u;yy<h && (uint16_t)y+yy<A2HGR_HEIGHT;yy++){
        OregonCacheRead(p,src,byte_w); p=(uint16_t)(p+byte_w);
        if(transparent_or){
            uint16_t addr=(uint16_t)(base+(uint16_t)(y+yy)*A2HGR_BYTES_PER_ROW+byte_x);
            SpiRamReadInto(bank,addr,dst,byte_w);
            for(uint8_t j=0u;j<byte_w;j++) src[j]|=dst[j];
        }
        SpiRamWriteFrom(bank,(uint16_t)(base+(uint16_t)(y+yy)*A2HGR_BYTES_PER_ROW+byte_x),src,byte_w);
    }
}


static uint8_t mecc_index(uint8_t ch){
    ch &= 0x7f;
    if(ch < 0x20 || ch > 0x7f) ch='?';
    return (uint8_t)(ch-0x20);
}

static uint8_t mecc_advance(uint8_t ch){
    return cache_blob_u8((uint16_t)(OTBLOB_MECC_FONT_ADVANCE_OFFSET + mecc_index(ch)));
}

static uint8_t mecc_row(uint8_t ch, uint8_t gy){
    return cache_blob_u8((uint16_t)(OTBLOB_MECC_FONT_ROWS_OFFSET +
                         (uint16_t)mecc_index(ch)*8u + gy));
}

uint16_t OregonUiMeccTextWidth(const char *s, uint8_t hspace){
    uint16_t w=0;
    uint8_t any=0;
    while(*s){
        w=(uint16_t)(w + mecc_advance((uint8_t)*s++) + hspace);
        any=1;
    }
    if(any && w>=hspace) w=(uint16_t)(w-hspace);
    return w;
}

uint16_t OregonUiMeccTextWidthC(uint16_t rel,uint8_t hspace){
    char text[56];
    OregonUiCopyC(text,sizeof(text),rel);
    return OregonUiMeccTextWidth(text,hspace);
}

/* Modify one framebuffer row in SRAM.  Font bits are intentionally written
 * directly into HGR pixel bits: the original MECC glyphs use paired pixels so
 * their strokes artifact to white, matching the Apple II software renderer. */
static void mecc_raster_span(uint8_t row[A2HGR_BYTES_PER_ROW], uint16_t x,
                             uint8_t span, uint8_t glyph, uint8_t inverse){
    for(uint8_t i=0;i<span;i++){
        uint16_t px=(uint16_t)(x+i);
        if(px>=A2HGR_WIDTH) break;
        uint8_t bx=(uint8_t)(px/7u);
        uint8_t bit=(uint8_t)(px%7u);
        uint8_t on=inverse ? 1u : 0u;
        if(i<8u && (glyph & ((uint8_t)1u<<i))) on^=1u;
        if(on) row[bx] |= (uint8_t)(1u<<bit);
        else   row[bx] &= (uint8_t)~(1u<<bit);
    }
}

void OregonUiMeccPutChar(uint16_t x, uint8_t y, uint8_t ch, uint8_t hspace, uint8_t inverse){
    if(x>=A2HGR_WIDTH || y>A2HGR_HEIGHT-8) return;
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    uint8_t span=(uint8_t)(mecc_advance(ch)+hspace);
    uint8_t row[A2HGR_BYTES_PER_ROW];
    for(uint8_t gy=0;gy<8;gy++){
        uint16_t addr=(uint16_t)(base+(uint16_t)(y+gy)*A2HGR_BYTES_PER_ROW);
        SpiRamReadInto(bank,addr,row,A2HGR_BYTES_PER_ROW);
        mecc_raster_span(row,x,span,mecc_row(ch,gy),inverse);
        SpiRamWriteFrom(bank,addr,row,A2HGR_BYTES_PER_ROW);
    }
}

void OregonUiMeccPrint(uint16_t x, uint8_t y, const char *s, uint8_t hspace, uint8_t inverse){
    if(y>A2HGR_HEIGHT-8 || x>=A2HGR_WIDTH) return;
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    uint8_t row[A2HGR_BYTES_PER_ROW];
    for(uint8_t gy=0;gy<8;gy++){
        uint16_t addr=(uint16_t)(base+(uint16_t)(y+gy)*A2HGR_BYTES_PER_ROW);
        SpiRamReadInto(bank,addr,row,A2HGR_BYTES_PER_ROW);
        uint16_t cx=x;
        const char *q=s;
        uint8_t ch;
        while(cx<A2HGR_WIDTH && (ch=(uint8_t)*q++)!=0){
            uint8_t span=(uint8_t)(mecc_advance(ch)+hspace);
            mecc_raster_span(row,cx,span,mecc_row(ch,gy),inverse);
            cx=(uint16_t)(cx+span);
        }
        SpiRamWriteFrom(bank,addr,row,A2HGR_BYTES_PER_ROW);
    }
}

void OregonUiMeccPrintC(uint16_t x,uint8_t y,uint16_t rel,uint8_t hspace,uint8_t inverse){
    char text[56]; OregonUiCopyC(text,sizeof(text),rel);
    OregonUiMeccPrint(x,y,text,hspace,inverse);
}

void OregonUiMeccPrintCenteredC(uint8_t y,uint16_t rel,uint8_t hspace,uint8_t inverse){
    char text[56]; OregonUiCopyC(text,sizeof(text),rel);
    uint16_t w=OregonUiMeccTextWidth(text,hspace);
    uint16_t x=(w<A2HGR_WIDTH)?(uint16_t)((A2HGR_WIDTH-w)/2u):0u;
    OregonUiMeccPrint(x,y,text,hspace,inverse);
}

static void mecc_scaled_pixel(uint8_t row[A2HGR_BYTES_PER_ROW], uint16_t x, uint8_t on){
    if(x>=A2HGR_WIDTH) return;
    uint8_t bx=(uint8_t)(x/7u), bit=(uint8_t)(x%7u);
    if(on) row[bx]|=(uint8_t)(1u<<bit); else row[bx]&=(uint8_t)~(1u<<bit);
}

