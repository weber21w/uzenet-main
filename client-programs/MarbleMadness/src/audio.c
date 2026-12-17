/* Original sequencer and frame-side APU state stay resident in SRAM.
 * Only immutable music data uses foreground SPI reads; the ISR never uses SPI. */
#include "audio.h"
#include "sim.h"
#include "audio_driver.h"
#include <2a03.h>
#include <avr/interrupt.h>
static uint8_t active,pending[4],result_song,ending;
uint16_t mm_audio_cache_tag __attribute__((used,externally_visible))=65535;
uint8_t mm_audio_cache[4] __attribute__((used,externally_visible));
void MmAudioEffect(uint8_t channel,uint8_t effect){if(channel<4 && effect && effect<=10)pending[channel]=effect;}
void MmAudioStop(void){
 uint8_t status=SREG;cli();
 ApuPulse1Amp=ApuPulse2Amp=ApuTriAmp=ApuNoiseAmp=0;ApuLastSample=128;
 SREG=status;active=0;result_song=ending=0;for(uint8_t i=0;i<4;++i)pending[i]=0;
}
void MmAudioStart(uint8_t song){
 MmAudioStop();mm_audio_cache_tag=65535;ApuReset();ApuWrite(0x4015,15);AudioDriverStart(song);
 active=1;
}
void MmAudioFrame(void){
 if(!active)return;
 if(game.paused){ApuPulse1Amp=ApuPulse2Amp=ApuTriAmp=ApuNoiseAmp=0;return;}
 extern uint8_t AudioDriverEffectsBusy(void);
 if(result_song && !AudioDriverEffectsBusy() && !pending[2]){
  uint8_t song=result_song;MmAudioStart(song);
  if(DIRECT_COURSE==5 && song==10)ending=200;
 }
 if(ending && !--ending)MmAudioStart(6);
 for(uint8_t i=0;i<4;++i){if(pending[i])AudioDriverSound(i,pending[i]);pending[i]=0;}
 ApuFrameTick();AudioDriverTick();
 extern void MmApuCommit(void);MmApuCommit();

}

void MmAudioResult(void){result_song=SimFinished(game.player)||SimFinished(game.player+1)?10:9;}
