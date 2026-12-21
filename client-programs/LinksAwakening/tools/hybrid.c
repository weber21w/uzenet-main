/* Native correctness/timing experiment. It deliberately suspends video while
 * benchmarking, then resumes a status screen. SPI captures are NOT scanout.
 * Uses a fixed-palette flash decoder plus C sprite blitting. Measurements show
 * this serial implementation DOES NOT fit the real-time scanline budget. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <string.h>
#include "../storage.h"

typedef struct { s16 x,y; u8 graphic,palette,flip; } HybridSprite;
#include "../default/hybrid/fixture.h"

volatile u8 hybrid_ready, hybrid_error;
volatile u16 hybrid_max_ticks[3]; /* fetch a tile row, decode line, sprites */
volatile u32 hybrid_total_ticks[3];
volatile u16 hybrid_lines;
volatile u16 hybrid_animation_ticks;
volatile u8 hybrid_peak_sprites;
/* Explicitly reserve both buffers now, even though scheduling is serial. */
u8 hybrid_bg_cache[2][320];
u8 hybrid_lines_buffer[2][160];
static u8 attributes[2][20];
u8 hybrid_priority[20];
#define priority hybrid_priority
static u8 bg_palette[32], sprite_palette[48], sprite_pixels[256];
static HybridSprite actors[12];
static u16 references[20];

static void StartTicks(void)
{
    TCNT1=0;
    TIFR1=_BV(TOV1);
}

static u16 Ticks(void)
{
    u16 ticks=TCNT1;
    if (TIFR1&_BV(TOV1)) hybrid_error=2;
    return ticks;
}

static void Record(u8 stage)
{
    u16 ticks=Ticks();
    hybrid_total_ticks[stage]+=ticks;
    if (ticks>hybrid_max_ticks[stage]) hybrid_max_ticks[stage]=ticks;
}

static u8 FetchRow(u8 row,u8 bank)
{
    if (!LadxBgReadMapRow(0,row,references,attributes[bank])) return 0;
    for (u8 x=0;x<20;++x)
        if (!LadxBgReadTile(references[x],hybrid_bg_cache[bank]+(u16)x*16)) return 0;
    return 1;
}

extern void HybridDecodeFast(const u8 *source,const u8 *attrs,u8 *line);

static void BlitLine(u8 y,u8 *line)
{
    u8 active=0;
    /* Lower actor index wins opaque overlap, matching front-to-back ordering. */
    for (s8 i=11;i>=0;--i){
        HybridSprite *s=actors+i;
        s16 py=(s16)y-s->y;
        if (py<0 || py>=16) continue;
        ++active;
        if (s->flip&2) py=15-py;
        const u8 *source=sprite_pixels+(u16)s->graphic*128+py*8;
        for (u8 x=0;x<16;++x){
            s16 dx=s->x+x;
            if (dx<0 || dx>=160) continue;
            u8 px=(s->flip&1) ? 15-x : x;
            u8 packed=source[px>>1];
            u8 color=(px&1) ? packed&15 : packed>>4;
            if (color && !(priority[dx>>3] & (0x80>>(dx&7))))
                line[dx]=sprite_palette[(u16)s->palette*16+color];
        }
    }
    if (active>hybrid_peak_sprites) hybrid_peak_sprites=active;
}

static void AnimateBackground(void)
{
    u8 tile[64];
    /* Synthetic stress animation: rotate pixel values of source patterns
     * 1..4, maintaining all four precomputed orientations. Pattern 0 is HUD. */
    for (u8 id=1;id<=4;++id){
        u16 address=LADX_SPI_BG_BASE+16+(u16)id*64;
        SpiRamReadInto(0,address,tile,64);
        for (u8 i=0;i<64;++i){
            u8 value=tile[i], updated=0;
            for (u8 p=0;p<4;++p){
                updated|=((value+1)&3)<<(p*2);
                value>>=2;
            }
            tile[i]=updated;
        }
        SpiRamWriteFrom(0,address,tile,64);
    }
}

int main(void)
{
    memset(vram,0,VRAM_SIZE);
    memset(ram_tiles,0,VM14_TILE_BYTES);
    if (!LadxStorageInit()){ hybrid_error=1; goto done; }
    u8 header[16];
    SpiRamReadInto(0,LADX_SPI_BG_BASE,header,16);
    u16 palette_address=LADX_SPI_BG_BASE+16+(header[8]|((u16)header[9]<<8))+3240;
    SpiRamReadInto(0,palette_address,bg_palette,32);
    /* Force two priority cells under the overlap cluster for this fixture. */
    for (u8 row=11;row<=12;++row){
        u16 address=palette_address-1080+(u16)row*20+10;
        u8 attribute=SpiRamReadU8(0,address);
        SpiRamWriteU8(0,address,attribute|0x80);
    }
    memcpy_P(sprite_pixels,fixture_pixels,sizeof(sprite_pixels));
    memcpy_P(sprite_palette,fixture_palettes,sizeof(sprite_palette));
    memcpy_P(actors,fixture_sprites,sizeof(actors));
    /* Populate and fetch an active sprite cache from SPI. This one-time cost
     * is outside the scanline benchmark; animation-cache updates need budgeting. */
    SpiRamWriteFrom(0,0xE000,sprite_pixels,sizeof(sprite_pixels));
    memset(sprite_pixels,0,sizeof(sprite_pixels));
    SpiRamReadInto(0,0xE000,sprite_pixels,sizeof(sprite_pixels));
    WaitVsync(1);
    u8 saved_sreg=SREG;
    cli();
    u8 saved_a=TCCR1A, saved_b=TCCR1B;
    u16 saved_counter=TCNT1;
    TCCR1B=0; TCCR1A=0; TCNT1=0; TCCR1B=_BV(CS10);
    for (u8 frame=0;frame<2;++frame){
        if (frame){
            StartTicks(); AnimateBackground(); hybrid_animation_ticks=Ticks();
            for (u8 i=0;i<12;++i) ++actors[i].x;
        }
        for (u8 y=0;y<144;++y){
            u8 bank=(y>>3)&1;
            u8 *line=hybrid_lines_buffer[y&1];
            if (!(y&7)){
                StartTicks();
                if (!FetchRow(y>>3,bank)) hybrid_error=3;
                Record(0);
            }
            StartTicks();
            HybridDecodeFast(hybrid_bg_cache[bank]+(y&7)*2,attributes[bank],line);
            Record(1);
            StartTicks(); BlitLine(y,line); Record(2);
            /* Diagnostic capture only, deliberately excluded from timing. */
            SpiRamWriteFrom(1,(u16)frame*23040+(u16)y*160,line,160);
            ++hybrid_lines;
        }
    }
    TCCR1B=0; TCCR1A=saved_a; TCNT1=saved_counter; TCCR1B=saved_b;
    TIFR1=_BV(TOV1)|_BV(OCF1A)|_BV(OCF1B);
    SREG=saved_sreg;
done:
    hybrid_ready=1;
    for (;;) WaitVsync(1);
}
