#include <avr/interrupt.h>
#include <stdint.h>
#include <spiram.h>
#include "title_pcm.h"
#include "m18_pcm_audio.h"

#define NO_SFX 0xffu

/* The stock VSYNC mixer owns mix_buf/mix_pos/mix_bank.  The kernel headers
 * provide their canonical declarations, including mix_pos as a byte pointer. */
extern volatile uint8_t rcproam_foreground_spi_busy;

typedef struct {
    uint32_t cursor;
    uint32_t left;
} PcmCursor;

static PcmCursor music;
static PcmCursor sfx;
static volatile uint8_t sfx_request=NO_SFX;
static uint8_t sfx_active;
static uint8_t prepared;
static volatile uint8_t running;

static void music_reset(void){
    music.cursor=M18_AUDIO_SPI_BASE+M18_PCM_MUSIC_OFFSET;
    music.left=M18_PCM_MUSIC_SAMPLES;
}

static void sfx_reset(uint8_t id){
    if(id==M18_AUDIO_SFX_SKID_LONG){
        sfx.cursor=M18_AUDIO_SPI_BASE+M18_PCM_SFX1_OFFSET;
        sfx.left=M18_PCM_SFX1_SAMPLES;
    }else{
        sfx.cursor=M18_AUDIO_SPI_BASE+M18_PCM_SFX0_OFFSET;
        sfx.left=M18_PCM_SFX0_SAMPLES;
    }
    sfx_active=1u;
}

/* Keep every sequential transaction inside one 64 KiB address bank.  Limit
 * each C loop to <=255 bytes as well so the hot loop uses an 8-bit counter. */
static uint8_t chunk_limit(uint32_t cursor,uint32_t left,uint16_t want){
    uint16_t n=want;
    uint16_t bank_left=(uint16_t)(0u-(uint16_t)cursor);
    if(n>255u) n=255u;
    if(left<(uint32_t)n) n=(uint16_t)left;
    if(bank_left && n>bank_left) n=bank_left;
    return (uint8_t)n;
}

static void music_copy(uint8_t *dst,uint16_t count){
    uint16_t out=0u;
    while(out<count){
        uint8_t chunk;
        if(!music.left) music_reset();
        chunk=chunk_limit(music.cursor,music.left,(uint16_t)(count-out));
        if(!chunk) continue;
        SpiRamSeqReadStart((uint8_t)(music.cursor>>16),(uint16_t)music.cursor);
        for(uint8_t i=0u;i<chunk;i++) dst[out+i]=SpiRamSeqReadU8();
        SpiRamSeqReadEnd();
        out=(uint16_t)(out+chunk);
        music.cursor+=chunk;
        music.left-=chunk;
    }
}

static void music_advance(uint16_t count){
    while(count){
        uint16_t n;
        if(!music.left) music_reset();
        n=count;
        if(music.left<(uint32_t)n) n=(uint16_t)music.left;
        music.cursor+=n;
        music.left-=n;
        count=(uint16_t)(count-n);
    }
}

static uint8_t clamp_mix(uint8_t music_sample,uint8_t effect_sample){
    int16_t v=(int16_t)music_sample+(((int16_t)effect_sample-128)>>1);
    if(v<0) return 0u;
    if(v>255) return 255u;
    return (uint8_t)v;
}

static void sfx_mix(uint8_t *dst,uint16_t count){
    uint16_t out=0u;
    while(out<count && sfx_active){
        uint8_t chunk;
        if(!sfx.left){ sfx_active=0u; break; }
        chunk=chunk_limit(sfx.cursor,sfx.left,(uint16_t)(count-out));
        if(!chunk) break;
        SpiRamSeqReadStart((uint8_t)(sfx.cursor>>16),(uint16_t)sfx.cursor);
        for(uint8_t i=0u;i<chunk;i++){
            uint8_t e=SpiRamSeqReadU8();
            dst[out+i]=clamp_mix(dst[out+i],e);
        }
        SpiRamSeqReadEnd();
        out=(uint16_t)(out+chunk);
        sfx.cursor+=chunk;
        sfx.left-=chunk;
        if(!sfx.left) sfx_active=0u;
    }
}

static void sfx_advance(uint16_t count){
    if(!sfx_active) return;
    if(sfx.left<=(uint32_t)count){
        sfx.left=0u;
        sfx_active=0u;
    }else{
        sfx.cursor+=count;
        sfx.left-=count;
    }
}

static void render_bank(uint8_t *dst){
    music_copy(dst,M18_PCM_BANK_SAMPLES);
    if(sfx_active) sfx_mix(dst,M18_PCM_BANK_SAMPLES);
}

void M18AudioPrepare(void){
    uint8_t old_running=running;
    running=0u;
    sfx_request=NO_SFX;
    sfx_active=0u;
    music_reset();
    render_bank(mix_buf);
    render_bank(mix_buf+M18_PCM_BANK_SAMPLES);
    prepared=1u;
    running=old_running;
}

void M18AudioStart(void){
    uint8_t sr;
    if(!prepared) M18AudioPrepare();
    sr=SREG; cli();
    mix_pos=mix_buf;
    /* Bank 0 is consumed first.  At the next VSync it is the bank that has
     * just been consumed, so refill bank 0 with the third PCM chunk. */
    mix_bank=0u;
    running=1u;
    SREG=sr;
}

void M18AudioStop(void){
    running=0u;
    sfx_active=0u;
    sfx_request=NO_SFX;
}

uint8_t M18AudioTriggerSfx(uint8_t id){
    if(id>1u) return 0u;
    sfx_request=id;
    return 1u;
}

uint8_t M18AudioSfxBusy(void){
    return (uint8_t)(sfx_active || sfx_request!=NO_SFX);
}

void M18AudioVsyncService(void){
    uint8_t bank;
    uint8_t *dst;
    if(!running) return;

    bank=mix_bank;
    mix_bank=(uint8_t)(bank^1u);
    dst=mix_buf+(bank?M18_PCM_BANK_SAMPLES:0u);

    /* A foreground overrun must never have its SPI transaction torn in half by
     * audio.  PCM has no predictor state, so on a rare collision we can drop
     * exactly one frame of source samples instead of slowing the music down. */
    if(rcproam_foreground_spi_busy){
        music_advance(M18_PCM_BANK_SAMPLES);
        sfx_advance(M18_PCM_BANK_SAMPLES);
        return;
    }

    if(sfx_request!=NO_SFX){
        uint8_t id=sfx_request;
        sfx_request=NO_SFX;
        sfx_reset(id);
    }
    render_bank(dst);
}
