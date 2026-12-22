/* Real foreground API, including immediate replay of the one-note footstep. */
#include <string.h>
#include <avr/pgmspace.h>
#include "joust_audio.h"
#include "joust7800_ram.h"
#include "joust_synth_pack.h"
u8 ram[JOUST7800_RAM_SIZE],joust_audio_pending[2];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 fallback_result;
volatile uint16_t fallback_case;
int main(void){
 joust_audio_enabled=2;
 for(uint16_t n=0;n<sizeof ram;n++)ram[n]=(u8)(n*37+11);
 for(u8 channel=0;channel<2;channel++){
  W8(SFXChannel0Index+(channel^1),255);
  for(u8 sound=0;sound<19;sound++){
   u8 length=pgm_read_byte(JoustSynthLengths+sound);
   for(u8 cursor=0;cursor<length;cursor++){
    fallback_case++;
    W8(SFXChannel0Index+channel,sound);W8(SFXPitchCursorBase+channel,cursor);
    memcpy(expected,ram,sizeof ram);
    volatile JoustAudioVoice *v=&joust_audio_voices[channel];
    v->position[0]=37;v->position[2]=109;
    for(u8 repeat=0;repeat<2;repeat++){
     JoustAudio_Play(channel,sound);JoustAudio_Service();
     const u8 *p=JoustSynthRecipes+pgm_read_word(JoustSynthOffsets+sound)+2u*cursor;
     u8 shape=pgm_read_byte(p+1);
     if(v->position[1]!=pgm_read_byte(p)||v->predictor!=(shape&63)||v->accumulator!=(shape>>7))goto fail;
     if(v->position[0]!=37||v->position[2]!=109||memcmp(expected,ram,sizeof ram))goto fail;
     JoustAudio_Stop(channel);if(v->predictor)goto fail;
    }
   }
  }
  W8(SFXChannel0Index+channel,255);JoustAudio_Service();
  if(joust_audio_voices[channel].predictor)goto fail;
 }
 fallback_result=0xa5;for(;;){}
fail:fallback_result=0x5a;for(;;){}
}
