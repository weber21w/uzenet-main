#include "joust7800_flash.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust_audio.h"

#include <stdio.h>

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
/* Native input is latched before the first Frame; use spare palette bytes. */
extern InputState joust_native_input;
#define g_input joust_native_input
#else
static InputState g_input = {0xFFu,0x80u,0x80u,0xFFu};
#endif
static bool g_hsc_present;
static u8 g_last_hsc_status = 0x80u;

const u8 SFXSampleDurationLUT[SFX_COUNT] JOUST_FLASH __attribute__((used,externally_visible)) = {
	0x02u,0x01u,0x02u,0x01u,0x01u,0x01u,0x01u,0x04u,
	0x02u,0x04u,0x07u,0x02u,0x04u,0x02u,0x0Eu,0x01u,
	0x02u,0x01u,0x01u
};

static const u8 SFXInterruptGroups[SFX_COUNT] JOUST_FLASH = {
	0x00u,0x09u,0x05u,0x09u,0x02u,0x04u,0x02u,0x08u,
	0x04u,0x05u,0x05u,0x00u,0x03u,0x04u,0x06u,0x03u,
	0x07u,0x00u,0x02u
};

/* Number of AUDF steps before the original $FF end marker.  The portable
 * stub does not emit real 7800 audio yet, but keeping these lifetimes makes
 * channel availability and interruption timing match the source much more
 * closely than the previous single-last-SFX latch.
 */
const u8 SFXStepCountLUT[SFX_COUNT] JOUST_FLASH __attribute__((used,externally_visible)) = {
	0x1Au,0x18u,0x07u,0x54u,0x05u,0x10u,0x01u,0x15u,
	0x11u,0x08u,0x18u,0x0Bu,0x10u,0x04u,0x0Au,0x20u,
	0x0Au,0x1Au,0x0Au
};

static const u8 SFXFirstFreqLUT[SFX_COUNT] JOUST_FLASH = {
	0x0Bu,0x0Cu,0x18u,0x0Du,0x0Fu,0x0Fu,0x04u,0x0Fu,
	0x08u,0x1Fu,0x1Fu,0x0Du,0x1Fu,0x03u,0x04u,0x14u,
	0x0Fu,0x0Fu,0x18u
};

bool Platform_SfxIndexIsValid(u8 sfx_index)
{
	return sfx_index < SFX_COUNT;
}

u8 Platform_ClampSfxIndex(u8 sfx_index)
{
	sfx_index &= 0x7Fu;
	if(!Platform_SfxIndexIsValid(sfx_index)){
		sfx_index = 0u;
	}
	return sfx_index;
}

u8 Platform_EncodeNewSfxChannelIndex(u8 sfx_index)
{
	return (u8)(sfx_index | 0x80u);
}

u8 Platform_DecodeSfxChannelIndex(u8 channel_index)
{
	return (u8)(channel_index & 0x7Fu);
}

bool Platform_SfxChannelIndexIsAvailable(u8 channel_index)
{
	return channel_index == SFX_ChannelAvailable;
}

bool Platform_SfxChannelIndexIsNew(u8 channel_index)
{
	return !Platform_SfxChannelIndexIsAvailable(channel_index) && ((channel_index & 0x80u) != 0u);
}

bool Platform_SfxSchedulingAllowed(u8 game_active_flag, u8 demo_mode)
{
	return game_active_flag == 0u && demo_mode == 0u;
}

u8 Platform_SelectSfxChannelForSchedule(u8 sfx_index, u8 channel0_index, u8 channel1_index)
{
	u8 group;

	if(!Platform_SfxIndexIsValid(sfx_index)){
		return SFX_ChannelAvailable;
	}
	if(Platform_SfxChannelIndexIsAvailable(channel1_index)){
		return 1u;
	}
	if(Platform_SfxChannelIndexIsAvailable(channel0_index)){
		return 0u;
	}

	group = JOUST_READ_BYTE(SFXInterruptGroups, sfx_index);
	if(group >= JOUST_READ_BYTE(SFXInterruptGroups, Platform_ClampSfxIndex(channel1_index))){
		return 1u;
	}
	if(group < JOUST_READ_BYTE(SFXInterruptGroups, Platform_ClampSfxIndex(channel0_index))){
		return SFX_ChannelAvailable;
	}
	return 0u;
}

