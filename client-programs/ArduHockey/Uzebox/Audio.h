#ifndef SOCCER_AUDIO_H
#define SOCCER_AUDIO_H
#include <stdint.h>
enum SoccerSound { AudioKick, AudioLargeKick, AudioBounce, AudioSlide,
    AudioWhistle, AudioGoal, AudioWin, AudioLose, AudioCrowd, AudioSoundCount };
#ifdef __cplusplus
extern "C" {
#endif
/* Packed layout shared with the bounded scanline decoder. Accumulator is signed. */
typedef struct __attribute__((packed)) {
    uint16_t next, end;
    uint8_t packed, left;
    int8_t sample;
    uint8_t state, priority;
} SoccerAudioVoice;
extern volatile SoccerAudioVoice soccerAudioVoices[2];
extern volatile uint8_t soccerAudioPending;
extern volatile uint8_t soccerCrowdGain;
extern uint8_t soccerCrowdFields;
void SoccerAudioPlay(uint8_t sound);
void SoccerAudioStop(void);
/* Sole channel-state writer; called after controller capture inside VSYNC. */
void SoccerAudioService(uint8_t muted);
#ifdef __cplusplus
}
#endif
#endif
