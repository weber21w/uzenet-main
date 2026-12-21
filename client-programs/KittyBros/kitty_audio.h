/* Original cat PCM, using the stock inline mixer's fifth channel. */
#ifndef KITTY_AUDIO_H
#define KITTY_AUDIO_H
#include "data/cat_pcm.inc"
#ifdef __AVR__
#include <util/atomic.h>
#endif
static uint8_t catAudioFrames,catAudioPriority;

static void catAudioInit(void) {
    catAudioFrames=catAudioPriority=0;
#ifdef __AVR__
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        mixer.channels.type.pcm.volume=0;
        mixer.channels.type.pcm.step=0;
        mixer.channels.type.pcm.positionFrac=0;
        mixer.channels.type.pcm.position=(const char *)cat_meow+sizeof(cat_meow)-1;
        mixer.pcmLoopEnd=(const char *)cat_meow+sizeof(cat_meow);
        mixer.pcmLoopLength=1;
    }
#endif
}
static void catAudioTick(void) {
    if(catAudioFrames && !--catAudioFrames) {
        catAudioPriority=0;
#ifdef __AVR__
        mixer.channels.type.pcm.volume=0;
#endif
    }
}
static void catAudioPlay(uint8_t event) {
    const int8_t *sample;
    uint16_t size;
    uint8_t frames,priority;
    if(event==FX_HURT) { sample=cat_yowl; size=sizeof(cat_yowl); frames=27; priority=3; }
    else if(event==FX_CLEAR) { sample=cat_meow; size=sizeof(cat_meow); frames=22; priority=2; }
    else if(event==FX_COIN) { sample=cat_chirp; size=sizeof(cat_chirp); frames=10; priority=1; }
    else return;
    if(catAudioFrames && priority<catAudioPriority) return;
    catAudioFrames=frames; catAudioPriority=priority;
#ifdef __AVR__
    /* The ISR advances before reading. Begin at a silent byte, then keep
     * reading the final zero after the one-shot has finished. Metadata writes
     * must be atomic because the mixer runs in the scanline interrupt. */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        mixer.channels.type.pcm.volume=0;
        mixer.channels.type.pcm.step=130; /* 8000 / ~15734 Hz, unsigned 8:8 */
        mixer.channels.type.pcm.positionFrac=0;
        mixer.channels.type.pcm.position=(const char *)sample;
        mixer.pcmLoopEnd=(const char *)sample+size;
        mixer.pcmLoopLength=1;
        mixer.channels.type.pcm.volume=200;
    }
#else
    (void)sample; (void)size;
#endif
}
#endif