bool Platform_SfxServiceAllowed(u8 demo_mode)
{
	return demo_mode == 0u;
}

u8 Platform_GetSfxInitialCursor(void)
{
	return 0xFFu;
}

u8 Platform_StepSfxVoiceTimer(u8 timer)
{
	return (u8)(timer - 1u);
}

bool Platform_SfxVoiceTimerExpired(u8 timer)
{
	return timer == 0u;
}

u8 Platform_GetNextSfxCursor(u8 cursor)
{
	return (u8)(cursor + 1u);
}

bool Platform_SfxCursorReachedEnd(u8 sfx_index, u8 cursor)
{
	return cursor >= Platform_GetSfxStepCount(sfx_index);
}

u8 Platform_GetSfxFrequencyForCursor(u8 sfx_index, u8 cursor)
{
	return (u8)((Platform_GetSfxFirstFrequency(sfx_index) + cursor) & 0x1Fu);
}

u8 Platform_GetSfxControlForIndex(u8 sfx_index)
{
	return (u8)(0x04u | (Platform_GetSfxInterruptGroup(sfx_index) & 0x0Fu));
}

u8 Platform_GetSfxVolumeForCursor(u8 sfx_index, u8 cursor)
{
	return (u8)((Platform_GetSfxStepCount(sfx_index) - cursor) & 0x0Fu);
}

u8 Platform_GetFireSample(u8 raw_fire)
{
	return (u8)(raw_fire & 0x80u);
}

bool Platform_FireSampleChanged(u8 sample, u8 last_fire)
{
	return sample != last_fire;
}

bool Platform_FireReleaseTransitionDelaysCurrent(u8 sample)
{
	return sample != 0u;
}

u8 Platform_GetFireLastAfterSample(u8 raw_fire, u8 last_fire)
{
	u8 sample = Platform_GetFireSample(raw_fire);
	if(Platform_FireSampleChanged(sample, last_fire)){
		return sample;
	}
	return last_fire;
}

u8 Platform_GetFireCurrentAfterSample(u8 raw_fire, u8 last_fire, u8 current_fire)
{
	u8 sample = Platform_GetFireSample(raw_fire);
	if(Platform_FireSampleChanged(sample, last_fire) && Platform_FireReleaseTransitionDelaysCurrent(sample)){
		return current_fire;
	}
	return sample;
}

u8 Platform_StepFrameTimerLo(u8 timer_lo)
{
	return (u8)(timer_lo + 1u);
}

u8 Platform_StepFrameTimerHi(u8 timer_lo_before_step, u8 timer_hi)
{
	return (Platform_StepFrameTimerLo(timer_lo_before_step) == 0u) ? (u8)(timer_hi + 1u) : timer_hi;
}

void Platform_SetInput(const InputState *input)
{
	if(input != NULL){
		g_input = *input;
	}
}

InputState Platform_GetInput(void)
{
	return g_input;
}

static u8 sfx_value_or_zero(const u8 *table, u8 sfx_index)
{
	if(sfx_index >= SFX_COUNT){
		return 0u;
	}
	return JOUST_READ_BYTE(table, sfx_index);
}

u8 Platform_GetSfxCount(void)
{
	return SFX_COUNT;
}

u8 Platform_GetSfxSampleDuration(u8 sfx_index)
{
	return sfx_value_or_zero(SFXSampleDurationLUT, sfx_index);
}

u8 Platform_GetSfxInterruptGroup(u8 sfx_index)
{
	return sfx_value_or_zero(SFXInterruptGroups, sfx_index);
}

u8 Platform_GetSfxStepCount(u8 sfx_index)
{
	return sfx_value_or_zero(SFXStepCountLUT, sfx_index);
}

