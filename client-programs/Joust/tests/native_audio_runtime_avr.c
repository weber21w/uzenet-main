/* Compare foreground descriptors with retained C, without an audio ISR. */
#include <stdint.h>
#include <string.h>
#include "joust_audio.h"
#include "joust7800_ram.h"
#include "joust_asm_offsets.h"
#define JOUST_AUDIO_TABLE __attribute__((used,externally_visible))
#include "joust_audio_pack.h"
#include "joust_synth_pack.h"
u8 ram[JOUST7800_RAM_SIZE];
volatile JoustAudioVoice joust_audio_voices[2];
volatile uint8_t joust_audio_enabled;
uint8_t joust_audio_pending[2];
volatile uint8_t audio_result,audio_error,audio_marker;
volatile uint32_t audio_case;
static uint8_t initial[18],expected[18];
extern void AudioReference_Service(void),AudioReference_Play(uint8_t,uint8_t),AudioReference_Stop(uint8_t),AudioReference_EndSkid(uint8_t);
u16 JoustRam_Translate(u16 a){
 if(a>=SFXChannel0Index && a<=SFXChannel0Index+1)return JO_SFXChannel0Index+a-SFXChannel0Index;
 if(a>=SFXPitchCursorBase && a<=SFXPitchCursorBase+1)return JO_SFXPitchCursorBase+a-SFXPitchCursorBase;
 audio_error=9;return 0;
}
static void snapshot(uint8_t *p){memcpy(p,(const void *)joust_audio_voices,16);memcpy(p+16,joust_audio_pending,2);}
static void restore(const uint8_t *p){memcpy((void *)joust_audio_voices,p,16);memcpy(joust_audio_pending,p+16,2);}
static uint8_t matches(void){uint8_t actual[18],zero;__asm__ volatile("mov %0,r1":"=r"(zero));snapshot(actual);return !zero && !memcmp(actual,expected,18);}
static void seed(uint16_t v){for(uint8_t n=0;n<18;n++)initial[n]=(uint8_t)(v+(v>>8)*19+n*37);restore(initial);}
int main(void){
#if AUDIO_SERVICE_TEST
 for(audio_case=0;audio_case<196864UL;audio_case++){
  uint16_t v=audio_case;seed(v);
  ram[JO_SFXChannel0Index]=v;ram[JO_SFXChannel0Index+1]=(v>>8)^0xb7;
  ram[JO_SFXPitchCursorBase]=v>>8;ram[JO_SFXPitchCursorBase+1]=v^0x4d;
  if(audio_case<131072UL){
   joust_audio_enabled=2;
   if(audio_case<65536UL){joust_audio_voices[0].left[0]=v&127;joust_audio_voices[0].left[1]=(v&128)?0:v>>8;}
   else{joust_audio_voices[0].left[0]=255;joust_audio_voices[1].left[0]=255;}
  }else if(audio_case<196608UL){
   joust_audio_enabled=1;joust_audio_pending[0]=v;joust_audio_pending[1]=v>>8;
   joust_audio_voices[0].mode=(v&1)?0:(v>>1)&7;joust_audio_voices[1].mode=(v&2)?0:(v>>3)&7;
  }else joust_audio_enabled=v%3==0?0:v%3==1?3:255;
  snapshot(initial);
  audio_marker=1;JoustAudio_Service();audio_marker=2;
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){audio_error=1;goto fail;}
  snapshot(expected);restore(initial);
  audio_marker=3;AudioReference_Service();audio_marker=4;
  if(!matches()){audio_error=2;goto fail;}
 }
#else
 for(audio_case=0;audio_case<327680UL;audio_case++){
  uint16_t v=audio_case;uint8_t channel=v>>8,sound=v;
  seed(v);joust_audio_enabled=(audio_case>>16)==4?255:audio_case>>16;
  snapshot(initial);JoustAudio_Play(channel,sound);snapshot(expected);restore(initial);AudioReference_Play(channel,sound);
  if(!matches()){audio_error=3;goto fail;}
  if(sound==0){
   restore(initial);JoustAudio_Stop(channel);snapshot(expected);restore(initial);AudioReference_Stop(channel);
   if(!matches()){audio_error=4;goto fail;}
   restore(initial);JoustAudio_EndSkid(channel);snapshot(expected);restore(initial);AudioReference_EndSkid(channel);
   if(!matches()){audio_error=5;goto fail;}
  }
 }
#endif
 audio_result=0xa5;for(;;){}
fail:audio_result=0x5a;for(;;){}
}
