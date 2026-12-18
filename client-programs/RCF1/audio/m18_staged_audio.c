#include <avr/interrupt.h>
#include <stdint.h>
#include <spiram.h>
#include "m18_staged_audio.h"
#include "title_staged.h"

#define MUSIC_BYTES M18_STAGED_MUSIC_FRAME_BYTES
#define SFX_BYTES   M18_STAGED_SFX_FRAME_BYTES
#define NO_SFX      0xffu

/* Pass215 intentionally stages decoder SYMBOLS, not PCM and not packed bytes.
 * There is only one frame buffer per stream. MixSound() runs in VSync, after
 * the previous 253 normal-HSync samples have been consumed; it temporarily
 * gates the HSync decoder while overwriting these buffers. This uses 506 bytes,
 * slightly less than the old silent 524-byte PCM ring, but leaves HSync with
 * only SRAM loads + LUT decodes and absolutely no active-video SPI traffic. */
volatile uint8_t m18_stage_music_buf[MUSIC_BYTES];
volatile uint8_t m18_stage_sfx_buf[SFX_BYTES];
volatile uint8_t * volatile m18_stage_music_ptr;
volatile uint8_t * volatile m18_stage_sfx_ptr;
volatile uint8_t m18_stage_music_acc=128u;
volatile uint8_t m18_stage_music_state;
volatile uint8_t m18_stage_sfx_acc=128u;
volatile uint8_t m18_stage_sfx_state;
volatile uint8_t m18_stage_sfx_active;
volatile uint8_t m18_stage_running;

static uint8_t m18_stage_enabled;
static uint32_t music_next_frame;
static uint8_t sfx_request=NO_SFX;
static uint8_t sfx_id;
static uint32_t sfx_next_frame;
static uint32_t sfx_total_frames;

static uint32_t sfx_offset(uint8_t id){
    return id?M18_STAGED_SFX1_OFFSET:M18_STAGED_SFX0_OFFSET;
}
static uint32_t sfx_frames(uint8_t id){
    return id?M18_STAGED_SFX1_FRAMES:M18_STAGED_SFX0_FRAMES;
}

static void read_block(uint32_t a,volatile uint8_t *dst,uint16_t n){
    SpiRamSeqReadStart((uint8_t)(a>>16),(uint16_t)a);
    for(uint16_t i=0;i<n;i++) dst[i]=SpiRamSeqReadU8();
    SpiRamSeqReadEnd();
}

static void fill_music(uint32_t frame){
    uint32_t a=M18_AUDIO_SPI_BASE+M18_STAGED_MUSIC_OFFSET+
               frame*(uint32_t)MUSIC_BYTES;
    read_block(a,m18_stage_music_buf,MUSIC_BYTES);
}

static void fill_sfx(uint8_t id,uint32_t frame){
    uint32_t a=M18_AUDIO_SPI_BASE+sfx_offset(id)+frame*(uint32_t)SFX_BYTES;
    read_block(a,m18_stage_sfx_buf,SFX_BYTES);
}

static void publish_frame(uint8_t music_reset,uint8_t sfx_enable,uint8_t sfx_reset){
    uint8_t sr=SREG;
    cli();
    m18_stage_music_ptr=m18_stage_music_buf;
    m18_stage_sfx_ptr=m18_stage_sfx_buf;
    if(music_reset){
        m18_stage_music_acc=128u;
        m18_stage_music_state=0u;
    }
    m18_stage_sfx_active=sfx_enable;
    if(sfx_reset){
        m18_stage_sfx_acc=128u;
        m18_stage_sfx_state=0u;
    }
    m18_stage_running=m18_stage_enabled;
    SREG=sr;
}

void M18StageAudioInit(void){
    uint8_t sr=SREG;
    cli();
    m18_stage_enabled=0u;
    m18_stage_running=0u;
    m18_stage_music_acc=128u;
    m18_stage_music_state=0u;
    m18_stage_sfx_acc=128u;
    m18_stage_sfx_state=0u;
    m18_stage_sfx_active=0u;
    m18_stage_music_ptr=m18_stage_music_buf;
    m18_stage_sfx_ptr=m18_stage_sfx_buf;
    music_next_frame=0u;
    sfx_request=NO_SFX;
    sfx_next_frame=0u;
    sfx_total_frames=0u;
    SREG=sr;
}

void M18StageAudioPrepare(void){
    M18StageAudioInit();
    fill_music(0u);
    music_next_frame=1u;
    publish_frame(1u,0u,0u);
}

void M18StageAudioStart(void){
    uint8_t sr=SREG;
    cli();
    m18_stage_enabled=1u;
    m18_stage_running=1u;
    SREG=sr;
}

void M18StageAudioStop(void){
    uint8_t sr=SREG;
    cli();
    m18_stage_enabled=0u;
    m18_stage_running=0u;
    m18_stage_sfx_active=0u;
    SREG=sr;
}

uint8_t M18StageAudioTriggerSfx(uint8_t id){
    if(id>1u) return 0u;
    sfx_request=id;
    return 1u;
}

uint8_t M18StageAudioSfxBusy(void){
    return (uint8_t)(sfx_request!=NO_SFX || m18_stage_sfx_active ||
                     sfx_next_frame<sfx_total_frames);
}

void M18StageAudioVsyncService(void){
    uint8_t music_reset;
    uint8_t sfx_enable=0u;
    uint8_t sfx_reset=0u;

    if(!m18_stage_enabled) return;

    /* No normal-HSync decoder may read a frame while it is being replaced.
     * Equalization/double-rate calls to update_sound do not consume symbols. */
    m18_stage_running=0u;

    music_reset=(uint8_t)(music_next_frame==0u);
    fill_music(music_next_frame);
    music_next_frame++;
    if(music_next_frame>=M18_STAGED_MUSIC_FRAMES) music_next_frame=0u;

    if(sfx_request!=NO_SFX){
        sfx_id=sfx_request;
        sfx_request=NO_SFX;
        sfx_next_frame=0u;
        sfx_total_frames=sfx_frames(sfx_id);
    }
    if(sfx_next_frame<sfx_total_frames){
        sfx_reset=(uint8_t)(sfx_next_frame==0u);
        fill_sfx(sfx_id,sfx_next_frame);
        sfx_next_frame++;
        sfx_enable=1u;
    }

    publish_frame(music_reset,sfx_enable,sfx_reset);
}
