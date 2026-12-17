#include "videoMode.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
extern const uint16_t a2hgr_dispatch_bank0[] PROGMEM;
#endif
/* Low/high planes, two parities. Alignment makes each byte a direct index. */
volatile uint8_t a2hgr_lookup[1024] __attribute__((aligned(256)));
void A2HgrInitializeDispatch(const uint16_t *table){
    for(uint16_t i=0;i<512u;i++){
#ifdef __AVR__
        uint16_t address=pgm_read_word(&table[i]);
#else
        uint16_t address=table[i];
#endif
        uint16_t slot=(i&255u)+((i&256u)<<1);
        a2hgr_lookup[slot]=(uint8_t)address;a2hgr_lookup[slot+256u]=(uint8_t)(address>>8);
    }
}

#ifndef A2TEXT_RENDERER_ENABLE
#define A2TEXT_RENDERER_ENABLE 1
#endif

/* Read directly by videoModeCore.s once per frame. */
volatile uint8_t a2hgr_fb_bank = 0;
volatile uint16_t a2hgr_fb_addr = 0;
volatile uint8_t a2video_mode = A2VIDEO_HGR_FULL;
volatile uint8_t a2text_split_line = 60;

#if A2TEXT_RENDERER_ENABLE
/* Optional legacy mixed-text renderer. The production Oregon Trail build
 * rasterizes text into HGR SPI RAM instead and does not pay this 1056-byte
 * SRAM cost. */
uint8_t a2text_cells[A2TEXT_COLUMNS*A2TEXT_MAX_ROWS];
uint8_t a2text_row_palette[A2TEXT_MAX_ROWS*4u];
#endif

void A2HgrSetFramebuffer(uint8_t bank, uint16_t address){
    a2hgr_fb_bank = bank;
    a2hgr_fb_addr = address;
}

uint8_t A2HgrFramebufferBank(void){ return a2hgr_fb_bank; }
uint16_t A2HgrFramebufferAddress(void){ return a2hgr_fb_addr; }

void A2VideoUseHgr(void){ a2video_mode = A2VIDEO_HGR_FULL; }
void A2VideoUseBootSafe(void){ a2video_mode = A2VIDEO_BOOT_SAFE; }

void A2HgrResumeRendering(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    A2VideoUseHgr();
    ClearVsyncFlag();
    WaitVsync(1);
    /* Starting the fixed 192-line raster in the middle of the active window
     * would run past the end of the field. Publish only at a fresh boundary. */
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,A2HGR_HEIGHT);
}

void A2VideoUseMixedText(uint8_t splitLine){
#if A2TEXT_RENDERER_ENABLE
    if(splitLine == 0) splitLine = 1;
    if(splitLine >= A2HGR_HEIGHT) splitLine = A2HGR_HEIGHT-1;
    a2text_split_line = splitLine;
    a2video_mode = A2VIDEO_HGR_TEXT;
#else
    (void)splitLine;
    a2video_mode = A2VIDEO_HGR_FULL;
#endif
}

uint8_t A2VideoMode(void){ return a2video_mode; }
uint8_t A2VideoTextSplit(void){ return a2text_split_line; }

#if A2TEXT_RENDERER_ENABLE
static uint16_t cell_index(uint8_t col, uint8_t row){
    return (uint16_t)row*A2TEXT_COLUMNS + col;
}

void A2TextClear(uint8_t ch, uint8_t style){
    uint8_t v=(ch&A2TEXT_CHAR_MASK) | (style&A2TEXT_STYLE_ALT);
    for(uint16_t i=0;i<(uint16_t)A2TEXT_COLUMNS*A2TEXT_MAX_ROWS;i++) a2text_cells[i]=v;
}

void A2TextClearRow(uint8_t row, uint8_t ch, uint8_t style){
    if(row>=A2TEXT_MAX_ROWS) return;
    uint8_t v=(ch&A2TEXT_CHAR_MASK) | (style&A2TEXT_STYLE_ALT);
    uint16_t o=(uint16_t)row*A2TEXT_COLUMNS;
    for(uint8_t x=0;x<A2TEXT_COLUMNS;x++) a2text_cells[o+x]=v;
}

void A2TextPutChar(uint8_t col, uint8_t row, uint8_t ch, uint8_t style){
    if(col>=A2TEXT_COLUMNS || row>=A2TEXT_MAX_ROWS) return;
    a2text_cells[cell_index(col,row)] = (ch&A2TEXT_CHAR_MASK) | (style&A2TEXT_STYLE_ALT);
}

void A2TextPrint(uint8_t col, uint8_t row, const char *s, uint8_t style){
    if(row>=A2TEXT_MAX_ROWS) return;
    while(*s && col<A2TEXT_COLUMNS){
        A2TextPutChar(col++,row,(uint8_t)*s++,style);
    }
}

void A2TextPrintCentered(uint8_t row, const char *s, uint8_t style){
    uint8_t n=0;
    while(s[n] && n<A2TEXT_COLUMNS) n++;
    uint8_t col=(uint8_t)((A2TEXT_COLUMNS-n)/2u);
    A2TextPrint(col,row,s,style);
}

void A2TextFill(uint8_t col, uint8_t row, uint8_t width, uint8_t ch, uint8_t style){
    if(row>=A2TEXT_MAX_ROWS || col>=A2TEXT_COLUMNS) return;
    if((uint16_t)col+width>A2TEXT_COLUMNS) width=A2TEXT_COLUMNS-col;
    while(width--) A2TextPutChar(col++,row,ch,style);
}

void A2TextSetRowPalette(uint8_t row,
                         uint8_t bg0, uint8_t fg0,
                         uint8_t bg1, uint8_t fg1){
    if(row>=A2TEXT_MAX_ROWS) return;
    uint16_t o=(uint16_t)row*4u;
    a2text_row_palette[o+0]=bg0;
    a2text_row_palette[o+1]=fg0;
    a2text_row_palette[o+2]=bg1;
    a2text_row_palette[o+3]=fg1;
}
#endif

void InitializeVideoMode(void){
#ifdef __AVR__
    A2HgrInitializeDispatch(a2hgr_dispatch_bank0);
#endif
    a2hgr_fb_bank = 0;
    a2hgr_fb_addr = 0;
    a2video_mode = A2VIDEO_HGR_FULL;
#if A2TEXT_RENDERER_ENABLE
    a2text_split_line = 60;
    A2TextClear(' ',0);
    for(uint8_t row=0;row<A2TEXT_MAX_ROWS;row++){
        A2TextSetRowPalette(row,A2COLOR_BLACK,A2COLOR_WHITE,A2COLOR_WHITE,A2COLOR_BLACK);
    }
#endif
}

extern volatile uint8_t render_lines_count;
extern volatile uint8_t sync_flags;
void VideoModeVsync(void){
    /* The active raster normally publishes this at its terminal HSYNC. When
     * rendering is disabled for shared-SPI transfers, that raster never runs;
     * keep WaitVsync/field parity alive from the kernel's vertical callback.
     * Do not publish twice during an active HGR/boot-safe field. */
    if(!render_lines_count)
        sync_flags=(uint8_t)((sync_flags|SYNC_FLAG_VSYNC)^SYNC_FLAG_FIELD);
}
void DisplayLogo(void){}
