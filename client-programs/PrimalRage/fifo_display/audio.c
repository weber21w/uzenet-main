/* ADPCM4 music plus one independent ADPCM2 effects/voice lane per fighter. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "audio_assets.h"
#include "archive_assets.h"
#include "bus.h"
#include "voice_events.h"
#include "fighter_registry.h"
#include "game.h"
#include "haptics.h"
#include "network.h"
#include "audio_stream.h"
static u8 voice_request[2]={255,255},voice_priority[2],voice_ttl[2];
static u8 effect_request[2],announcer_playing;
#ifndef PRIMAL_RAGE
static u8 level_pending;
#endif
static u8 last_banner,announcer_delay;
#ifdef PRIMAL_RAGE
static u8 last_seconds=255;
static u16 last_finisher_audio_frame;
#endif
static u8 announcer_queue[4]={255,255,255,255};
#if SFA2_NET
uint8_t AudioNetHold(void){
    return !!game_fight_voice | ((announcer_queue[0]!=255||
        spiram_adpcm_sfx_active[0]||spiram_adpcm_sfx_active[1])?2:0);
}
#endif
static void Announce(u8 id){
    for(u8 i=0;i<sizeof announcer_queue;i++)if(announcer_queue[i]==255){announcer_queue[i]=id;return;}
}
void AudioStop(void){
    HapticStop();
    AudioStreamsStop();game_fight_voice=0;
    memset(voice_request,255,sizeof voice_request);
    memset(effect_request,0,sizeof effect_request);
    last_banner=announcer_delay=announcer_playing=0;
#ifndef PRIMAL_RAGE
    level_pending=0;
#endif
    memset(announcer_queue,255,sizeof announcer_queue);
#ifdef PRIMAL_RAGE
    last_seconds=255;last_finisher_audio_frame=0;
#endif
}
/* Tick callbacks only retain requests; compressed data reads run in blanking. */
/* Keep audio's temporary records out of main's permanent frame. LTO otherwise
 * holds this workspace even while the deeper gameplay/pose calls are running. */
