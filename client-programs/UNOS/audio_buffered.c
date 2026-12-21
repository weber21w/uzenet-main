/* UNOS pass 17 native buffered ADPCM service.
 *
 * The HSync/VSYNC assembly only drains precomputed unsigned PCM from AVR SRAM.
 * All compressed-data reads and ADPCM work happen in foreground immediately
 * after WaitVsync(), through the kernel-owned SPI arbiter. This makes music a
 * stress test of the same CPU/SPI budget available to applications.
 *
 * 1-, 2-, and 4-bit Precedent-Scaling decoders are native OS calls. Pass 17
 * exercises the 2-bit direct-to-inactive-sound-bank path with an 8-second real
 * music excerpt cached in bank 1 of SPI RAM.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_audio.h"
#if UOS_REMOTE && UOS_GUI
#include "remote/radio.h"
#endif
#if UOS_COPROC
extern void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples);
#endif
#include "audio/generated/battle0_adpcm2.inc"

typedef uint8_t u8;
typedef uint16_t u16;

#define UOS_STRESS_MUSIC_BANK 1u
#define UOS_STRESS_MUSIC_ADDR 0x0000u
#define UOS_STRESS_COPY_CHUNK 64u

extern volatile u8 sound_enabled;

static UosAdpcmStream music_stream;
static UosAudioStats audio_stats;
static u8 audio_ready;
static u8 audio_enabled;
static u16 service_source_bytes;
volatile u8 uos_audio_bank_ready;
volatile u8 uos_audio_underruns;
volatile u8 uos_audio_frame_counter;
static u8 audio_wait_seen;
static u8 audio_wait_armed;

static void center_bank(volatile u8 *dst){
    u16 i;
    for(i=0;i<UOS_AUDIO_BANK_SAMPLES;i++) dst[i]=128u;
}

static void center_all(void){
    u16 i;
    for(i=0;i<UOS_AUDIO_BUFFER_SAMPLES;i++) mix_buf[i]=128u;
}

static void stream_close(UosAdpcmStream *s){
    UosSpiSeqReaderEnd(&s->reader);
}

static void stream_reset_decoder(UosAdpcmStream *s){
    s->byte_pos=0;
    s->accumulator=s->init_accumulator;
    s->slope=s->init_slope;
    s->up_count=0;
    s->down_count=0;
    s->neutral_count=0;
    s->packed=0;
    s->symbols_left=0;
    UosSpiSeqReaderInit(&s->reader,s->bank,s->start_addr);
}

void UosAdpcmStart(UosAdpcmStream *s,u8 bits,u8 bank,u16 addr,
                   u16 byte_length,u8 accumulator,u8 slope,u8 loop){
    if(!s) return;
    memset(s,0,sizeof(*s));
    if(bits!=UOS_ADPCM_BITS_1 && bits!=UOS_ADPCM_BITS_2 && bits!=UOS_ADPCM_BITS_4)
        return;
    s->bits=bits;
    s->bank=bank;
    s->start_addr=addr;
    s->byte_length=byte_length;
    s->init_accumulator=accumulator;
    s->init_slope=slope;
    s->loop=(u8)(loop!=0u);
    s->active=(u8)(byte_length!=0u);
    stream_reset_decoder(s);
}

void UosAdpcmStop(UosAdpcmStream *s){
    if(!s) return;
    stream_close(s);
    s->active=0;
}

static u8 next_packed(UosAdpcmStream *s,u8 *ok){
    u8 b;
    if(!s->active || !s->byte_length){ *ok=0; return 0; }
    if(s->byte_pos>=s->byte_length){
        stream_close(s);
        if(!s->loop){ s->active=0; *ok=0; return 0; }
        stream_reset_decoder(s);
    }
    b=UosSpiSeqReaderU8(&s->reader);
    ++s->byte_pos;
    ++service_source_bytes;
    ++audio_stats.total_source_bytes;
    *ok=1;
    return b;
}

static u8 next_code(UosAdpcmStream *s,u8 *ok){
    u8 mask;
    if(!s->symbols_left){
        s->packed=next_packed(s,ok);
        if(!*ok) return 0;
        s->symbols_left=(u8)(8u/s->bits);
    }
    mask=(u8)((1u<<s->bits)-1u);
    {
        u8 c=(u8)(s->packed&mask);
        s->packed=(u8)(s->packed>>s->bits);
        --s->symbols_left;
        *ok=1;
        return c;
    }
}

static inline void step_decision(UosAdpcmStream *s,u8 up,u8 delta){
    if(up){
        s->accumulator=(u8)(s->accumulator+delta);
        ++s->up_count;
        s->down_count=0;
    }else{
        s->accumulator=(u8)(s->accumulator-delta);
        ++s->down_count;
        s->up_count=0;
    }
}

uint16_t UosAdpcm1Decode(UosAdpcmStream *s,volatile u8 *dst,u16 samples){
    u16 done=0;
    while(done<samples){
        u8 ok,code=next_code(s,&ok);
        if(!ok) break;
        step_decision(s,(u8)(code&1u),s->slope);
        if(++s->neutral_count==6u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope) --s->slope;
        }
        if(s->up_count==3u || s->down_count==3u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope<16u) s->slope=(u8)(s->slope+2u);
        }
        dst[done++]=s->accumulator;
    }
    while(done<samples) dst[done++]=128u;
    return done;
}

uint16_t UosAdpcm2Decode(UosAdpcmStream *s,volatile u8 *dst,u16 samples){
    u16 done=0;
    while(done<samples){
        u8 ok,code=next_code(s,&ok);
        if(!ok) break;
        step_decision(s,(u8)(code&2u),s->slope);
        step_decision(s,(u8)(code&1u),(u8)(s->slope>>1));
        if(++s->neutral_count==4u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope>2u) --s->slope;
        }
        if(s->up_count==2u || s->down_count==2u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope<16u) ++s->slope;
        }
        dst[done++]=s->accumulator;
    }
    while(done<samples) dst[done++]=128u;
    return done;
}

uint16_t UosAdpcm4Decode(UosAdpcmStream *s,volatile u8 *dst,u16 samples){
    u16 done=0;
    while(done<samples){
        u8 ok,code=next_code(s,&ok);
        if(!ok) break;
        step_decision(s,(u8)(code&8u),s->slope);
        step_decision(s,(u8)(code&4u),(u8)(s->slope>>1));
        step_decision(s,(u8)(code&2u),(u8)(s->slope>>2));
        step_decision(s,(u8)(code&1u),(u8)(s->slope>>3));
        if(++s->neutral_count>2u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope>4u) --s->slope;
        }
        if(s->up_count>3u || s->down_count>3u){
            s->up_count=s->down_count=s->neutral_count=0;
            if(s->slope<24u) s->slope=(u8)(s->slope+2u);
        }
        dst[done++]=s->accumulator;
    }
    while(done<samples) dst[done++]=128u;
    return done;
}

static volatile u8 *inactive_bank(void){
    return mix_bank ? mix_buf : (mix_buf+UOS_AUDIO_BANK_SAMPLES);
}

uint16_t UosAdpcm1ToSoundBank(UosAdpcmStream *s){
    return UosAdpcm1Decode(s,inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
}
uint16_t UosAdpcm2ToSoundBank(UosAdpcmStream *s){
    return UosAdpcm2Decode(s,inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
}
uint16_t UosAdpcm4ToSoundBank(UosAdpcmStream *s){
    return UosAdpcm4Decode(s,inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
}

void UosAudioInstallStressMusic(void){
    u16 off=0;
    u8 buf[UOS_STRESS_COPY_CHUNK];
    while(off<UOS_STRESS_MUSIC_BYTES){
        u8 i;
        u16 n=(u16)(UOS_STRESS_MUSIC_BYTES-off);
        if(n>sizeof(buf)) n=sizeof(buf);
        for(i=0;i<(u8)n;i++) buf[i]=pgm_read_byte(&uos_stress_music_adpcm2[off+i]);
        UosSpiWrite(UOS_STRESS_MUSIC_BANK,(u16)(UOS_STRESS_MUSIC_ADDR+off),buf,n);
        off=(u16)(off+n);
    }
}

uint8_t UosAudioStartNative(u8 bits,u8 bank,u16 addr,u16 bytes,
                            u8 accumulator,u8 slope,u8 loop){
    if(bits!=1u && bits!=2u && bits!=4u) return 0;
    UosAdpcmStop(&music_stream);
    UosAdpcmStart(&music_stream,bits,bank,addr,bytes,accumulator,slope,loop);
    audio_enabled=(u8)(music_stream.active!=0u);
    uos_audio_bank_ready=0u;
    audio_stats.bits=bits;
    audio_stats.enabled=audio_enabled;
    audio_stats.last_source_bytes=0;
    audio_stats.last_samples=0;
    return audio_enabled;
}

void UosAudioStopNative(void){
    UosAdpcmStop(&music_stream);
    audio_enabled=0;
    uos_audio_bank_ready=1u;
    audio_stats.enabled=0;
    audio_stats.last_source_bytes=0;
    audio_stats.last_samples=0;
}

static uint16_t render_current_bank(volatile u8 *dst){
    if(!audio_enabled || !music_stream.active){ center_bank(dst); return UOS_AUDIO_BANK_SAMPLES; }
    switch(music_stream.bits){
        case 1: return UosAdpcm1Decode(&music_stream,dst,UOS_AUDIO_BANK_SAMPLES);
        case 2: return UosAdpcm2Decode(&music_stream,dst,UOS_AUDIO_BANK_SAMPLES);
        case 4: return UosAdpcm4Decode(&music_stream,dst,UOS_AUDIO_BANK_SAMPLES);
        default: center_bank(dst); return UOS_AUDIO_BANK_SAMPLES;
    }
}

void UosAudioInit(void){
    u8 sreg;
    volatile u8 *current,*next;
    memset(&audio_stats,0,sizeof(audio_stats));
    uos_audio_bank_ready=0u;
    uos_audio_underruns=0u;
    audio_wait_armed=0u;
    center_all();
#if UOS_REMOTE || UOS_COPROC
    /* Remote/coprocessor builds own bank 1 onward. Do not decode the proof's fixed
     * bank-1 stress sample in this build; retain the exact PCM timing. */
    UosAdpcmStop(&music_stream);
    audio_enabled=0;
