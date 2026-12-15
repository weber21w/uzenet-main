#include "Sound.h"
#include <avr/pgmspace.h>
#ifndef QP_HOST_TEST
#include <util/atomic.h>
#else
#define ATOMIC_RESTORESTATE 0
#define ATOMIC_BLOCK(x) for(uint8_t once=1;once;once=0)
#endif
#include "data/audio.inc"
/* The scanline mixer only reads unsigned PCM from this SPSC ring. ADPCM
 * decoding stays in bounded foreground work and never touches the SPI bus. */
uint8_t qp_audio_ring[512];
volatile uint16_t qp_audio_head,qp_audio_tail;
volatile uint8_t qp_audio_expected,qp_audio_underruns;
uint8_t sound_event_serial,sound_event_id=255;
static const uint8_t *cursor;
static uint16_t left,write_head;
static uint8_t priming;
static uint8_t packed,half,step,priority;
static int8_t accumulator;
static void pump(uint16_t budget){
    uint16_t head=write_head,tail;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){tail=qp_audio_tail;}
    uint16_t free=(tail-head-1u)&511u;
    if(budget>free)budget=free;
    while(budget-- && (left || half)){
        uint8_t code;
        if(!half){packed=pgm_read_byte(cursor++);left--;code=packed&15;half=1;}
        else{code=packed>>4;half=0;}
        uint8_t index=step|code;
        int16_t sample=(int16_t)accumulator+(int8_t)pgm_read_byte(audio_delta+index);
        accumulator=sample>127?127:sample< -128?-128:sample;
        step=pgm_read_byte(audio_next+index);
        qp_audio_ring[head]=(uint8_t)((int16_t)accumulator+128);head=(head+1)&511u;
        /* Hold the initial chunk until it covers the visible raster, when
         * foreground decoding cannot run. Publish subsequent chunks promptly. */
        if(!(head&31u) && (!priming || head>=384)){
            priming=0;uint8_t expected=!!(left||half);
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE){qp_audio_head=head;qp_audio_expected=expected;}
        }
    }
    write_head=head;
    if(!priming || !(left||half)){
        priming=0;uint8_t expected=!!(left||half);
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){qp_audio_head=head;qp_audio_expected=expected;}
    }
}
void Sound_Reset(void){
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){qp_audio_head=qp_audio_tail=0;qp_audio_expected=qp_audio_underruns=0;}
    write_head=priming=0;left=half=step=priority=0;accumulator=0;sound_event_serial=0;sound_event_id=255;
}
static void play(uint8_t id){
    if(id>=SFX_COUNT)return;
    uint8_t next=pgm_read_byte(sfx_priorities+id);uint16_t tail;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){tail=qp_audio_tail;}
    if((left || half || qp_audio_head!=tail) && next<priority)return;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){qp_audio_expected=0;qp_audio_head=qp_audio_tail=0;}
    cursor=(const uint8_t*)pgm_read_ptr(sfx_samples+id);left=pgm_read_word(sfx_lengths+id);
    write_head=0;priming=1;half=step=0;accumulator=0;priority=next;pump(32);
}
void Sound_Emit(uint8_t id){
    if(id>=SFX_COUNT)return;
    sound_event_id=id;sound_event_serial++;play(id);
}
void Sound_Remote(uint8_t id){play(id);}
void Sound_Service(void){pump(32);}
void Sound_Field(void){pump(384);}
#ifdef QP_HOST_TEST
uint8_t Sound_TestSample(void){
    if(qp_audio_head==qp_audio_tail){if(qp_audio_expected && qp_audio_underruns<255)qp_audio_underruns++;return 128;}
    uint8_t sample=qp_audio_ring[qp_audio_tail];qp_audio_tail=(qp_audio_tail+1)&511u;return sample;
}
#endif
