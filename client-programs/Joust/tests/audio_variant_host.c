/* Use the real foreground playback and platform sound scheduler bodies. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "joust_audio.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust_audio_pack.h"
volatile JoustAudioVoice joust_audio_voices[2];
volatile uint8_t joust_audio_enabled;
uint8_t joust_audio_pending[2];
#define pending joust_audio_pending
#include "audio_variant_functions.h"
static void reset(void){
 memset(ram,0,JOUST7800_RAM_SIZE);memset((void*)joust_audio_voices,0,sizeof joust_audio_voices);
 pending[0]=pending[1]=255;joust_audio_enabled=1;
 W8(SFXChannel0Index,255);W8(SFXChannel1Index,255);
}
static void arm(unsigned channel,unsigned clip){
 assert(joust_audio_voices[channel].mode==4);JoustAudio_Service();
 assert(joust_audio_voices[channel].mode==4); /* ISR still owns live cursor. */
 joust_audio_voices[channel].mode=0;JoustAudio_Service();
 assert(joust_audio_voices[channel].mode==2);
 assert(!memcmp((const void*)joust_audio_voices[channel].position,JoustAudioClips[clip],3));
 assert(!memcmp((const void*)joust_audio_voices[channel].left,JoustAudioClips[clip]+3,2));
 assert(pending[channel]==255);
}
int main(void){
 reset();ScheduleSFX(SFX_PterryArrival);
 assert(R8(Temp6ASFXIndex)==SFX_PterryCharging);
 assert(R8(SFXChannel1Index)==(128|SFX_PterryCharging));assert(pending[1]==0);arm(1,0);
 reset();ScheduleSFX(SFX_PterryCharging);assert(pending[1]==7);arm(1,7);
 reset();ScheduleSFX(SFX_Skid);assert(pending[1]==10);arm(1,10);
 SilenceSFXIfPlaying(SFX_Skid);assert(R8(SFXChannel1Index)==255 && pending[1]==6);arm(1,6);
 MuteAudio();assert(pending[0]==255 && pending[1]==255);
 assert(joust_audio_voices[0].mode==4 && joust_audio_voices[1].mode==4);
 for(unsigned n=0;n<3;n++){
  const unsigned sound[]={SFX_Invulnerable,SFX_PlatformDissolve,SFX_CheepCheep};
  const unsigned clip[]={3,8,13};
  reset();ScheduleSFX(sound[n]);assert(pending[1]==clip[n]);arm(1,clip[n]);
 }
 reset();ScheduleSFX(SFX_PlayerFootstep);assert(pending[1]==12);arm(1,12);
 SilenceSFXIfPlaying(SFX_PlayerFootstep);assert(pending[1]==255 && joust_audio_voices[1].mode==4);
 reset();W8(GameActiveFlag,1);ScheduleSFX(SFX_PterryArrival);
 assert(R8(Temp6ASFXIndex)==8 && R8(SFXChannel1Index)==255 && pending[0]==255);
 for(unsigned ch=0;ch<2;ch++){
  reset();JoustAudio_EndSkid(ch);assert(pending[ch]==6);arm(ch,6);
  JoustAudio_Stop(ch);assert(pending[ch]==255);
  JoustAudio_Play(ch,19);arm(ch,0);JoustAudio_Play(ch,8);arm(ch,7);
  unsigned old=pending[ch];JoustAudio_Play(ch,21);JoustAudio_Play(ch,255);assert(pending[ch]==old);
  joust_audio_enabled=0;JoustAudio_Play(ch,19);assert(pending[ch]==old);
 }
 puts("Audio variants: arrival/attack, skid release, hard mute, gating, both voices and ownership pass");
}
