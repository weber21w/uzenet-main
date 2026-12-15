#ifndef QUADRA_SOUND_H
#define QUADRA_SOUND_H
#include <stdint.h>
enum {SFX_PADDLE,SFX_WALL,SFX_SERVE,SFX_GOAL,SFX_ELIMINATION,SFX_WINNER,SFX_COUNT};
extern uint8_t sound_event_serial,sound_event_id;
extern volatile uint8_t qp_audio_underruns;
void Sound_Reset(void);
void Sound_Emit(uint8_t id);
void Sound_Remote(uint8_t id);
void Sound_Service(void);
void Sound_Field(void);
#ifdef QP_HOST_TEST
uint8_t Sound_TestSample(void);
#endif
#endif