#else
    UosAudioStartNative(UOS_ADPCM_BITS_2,UOS_STRESS_MUSIC_BANK,
                        UOS_STRESS_MUSIC_ADDR,UOS_STRESS_MUSIC_BYTES,
                        UOS_STRESS_MUSIC_INIT_ACCUM,UOS_STRESS_MUSIC_INIT_SLOPE,1u);
#endif

    current=mix_bank ? (mix_buf+UOS_AUDIO_BANK_SAMPLES) : mix_buf;
    next=mix_bank ? mix_buf : (mix_buf+UOS_AUDIO_BANK_SAMPLES);
    service_source_bytes=0;
    render_current_bank(current);
    render_current_bank(next);

    /* Both startup banks are now complete.  render_current_bank() deliberately
     * leaves its sequential reader open so normal frame service can amortize
     * SPI setup while decoding.  Startup is different: the next subsystem is
     * the framebuffer cursor, so release UNOS SPI ownership before returning. */
    stream_close(&music_stream);
    /* Both banks are complete. The next VSYNC may safely advance to bank B. */
    uos_audio_bank_ready=1u;

    sreg=SREG;
    cli();
    mix_pos=current;
    uos_audio_half_phase=0;
    SREG=sreg;

    sound_enabled=1;
    audio_ready=1;
}

