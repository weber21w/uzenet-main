#include "speech.h"
#include <avr/interrupt.h>
#include <spiram.h>
#include "speech_data.h"
#include "speech_buffer.h"
volatile u8 SpeechEnabled,SpeechPacked,SpeechLast;
volatile u16 SpeechPosition;
volatile u8 SpeechRead;
u8 SpeechBuffer[SPEECH_BUFFER_BYTES];
#include "../monsters.h"
void SpeechStart(u8 cue){
    SpeechEnabled=0;
    SpeechPosition=(u16)(cue==2?(player_class==0?speech_hurt_warrior:player_class==1?speech_hurt_valkyrie:speech_hurt):cue?speech_death:player_class==1?speech_valkyrie:speech_food);
    SpeechRead=SpeechPacked=SpeechLast=0;
    SpiRamReadInto(1,SpeechPosition,SpeechBuffer,sizeof(SpeechBuffer));
    SpeechEnabled=1;
}
void SpeechPause(u8 paused){
    u8 saved=SREG;cli();
    if(SpeechEnabled)SpeechEnabled=paused?2:1;
    SREG=saved;
}