u8 Platform_GetSfxFirstFrequency(u8 sfx_index)
{
	return sfx_value_or_zero(SFXFirstFreqLUT, sfx_index);
}

u8 Platform_GetSfxChannelIndex(u8 channel)
{
	if(channel >= 2u){
		return SFX_ChannelAvailable;
	}
	return R8(SFXChannel0Index + channel);
}

u8 Platform_GetSfxVoiceTimer(u8 channel)
{
	if(channel >= 2u){
		return 0u;
	}
	return R8(SFXVoiceTimerBase + channel);
}

void ScheduleSFX(u8 sfx_index)
{
	u8 y;
	u8 arrival = sfx_index == SFX_PterryArrival;
	if(arrival){ sfx_index = SFX_PterryCharging; }

	W8(Temp6ASFXIndex, sfx_index);
	if(!Platform_SfxSchedulingAllowed(R8(GameActiveFlag), R8(DemoMode))){
		return;
	}
	y = Platform_SelectSfxChannelForSchedule(sfx_index, R8(SFXChannel0Index), R8(SFXChannel1Index));
	if(y == SFX_ChannelAvailable){
		return;
	}
	W8(SFXChannel0Index + y, Platform_EncodeNewSfxChannelIndex(sfx_index));
	JoustAudio_Play(y,arrival ? 19u : sfx_index);
}

void SilenceSFXIfPlaying(u8 sfx_index)
{
	if(Platform_DecodeSfxChannelIndex(R8(SFXChannel0Index)) == sfx_index && !Platform_SfxChannelIndexIsAvailable(R8(SFXChannel0Index))){
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS
		W8(AUDV0, 0u);
#endif
		if(sfx_index == SFX_Skid){ JoustAudio_EndSkid(0); }else{ JoustAudio_Stop(0); }
		W8(SFXChannel0Index, SFX_ChannelAvailable);
	}
	if(Platform_DecodeSfxChannelIndex(R8(SFXChannel1Index)) == sfx_index && !Platform_SfxChannelIndexIsAvailable(R8(SFXChannel1Index))){
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS
		W8(AUDV1, 0u);
#endif
		if(sfx_index == SFX_Skid){ JoustAudio_EndSkid(1); }else{ JoustAudio_Stop(1); }
		W8(SFXChannel1Index, SFX_ChannelAvailable);
	}
}

