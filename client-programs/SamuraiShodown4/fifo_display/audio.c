/* ADPCM4 music plus one independent ADPCM2 effects/voice lane per fighter. */
#include <uzebox.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#if SAMSHO4_BUILD
#define SS4_ASM_AUDIO SS4_ASM
#endif
#include "audio_assets.h"
#include "archive_assets.h"
#include "bus.h"
#include "voice_events.h"
#include "fighter_registry.h"
#include "game.h"
#include "haptics.h"
#include "network.h"
#include "audio_stream.h"
#if SAMSHO4_BUILD
#define FLASH PROGMEM
#include "samsho4_sound.h"
#endif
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
#if !SAMSHO4_BUILD
static void Announce(u8 id){
    for(u8 i=0;i<sizeof announcer_queue;i++)if(announcer_queue[i]==255){announcer_queue[i]=id;return;}
}
#endif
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
#if SAMSHO4_BUILD
    static const u8 calls[] PROGMEM={SS4_SOUND_FAIR,SS4_SOUND_BATTLE1,SS4_SOUND_BATTLE2,
                                    SS4_SOUND_BATTLE3,SS4_SOUND_ENGARDE};
    u8 cue=GameRoundBanner();
    if(cue&&cue!=last_banner)effect_request[0]=pgm_read_byte(calls+cue-1);
    last_banner=cue;
    for(u8 i=0;i<2;i++){
        if(game_sfx[i]>=SS4_SOUND_ACTION_CAST0&&game_sfx[i]<=SS4_SOUND_ACTION_HIT0+1){
            /* These bytes are disposable between simulation and composition.
             * Source descriptors stay immutable while each lane reuses its
             * own cast/impact slot. Existing ADPCM cursors are unaffected. */
            extern u8 walk_cache[];
#ifdef SS4_EXTENDED_CUES
            u8 request=game.pending_special[i];
            u16 offset=((u16)(request>>7)<<10)+((u16)(request&127)<<3);
#else
            u8 request=game.pending_special[i],owner=request>>7,kind=(request>>3)&15,phase=request&7;
            u16 offset=kind==9?624+((u16)owner*2+phase)*8:kind>=8?560+((u16)owner*4+phase)*8:kind>=5?464+((u16)owner*6+(kind-5)*2+phase)*8:
                kind==4?448+(u16)i*8:((u16)owner*28+kind*7+phase)*8;
#endif
            AudioRead(AUDIO_DESCRIPTOR_OFFSET+SS4_SYSTEM_SFX_OFFSET+offset,walk_cache,8);
            AudioWrite(AUDIO_DESCRIPTOR_OFFSET>>16,(u16)AUDIO_DESCRIPTOR_OFFSET+(u16)game_sfx[i]*8,walk_cache,8);
        }
        if(game_sfx[i])effect_request[i]=game_sfx[i];
        game_sfx[i]=0;
        game_voice[i]=VOICE_NONE;
    }
    game_meter_event=0;
#else
    /* Asset reloads stop the mixer before this callback; queue the accepted
     * menu action afterwards so confirmations survive those transitions. */
    if(game_gui_sound){AudioCancel(0);audio_sfx_request=MISC_GUI_MOVE+game_gui_sound-1;game_gui_sound=0;}
    if(game_pause)return;
    u8 cue=game_menu?0:!game.fighter[0].hp||!game.fighter[1].hp?5:!game_seconds?6:GameRoundBanner();
    if(cue&&cue!=last_banner){
        if(cue<4){Announce(ANNOUNCER_ROUND);Announce(ANNOUNCER_ROUND+cue);}
        else {
            Announce(ANNOUNCER_FIGHT+cue-4);
            if(cue==4)game_fight_voice=1;
            else {
                if(game.fighter[0].hp==game.fighter[1].hp)Announce(ANNOUNCER_DRAW_GAME);
                announcer_delay=cue==5?30:0;
            }
        }
    }
    last_banner=cue;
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
        HapticEvent(i,game_sfx[i]);
        if(game_sfx[i]&&game_sfx[i]<=SFX_SUPER_KO)effect_request[i]=game_sfx[i];
        game_sfx[i]=0;
        u8 event=game_voice[i];game_voice[i]=VOICE_NONE;if(event>=VOICE_COUNT)continue;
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
    }
    game_meter_event=0;
#endif
}
__attribute__((noinline)) void AudioTick(void){
    MbAdpcmVsyncService();
#if SAMSHO4_BUILD
    for(u8 i=0;i<2;i++){
        if(!effect_request[i])continue;
        AudioCancel(i);AudioEffectOn(i,effect_request[i]);effect_request[i]=0;
    }
#else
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
            AudioCancel(i);AudioEffectOn(i,MISC_HIT_LIGHT+effect_request[i]-1);effect_request[i]=0;
        }else if((level_pending&(1<<i))&&!spiram_adpcm_sfx_active[i]){
            AudioEffectOn(i,MISC_SUPER_LEVEL);level_pending&=~(1<<i);
        }else if(voice_request[i]!=255){
            /* The supplied charge has a long tail. Its caster voice takes over
             * at pause exit instead of announcing the move two seconds late. */
            if(audio_sfx_current[i]==MISC_SUPER_CHARGE&&GameSuperPause()!=i+1)AudioCancel(i);
            if(AudioEffectOn(i,voice_request[i])||!--voice_ttl[i])voice_request[i]=255;
        }
    }
    if(audio_sfx_request!=255&&AudioEffect(audio_sfx_request))audio_sfx_request=255;
#endif
}
