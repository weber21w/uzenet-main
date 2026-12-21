#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
#include "game_audio.h"
#include "output.h"
#include "game/core.h"
#include "storage/music.h"
#include "default/.build/music_meta.h"
#include "default/.build/demo_audio.h"
#ifdef GAW_FRONTEND
#include "default/.build/frontend_music_tracks.h"
#else
#include "default/.build/music_tracks.h"
#endif
static SmsPsg music,effect;
static uint32_t music_at,music_end,music_loop;
static uint8_t effect_at;
uint8_t music_command;
static uint8_t effect_active,music_wait,effect_wait,effect_mask;
static const uint8_t *effect_data;
static uint8_t effect_length;
void game_audio_init(void) {
    sms_psg_reset(&music);sms_psg_reset(&effect);music_at=effect_at=effect_active=music_wait=effect_wait=0;
    effect_mask=0;music_command=0;game_audio_select(0x82);
}
void game_audio_select(uint8_t command) {
    if(command==music_command||command<0x81||command>0x8d)return;
    uint8_t track=command-0x81;music_command=command;
    music_at=pgm_read_dword(&music_tracks[track][0]);music_end=pgm_read_dword(&music_tracks[track][1]);
    music_loop=pgm_read_dword(&music_tracks[track][2]);music_wait=0;
    effect_active=effect_mask=0;sms_psg_reset(&music);
    /* A new song starts a fresh noise sequence; natural loops do not. */
    sms_audio_write(&music,0xe0);
}
void game_audio_scene(uint8_t title,uint8_t room,uint8_t dead) {
#ifndef GAW_FRONTEND
    game_audio_select(title?0x81:dead?0x8a:room<sizeof(room_music)?pgm_read_byte(room_music+room):0x82);
#else
    (void)title;(void)room;(void)dead;
#endif
}
static uint8_t advance(SmsPsg *p,const uint8_t *data,uint8_t *at,uint8_t *wait) {
    if(*wait){--*wait;return 0;}
    const uint8_t *frame=data+*at;uint8_t count,noise=0;
    count=pgm_read_byte(frame++);effect_mask=pgm_read_byte(frame++);*at+=2;
    if(count>=128){*wait=count-128;return 0;}
    *at+=count;
    while(count--) {
        uint8_t b=pgm_read_byte(frame++);
        sms_psg_write(p,b);if(p->latch==6)noise=1;
    }
    return noise;
}
static uint8_t advance_music(void) {
    uint8_t count,noise=0;
    if(music_status!=MUSIC_READY)return 0;
    if(music_wait){--music_wait;return 0;}
    if(music_at>=music_end){
        if(music_loop==0xffffffffUL){
#ifdef GAW_FRONTEND
            /* The boot recording is a finite clip, not a driver-proven
             * one-shot ending. Do not hold its last note during transitions. */
            for(uint8_t i=0;i<4;i++)music.attenuation[i]=15;
#endif
            return 0;
        }
        music_at=music_loop;
    }
    count=music_read(music_at++);
    if(count>=128){music_wait=count-128;return 0;}
    uint32_t source=music_at;
#ifndef GAW_FRONTEND
    if(count==127){
        uint16_t index=(uint16_t)music_read(music_at++)*2;
        source=music_read(index);source|=(uint16_t)music_read(index+1)<<8;
        count=music_read(source++);
    }else
#endif
    music_at+=count;
    while(count--) {
        uint8_t b=music_read(source++);sms_psg_write(&music,b);
        if(music.latch==6)noise=1;
    }
    return noise;
}
void game_audio_update(uint8_t events,uint8_t muted) {
    SmsPsg mixed;uint8_t i,noise,old_mask=effect_mask;
    if(muted) { mixed=music;for(i=0;i<4;i++)mixed.attenuation[i]=15;sms_audio_commit(&mixed);return; }
    noise=advance_music();
    /* ROM priority wins across frames as well as within one event batch.
     * Equal-priority requests retrigger, matching the driver's >= test. */
    uint8_t priority=0,length=0;const uint8_t *data=0;
#define REQUEST(event,name,rank) if((events&(event))&&(rank)>=priority){priority=rank;data=name;length=sizeof(name);}
    REQUEST(SFX_AXE,demo_sfx,DEMO_SFX_PRIORITY)
    REQUEST(SFX_HURT,hurt_sfx,HURT_SFX_PRIORITY)
    REQUEST(SFX_BLOCK,block_sfx,BLOCK_SFX_PRIORITY)
    REQUEST(SFX_PICKUP,pickup_sfx,PICKUP_SFX_PRIORITY)
    REQUEST(SFX_KILL,kill_sfx,KILL_SFX_PRIORITY)
    REQUEST(SFX_DEATH,death_sfx,DEATH_SFX_PRIORITY)
#undef REQUEST
    if(priority&&priority>=effect_active){
        effect_data=data;effect_length=length;effect_active=priority;
        effect_at=effect_wait=0;sms_psg_reset(&effect);
    }
    mixed=music;
    if(effect_active) {
        uint8_t fxnoise=advance(&effect,effect_data,&effect_at,&effect_wait);
        for(i=0;i<4;i++) if(effect_mask&(1<<i)) {
            mixed.attenuation[i]=effect.attenuation[i];
            if(i<3)mixed.period[i]=effect.period[i];
            else {
                mixed.noise=effect.noise;noise=fxnoise;
                if((effect.noise&3)==3) {mixed.period[2]=effect.period[2];mixed.attenuation[2]=effect.attenuation[2];}
            }
        }
        if(!effect_wait&&effect_at>=effect_length)effect_active=0;
    }else effect_mask=0;
    /* A music noise write hidden by an effect must not reset its LFSR.
     * Restore the music noise generator when the channel is handed back. */
    if((old_mask&8)&&!(effect_mask&8))noise=1;
    if(noise)sms_audio_write(&mixed,0xe0|mixed.noise);
    sms_audio_commit(&mixed);
}