void MuteAudio(void)
{
	JoustAudio_Stop(0);JoustAudio_Stop(1);
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS
	W8(AUDV0, 0u);
#endif
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS
	W8(AUDV1, 0u);
#endif
	W8(SFXChannel0Index, SFX_ChannelAvailable);
	W8(SFXChannel1Index, SFX_ChannelAvailable);
	for(u8 x = 0u; x < (JOUST_TRIM_TITLE_RAM ? 4u : 8u); x++){
		W8(SFXVoiceTimerBase + x, 0u);
	}
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && JOUST_SAMPLE_AUDIO && !defined(JOUST_C_SFX_VOICE_REFERENCE)
typedef char NativeSFXVoiceABI[(SFX_COUNT==19 && SFX_ChannelAvailable==255)?1:-1];
extern void JoustServiceSFXVoice(u8 channel);
#define ServiceSFXVoice JoustServiceSFXVoice
#else
static __attribute__((noinline,noclone)) void ServiceSFXVoice(u8 channel)
{
	u8 *state=RP(SFXChannel0Index)+channel;
	u8 *voice_timer=RP(SFXVoiceTimerBase)+channel;
	u8 *pitch=RP(SFXPitchCursorBase)+channel;
#if !JOUST_SAMPLE_AUDIO
	u8 *distortion=RP(SFXDistortionCursorBase)+channel;
	u8 *volume=RP(SFXVolumeCursorBase)+channel;
#endif
	u8 index = *state;
	u8 timer;
	u8 cursor;

	if(Platform_SfxChannelIndexIsAvailable(index)){
		return;
	}

	if(Platform_SfxChannelIndexIsNew(index)){
		index = Platform_DecodeSfxChannelIndex(index);
		if(!Platform_SfxIndexIsValid(index)){
			*state = SFX_ChannelAvailable;
			return;
		}
		*state = index;
		*voice_timer = 1u;
		*pitch = Platform_GetSfxInitialCursor();
#if !JOUST_SAMPLE_AUDIO
		*distortion = Platform_GetSfxInitialCursor();
		*volume = Platform_GetSfxInitialCursor();
#endif
	}else{
		index = Platform_ClampSfxIndex(index);
	}

	timer = Platform_StepSfxVoiceTimer(*voice_timer);
	*voice_timer = timer;
	if(!Platform_SfxVoiceTimerExpired(timer)){
		return;
	}

	*voice_timer = Platform_GetSfxSampleDuration(index);
	cursor = Platform_GetNextSfxCursor(*pitch);
	if(Platform_SfxCursorReachedEnd(index, cursor)){
		*state = SFX_ChannelAvailable;
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS
		RP(AUDV0)[channel] = 0u;
#endif
		return;
	}

	*pitch = cursor;
#if !JOUST_SAMPLE_AUDIO
	*distortion = cursor;
	*volume = cursor;
	RP(AUDF0)[channel] = Platform_GetSfxFrequencyForCursor(index, cursor);
	RP(AUDC0)[channel] = Platform_GetSfxControlForIndex(index);
	RP(AUDV0)[channel] = Platform_GetSfxVolumeForCursor(index, cursor);
#endif
}
#endif

static void ServiceSFX(void)
{
	if(!Platform_SfxServiceAllowed(R8(DemoMode))){
		return;
	}
	ServiceSFXVoice(1u);
	ServiceSFXVoice(0u);
}

static void SampleFireInput(u8 raw_fire, u8 *last, u8 *current)
{
	u8 last_fire = *last;
	u8 current_fire = *current;
	*last = Platform_GetFireLastAfterSample(raw_fire, last_fire);
	*current = Platform_GetFireCurrentAfterSample(raw_fire, last_fire, current_fire);
}

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_SAMPLE_AUDIO || defined(JOUST_C_NMI_REFERENCE)
void NmiProcessNormalGame(void)
{
	InputState input = Platform_GetInput();
	u8 lo;

	W8(SWCHA, input.swcha);
	W8(SWCHB, input.console_switches);
	W8(INPT4, (u8)(input.p0_fire & 0x80u));
	W8(INPT5, (u8)(input.p1_fire & 0x80u));

	ServiceSFX();
	SampleFireInput(R8(INPT4), RP(P0LastFire), RP(P0CurrentFire));
	SampleFireInput(R8(INPT5), RP(P1LastFire), RP(P1CurrentFire));

	lo = R8(TimerLo);
	W8(TimerHi, Platform_StepFrameTimerHi(lo, R8(TimerHi)));
	W8(TimerLo, Platform_StepFrameTimerLo(lo));
}
#endif

#ifndef JOUST_ASM_CORE_GLUE
void Video_AddSpriteStub(u8 object_index)
{
	(void)object_index;
}
#endif

bool Platform_HscPresent(void)
{
	return g_hsc_present;
}

void Platform_SetHscPresent(bool present)
{
	g_hsc_present = present;
}

u8 Platform_HscStatusCheck(const u8 *argument_block)
{
	(void)argument_block;
	g_last_hsc_status = g_hsc_present ? 0x00u : 0x80u;
	return g_last_hsc_status;
}

void Platform_HscAttractMode(const u8 *argument_block)
{
	(void)argument_block;
	g_last_hsc_status = g_hsc_present ? 0x00u : 0x80u;
}

void Platform_HscScoreEntry(u8 current_player, u8 difficulty, const u8 *score_bcd, u8 *argument_block)
{
	(void)current_player;
	(void)difficulty;
	(void)score_bcd;
	(void)argument_block;
	g_last_hsc_status = g_hsc_present ? 0x00u : 0x80u;
}

u8 Platform_GetLastHscStatus(void)
{
	return g_last_hsc_status;
}
