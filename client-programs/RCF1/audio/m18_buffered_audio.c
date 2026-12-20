#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <spiram.h>
#include "title_adpcm4.h"
#include "m18_buffered_audio.h"

#define MIX_BANK_SAMPLES 262u
#define NO_SFX 0xffu

typedef struct {
    uint32_t offset;
    uint32_t packed_bytes;
    uint32_t samples;
} AudioSpan;

static const AudioSpan music_span[M18_AUDIO_SEG_COUNT] PROGMEM={ M18_AUDIO_SEGMENT_INIT };
static const AudioSpan sfx_span[M18_AUDIO_SFX_COUNT] PROGMEM={ M18_AUDIO_SFX_INIT };
static const uint8_t adpcm_steps[16] PROGMEM={1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127};
static const int8_t adpcm_index[8] PROGMEM={-1,-1,-1,0,1,2,3,4};

/* mix_buf, mix_pos and mix_bank are declared by the Uzebox kernel headers.
 * In particular, mix_pos is a volatile unsigned-char pointer, not an integer
 * offset.  Do not redeclare these symbols here: using the kernel ABI directly
 * keeps this module consistent with soundMixerVsyncControl.s. */

/* Set only around foreground map-ID SPI transactions. If a frame preparation
 * overruns into VSync, audio drops/repeats one 262-sample bank rather than
 * stealing SPI from a transaction already in progress. */
extern volatile uint8_t rcproam_foreground_spi_busy;

typedef struct {
    uint32_t cursor;
    uint32_t samples_left;
    uint8_t acc;
    uint8_t state;
    uint8_t index;
} MusicState;

typedef struct {
    uint32_t cursor;
    uint32_t samples_left;
    uint8_t acc;
    uint8_t state;
    uint8_t active;
} SfxState;

static MusicState music;
static SfxState sfx;
static volatile uint8_t sfx_request=NO_SFX;
static volatile uint8_t running;
static uint8_t prepared;

static uint32_t span_dword(const AudioSpan *s,uint8_t field){
    const uint32_t *p=(const uint32_t *)s;
    return pgm_read_dword(p+field);
}

static void music_select(uint8_t i){
    const AudioSpan *s=&music_span[i];
    music.index=i;
    music.cursor=M18_AUDIO_SPI_BASE+span_dword(s,0);
    music.samples_left=span_dword(s,2);
    music.acc=128u;
    music.state=0u;
}

static void sfx_select(uint8_t i){
    const AudioSpan *s=&sfx_span[i];
    sfx.cursor=M18_AUDIO_SPI_BASE+span_dword(s,0);
    sfx.samples_left=span_dword(s,2);
    sfx.acc=128u;
    sfx.state=0u;
    sfx.active=1u;
}

static uint8_t decode_code(uint8_t code,uint8_t *acc,uint8_t *state){
    uint8_t mag=(uint8_t)(code&7u);
    uint8_t step=pgm_read_byte(&adpcm_steps[*state]);
    uint16_t d=(uint16_t)(uint8_t)(mag+mag+1u)*step+4u;
    int16_t ns=(int16_t)(*state)+(int8_t)pgm_read_byte(&adpcm_index[mag]);
    d>>=3;
    if(!d) d=1u;
    if(d>127u) d=127u;
    if(ns<0) ns=0; else if(ns>15) ns=15;
    *state=(uint8_t)ns;
    if(code&8u) *acc=(uint8_t)(*acc-(uint8_t)d);
    else        *acc=(uint8_t)(*acc+(uint8_t)d);
    return *acc;
}

static uint8_t stream_chunk_limit(uint32_t cursor,uint32_t bytes_left,uint8_t want){
    uint16_t low=(uint16_t)cursor;
    uint16_t bank_left=(uint16_t)(0u-low); /* zero means full 64K remains */
    uint32_t n=bytes_left;
    if(n>want) n=want;
    if(bank_left && n>bank_left) n=bank_left;
    return (uint8_t)n;
}

