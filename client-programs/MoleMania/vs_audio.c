/* Present committed simulation events through the native Uzebox sound engine.
 * No audio state participates in gameplay or network pacing. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "vs_audio.h"
#include "data/mole_audio_patches.inc"
#include "data/vs_audio.inc"
void MoleVsAudioInit(void){InitMusicPlayer(mole_vs_audio_patches);}
const char *MoleVsAudioSong(void){return mm_song_vs;}
static void play_effect(MoleAudioPatch patch){TriggerFx((uint8_t)patch,255,true);}
void MoleVsAudioStep(const MoleVs *v){
 uint16_t events=v->events;
 if(events&(VS_EV_HURT|VS_EV_STUN))play_effect(MM_PATCH_ENEMY_HIT);
 else if(events&VS_EV_SCORE)play_effect(MM_PATCH_BALL_SINK);
 else if(events&VS_EV_HOE_LAND)TriggerFx(VS_PATCH_HOE_LAND,255,true);
 else if(events&VS_EV_HOE_THROW)TriggerFx(VS_PATCH_HOE_THROW,255,true);
 else if(events&VS_EV_HOE_SWING)TriggerFx(VS_PATCH_HOE_SWING,255,true);
 else if(events&VS_EV_CABBAGE_HIT)play_effect(MM_PATCH_BALL_PUSH);
 else if(events&VS_EV_THROW)play_effect(MM_PATCH_BALL_THROW);
 else if(events&(VS_EV_DIG|VS_EV_MAGGIE))play_effect(MM_PATCH_DIG);
 else if(events&VS_EV_EMERGE)play_effect(MM_PATCH_RESURFACE);
 else if(events&(VS_EV_GRAB|VS_EV_CHARGE))play_effect(MM_PATCH_BALL_GRAB_CHARGE);
 else if(events&VS_EV_PUSH)play_effect(MM_PATCH_BALL_PUSH);
 else if(events&(VS_EV_BOOT|VS_EV_MENU))play_effect(MM_PATCH_PEEK);
}
