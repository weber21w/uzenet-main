/* Portable C reference for the three-lane scanline DSP. Caller supplies the
 * decoder's established lookup tables. Ring publication is a separate step.
 * This advances one sample in every invocation, including the VSYNC calls. */
#include <stdint.h>

uint8_t primal_audio_reference_step(uint8_t state[3],uint8_t accumulator[3],
    uint8_t packed[3],const uint8_t volume[3],const uint8_t music_delta[256],
    const uint8_t music_next[256],const uint8_t aux_delta[360],const uint8_t aux_next[360])
{
    int mixed=128;
    for(unsigned lane=0;lane<3;lane++){
        unsigned index=lane?(unsigned)state[lane]*2+(packed[lane]&3):(unsigned)state[0]+(packed[0]&15);
        accumulator[lane]=(uint8_t)(accumulator[lane]+(lane?aux_delta[index]:music_delta[index]));
        state[lane]=lane?aux_next[index]:music_next[index];
        packed[lane]>>=lane?2:4;
        mixed+=(int)((unsigned)accumulator[lane]*volume[lane]>>8)-(int)(volume[lane]>>1);
    }
    return mixed<0?0:mixed>255?255:(uint8_t)mixed;
}
