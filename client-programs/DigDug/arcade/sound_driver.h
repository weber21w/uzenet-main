#pragma once
#include <stdint.h>
#ifdef DD_SOUND_COMPACT
#define ARCADE_SOUND_RAM_BYTES 155
#else
#define ARCADE_SOUND_RAM_BYTES 188
#endif
extern uint8_t arcade_sound_ram[ARCADE_SOUND_RAM_BYTES];
#ifdef DD_SOUND_HOST
uint8_t ArcadeSoundHostRead(uint16_t address);
void ArcadeSoundHostWrite(uint16_t address,uint8_t value);
#endif
/* Port integration metadata; the native sequencer reads only mode bit 1.
 * Preserve the previous logical tick's Game Over busy observation in bit 7. */
#define ARCADE_SOUND_GAMEOVER_PENDING 128u
extern uint8_t arcade_sound_game_flags,arcade_sound_player_flags,arcade_sound_mode,arcade_sound_dips;
void ArcadeSoundInit(void);
void ArcadeSoundTick(void);
void ArcadeSoundRequest(uint8_t id);
void ArcadeSoundClearRequests(void);
uint8_t ArcadeSoundPending(uint8_t id);
void ArcadeSoundApply(void);