__attribute__((noinline)) void AudioGameEvents(void){
#ifdef PRIMAL_RAGE
    if(GamePrimalFinishing()){
        /* Seek by serialized playback sample: paused or repeated samples stay silent;
         * rollback/catch-up starts the current sound, never a delayed queue. */
        if(game_gui_sound){AudioCancel(1);AudioEffectOn(1,MISC_GUI_MOVE+game_gui_sound-1);game_gui_sound=0;}
        u16 age=(uint16_t)game.projectile[0].x;
        if(!game_pause&&age!=last_finisher_audio_frame){
            last_finisher_audio_frame=age;AudioCancel(0);AudioEffectOn(0,18);
        }
        return;
    }
#endif
    /* Asset reloads stop the mixer before this callback; queue the accepted
     * menu action afterwards so confirmations survive those transitions. */
    if(game_gui_sound){AudioCancel(0);audio_sfx_request=MISC_GUI_MOVE+game_gui_sound-1;game_gui_sound=0;}
    if(game_pause)return;
    u8 cue=game_menu?0:!game.fighter[0].hp||!game.fighter[1].hp?5:!game_seconds?6:GameRoundBanner();
    if(cue&&cue!=last_banner){
        if(cue<4){
#ifndef PRIMAL_RAGE
            Announce(ANNOUNCER_ROUND);Announce(ANNOUNCER_ROUND+cue);
#endif
        }
        else {
#ifdef PRIMAL_RAGE
            if(cue==5){
                u8 defeated=FighterIdentity(game.fighter[0].hp!=0);
                if(defeated==0)Announce(PRIMAL_SAURON_KO_SOUND);
                if(defeated==6)Announce(ANNOUNCER_KO);
                announcer_delay=30;
            }else{
                Announce(ANNOUNCER_FIGHT+cue-4);
                if(cue==4)game_fight_voice=1;
            }
#else
            Announce(ANNOUNCER_FIGHT+cue-4);
            if(cue==4)game_fight_voice=1;
            else {
                if(game.fighter[0].hp==game.fighter[1].hp)Announce(ANNOUNCER_DRAW_GAME);
                announcer_delay=cue==5?30:0;
            }
#endif
        }
    }
    last_banner=cue;
#ifdef PRIMAL_RAGE
    if(!game_menu&&!game_prefight&&!game.round_delay&&game_seconds!=last_seconds){
        last_seconds=game_seconds;
        if(game_seconds&&game_seconds<=10)audio_sfx_request=PRIMAL_CLOCK_SOUND;
    }
#endif
    if(game.round_delay==1&&
#if SFA2_NET
       (game_net_hold?(game_net_hold&2):
#endif
       (announcer_queue[0]!=255||spiram_adpcm_sfx_active[0]||spiram_adpcm_sfx_active[1])
#if SFA2_NET
       )
#endif
    )game.round_delay=2;
#ifndef PRIMAL_RAGE
    level_pending|=game_meter_event;
#endif
    for(u8 i=0;i<2;i++){
        HapticEvent(i,game_sfx[i]);
#ifdef PRIMAL_RAGE
        if(game_sfx[i]==SFX_LAND)effect_request[i]=SFX_LAND;
#endif
        if(game_sfx[i]&&game_sfx[i]<=SFX_SUPER_KO)effect_request[i]=game_sfx[i];
        game_sfx[i]=0;
        u8 event=game_voice[i];game_voice[i]=VOICE_NONE;
#ifdef PRIMAL_RAGE
        if(event>=VOICE_PRIMAL_ATTACK&&event<=VOICE_PRIMAL_JUMP){
            u8 identity=FighterIdentity(i);
            if(event!=VOICE_PRIMAL_JUMP&&identity!=0&&identity!=6)continue;
            voice_request[i]=event==VOICE_PRIMAL_JUMP?PRIMAL_JUMP_SOUND:
                event-VOICE_PRIMAL_ATTACK+(identity==6?PRIMAL_ATTACK_SOUNDS:0);
            voice_priority[i]=1;voice_ttl[i]=8;
            continue;
        }
#endif
#ifndef PRIMAL_RAGE
        if(event>=VOICE_COUNT)continue;
        /* Scheduled caster calls include Gen's throw grunt on Shitenshu.
         * They replace an active charge tail; initial calls still leave
         * their queued charge effect first. Normal throws also speak promptly. */
        if(event==VOICE_SUPER||event==VOICE_THROW)AudioCancel(i);
        if(event==VOICE_VICTORY){
            if(!i||game_mode)Announce(ANNOUNCER_YOU_WIN);
            else if(game.match_over==2)Announce(ANNOUNCER_GAME_OVER);
            if(game.fighter[i].wins==2)event=VOICE_VICTORY2;
        }
        u8 id,priority=VoicePriority(event);
        AudioRead(AUDIO_VOICE_OFFSET+(uint16_t)FighterVoiceBank(i)*VOICE_COUNT+event,&id,1);
        if(id==255)continue;
        if(voice_request[i]==255||priority>=voice_priority[i]){
            voice_request[i]=id;voice_priority[i]=priority;
            voice_ttl[i]=(event==VOICE_VICTORY||event==VOICE_VICTORY2||event==VOICE_DEFEAT||effect_request[i])?180:8;
        }
#endif
    }
    game_meter_event=0;
}
__attribute__((noinline)) void AudioTick(void){
    MbAdpcmVsyncService();
    if(!spiram_adpcm_sfx_active[0]){
        announcer_playing=0;if(game_fight_voice==2)game_fight_voice=0;
    }
    if(announcer_delay)announcer_delay--;
    if(announcer_queue[0]!=255&&!announcer_delay&&AudioEffect(announcer_queue[0])){
        announcer_playing=1;
        if(announcer_queue[0]==ANNOUNCER_FIGHT)game_fight_voice=2;
        announcer_queue[0]=announcer_queue[1];announcer_queue[1]=announcer_queue[2];
        announcer_queue[2]=announcer_queue[3];announcer_queue[3]=255;
    }
    for(u8 i=0;i<2;i++){
        if(!i&&(announcer_playing||(announcer_queue[0]!=255&&!announcer_delay)))continue;
        if(effect_request[i]){
            /* Contacts interrupt the defender's previous clip. Charge precedes
             * the caster voice; the other fighter remains independently audible. */
            AudioCancel(i);
#ifdef PRIMAL_RAGE
            if(effect_request[i]==SFX_LAND)AudioEffectOn(i,PRIMAL_LAND_SOUND);
            else
#endif
            AudioEffectOn(i,MISC_HIT_LIGHT+effect_request[i]-1);
            effect_request[i]=0;
        }
#ifndef PRIMAL_RAGE
        else if((level_pending&(1<<i))&&!spiram_adpcm_sfx_active[i]){
            AudioEffectOn(i,MISC_SUPER_LEVEL);level_pending&=~(1<<i);
        }
#endif
        else if(voice_request[i]!=255){
            /* The supplied charge has a long tail. Its caster voice takes over
             * at pause exit instead of announcing the move two seconds late. */
#ifndef PRIMAL_RAGE
            if(audio_sfx_current[i]==MISC_SUPER_CHARGE&&GameSuperPause()!=i+1)AudioCancel(i);
#endif
            if(AudioEffectOn(i,voice_request[i])||!--voice_ttl[i])voice_request[i]=255;
        }
    }
    if(audio_sfx_request!=255&&AudioEffect(audio_sfx_request))audio_sfx_request=255;
}
