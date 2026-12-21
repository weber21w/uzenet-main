#ifndef JOUST7800_PLATFORM_H
#define JOUST7800_PLATFORM_H

#include "joust7800_types.h"

typedef struct InputState {
	u8 swcha;
	u8 p0_fire;
	u8 p1_fire;
	u8 console_switches;
} InputState;

void Platform_SetInput(const InputState *input);
InputState Platform_GetInput(void);
void ScheduleSFX(u8 sfx_index);
void SilenceSFXIfPlaying(u8 sfx_index);
void MuteAudio(void);
u8 Platform_GetSfxCount(void);
u8 Platform_GetSfxSampleDuration(u8 sfx_index);
u8 Platform_GetSfxInterruptGroup(u8 sfx_index);
u8 Platform_GetSfxStepCount(u8 sfx_index);
u8 Platform_GetSfxFirstFrequency(u8 sfx_index);
bool Platform_SfxIndexIsValid(u8 sfx_index);
u8 Platform_ClampSfxIndex(u8 sfx_index);
u8 Platform_EncodeNewSfxChannelIndex(u8 sfx_index);
u8 Platform_DecodeSfxChannelIndex(u8 channel_index);
bool Platform_SfxChannelIndexIsAvailable(u8 channel_index);
bool Platform_SfxChannelIndexIsNew(u8 channel_index);
bool Platform_SfxSchedulingAllowed(u8 game_active_flag, u8 demo_mode);
u8 Platform_SelectSfxChannelForSchedule(u8 sfx_index, u8 channel0_index, u8 channel1_index);
bool Platform_SfxServiceAllowed(u8 demo_mode);
u8 Platform_GetSfxInitialCursor(void);
u8 Platform_StepSfxVoiceTimer(u8 timer);
bool Platform_SfxVoiceTimerExpired(u8 timer);
u8 Platform_GetNextSfxCursor(u8 cursor);
bool Platform_SfxCursorReachedEnd(u8 sfx_index, u8 cursor);
u8 Platform_GetSfxFrequencyForCursor(u8 sfx_index, u8 cursor);
u8 Platform_GetSfxControlForIndex(u8 sfx_index);
u8 Platform_GetSfxVolumeForCursor(u8 sfx_index, u8 cursor);
u8 Platform_GetFireSample(u8 raw_fire);
bool Platform_FireSampleChanged(u8 sample, u8 last_fire);
bool Platform_FireReleaseTransitionDelaysCurrent(u8 sample);
u8 Platform_GetFireLastAfterSample(u8 raw_fire, u8 last_fire);
u8 Platform_GetFireCurrentAfterSample(u8 raw_fire, u8 last_fire, u8 current_fire);
u8 Platform_StepFrameTimerLo(u8 timer_lo);
u8 Platform_StepFrameTimerHi(u8 timer_lo_before_step, u8 timer_hi);
u8 Platform_GetSfxChannelIndex(u8 channel);
u8 Platform_GetSfxVoiceTimer(u8 channel);
void Video_AddSpriteStub(u8 object_index);

bool Platform_HscPresent(void);
u8 Platform_HscStatusCheck(const u8 *argument_block);
void Platform_HscAttractMode(const u8 *argument_block);
void Platform_HscScoreEntry(u8 current_player, u8 difficulty, const u8 *score_bcd, u8 *argument_block);
void Platform_SetHscPresent(bool present);
u8 Platform_GetLastHscStatus(void);

#endif
