/* UNOS VSYNC-scheduled 262-sample double-buffered audio service.
 *
 * The HSync/VSYNC assembly only drains precomputed unsigned PCM from AVR SRAM
 * (2 x 262 bytes inside MIX_BUF_SIZE=524 = 15,734 Hz). Foreground renders the
 * inactive PCM bank via UosCoprocAudioRender() (3-voice chiptune synth or live
 * UzeNet Radio UMX1 ADPCM ring buffer).
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include "uos_audio.h"

extern void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples);

typedef uint8_t u8;
typedef uint16_t u16;

extern volatile u8 sound_enabled;

static UosAudioStats audio_stats;
static u8 audio_ready;
static u8 audio_enabled;
volatile u8 uos_audio_bank_ready;
volatile u8 uos_audio_underruns;
volatile u8 uos_audio_frame_counter;
static u8 audio_wait_seen;
static u8 audio_wait_armed;

static void center_all(void){
    u16 i;
    for(i=0;i<UOS_AUDIO_BUFFER_SAMPLES;i++) mix_buf[i]=128u;
}

static volatile u8 *inactive_bank(void){
    return mix_bank ? mix_buf : (mix_buf+UOS_AUDIO_BANK_SAMPLES);
}

void UosAudioInit(void){
    u8 sreg;
    volatile u8 *current;
    memset(&audio_stats,0,sizeof(audio_stats));
    uos_audio_bank_ready=0u;
    uos_audio_underruns=0u;
    audio_wait_armed=0u;
    audio_enabled=1u;
    center_all();

    current=mix_bank ? (mix_buf+UOS_AUDIO_BANK_SAMPLES) : mix_buf;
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
    if(!audio_wait_armed){
        audio_wait_seen=uos_audio_frame_counter;
        audio_wait_armed=1u;
    }
    do{ now=uos_audio_frame_counter; }while(now==audio_wait_seen);
    audio_wait_seen=now;
}

void UosAudioService(void){
    if(!audio_ready || uos_audio_bank_ready) return;
    UosCoprocAudioRender(inactive_bank(),UOS_AUDIO_BANK_SAMPLES);
    uos_audio_bank_ready=1u;
    ++audio_stats.fills;
}

volatile uint8_t *UosAudioBeginExternalFill(void){
    if(!audio_ready || uos_audio_bank_ready) return (volatile uint8_t *)0;
    return inactive_bank();
}

void UosAudioCommitExternalFill(void){
    uos_audio_bank_ready=1u;
    ++audio_stats.fills;
}

void UosAudioSetEnabled(u8 enabled){
    audio_enabled=(u8)(enabled!=0u);
    if(!audio_enabled){
        center_all();
        uos_audio_bank_ready=1u;
    }
}

uint8_t UosAudioIsEnabled(void){ return audio_enabled; }

const UosAudioStats *UosAudioGetStats(void){
    audio_stats.underruns=uos_audio_underruns;
    return &audio_stats;
}
