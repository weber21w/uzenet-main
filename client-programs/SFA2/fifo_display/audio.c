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
static u8 effect_request[2],level_pending,announcer_playing;
static u8 last_banner,announcer_delay;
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
    last_banner=announcer_delay=level_pending=announcer_playing=0;
    memset(announcer_queue,255,sizeof announcer_queue);
}
/* Tick callbacks only retain requests; compressed data reads run in blanking. */
/* Keep audio's temporary records out of main's permanent frame. LTO otherwise
 * holds this workspace even while the deeper gameplay/pose calls are running. */
__attribute__((noinline)) void AudioGameEvents(void){
    /* Asset reloads stop the mixer before this callback; queue the accepted
     * menu action afterwards so confirmations survive those transitions. */
    if(game_gui_sound){AudioCancel(0);audio_sfx_request=MISC_GUI_MOVE+game_gui_sound-1;game_gui_sound=0;}
    if(game_pause)return;
    u8 cue=game_menu?0:!game.fighter[0].hp||!game.fighter[1].hp?5:!game_seconds?6:GameRoundBanner();
    #ifdef PRESENTATION_DIRECT_VOICES
    u8 prior=last_banner&127;
#else
    u8 prior=last_banner;
#endif
    if(cue&&cue!=prior){
        if(cue<4){Announce(ANNOUNCER_ROUND);Announce(ANNOUNCER_ROUND+cue);}
        else {
            Announce(ANNOUNCER_FIGHT+cue-4);
            if(cue==4)game_fight_voice=1;
            else {
                /* A round boundary invalidates pending combat shouts. */
                memset(voice_request,255,sizeof voice_request);
                memset(voice_priority,0,sizeof voice_priority);
                memset(voice_ttl,0,sizeof voice_ttl);
                if(game.fighter[0].hp==game.fighter[1].hp)Announce(ANNOUNCER_DRAW_GAME);
                announcer_delay=cue==5?30:0;
            }
        }
    }
#ifdef PRESENTATION_DIRECT_VOICES
    if(!cue||cue!=prior)last_banner=cue;
    if(!game_menu&&presentation_mode==2&&(presentation_mask&3)&&!(last_banner&128)){
        last_banner|=128;
        if(!(presentation_mask&1)&&!game_mode&&game.match_over==2)Announce(ANNOUNCER_GAME_OVER);
        else Announce(ANNOUNCER_YOU_WIN);
    }
#else
    last_banner=cue;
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
    level_pending|=game_meter_event;
    for(u8 i=0;i<2;i++){
        extern u8 hit_spark[2];
        u8 sound=game_sfx[i];
        if(sound&SFX_SPARK)
            hit_spark[i]=13|(sound>=SFX_SPARK+SFX_BLOCK_LIGHT?16:0);
        else if(hit_spark[i]&15)hit_spark[i]--;
        sound&=~SFX_SPARK;
        HapticEvent(i,sound);
        if(sound&&sound<=SFX_SUPER_KO)effect_request[i]=sound;
        game_sfx[i]=0;
        u8 event=game_voice[i];game_voice[i]=VOICE_NONE;
#ifdef PRESENTATION_DIRECT_VOICES
        if(event>=31&&event!=255){
            voice_request[i]=255;voice_priority[i]=voice_ttl[i]=0;
            if(event>=32&&event-32<AUDIO_SFX_COUNT){voice_request[i]=event-32;voice_priority[i]=1;voice_ttl[i]=180;}
            continue;
        }
#endif
        if(event>=VOICE_COUNT)continue;
        if(event==VOICE_DEFEAT||event==VOICE_VICTORY||event==VOICE_VICTORY2){
            voice_request[i]=255;voice_priority[i]=voice_ttl[i]=0;
        }else if(last_banner>=5)continue;
        /* Scheduled caster calls include Gen's throw grunt on Shitenshu.
         * They replace an active charge tail; initial calls still leave
         * their queued charge effect first. Normal throws also speak promptly. */
        if(event==VOICE_SUPER||event==VOICE_SUPER_ALT||event==VOICE_THROW)AudioCancel(i);
        if(event==VOICE_VICTORY){
            if(!i||game_mode)Announce(ANNOUNCER_YOU_WIN);
            else if(game.match_over==2)Announce(ANNOUNCER_GAME_OVER);
            if(game.fighter[i].wins==2)event=VOICE_VICTORY2;
        }
        u8 id,priority=(event==VOICE_SUPER||event==VOICE_SUPER_ALT)?2:VoicePriority(event);
        AudioRead(AUDIO_VOICE_OFFSET+(uint16_t)FighterVoiceBank(i)*VOICE_COUNT+event,&id,1);
        if(id==255)continue;
        if(voice_request[i]==255||priority>=voice_priority[i]){
            voice_request[i]=id;voice_priority[i]=priority;
            voice_ttl[i]=(event==VOICE_VICTORY||event==VOICE_VICTORY2||event==VOICE_DEFEAT||effect_request[i])?180:8;
        }
    }
    game_meter_event=0;
}
__attribute__((noinline)) void AudioTick(void){
    MbAdpcmVsyncService();
#ifdef PRESENTATION_DIRECT_VOICES
    u8 announcer_lane=!game_menu&&presentation_mode==2&&(presentation_mask&3)==1;
    if(!spiram_adpcm_sfx_active[announcer_playing?announcer_playing-1:0]){
#else
    if(!spiram_adpcm_sfx_active[0]){
#endif
        announcer_playing=0;if(game_fight_voice==2)game_fight_voice=0;
    }
    if(announcer_delay)announcer_delay--;
    if(announcer_queue[0]!=255&&!announcer_delay&&
#ifdef PRESENTATION_DIRECT_VOICES
       AudioEffectOn(announcer_lane,announcer_queue[0])){
        announcer_playing=announcer_lane+1;
#else
       AudioEffect(announcer_queue[0])){
        announcer_playing=1;
#endif
        if(announcer_queue[0]==ANNOUNCER_FIGHT)game_fight_voice=2;
        announcer_queue[0]=announcer_queue[1];announcer_queue[1]=announcer_queue[2];
        announcer_queue[2]=announcer_queue[3];announcer_queue[3]=255;
    }
    for(u8 i=0;i<2;i++){
        #ifdef PRESENTATION_DIRECT_VOICES
        if(announcer_playing==i+1||(announcer_queue[0]!=255&&!announcer_delay&&announcer_lane==i))continue;
#else
        if(!i&&(announcer_playing||(announcer_queue[0]!=255&&!announcer_delay)))continue;
#endif
        if(effect_request[i]){
            /* Contacts interrupt the defender's previous clip. Charge precedes
             * the caster voice; the other fighter remains independently audible. */
            AudioCancel(i);AudioEffectOn(i,MISC_HIT_LIGHT+effect_request[i]-1);effect_request[i]=0;
        }else if((level_pending&(1<<i))&&!spiram_adpcm_sfx_active[i]){
            AudioEffectOn(i,MISC_SUPER_LEVEL);level_pending&=~(1<<i);
        }else if(voice_request[i]!=255){
            /* The charge may start first, but must not hold its caster until
             * freeze exit. Hurt/defeat calls also replace that long tail. */
            if(audio_sfx_current[i]==MISC_SUPER_CHARGE&&(voice_priority[i]>=2||GameSuperPause()!=i+1))AudioCancel(i);
            if(AudioEffectOn(i,voice_request[i])||!--voice_ttl[i])voice_request[i]=255;
        }
    }
    if(audio_sfx_request!=255&&AudioEffect(audio_sfx_request))audio_sfx_request=255;
}
