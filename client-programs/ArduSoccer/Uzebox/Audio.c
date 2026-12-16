#include "Audio.h"
#include <avr/pgmspace.h>
#include "Generated/AudioAssets.inc.h"

_Static_assert(sizeof(SoccerAudioVoice)==9,"Scanline voice layout");
volatile uint8_t soccerAudioPending;

static void start(uint8_t channel,uint8_t sound) {
    volatile SoccerAudioVoice* v=&soccerAudioVoices[channel];
    uint8_t priority=pgm_read_byte(&audioClips[sound].priority);
    if(channel==0 && (v->next!=v->end || v->left) && priority<=v->priority)return;
    uint16_t next=pgm_read_word(&audioClips[sound].data);
    v->next=next;v->end=next+pgm_read_word(&audioClips[sound].size);
    v->packed=v->left=v->state=0;v->sample=0;v->priority=priority;
}
void SoccerAudioPlay(uint8_t sound) {
    if(sound>=AudioSoundCount)return;
    uint8_t pending=soccerAudioPending;
    if(pending==255)return;
    if(!pending || pgm_read_byte(&audioClips[sound].priority)>=
            pgm_read_byte(&audioClips[pending-1].priority))soccerAudioPending=sound+1;
}
void SoccerAudioStop(void) {
    soccerAudioPending=255;
}
void SoccerAudioService(uint8_t muted) {
    uint8_t pending=soccerAudioPending;soccerAudioPending=0;
    if(muted || pending==255) {
        for(uint8_t i=0;i<2;++i){
            soccerAudioVoices[i].next=soccerAudioVoices[i].end=0;
            soccerAudioVoices[i].left=0;soccerAudioVoices[i].sample=0;
        }
    }else if(pending){
        uint8_t sound=pending-1;
        start(sound==AudioCrowd,sound);
        if(sound==AudioGoal || sound==AudioWin)start(1,AudioCrowd);
    }
    asm volatile(".global SoccerAudioServiceComplete\nSoccerAudioServiceComplete:");
}