static void fill_music(uint8_t *dst){
    uint16_t out=0;
    while(out<MIX_BANK_SAMPLES){
        uint8_t want,chunk;
        uint32_t bytes_left;
        if(!music.samples_left){
            uint8_t n=(uint8_t)(music.index+1u);
            if(n>=M18_AUDIO_SEG_COUNT) n=0u;
            music_select(n);
        }
        bytes_left=music.samples_left>>1;
        want=(uint8_t)((MIX_BANK_SAMPLES-out)>>1);
        chunk=stream_chunk_limit(music.cursor,bytes_left,want);
        if(!chunk) continue;
        SpiRamSeqReadStart((uint8_t)(music.cursor>>16),(uint16_t)music.cursor);
        for(uint8_t i=0;i<chunk;i++){
            uint8_t b=SpiRamSeqReadU8();
            dst[out++]=decode_code((uint8_t)(b&15u),&music.acc,&music.state);
            dst[out++]=decode_code((uint8_t)(b>>4),&music.acc,&music.state);
        }
        SpiRamSeqReadEnd();
        music.cursor+=chunk;
        music.samples_left-=(uint32_t)chunk*2u;
    }
}

static int16_t scale_sfx(uint8_t v){
    return ((int16_t)v-128)>>1; /* 50% effect over full-volume music */
}

static uint8_t clamp_u8(int16_t v){
    if(v<0) return 0u;
    if(v>255) return 255u;
    return (uint8_t)v;
}

static void mix_sfx(uint8_t *dst){
    uint16_t out=0;
    while(out<MIX_BANK_SAMPLES && sfx.active){
        uint8_t want,chunk;
        uint32_t bytes_left;
        if(!sfx.samples_left){ sfx.active=0u; break; }
        bytes_left=sfx.samples_left>>1;
        want=(uint8_t)((MIX_BANK_SAMPLES-out)>>1);
        chunk=stream_chunk_limit(sfx.cursor,bytes_left,want);
        if(!chunk) break;
        SpiRamSeqReadStart((uint8_t)(sfx.cursor>>16),(uint16_t)sfx.cursor);
        for(uint8_t i=0;i<chunk;i++){
            uint8_t b=SpiRamSeqReadU8();
            uint8_t a=decode_code((uint8_t)(b&15u),&sfx.acc,&sfx.state);
            uint8_t c=decode_code((uint8_t)(b>>4),&sfx.acc,&sfx.state);
            dst[out]=clamp_u8((int16_t)dst[out]+scale_sfx(a)); out++;
            dst[out]=clamp_u8((int16_t)dst[out]+scale_sfx(c)); out++;
        }
        SpiRamSeqReadEnd();
        sfx.cursor+=chunk;
        sfx.samples_left-=(uint32_t)chunk*2u;
        if(!sfx.samples_left) sfx.active=0u;
    }
}

static void render_bank(uint8_t *dst){
    fill_music(dst);
    if(sfx.active) mix_sfx(dst);
}

void M18AudioPrepare(void){
    uint8_t old_running=running;
    running=0u;
    sfx.active=0u;
    sfx_request=NO_SFX;
    music_select(0u);
    render_bank(mix_buf);
    render_bank(mix_buf+MIX_BANK_SAMPLES);
    prepared=1u;
    running=old_running;
}

void M18AudioStart(void){
    uint8_t sr;
    if(!prepared) M18AudioPrepare();
    sr=SREG; cli();
    mix_pos=mix_buf;
    mix_bank=0u;
    running=1u;
    SREG=sr;
}

void M18AudioStop(void){
    running=0u;
    sfx.active=0u;
    sfx_request=NO_SFX;
}

uint8_t M18AudioTriggerSfx(uint8_t id){
    if(id>=M18_AUDIO_SFX_COUNT) return 0u;
    sfx_request=id;
    return 1u;
}

uint8_t M18AudioSfxBusy(void){
    return (uint8_t)(sfx.active || sfx_request!=NO_SFX);
}

void M18AudioVsyncService(void){
    uint8_t bank;
    uint8_t *dst;
    if(!running) return;

    bank=mix_bank;
    mix_bank=(uint8_t)(bank^1u);
    dst=mix_buf+(bank?MIX_BANK_SAMPLES:0u);

    /* Never interrupt a foreground map SPI transaction. Reusing this bank for
     * one frame is preferable to corrupting either the map read or audio. */
    if(rcproam_foreground_spi_busy) return;

    if(sfx_request!=NO_SFX){
        uint8_t id=sfx_request;
        sfx_request=NO_SFX;
        sfx_select(id);
    }
    render_bank(dst);
}