void UosAudioWaitFrame(void){
    uint8_t now;
    /* The first foreground call may occur some time after UosAudioInit() while
     * cursor/input setup is still running. Resynchronize here and wait for a
     * fresh real VSYNC instead of consuming a stale startup tick. */
    if(!audio_wait_armed){
        audio_wait_seen=uos_audio_frame_counter;
        audio_wait_armed=1u;
    }
    do{ now=uos_audio_frame_counter; }while(now==audio_wait_seen);
    audio_wait_seen=now;
}

void UosAudioService(void){
    uint16_t samples;
    uint16_t yields_before;
    if(!audio_ready) return;
#if UOS_REMOTE && UOS_GUI
    if(uos_audio_bank_ready)return;
    UosRadioRender(inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
    uos_audio_bank_ready=1u;
    ++audio_stats.fills;
    return;
#elif UOS_COPROC
    if(uos_audio_bank_ready)return;
    UosCoprocAudioRender(inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
    uos_audio_bank_ready=1u;
    ++audio_stats.fills;
    return;
#endif
    if(!audio_enabled){
        /* Keep the two centered banks advancing normally while muted. */
        uos_audio_bank_ready=1u;
        return;
    }
    /* If the previous decode missed its VSYNC deadline, the mixer deliberately
     * repeated the old bank. Do not overwrite the completed pending bank; wait
     * for the next VSYNC to consume it. */
    if(uos_audio_bank_ready) return;

    yields_before=uos_spi_yields;
    service_source_bytes=0;
    samples=render_current_bank(inactive_bank());
    stream_close(&music_stream);

    /* Publish only after every PCM byte is complete. This single-byte store is
     * the producer/VSYNC commit point. */
    uos_audio_bank_ready=1u;
    ++audio_stats.fills;
    audio_stats.last_samples=samples;
    audio_stats.last_source_bytes=service_source_bytes;
    audio_stats.last_spi_yields=(uint16_t)(uos_spi_yields-yields_before);
    audio_stats.bits=music_stream.bits;
    audio_stats.enabled=audio_enabled;
}

void UosAudioSetEnabled(u8 enabled){
    enabled=(u8)(enabled!=0u);
    if(enabled==audio_enabled) return;
    if(!enabled){
        UosAudioStopNative();
        center_all();
        uos_audio_bank_ready=1u;
        return;
    }
    center_all();
    uos_audio_bank_ready=0u;
    UosAudioStartNative(UOS_ADPCM_BITS_2,UOS_STRESS_MUSIC_BANK,
                        UOS_STRESS_MUSIC_ADDR,UOS_STRESS_MUSIC_BYTES,
                        UOS_STRESS_MUSIC_INIT_ACCUM,UOS_STRESS_MUSIC_INIT_SLOPE,1u);
}

uint8_t UosAudioIsEnabled(void){ return audio_enabled; }
const UosAudioStats *UosAudioGetStats(void){
    audio_stats.underruns=uos_audio_underruns;
    return &audio_stats;
}
