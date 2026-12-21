/* Diagnostic linking the complete backend and raw room reader. No game data
 * in flash. Audible test tones are synthetic, not the game's music. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "../audio.h"
#include "../world.h"
volatile uint8_t foundation_ready,foundation_sample,foundation_world_check;
static const uint8_t wave[16] PROGMEM={0x01,0x23,0x45,0x67,0x89,0xAB,0xCD,0xEF,
    0xFE,0xDC,0xBA,0x98,0x76,0x54,0x32,0x10};
static uint8_t absent(uint32_t offset,void *dst,uint16_t count) {
    (void)offset;
    uint8_t *p=dst;
    while(count--) *p++=255;
    return 1;
}
int main(void) {
    ClearVram();
#ifndef FOUNDATION_NO_AUDIO
    uint8_t samples[16];
    memcpy_P(samples,wave,16);
    GbAudioReset();
    GbPulse(0,1750,2,10);
    GbPulse(1,1810,1,8);
    GbWave(1800,2,samples);
    GbNoise(0x43,4);
#endif
    foundation_world_check=!WorldRoom(absent,0,0,0,0,0);
    foundation_ready=1;
    for(;;) {
        WaitVsync(1);
#ifndef FOUNDATION_NO_AUDIO
        foundation_sample=GbLastSample;
#endif
    }
}
