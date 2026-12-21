#include "game.h"
#include "network.h"
#include "combat_scratch.h"
#include "normal_impact.h"
#include "normal_cancel.h"
#include "special_moves.h"
#include "juggle_data.h"
#include "idle_data.h"
#include "super_moves.h"
#include "sequence_moves.h"
#include <string.h>
#include "interactions.h"
#include "presentation.h"
#ifndef __AVR__
#include "voice_cue_data.h"
#endif
#ifdef __AVR__
#include <avr/pgmspace.h>
#include "audio_assets.h"
#define FLASH PROGMEM
#define BYTE(x) pgm_read_byte(&(x))
#else
#define FLASH
#define BYTE(x) (x)
#endif
CORE_DATA Game game;
CORE_DATA int16_t spark_x[2];
CORE_DATA uint8_t spark_height[2];
CORE_DATA uint8_t game_cpu_defer;
CORE_DATA uint8_t game_opponent,game_player;
#if SFA2_GAME_CORE
extern uint8_t FighterIdentity(uint8_t slot);
#else
__attribute__((noinline)) uint8_t FighterIdentity(uint8_t slot){return slot?FighterOpponent(game_opponent):game_player;}
#endif
CORE_DATA uint8_t game_menu,game_campaign;
CORE_DATA uint8_t game_gui_sound;
CORE_DATA uint8_t game_mode,game_title_choice,game_pause,game_select_slot;
#if SFA2_GAME_CORE
extern uint8_t game_difficulty;
#else
uint8_t game_difficulty=1;
#endif
CORE_LOCAL uint8_t select_first,pause_owner;
CORE_DATA uint16_t game_prefight;
CORE_DATA uint8_t game_seconds;
CORE_DATA uint8_t game_display_wins[2];
CORE_LOCAL uint8_t round_subsecond;
CORE_DATA uint8_t game_fight_voice; /* 1 queued, 2 playing; FIGHT holds until playback ends. */
#ifndef __AVR__
SelectedFighter selected_fighters[2];
#endif
void TryAirThrow(uint8_t,uint16_t,uint16_t);
void AirThrowAdvance(uint8_t);
int8_t AirReactionAdvance(ReactionMotion *);
/* Only contact attributes stay live; startup cost/gain/voice are consumed once. */
/* These trackers are reset together at each round boundary. Grouping the
 * existing bytes lets the reset use one clear without changing their values. */
#include "game_state.h"
#include "game_core_abi.h"
#include "commands_abi.h"
#include "sequence_exec_abi.h"
#include "combat_support_abi.h"
CORE_LOCAL struct RoundTrackers round_trackers;
CORE_LOCAL uint8_t taunt_used;
CORE_LOCAL struct CustomComboState custom_combos;
#define command_motion round_trackers.command
#define sequence_age_high round_trackers.high
#define sequence_air_bias round_trackers.bias
#define roll_motion round_trackers.roll
#define roll_buffer round_trackers.buffer
#define super_motion round_trackers.motion
#define sequence_move round_trackers.move
#define sequence_action round_trackers.action
#define super_frame round_trackers.frame
#define shot_wait round_trackers.wait
#define shot_super round_trackers.shot
#define ko_slow round_trackers.slow
#define ko_divider round_trackers.divider
#define cpu_due round_trackers.cpu
#define shot_released round_trackers.released
#define round_timeout round_trackers.timeout
#if !SFA2_SEQUENCE_EXEC
void SequenceCombatReadNative(uint8_t slot,uint8_t index,void *dst,uint8_t n){
    uint16_t base=selected_fighters[slot].combat;
    if(sequence_move[slot]==TAUNT_MOVE)TauntRead(slot,4,&base,2);
    SequenceRead(slot,base+(uint16_t)index*31,dst,n);
}
#endif
#if SFA2_GAME_CORE
extern uint8_t Sequenced(uint8_t i);
#else
static uint8_t Sequenced(uint8_t i){return sequence_move[i]>=96||((custom_combos.flags>>i)&21)||SequenceFighter(i);}
#endif
CORE_DATA uint16_t command_throw_profile;
CORE_LOCAL uint16_t command_victim_pose;
#if SFA2_GAME_CORE
extern uint16_t SequenceAge(uint8_t i);
#else
static __attribute__((noinline)) uint16_t SequenceAge(uint8_t i){return game.fighter[i].age|((uint16_t)sequence_age_high[i]<<8);}
#endif
#if SFA2_GAME_CORE
extern uint8_t game_voice[2];
#else
uint8_t game_voice[2]={VOICE_NONE,VOICE_NONE};
#endif
CORE_DATA uint8_t game_sfx[2],game_meter_flash[2],game_super_ko;
#if SFA2_GAME_CORE
extern uint8_t Charged(uint8_t i);
#else
static uint8_t Charged(uint8_t i){return sequence_move[i]<96&&!((custom_combos.flags>>i)&17)&&(!SequenceFighter(i)||(sequence_action[i].level&32));}
#endif
#if SFA2_GAME_CORE
extern void SuperKO(uint8_t i);
#else
static void SuperKO(uint8_t i){game_super_ko=150;game_sfx[i]=SFX_SUPER_KO;}
#endif
CORE_LOCAL uint8_t hurt_voice_next[2];
CORE_LOCAL SuperCombat super_combat[2];
CORE_LOCAL uint16_t shot_y[2];
CORE_LOCAL void Voice(uint8_t fighter,uint8_t event);
#if SFA2_GAME_CORE
extern void SequenceVoice(uint8_t i);
#else
static __attribute__((noinline)) void SequenceVoice(uint8_t i){
#ifdef __AVR__
    /* The entered frame/combat record is already copied out. Reuse the
     * foreground lookup scratch rather than growing the combat stack. */
    uint8_t *cue=walk_cache+COMBAT_SEQUENCE_OFFSET;
#else
    uint8_t cue[4];
#endif
    if(sequence_move[i]==TAUNT_MOVE)TauntRead(i,6,cue,4);
    else {
#if defined(__AVR__) && defined(AUDIO_SEQUENCE_CUES_OFFSET)
    AudioRead(AUDIO_SEQUENCE_CUES_OFFSET+(uint16_t)FighterIdentity(i)*(SEQUENCE_ACTION_COUNT*4)+(uint16_t)sequence_move[i]*4,cue,4);
#elif !defined(__AVR__)
    memcpy(cue,sequence_voice_cues+(uint16_t)FighterIdentity(i)*(SEQUENCE_ACTION_COUNT*4)+(uint16_t)sequence_move[i]*4,4);
#else
    SequenceRead(i,selected_fighters[i].attributes+SEQUENCE_ACTION_COUNT*sizeof(SequenceAction)+(uint16_t)sequence_move[i]*4,cue,4);
#endif
    }
    for(uint8_t n=0;n<4;n+=2)if(cue[n]==game.fighter[i].age)Voice(i,cue[n+1]);
}
#endif
CORE_LOCAL int16_t teleport_step[2];
#if SFA2_GAME_CORE
extern uint8_t VariableShotHeight(uint8_t i);
#else
static __attribute__((noinline)) uint8_t VariableShotHeight(uint8_t i){
    uint8_t id=FighterIdentity(i);
    return id==10||id==12||(SFA2_FULL_ROSTER&&id==17);
}
#endif
#if SFA2_GAME_CORE
extern uint8_t GameShotHeight(uint8_t i);
#else
uint8_t GameShotHeight(uint8_t i){return VariableShotHeight(i)?shot_y[i]>>8:FighterShotHeight(i,game.shot_strength[i]);}
#endif
/* Forward punch/kick and backward punch/kick share the vanish and
 * recovery poses. The backward command reaches the vanish one update sooner. */
CORE_LOCAL int16_t Clamp(int16_t);
#if SFA2_SEQUENCE_EXEC
extern int16_t SourceX(int16_t);
#else
static int16_t SourceX(int16_t);
#endif
#if SFA2_SEQUENCE_EXEC
extern void SuperAdvance(uint8_t i);
#else
static void SuperAdvance(uint8_t i){
    Fighter *jumper=&game.fighter[i];
    uint8_t identity=FighterIdentity(i);
    uint8_t head=identity==8&&(uint8_t)(sequence_move[i]-36)<3;
    if(head&&jumper->age>=4&&!game.air[i].landing){
        if(jumper->hit_done){
            game.air[i].landing=1;jumper->age=29;
            sequence_air_bias[i]=(int16_t)jumper->lift-42;
        }else if(jumper->age>=28)jumper->age=28;
    }
    if(!++game.fighter[i].age)sequence_age_high[i]++;
    SuperFrame next=Sequenced(i)?SequenceFrameAt(i,sequence_move[i],SequenceAge(i)):SuperFrameAt(FighterStyle(i),game.special_strength[i],game.fighter[i].age);
    /* Air normals replace pose/combat, never the running jump trajectory.
     * Captures include twelve jump updates before the attack button. */
    if(jumper->air_attack&&jumper->air_attack!=255){
        SuperFrame attack=SequenceFrameAt(i,game.normal_move[i],jumper->air_attack++);
        if(!attack.lift||!next.lift)jumper->air_attack=255;
        else {attack.lift=next.lift;attack.dx=next.dx;next=attack;}
    }
    if((next.flags&128)&&identity==8){
        int8_t offset=next.dx;
        jumper->x=Clamp(game.fighter[i^1].x+(jumper->face?-offset:offset));
        jumper->face=jumper->x>game.fighter[i^1].x;
        next.dx=0;
    }else if(identity==12&&sequence_move[i]>=78&&sequence_move[i]<=81){
        Fighter *f=jumper;
        if(f->age==1){teleport_step[i]=(game.fighter[i^1].x-f->x)*(f->face?-1:1)+next.dx;sequence_air_bias[i]=0;}
        next.dx=0;
        if((next.flags&64)&&f->age!=24){
            int16_t step=teleport_step[i]+sequence_air_bias[i];next.dx=step>>4;sequence_air_bias[i]=step&15;
        }
        if(next.flags&128){f->face=f->x>game.fighter[i^1].x;sequence_air_bias[i]=0;}
    }
    /* C1:73CD-7466: aim once at takeoff, in original 8.8 units.
     * Continue the flight until real contact or landing, then enter the
     * captured Head Press rebound at the actual contact height. */
    if(head&&jumper->age==4){
        AirMotion *air=&game.air[i];
        int16_t dx=SourceX(game.fighter[i^1].x)-SourceX(jumper->x);
        uint8_t reverse=dx<0;if(reverse)dx=-dx;
        air->vx=((uint8_t)dx+12)*8;
        if(reverse!=jumper->face)air->vx=-air->vx;
        air->height=0;air->vy=1922;air->fraction=0;air->landing=0;
    }
    if(head&&jumper->age>=5&&!game.air[i].landing){
        AirMotion *air=&game.air[i];
        next.dx=AirAdvance(air);air->vy-=60; /* Original gravity: 108. */
        next.lift=(uint8_t)((air->height+255)>>8)*5/7;
        if(air->landing)jumper->age=108;
    }
    if(sequence_air_bias[i]&&!(next.flags&64)){int16_t lift=(int16_t)next.lift+sequence_air_bias[i];next.lift=lift<0?0:lift>127?127:lift;}
    if(game.fighter[i].age==1||next.combat!=super_frame[i].combat){
        if(Sequenced(i))SequenceCombatRead(i,next.combat,&super_combat[i],sizeof super_combat[i]);
        else SuperCombatRead(next.combat,0,&super_combat[i],sizeof super_combat[i]);
    }
    super_frame[i]=next;
    if(sequence_action[i].level&SEQUENCE_VOICE_CUE)SequenceVoice(i);
    if(next.flags&32)game.projectile[i].active=0;
    /* Release belongs to the entered frame, including the pause-exit frame. */
    if(next.flags&2){
        if(!SequenceFighter(i))Voice(i,VOICE_FIREBALL);
        Fighter *f=&game.fighter[i];Projectile *p=&game.projectile[i];
        p->active=SequenceFighter(i)?sequence_action[i].contacts:3+game.special_strength[i];
        shot_super=(shot_super&~(1<<i))|(Charged(i)?1<<i:0);
        p->face=f->face;p->life=255;
        game.shot_strength[i]=SequenceFighter(i)?sequence_action[i].shot:3+game.special_strength[i];
        uint8_t dx=identity==12?SequenceShotWord(i,game.shot_strength[i],19):38;
        p->x=f->x+16+(f->face?-dx:dx);
        if(VariableShotHeight(i))shot_y[i]=(SequenceShotWord(i,game.shot_strength[i],21)+(uint16_t)f->lift*7/5)<<8;
        game.shot_fraction[i]=shot_wait[i]=0;
        shot_released|=1<<i;
    }
}
#endif
CORE_DATA uint8_t game_meter_event;
#if SFA2_GAME_CORE
extern void Voice(uint8_t fighter,uint8_t event);
#else
static void Voice(uint8_t fighter,uint8_t event){
    if(event==VOICE_SUPER&&!SequenceFighter(fighter))game_sfx[fighter]=SFX_SUPER_CHARGE;
    if(game_voice[fighter]==VOICE_NONE||VoicePriority(event)>=VoicePriority(game_voice[fighter]))game_voice[fighter]=event;
}
#endif
#if SFA2_GAME_CORE
extern int16_t Clamp(int16_t x);
#else
static __attribute__((noinline)) int16_t Clamp(int16_t x){return x<0?0:x>368?368:x;}
#endif
#if SFA2_FULL_ROSTER
static struct {uint8_t timer, pulses;} gen_countdown[2];
#endif
#if SFA2_NET || SFA2_ROLLBACK
/* Explicit simulation ranges: no pointers, row caches, UART, local audio
 * cursors or wall-clock/CPU scheduling. Reset the same ranges at session start
 * so dormant state from previous offline matches cannot cause false desyncs. */
#if !SFA2_GAME_CORE
const struct {uint8_t *p;uint8_t n;} net_state[] FLASH __attribute__((used,externally_visible))={
#define NET_STATE(v) {(uint8_t *)&(v),sizeof(v)}
    NET_STATE(game),NET_STATE(game_player),NET_STATE(game_opponent),
    NET_STATE(game_menu),NET_STATE(game_mode),NET_STATE(game_difficulty),
    NET_STATE(game_campaign),NET_STATE(game_pause),NET_STATE(game_select_slot),
    NET_STATE(select_first),NET_STATE(pause_owner),NET_STATE(game_prefight),
    NET_STATE(game_seconds),NET_STATE(round_subsecond),NET_STATE(round_timeout),
    NET_STATE(sequence_action),NET_STATE(sequence_move),NET_STATE(sequence_age_high),
    NET_STATE(sequence_air_bias),NET_STATE(command_throw_profile),NET_STATE(command_victim_pose),
    NET_STATE(shot_super),NET_STATE(ko_slow),NET_STATE(ko_divider),
    NET_STATE(super_motion),NET_STATE(command_motion),NET_STATE(super_frame),NET_STATE(super_combat),
    NET_STATE(shot_wait),NET_STATE(shot_released),NET_STATE(shot_y),NET_STATE(teleport_step),
    NET_STATE(roll_motion),NET_STATE(roll_buffer),NET_STATE(taunt_used),NET_STATE(custom_combos),
#if SFA2_FULL_ROSTER
    NET_STATE(gen_countdown),
#endif
    NET_STATE(presentation_mode),NET_STATE(presentation_mask),NET_STATE(presentation_cursor),
    NET_STATE(presentation_wait),NET_STATE(presentation_pose)
#if SFA2_ROLLBACK
    ,NET_STATE(game_title_choice),NET_STATE(game_display_wins),NET_STATE(game_meter_flash),NET_STATE(game_super_ko),
    NET_STATE(hurt_voice_next),NET_STATE(game_voice),NET_STATE(game_sfx),
    NET_STATE(game_meter_event),NET_STATE(game_gui_sound)
#endif
#undef NET_STATE
};
const uint8_t net_state_count FLASH __attribute__((used,externally_visible))=sizeof(net_state)/sizeof(net_state[0]);
#endif
#ifndef __AVR__
uint32_t GameNetworkState(uint8_t reset){
    uint32_t crc=0xffffffffUL;
    for(uint8_t i=0;i<sizeof(net_state)/sizeof(net_state[0]);i++){
#ifdef __AVR__
        uint8_t *p=(uint8_t *)pgm_read_word(&net_state[i].p);
#else
        uint8_t *p=net_state[i].p;
#endif
        uint8_t n=BYTE(net_state[i].n);
        do{
            if(reset)*p=0;
            else{
                crc^=*p;
                for(uint8_t bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
            }
            p++;
        }while(--n);
    }
    return ~crc;
}
#endif
#if SFA2_ROLLBACK
/* Bank 63 is outside the two render buffers (61/62) and every asset bank.
 * Copy directly between live state and SPI: no second AVR state buffer. */
#ifndef __AVR__
void GameRollbackState(uint8_t slot,uint8_t restore){
    uint16_t address=(uint16_t)(slot&7)*512;
    for(uint8_t i=0;i<sizeof(net_state)/sizeof(net_state[0]);i++){
#ifdef __AVR__
        uint8_t *p=(uint8_t *)pgm_read_word(&net_state[i].p);
#else
        uint8_t *p=net_state[i].p;
#endif
        uint8_t n=BYTE(net_state[i].n);
        GameRollbackTransfer(address,p,n,restore);address+=n;
    }
}
#endif
#if SFA2_GAME_CORE
extern void GameRollbackClearEvents(void);
#else
void GameRollbackClearEvents(void){
    game_voice[0]=game_voice[1]=VOICE_NONE;
    game_sfx[0]=game_sfx[1]=game_meter_event=game_gui_sound=0;
}
#endif
#endif
#endif
#if SFA2_GAME_CORE
extern void Round(void);
#else
static void Round(void){
    /* Clear the same contiguous fields together. Retain move selection,
     * push fractions/ages, meter and both PRNG streams between rounds. */
#define CLEAR_ROUND(first,last) memset((uint8_t *)&game+offsetof(Game,first),0,offsetof(Game,last)-offsetof(Game,first))
    CLEAR_ROUND(projectile,normal_move);
    CLEAR_ROUND(pending_normal,push_fraction);
    CLEAR_ROUND(special_hurt,super);
    memset(game.dizzy,0,sizeof(game)-offsetof(Game,dizzy));
#undef CLEAR_ROUND
    game_cpu_defer=game_super_ko=taunt_used=0;
    memset(&custom_combos,0,sizeof custom_combos);
    memset(game_sfx,0,sizeof game_sfx);memset(game_meter_flash,0,sizeof game_meter_flash);
    game_seconds=99;round_subsecond=60;
    memset(&round_trackers,0,sizeof round_trackers);
#if SFA2_FULL_ROSTER
    memset(gen_countdown,0,sizeof gen_countdown);
#endif
    presentation_mode=presentation_mask=0;
    for(uint8_t i=0;i<2;i++){
        game_display_wins[i]=game.fighter[i].wins;
        memset(&game.fighter[i],0,offsetof(Fighter,wins));
        game.fighter[i].hp=G_MAX_HP;
        game.fighter[i].x=i?160:64;game.fighter[i].face=i;
        /* throw_flags is already zero: read the normal profile's threshold
         * directly, without copying the other fourteen unused bytes. */
        InteractionRead((uint16_t)FighterIdentity(i)*sizeof(InteractionProfile)+offsetof(InteractionProfile,threshold),&game.dizzy_threshold[i],1);
    }
    game.round_delay=0;
    game.motion[0].random=FighterIdentity(0)>=3?0:37;game.motion[1].random=FighterIdentity(1)>=3?0:83;
    game_meter_event=0;
    memset(game.combo_hits,0,sizeof(game.combo_hits));
}
#endif
#if SFA2_GAME_CORE
extern void GameReset(void);
#else
void GameReset(void){game_prefight=0;game_fight_voice=0;FighterSelect();hurt_voice_next[0]=hurt_voice_next[1]=0;game_voice[0]=game_voice[1]=VOICE_NONE;memset(&game,0,sizeof(game));game.random=37;game.damage_random=37;Round();}
#endif
#if SFA2_GAME_CORE
extern void GameReloadFighters(void);
#else
void GameReloadFighters(void){FighterSelect();}
#endif
/* Combat fixtures may reset directly; every user-visible new fight starts here. */
#if SFA2_GAME_CORE
extern void GameStartFight(void);
#else
void GameStartFight(void){GameReset();presentation_mode=1;PresentationBegin(0,0);PresentationBegin(1,0);if(game_campaign)game_prefight=284;}
#endif
CORE_LOCAL void MenuReset(void);
#if SFA2_GAME_CORE
extern void GameBeginMatch(void);
#else
static __attribute__((noinline)) void GameBeginMatch(void){MenuReset();game_menu=3;game_prefight=423;}
#endif
#if SFA2_GAME_CORE
extern uint8_t GameRoundBanner(void);
#else
uint8_t GameRoundBanner(void){
    if(game_menu==2)return 8+game_difficulty+game_title_choice*3;
    if(game_menu==1)return 17+game_select_slot;
    if(game_pause)return 5+game_pause;
    if(!game_menu&&ko_slow)return 5;
    if(game_menu||!game_prefight)return 0;
    uint8_t round=game.fighter[0].wins+game.fighter[1].wins;
    uint16_t elapsed=(round?174:284)-game_prefight;
    if(elapsed<(round?2:131))return 0;
    if(elapsed<(round?144:254))return round<3?round+1:3;
    return 4;
}
#endif
#if SFA2_GAME_CORE
extern void MenuReset(void);
#else
static void MenuReset(void){
    memset(&game,0,sizeof game);game_prefight=game_fight_voice=0;
    game_pause=0;ko_slow=game_super_ko=0;
    memset(game_sfx,0,sizeof game_sfx);memset(game_meter_flash,0,sizeof game_meter_flash);
    presentation_mode=presentation_mask=game_meter_event=0;
    game_voice[0]=game_voice[1]=VOICE_NONE;
}
#endif
#if SFA2_GAME_CORE
extern void GameOpenSelect(void);
#else
void GameOpenSelect(void){game_menu=1;game_select_slot=0;if(!FighterEnabled(game_player))game_player=0;MenuReset();}
#endif
#if SFA2_GAME_CORE
extern void GameOpenTitle(void);
#else
__attribute__((noinline)) void GameOpenTitle(void){game_menu=2;MenuReset();}
#endif
#if SFA2_GAME_CORE
extern void State(Fighter *f,uint8_t state);
#else
static __attribute__((noinline)) void State(Fighter *f,uint8_t state){if(f->state==G_THROW&&state!=G_THROW&&(game.throw_flags&64))game.throw_flags=0;f->state=state;f->age=0;f->hit_done=0;f->air_attack=0;super_frame[f!=game.fighter].flags=0;sequence_age_high[f!=game.fighter]=0;if(state!=G_SUPER)custom_combos.flags&=~(17u<<(f!=game.fighter));if(!((state>=G_HIT&&state<=G_KO)||(state>=G_CROUCH_BLOCK&&state<=G_RISE)))custom_combos.flags&=~(4u<<(f!=game.fighter));if(state!=G_SUPER&&sequence_move[f!=game.fighter]>=96)sequence_move[f!=game.fighter]=0;}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Crouched(Fighter *f);
#else
static uint8_t Crouched(Fighter *f){return f->state>=G_CROUCH&&f->state<=G_CROUCH_BLOCK;}
#endif
#if SFA2_SEQUENCE_EXEC
extern uint8_t Ready(Fighter *f);
#else
static uint8_t Ready(Fighter *f){return f->state==G_IDLE||f->state==G_WALK||f->state==G_CROUCH;}
#endif
#if SFA2_GAME_CORE
extern uint8_t TryTaunt(uint8_t i);
#else
static uint8_t TryTaunt(uint8_t i){
    Fighter *f=&game.fighter[i];uint8_t bit=1<<i;
    if(game.round_delay||game.match_over||!f->hp||f->lift||!Ready(f)||
       ((taunt_used&bit)&&FighterIdentity(i)!=7))return 0;
    taunt_used|=bit;sequence_move[i]=TAUNT_MOVE;
    sequence_action[i].level=SEQUENCE_VOICE_CUE;sequence_action[i].shot=255;sequence_action[i].contacts=1;
    State(f,G_SUPER);return 1;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t ProfileId(uint8_t i);
#else
static uint8_t ProfileId(uint8_t i){
    Fighter *f=&game.fighter[i];
    if(f->state==G_JUMP)return 6+(!game.jump_dx[i]?0:((game.jump_dx[i]>0)!=f->face)?1:2);
    return (f->state==G_TATSU?9:f->state==G_UPPERCUT?3:0)+game.special_strength[i];
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Profiled(Fighter *f);
#else
static uint8_t Profiled(Fighter *f){return f->state==G_JUMP||f->state==G_FIREBALL||f->state==G_UPPERCUT||f->state==G_TATSU;}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Recoiling(uint8_t i);
#else
static uint8_t Recoiling(uint8_t i){return game.fighter[i].state==G_JUMP&&game.reaction[i].profile==4;}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Displaced(uint8_t i);
#else
static uint8_t Displaced(uint8_t i){
    uint8_t s=game.fighter[i].state;
    return s==G_HIT||s==G_BLOCK||s==G_CROUCH_BLOCK||s==G_FALL||s==G_DOWNED||s==G_RISE||s==G_KO||Recoiling(i);
}
#endif
/* One-based grounded anchor; zero keeps the ordinary two-fighter constraint. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t GroundAnchor(void);
#else
static uint8_t GroundAnchor(void){
    for(uint8_t i=0;i<2;i++)if(game.fighter[i].lift&&(game.fighter[i].state==G_FALL||game.fighter[i].state==G_KO)&&!game.fighter[i^1].lift)return (i^1)+1;
    for(uint8_t i=0;i<2;i++)if(Displaced(i)&&!Displaced(i^1)&&!game.fighter[i^1].lift)return (i^1)+1;
    return 0;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t AirAttack(Fighter *f);
#else
static uint8_t AirAttack(Fighter *f){return f->state==G_JUMP&&f->air_attack&&f->air_attack!=255;}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Teleporting(uint8_t i);
#else
static uint8_t Teleporting(uint8_t i){return game.fighter[i].state==G_SUPER&&(super_frame[i].flags&64);}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Invulnerable(Fighter *f);
#else
static uint8_t Invulnerable(Fighter *f){
    if(f->state==G_THROW)return !(game.throw_flags&64)||game.fighter[(f-game.fighter)^1].state==G_THROWN;
    if(f->state==G_THROWN)return 1;
    if(f->state==G_KEN_ROLL)return f->age<=24+12*game.special_strength[f!=game.fighter];
    if(f->state==G_SUPER)return !(super_combat[f-game.fighter].shape.mask&7);
    if(f->state==G_UPPERCUT){
        uint8_t i=f-game.fighter,mask;MotionFrame frame=MotionFrameAt(FighterStyle(i),ProfileId(i),f->age);
        NormalRead(&mask,&motion_shapes[frame.shape].mask,1);return !(mask&7);
    }
    return (f->state==G_FALL&&!f->lift)||f->state==G_DOWNED||f->state==G_RISE;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t IsNormal(Fighter *f);
#else
static uint8_t IsNormal(Fighter *f){return f->state==G_PUNCH||f->state==G_KICK||f->state==G_CROUCH_PUNCH||f->state==G_CROUCH_KICK;}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalId(uint8_t i);
#else
static uint8_t NormalId(uint8_t i){
    Fighter *f=&game.fighter[i];uint8_t id=game.normal_move[i];
    uint8_t base=f->state==G_CROUCH_PUNCH?6:f->state==G_CROUCH_KICK?9:f->state==G_KICK?3:f->state==G_JUMP?12:0;
    uint8_t limit=base==12?12:3,relative=id-base;
    return relative<limit?id:base;
}
#endif
#if SFA2_SEQUENCE_EXEC
extern uint8_t AttackButton(uint16_t edge);
#else
static uint8_t AttackButton(uint16_t edge){
    if(edge&G_B)return 0;
    if(edge&G_Y)return 1;
    if(edge&G_L)return 2;
    if(edge&G_A)return 3;
    if(edge&G_X)return 4;
    if(edge&G_R)return 5;
    return 255;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Cancelable(uint8_t i);
#else
static uint8_t Cancelable(uint8_t i){
    return IsNormal(&game.fighter[i])&&NormalSpecialCancelable(NormalId(i),game.fighter[i].age);
}
#endif
#if SFA2_COMBAT_SUPPORT
extern OriginalNormalEntry FighterFrame(uint8_t i);
#else
static OriginalNormalEntry FighterFrame(uint8_t i){
    Fighter *f=&game.fighter[i];
    return NormalFrameAt(FighterStyle(i),NormalId(i),f->state==G_JUMP?f->air_attack:f->age);
}
#endif
#if SFA2_COMBAT_SUPPORT
extern SuperFrame SequenceCurrent(uint8_t i);
#else
static SuperFrame SequenceCurrent(uint8_t i){
    Fighter *f=&game.fighter[i];uint8_t move=0,age=f->age+1;
    if(f->state==G_SUPER)return super_frame[i];
    if(f->state==G_WALK){move=game.previous[i]&(f->face?G_RIGHT:G_LEFT)?2:1;age=game.tick%SequenceProfileAt(i,move).count+1;}
    else if(Crouched(f)&&f->state!=G_CROUCH_BLOCK){move=3;age=1;}
    else if(f->state==G_IDLE||f->state==G_DIZZY)age=f->age%SequenceProfileAt(i,0).count+1;
    else{
        uint8_t script=f->state==G_BLOCK?0:f->state==G_CROUCH_BLOCK?1:f->state==G_RISE?8:game.reaction[i].script;
        move=51+script;age=f->state==G_HIT?game.hit_age[i]:f->state==G_RISE?30-f->age:f->state==G_KO&&game.reaction[i].phase==5?255:f->state==G_FALL||f->state==G_KO?f->age:1;
        if(script==20&&age)age=(age-1)%12+1;
    }
    return SequenceFrameAt(i,move,age);
}
#endif
#if SFA2_COMBAT_SUPPORT
extern void FighterShape(uint8_t i,NormalShape *shape);
#else
static void FighterShape(uint8_t i,NormalShape *shape){
    Fighter *f=&game.fighter[i];
    if(f->state==G_SUPER||(f->state==G_THROW&&(game.throw_flags&64))){*shape=super_combat[i].shape;return;}
    if(SequenceFighter(i)){SuperFrame f=SequenceCurrent(i);SequenceCombatRead(i,f.combat,shape,sizeof *shape);return;}
    if(game.air_guard[i]||(Recoiling(i)&&!AirAttack(f))||(f->state==G_HIT&&!game.special_hurt[i])){
        ReactionFrame frame=ReactionFrameAt(FighterStyle(i),(game.air_guard[i]||Recoiling(i))?19:game.reaction[i].script,game.air_guard[i]?1:game.hit_age[i]);
        NormalRead(shape,&reaction_shapes[frame.shape],sizeof *shape);return;
    }
    if(f->state==G_FALL||f->state==G_BLOCK||f->state==G_CROUCH_BLOCK){
        ReactionFrame frame=ReactionFrameAt(FighterStyle(i),f->state==G_FALL?game.reaction[i].script:f->state==G_CROUCH_BLOCK?1:0,f->state==G_FALL?f->age:1);
        NormalRead(shape,&reaction_shapes[frame.shape],sizeof *shape);return;
    }
    if(f->state==G_AIR_TATSU){
        AirFrame frame=AirFrameAt(FighterStyle(i),game.special_strength[i],f->age,game.air[i].landing);
        NormalRead(shape,&air_shapes[frame.shape],sizeof *shape);return;
    }
    if(f->state==G_HIT&&game.special_hurt[i]){
        uint8_t kind=game.special_hurt[i]-1,total=kind?24:20;
        uint8_t age=f->age<total?total-f->age:0;if(age>23)age=23;
        uint8_t index=ImpactByte(&special_hurt_frames[kind*24+age]);
        NormalRead(shape,&special_hurt_shapes[index],sizeof *shape);return;
    }
    if(Profiled(f)&&!AirAttack(f)){
        MotionFrame m=MotionFrameAt(FighterStyle(i),ProfileId(i),f->age);
        NormalRead(shape,&motion_shapes[m.shape],sizeof *shape);return;
    }
    uint8_t index=IsNormal(f)||AirAttack(f)?FighterFrame(i).descriptor:NormalNeutralShape(FighterStyle(i),Crouched(f)?1:0);
    NormalRead(shape,&normal_shapes[index],sizeof *shape);
}
#endif
#if SFA2_COMBAT_SUPPORT
extern int16_t CollisionLift(uint8_t i);
#else
static int16_t CollisionLift(uint8_t i){
    Fighter *f=&game.fighter[i];
    if(f->state==G_FALL||Recoiling(i))return (game.reaction[i].height+255)>>8;
    if(f->state==G_AIR_TATSU)return (game.air[i].height+255)>>8;
    if(f->state==G_TATSU||f->state==G_UPPERCUT){
        MotionFrame frame=MotionFrameAt(FighterStyle(i),ProfileId(i),f->age);
        return ((uint16_t)frame.lift*7+((frame.flags>>2)&7)-3)/5;
    }
    return (int16_t)f->lift*7/5;
}
#endif
typedef char CollisionScratchFits[2*sizeof(NormalShape)<=COMBAT_GRAB_OFFSET?1:-1];
#if SFA2_SEQUENCE_EXEC
extern int16_t SourceX(int16_t x);
#else
static __attribute__((noinline)) int16_t SourceX(int16_t x){
    return (x*32+12)/25;
}
#endif
/* C0:ADA5-ADDB averages the mirrored attack and hurt box centers.
 * Store the world position at contact, before knockback changes either actor. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t SparkOverlap(uint8_t target, const OriginalOrigin *a,
        const OriginalBox *attack, const OriginalOrigin *b, const OriginalBox *hurt);
#else
static __attribute__((noinline)) uint8_t SparkOverlap(uint8_t target, const OriginalOrigin *a,
        const OriginalBox *attack, const OriginalOrigin *b, const OriginalBox *hurt){
    int16_t ax=a->x+(a->flip?-attack->dx:attack->dx);
    int16_t bx=b->x+(b->flip?-hurt->dx:hurt->dx);
    int16_t ay=a->y-attack->dy,by=b->y-hurt->dy;
    int16_t dx=ax-bx,dy=ay-by;
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    if(dx>=attack->half_width+hurt->half_width||dy>=attack->half_height+hurt->half_height)return 0;
    /* DF:E7A6 jitter values. Use a cosmetic PRNG to leave combat RNG alone. */
    static const int8_t offsets[16] FLASH={0,0,4,-4,-1,-1,1,1,-2,-2,2,2,-3,-3,3,3};
    uint8_t sample=game.tick*109+89;
    int8_t xoff=(int8_t)BYTE(offsets[sample>>4]);
    int8_t yoff=(int8_t)BYTE(offsets[sample&15]);
    spark_x[target]=((((ax+bx)>>1)+xoff)*25>>5)+4;
    /* The effect OBJ draw pivot adds 40 source pixels after C0:ADD6's
     * -32 bias. Match the fighter descriptor's four-output-pixel anchor. */
    uint16_t height=20-((ay+by)>>1)-yoff;
    spark_height[target]=(height*5)/7-16;
    return 1;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalConnect(uint8_t i);
#else
static uint8_t NormalConnect(uint8_t i){
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    /* This phase finishes before ResolveMelee or row composition uses the
     * same scratch. Sequence readers use [176,181), tables [240,256).
     * Neither scanout nor the audio interrupt touches walk_cache. */
#ifdef __AVR__
    NormalShape *attack=(NormalShape *)(walk_cache+COMBAT_SHAPE_OFFSET);
#else
    NormalShape shapes[2];NormalShape *attack=shapes;
#endif
    NormalShape *hurt=attack+1;
    FighterShape(i,attack);
    if(!(attack->mask&8))return 0;
    FighterShape(i^1,hurt);
    OriginalOrigin aa={SourceX(a->x),-CollisionLift(i),!a->face};
    OriginalOrigin bb={SourceX(b->x),-CollisionLift(i^1),!b->face};
    uint8_t hits=0;
    for(uint8_t slot=0;slot<3;slot++)
        if((hurt->mask&(1<<slot))&&SparkOverlap(i^1,&aa,&attack->boxes[3],&bb,&hurt->boxes[slot])){
            if(!SFA2_FULL_ROSTER)return 1;
            hits|=1<<slot;
        }
    return hits;
}
#endif
/* Original QCF/DP/QCB parsers run before state eligibility, including hitstop.
 * The timeout distribution is original; the random stream is independent. */
#if SFA2_COMMANDS
extern uint8_t MotionSample(Motion *m,OriginalMotion *track,uint8_t dp,uint8_t dir,uint8_t events);
#else
static uint8_t MotionSample(Motion *m,OriginalMotion *track,uint8_t dp,uint8_t dir,uint8_t events){
    uint8_t seed=m->random*109+89,timeout,old=track->step;
    NormalRead(&timeout,&motion_timeouts[seed>>3],1);
    uint8_t result=OriginalMotionStep(track,dp,dir,events,timeout);
    if(track->step>old||(old==2&&result))m->random=seed;
    return result;
}
#endif
/* Normalize the six physical attack bits once for all command parsers. */
#ifdef __AVR__
uint8_t AttackBits(uint16_t v);
uint8_t DirectionBits(uint16_t input,uint8_t face);
#else
static __attribute__((noinline)) uint8_t AttackBits(uint16_t v){
    return (v&3)|((v>>8)&4)|((v>>5)&24)|((v>>6)&32);
}
static __attribute__((noinline)) uint8_t DirectionBits(uint16_t input,uint8_t face){
    uint8_t dir=((input>>1)&8)|((input>>3)&4)|((input>>6)&3);
    return face?(dir&12)|((dir&1)<<1)|((dir&2)>>1):dir;
}
#endif
/* SNES C11206: count matching button edges, then clamp to stored meter. */
#if SFA2_COMMANDS
extern uint8_t SuperLevel(uint8_t i,uint8_t buttons);
#else
static __attribute__((noinline)) uint8_t SuperLevel(uint8_t i,uint8_t buttons){
    uint8_t level=(buttons&1)+((buttons>>1)&1)+((buttons>>2)&1),available=game.super[i]/48;
    return level>available?available:level;
}
#endif
#if SFA2_COMMANDS
extern uint8_t Command(uint8_t i,uint16_t input,uint16_t events);
#else
static uint8_t Command(uint8_t i,uint16_t input,uint16_t events){
    Fighter *f=&game.fighter[i];Motion *m=&game.motion[i];
    uint8_t face=f->x>game.fighter[i^1].x;
    uint8_t dir=DirectionBits(input,face);
    uint8_t attack_bits=AttackBits(events),punches=attack_bits&7;
    uint8_t strength=punches&1?0:punches&2?1:2;
    uint8_t kick_events=attack_bits>>3;
    uint8_t timeout=ImpactByte(&motion_timeouts[m->random>>3]);
    uint8_t qcf=SuperMotionStep(&super_motion[i][0],0,dir,punches|(FighterStyle(i)?kick_events:0),timeout);
    uint8_t qcb=SuperMotionStep(&super_motion[i][1],3,dir,kick_events,timeout);
    uint8_t kind=255,buttons=0;
    if(qcf&&punches){kind=0;buttons=punches;}
    else if((FighterStyle(i)?qcf:qcb)&&kick_events){kind=1;buttons=kick_events;}
    if((input&G_CPU_COMMAND)&&(events&input&(G_L|G_R))){kind=(input&G_R)?1:0;buttons=1;}
    if(kind!=255&&game.super[i]>=48){
        uint8_t level=SuperLevel(i,buttons);
        return G_SUPER|((kind*3+level-1)<<5);
    }
    if((input&G_CPU_COMMAND)&&(events&input&G_X))return G_UPPERCUT;
    if((input&G_CPU_COMMAND)&&(events&input&G_Y))return G_FIREBALL;
    if(MotionSample(m,&m->dp,1,dir,punches))return G_UPPERCUT|(strength<<5);
    if(MotionSample(m,&m->qcf,0,dir,punches))return G_FIREBALL|(strength<<5);
    uint8_t kicks=kick_events;
    strength=kicks&1?0:kicks&2?1:2;
    if(MotionSample(m,&game.qcb[i],2,dir,kicks|(FighterStyle(i)?punches:0))){
        if(FighterStyle(i)&&punches)return G_KEN_ROLL|((punches&1?0:punches&2?1:2)<<5);
        return G_TATSU|(strength<<5);
    }
    return 0;
}
#endif
#if SFA2_SEQUENCE_EXEC
extern void GainSuper(uint8_t i,uint8_t amount);
#else
static void GainSuper(uint8_t i,uint8_t amount){
    if(custom_combos.timer[i]||!game.fighter[i^1].hp)return;
    uint8_t old=game.super[i]/48;
    uint16_t value=game.super[i]+amount;game.super[i]=value>G_MAX_SUPER?G_MAX_SUPER:value;
    if(game.super[i]/48>old){game_meter_event|=1<<i;game_meter_flash[i]=32;}
}
#endif
/* Both contact paths supply recovered impact data; no fallback hit profile. */
#if SFA2_HIT_RESOLUTION
extern void Strike(uint8_t target,uint8_t face,uint8_t damage,uint8_t chip,uint8_t level,uint16_t input,const NormalImpact *normal,uint8_t special,uint8_t launch);
#else
static void Strike(uint8_t target,uint8_t face,uint8_t damage,uint8_t chip,uint8_t level,uint16_t input,const NormalImpact *normal,uint8_t special,uint8_t launch){
    Fighter *b=&game.fighter[target];
    Fighter *attacker=&game.fighter[target^1];
    uint16_t away=face?G_LEFT:G_RIGHT;
    uint8_t air_block=b->state==G_JUMP&&b->lift&&(!b->air_attack||b->air_attack==255)&&
        (level==3||attacker->lift)&&!(launch&128)&&
        (input&away)&&!(input&(away==G_LEFT?G_RIGHT:G_LEFT));
    uint8_t crouching=Crouched(b);
    uint8_t blocked=!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
        (level!=1||(input&G_DOWN))&&(level!=2||!(input&G_DOWN))&&
        (input&away)&&!(input&(away==G_LEFT?G_RIGHT:G_LEFT));
    blocked|=air_block;
    uint8_t sound_strength=normal->strength;if(sound_strength>2)sound_strength=2;
    game_sfx[target]=SFX_SPARK|(blocked?SFX_BLOCK_LIGHT+sound_strength:SFX_HIT_LIGHT+sound_strength+(sound_strength==2&&(game.tick&1)));
    uint8_t fall=!blocked&&(level==4||normal->reaction==4||(special&&(normal->reaction==7||normal->reaction==11||normal->reaction==12||normal->reaction==19))||b->lift||b->state==G_JUMP);
    if(!blocked){
        /* C0:A768-A792: accumulate attack byte 8, expire after 210 updates.
         * C0:AB69 converts the threshold-crossing contact into a knockdown. */
        uint16_t dizzy=(b->state==G_DIZZY?0:game.dizzy[target])+normal->dizzy;
        game.dizzy[target]=dizzy>255?255:dizzy;game.dizzy_timer[target]=210;
        if(dizzy>=game.dizzy_threshold[target]){
            game.dizzy_pending|=1<<target;game.dizzy[target]=game.dizzy_timer[target]=0;fall=1;
        }
    }
    /* C0:A3E0-A409: recoil direction is independent of guard facing. */
    if(!blocked&&attacker->state==G_SUPER){
        uint8_t flags=super_frame[target^1].flags;
        if(flags&8)face=attacker->x>=b->x;
        else if(flags&4)face^=1;
    }
    if(fall){
        int32_t height=b->state==G_FALL?game.reaction[target].height:b->state==G_AIR_TATSU?game.air[target].height:(int32_t)CollisionLift(target)*256;
        uint8_t reaction=normal->reaction;
        uint8_t forced=(game.dizzy_pending&(1<<target))|| (reaction==11?0:!b->lift||reaction==4||(special&&(launch&64)));
        ReactionInit(&game.reaction[target],height,special?launch&63:reaction==4?7:0,face,forced,reaction);
    }
#if SFA2_FULL_ROSTER
    /* Shitenshu attaches the countdown only on an unguarded melee hit. */
    if(!blocked&&special&&level!=3&&attacker->state==G_SUPER&&
       sequence_move[target^1]>=45&&sequence_move[target^1]<=47&&FighterIdentity(target^1)==5){
        gen_countdown[target].timer=60;
        gen_countdown[target].pulses=((sequence_move[target^1]-44)<<4)|9;
    }
#endif
    if(blocked)damage=chip;
    /* C0:AAA2-AAEB: attack byte 15, halved on guard; victim gets 3 on hit.
     * C0:A64A awards meter before applying this contact's damage. */
    uint8_t gain=normal->meter;
    GainSuper(target^1,blocked?gain>>1:gain);GainSuper(target,blocked?0:3);
    b->hp=b->hp>damage?b->hp-damage:0;
    if(!b->hp){
        if(level==3?(shot_super&(1<<(target^1))):attacker->state==G_SUPER&&Charged(target^1))SuperKO(target^1);
        Voice(target,VOICE_DEFEAT);
        if(!fall)ReactionInit(&game.reaction[target],(int32_t)CollisionLift(target)*256,0,face,1,7);
        game.reaction[target].forced=1;fall=1;
    }
    else if(!blocked&&damage){
        Voice(target,VOICE_HIT1+hurt_voice_next[target]);
        if(++hurt_voice_next[target]==3)hurt_voice_next[target]=0;
    }
    int16_t pushed=b->x+((special||air_block)?0:(face?-4:4));
    b->x=Clamp(pushed);
    if(!fall&&!air_block)b->lift=0;
    /* At a wall, transfer the blocked displacement back to the melee attacker.
     * Projectile impacts must not move their distant owner. level 3 is a shot. */
    if(level!=3){
        Fighter *a=&game.fighter[target^1];
        a->x=Clamp(a->x-(pushed-b->x));
    }
    uint8_t pause=normal->pause;
    if(game.hitstop<pause)game.hitstop=pause;
    uint8_t recovery=special?ImpactByte(&special_recovery[normal->strength])-blocked:NormalRecovery(*normal,blocked);
    game.air_guard[target]=air_block&&b->hp?23:0;
    if(game.air_guard[target]){
        int32_t h=Recoiling(target)?game.reaction[target].height:AirBegin(b->age,ProfileId(target)-6,b->face,0).height;
        game.reaction[target]=(ReactionMotion){h,222,face?-875:875,4096,4,0,0,19};
        b->air_attack=0;
    }
    if(!air_block||!b->hp){
        State(b,b->hp?(fall?G_FALL:blocked?(input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK):G_HIT):G_KO);
        b->age=fall?1:recovery;
    }
    if(b->state==G_HIT){
        game.reaction[target].script=10+(crouching?6:normal->reaction==2?3:0)+sound_strength;
        game.hit_age[target]=1;
    }
    if(!blocked&&game.combo_hits[target]<31)game.combo_hits[target]++;
    if(blocked)game.special_contacts[target]=0;
    else if(level!=3&&game.special_contacts[target]<255)game.special_contacts[target]++;
    if(fall&&game.juggle_hits[target]<255)game.juggle_hits[target]++;
    if(fall)game.jump_dx[target]=face?-2:2;
    game.knockdown_ticks[target]=0;
    game.special_push[target]=special&&!fall&&!air_block?(normal->strength+1)|(face?128:0)|(level==3?64:0):0;
    game.push_fraction[target]=16;game.push_age[target]=blocked?1:0;
    game.special_hurt[target]=special&&!blocked&&normal->reaction==9?(normal->strength==3?2:1):0;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t Connect(uint8_t i);
#else
static uint8_t Connect(uint8_t i){
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    if(game.round_delay||game.match_over||!a->hp||!b->hp||Invulnerable(b))return 0;
    if(a->state==G_SUPER){
        SuperCombat *c=&super_combat[i];NormalImpact *v=&c->impact.impact;
        if(!v->contact){a->hit_done&=128;return 0;}
        if(game.juggle_hits[i^1]>c->juggle||game.special_contacts[i^1]>c->impact.limit)return 0;
        if((a->hit_done&128)&&(a->hit_done&127)==v->contact)return 0;
        return NormalConnect(i);
    }
    if(IsNormal(a)||AirAttack(a)){
        uint8_t descriptor=FighterFrame(i).descriptor;
        if(game.juggle_hits[i^1]>ImpactByte(&normal_juggle[descriptor])||
           game.special_contacts[i^1]>ImpactByte(&normal_contact_limits[descriptor]))return 0;
        NormalImpact v=NormalImpactAt(FighterStyle(i),NormalId(i),a->state==G_JUMP?a->air_attack:a->age);
        if(!v.contact){a->hit_done&=128;return 0;}
        if((a->hit_done&128)&&(a->hit_done&127)==v.contact)return 0;
        return NormalConnect(i);
    }
    if(a->state==G_UPPERCUT||a->state==G_TATSU||a->state==G_AIR_TATSU){
        SpecialImpact v=a->state==G_AIR_TATSU?SpecialImpactId(AirFrameAt(FighterStyle(i),game.special_strength[i],a->age,game.air[i].landing).impact):SpecialImpactAt(FighterStyle(i),ProfileId(i),a->age);
        if(game.juggle_hits[i^1])return 0; /* Ordinary special descriptors: allowance 0. */
        if(!v.impact.contact){a->hit_done&=128;return 0;}
        if((a->hit_done&128)&&(a->hit_done&127)==v.impact.contact)return 0;
        if(game.special_contacts[i^1]>v.limit)return 0;
        return NormalConnect(i);
    }
    /* Every attack above uses recovered collision records. */
    return 0;
}
#endif

/* Shared sequence engine; human motions and CPU commands select the same records. */
#if SFA2_COMMANDS
extern void ChargeHold(OriginalMotion *m,uint8_t held);
#else
static void ChargeHold(OriginalMotion *m,uint8_t held){
    if(held){
        if(!m->step&&custom_combos.timer[(uintptr_t)m>=(uintptr_t)&game.motion[1]])m->step=55;
        if(m->step<60)m->step++;m->timer=12;
    }else if(m->step<60)m->step=m->timer=0;
    else if(m->timer)m->timer--;else m->step=0;
}
#endif
#if SFA2_COMMANDS
extern uint8_t WarpCommand(OriginalMotion *motion, uint8_t *direction, uint8_t dir,uint8_t p,uint8_t k);
#else
static __attribute__((noinline)) uint8_t WarpCommand(OriginalMotion *motion, uint8_t *direction, uint8_t dir,uint8_t p,uint8_t k){
    if(!motion->step){if(dir==1)*direction|=128;else if(dir==2)*direction&=127;}
    uint8_t reverse=*direction&128,dpdir=reverse?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
    if(OriginalMotionStep(motion,1,dpdir,p|k,17)&&((p&(p-1))||(k&(k-1))))return (k?80:78)+!!reverse;
    return 255;
}
#endif
#if SFA2_COMMANDS
extern uint8_t ChargeCommand(uint8_t i,uint8_t identity,uint8_t dir,uint8_t punch,uint8_t kick,uint8_t pressed_kick);
#else
static uint8_t ChargeCommand(uint8_t i,uint8_t identity,uint8_t dir,uint8_t punch,uint8_t kick,uint8_t pressed_kick){
    Motion *m=&game.motion[i];uint8_t buttons=punch|kick;
    uint8_t strength=buttons&1?0:buttons&2?1:2;
    if(identity==8){
        uint8_t warp=WarpCommand(&game.qcb[i],&m->random,dir,punch,kick);
        if(warp!=255)return warp;
    }
    ChargeHold(&m->qcf,dir&1);ChargeHold(&m->dp,dir&4);
    OriginalMotion *horizontal=&super_motion[i][0],*vertical=&super_motion[i][1];
    if(horizontal->timer&&!--horizontal->timer)horizontal->step=0;
    if(vertical->timer&&!--vertical->timer)vertical->step=0;
    if(m->qcf.step>=60){
        if(!horizontal->step&&(dir&2)){horizontal->step=1;horizontal->timer=16;}
        else if(horizontal->step==1&&(dir&1)){horizontal->step=2;horizontal->timer=16;}
        else if(horizontal->step==2&&(dir&2)&&!(dir&8)&&buttons&&game.super[i]>=48&&(identity==3||identity==8||kick)){
            uint8_t level=SuperLevel(i,buttons);
            horizontal->step=0;m->qcf.step=0;
            return (identity==8?(punch?42:45):identity==3?(punch?42:48):45)+level-1;
        }
    }
    if(m->dp.step>=60){
        if(!vertical->step&&(dir&6)==6){vertical->step=1;vertical->timer=16;}
        else if(vertical->step==1&&(dir&5)==5){vertical->step=2;vertical->timer=16;}
        else if(identity!=8&&vertical->step==2&&(dir&10)==10&&kick&&game.super[i]>=48){
            uint8_t level=SuperLevel(i,kick);
            vertical->step=0;m->dp.step=0;return (identity==3?45:48)+level-1;
        }
        if((dir&8)&&(kick||(identity==8&&punch))){m->dp.step=0;return (identity==8&&punch?39:36)+strength;}
    }
    if(identity==3||identity==8){if(m->qcf.step>=60&&(dir&2)&&(punch||(identity==8&&kick))){m->qcf.step=0;return (punch?30:33)+strength;}return 255;}
    /* Chun-Li's half circles, repeated kicks, and double-QCF Kikosho. */
    OriginalMotion *half=&game.qcb[i];
    if(half->timer&&!--half->timer)half->step=0;
    if(!half->step&&(dir==1||dir==2)){half->step=dir==1?1:9;half->timer=17;}
    uint8_t reverse=half->step>=8,step=half->step&7;
    uint8_t wanted=step==1?(reverse?6:5):step==2?4:step==3?(reverse?5:6):(reverse?1:2);
    if(step&&step<5&&dir==wanted){half->step++;half->timer=17;step++;}
    if(step==5&&((reverse&&kick)||(!reverse&&punch))){half->step=0;return (reverse?39:30)+strength;}
    /* These legacy normal queues are unused by the sequence engine. */
    if(game.pending_special[i]&&!--game.pending_special[i])game.pending_normal[i]=0;
    uint8_t superstep=game.pending_normal[i];
    uint8_t need=superstep%3==0?4:superstep%3==1?6:2;
    if(superstep<6&&dir==need){game.pending_normal[i]=++superstep;game.pending_special[i]=17;}
    if(superstep==6&&punch&&game.super[i]>=48){
        uint8_t level=SuperLevel(i,punch);
        game.pending_normal[i]=0;return 42+level-1;
    }
    if((m->random&31))m->random--;else m->random=0;
    if(kick&pressed_kick){m->random=(m->random&224)+32+24;if((m->random>>5)>=5){m->random=0;return 33+strength;}}
    return 255;
}
#endif
#if SFA2_COMMANDS
extern uint8_t CircleStep(OriginalMotion *m,uint8_t dir);
#else
static uint8_t CircleStep(OriginalMotion *m,uint8_t dir){
    if(m->timer&&!--m->timer)m->step=0;
    uint8_t bit=dir==2?1:dir==4?2:dir==1?4:dir==8?8:0;
    uint8_t n=dir==2?0:dir==4?1:dir==1?2:3;
    if(bit&&(!m->step||((m->step>>5)&3)!=n)){
        uint8_t mask=(m->step&15)|bit,done=m->step&144;
        if(mask==15){done=done?128:16;mask=0;}
        m->step=done|mask|(n<<5);m->timer=17;
    }
    return m->step&128?2:m->step&16?1:0;
}
#endif
/* C60F67: initialize a 32-update charge, then release a complete chord.
 * C61C9C checks triples before pairs; C61D60 fixes the duration tier at zero. */
#if SFA2_COMMANDS
extern const uint16_t buttons[6] FLASH;
#else
static const uint8_t half_path[5] FLASH={2,6,4,5,1};
static const uint16_t buttons[6] FLASH={G_B,G_Y,G_L,G_A,G_X,G_R};
#endif
#if SFA2_COMMANDS
extern uint8_t HornCommand(uint8_t i,uint16_t input);
#else
static __attribute__((noinline)) uint8_t HornCommand(uint8_t i,uint16_t input){

    uint8_t charged=0,held=0;
    for(uint8_t n=0;n<6;n++){
#ifdef __AVR__
        uint16_t button=pgm_read_word(&buttons[n]);
#else
        uint16_t button=buttons[n];
#endif
        uint8_t *counter=&command_motion[i].horn[n];
        if(*counter>=33)charged|=1<<n;
        if(input&button){held|=1<<n;if(*counter<33)(*counter)++;}else *counter=0;
    }
    for(uint8_t n=0;n<8;n++){
        static const uint8_t chords[4] FLASH={7,3,5,6};
        uint8_t chord=BYTE(chords[n&3])<<(n>=4?3:0);
        if((charged&chord)==chord&&(held&chord)!=chord)return (n&3)?32+(n&3):72;
    }
    return 255;
}
#endif
#if SFA2_COMMANDS
extern uint8_t NextCommand(uint8_t i,uint16_t input,uint16_t events,uint8_t dir);
#else
#if !SFA2_ASM_SEQUENCE_DISPATCH
static
#endif
__attribute__((noinline)) uint8_t NextCommand(uint8_t i,uint16_t input,uint16_t events,uint8_t dir){
    uint8_t id=FighterIdentity(i),bits=AttackBits(events),p=bits&7,k=bits>>3,b=p|k;
    uint8_t strength=b&1?0:b&2?1:2,level=SuperLevel(i,b);
    Motion *m=&game.motion[i];Fighter *f=&game.fighter[i];
    uint8_t horn=id==9?HornCommand(i,input):255;
    if(id==12){
        if(SuperMotionStep(&super_motion[i][0],0,dir,b,17)&&level)return (p?42:45)+level-1;
        OriginalMotion *half=&super_motion[i][1];
        if(half->timer&&!--half->timer)half->step=0;

        if(half->step<5&&dir==BYTE(half_path[half->step])){half->step++;half->timer=17;}
        if(half->step==5&&b){half->step=0;return (p?33:36)+strength;}
        uint8_t warp=WarpCommand(&m->dp,&m->random,dir,p,k);
        if(warp!=255)return warp;
        if(OriginalMotionStep(&m->qcf,0,dir,p,17))return 30+strength;
        return 255;
    }
    if(id==10){
        OriginalMotion *d=&command_motion[i].demon,*h=&super_motion[i][1];
        if(d->timer&&!--d->timer)d->step=0;
        uint8_t event=d->step<2?(events&input&G_B)!=0:d->step==2?(dir&2)!=0:d->step==3?(events&input&G_A)!=0:(events&input&G_L)!=0;
        if(event){d->timer=24;if(++d->step==5){d->step=0;if(game.super[i]>=144)return 82;}}
        if(h->timer&&!--h->timer)h->step=0;

        if(h->step<10&&dir==BYTE(half_path[h->step%5])){h->step++;h->timer=17;}
        if(h->step>=5&&p){uint8_t two=h->step==10;h->step=0;if(two&&level)return 42+level-1;return 33+strength;}
        if(SuperMotionStep(&super_motion[i][0],0,dir,p,17)&&level)return (f->lift?48:45)+level-1;
        if(!m->dp.step){if(dir==1)m->random|=128;else if(dir==2)m->random&=127;}
        uint8_t reverse=m->random&128,dpdir=reverse?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
        if(OriginalMotionStep(&m->dp,1,dpdir,b,17)){
            if((p&(p-1))||(k&(k-1)))return (k?80:78)+!!reverse;
            if(p&&!reverse)return 36+strength;
        }
        if(OriginalMotionStep(&game.qcb[i],2,dir,b,17))return (p?87:f->lift?75:39)+strength;
        if(OriginalMotionStep(&m->qcf,0,dir,p,17))return (f->lift?72:dir&8?84:30)+strength;
        return 255;
    }
    uint8_t circles=CircleStep(&game.qcb[i],dir);
    if(SuperMotionStep(&super_motion[i][1],0,dir,id==9?b:k,17)&&level)return (id==9&&k?48:45)+level-1;
    if(circles&&b){
        game.qcb[i].step=game.qcb[i].timer=0;
        if(id==11&&circles==2&&p&&level)return 42+level-1;
        return (id==9?(p?36:39):(p?30:33))+strength;
    }
    if(id==11){
        if((p&(p-1))||(k&(k-1)))return k?39:36;
        if(OriginalMotionStep(&m->dp,1,dir,p,17))return 72+strength;
    }else{
        ChargeHold(&m->qcf,dir&1);OriginalMotion *s=&super_motion[i][0];
        if(s->timer&&!--s->timer)s->step=0;
        if(m->qcf.step>=60&&dir==2&&!s->step){s->step=1;s->timer=17;}
        if(s->step==1&&dir==1)s->step=2;
        if(s->step==2&&dir==2)s->step=3;
        if(s->step==3&&p&&level){s->step=0;m->qcf.step=0;return 42+level-1;}
        if(horn!=255)return horn;
        if(m->qcf.step>=60&&dir==2&&p){m->qcf.step=0;return 30+strength;}
    }
    return 255;
}
#endif
#if SFA2_COMMANDS
extern uint8_t FinalCommand(uint8_t i,uint8_t id,uint8_t dir,uint8_t p,uint8_t k);
#else
static __attribute__((noinline)) uint8_t FinalCommand(uint8_t i,uint8_t id,uint8_t dir,uint8_t p,uint8_t k){
    /* QCF, DP, QCB, double QCF and double QCB, punch/kick columns.
     * Animation, collision and impact data remain in each fighter's SPI bank. */
    static const uint8_t moves[][10] FLASH={
        {255,30,255,33,255,255,45,42,255,255},
#if SFA2_FULL_ROSTER
        {255,39,33,255,36,255,45,48,42,255},
#endif
        {30,255,36,255,255,39,42,48,255,45},
#if SFA2_FULL_ROSTER
        {30,255,255,39,255,255,42,255,255,255},
        {30,255,255,39,33,36,255,42,45,255}
#endif
    };
    uint8_t row=SFA2_FULL_ROSTER?id-13:id==15;
    uint8_t b=p|k,strength=b&1?0:b&2?1:2,level=SuperLevel(i,b);
    if(id==13){
        /* BF:F2D2/F2DA: independent button counters, six press/release
         * edges, with 15/12/9-update timeouts. C6197C gives a 24-tick latch.
         * Adon has no QCB move; its tracker holds the finisher latch. */
        OriginalMotion *latch=&game.qcb[i];
        if(latch->timer)latch->timer--;else latch->step=0;
        uint8_t bits=p|(k<<3);
        for(uint8_t n=0;n<6;n++){
            uint8_t v=command_motion[i].horn[n];
            if(bits&(1<<n)){
                uint8_t count=v>>4;
                command_motion[i].horn[n]=((count<5?count+1:5)<<4)+15-3*(n%3);
                if(count==5){
                    if(game.fighter[i].state==G_SUPER&&sequence_move[i]==47){latch->step=1+(n>=3);latch->timer=24;}
                    break;
                }
            }else if(v&15)command_motion[i].horn[n]=(v&15)==1?0:v-1;
        }
        if(game.fighter[i].state==G_SUPER&&sequence_move[i]==47&&latch->step&&(super_frame[i].flags&16)){
            uint8_t move=71+latch->step;latch->step=latch->timer=0;return move;
        }
    }
    if(SFA2_FULL_ROSTER&&id==17&&game.fighter[i].state==G_SUPER&&
       ((sequence_move[i]>=30&&sequence_move[i]<=32)||(sequence_move[i]>=87&&sequence_move[i]<=89)))
        return OriginalMotionStep(&game.motion[i].qcf,0,dir,p,17)?30+strength:255;
    uint8_t kind=255;
    if(SuperMotionStep(&super_motion[i][0],id==13?2:0,dir,b,17))kind=6;
    if(id!=13&&SuperMotionStep(&super_motion[i][1],1,dir,b,17))kind=8;
    if(kind!=255&&level){uint8_t move=BYTE(moves[row][kind+!p]);if(move!=255)return move+level-1;}
    OriginalMotion *extra=id==13?&super_motion[i][1]:&command_motion[i].demon;
    if(SFA2_FULL_ROSTER&&id==16){
        uint8_t circles=CircleStep(extra,dir);
        if(circles&&b){extra->step=extra->timer=0;if(circles==2&&p&&level)return 45+level-1;return (p?33:36)+strength;}
    }else if(id==13||(SFA2_FULL_ROSTER&&id==14)){

        uint8_t d=SFA2_FULL_ROSTER&&id==14?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
        if(extra->timer&&!--extra->timer)extra->step=0;
        if(extra->step<5&&d==BYTE(half_path[extra->step])){extra->step++;extra->timer=17;}
        if(extra->step==5&&(!SFA2_FULL_ROSTER||id==13?k:p)){extra->step=0;return (!SFA2_FULL_ROSTER||id==13?36:30)+strength;}
    }
    if(SFA2_FULL_ROSTER&&id==17&&p==7)return 72;
    if(OriginalMotionStep(&game.motion[i].dp,1,dir,b,17))kind=2;
    else if(id!=13&&OriginalMotionStep(&game.qcb[i],2,dir,b,17))kind=4;
    else if(OriginalMotionStep(&game.motion[i].qcf,0,dir,b,17))kind=0;
    else return 255;
    uint8_t move=BYTE(moves[row][kind+!p]);return move==255?255:move+strength;
}
#endif
#if SFA2_COMMANDS
extern uint8_t SequenceCommandFallback(uint8_t i,uint16_t input,uint16_t events);
uint8_t SequenceCommand(uint8_t i,uint16_t input,uint16_t events);
#else
#if SFA2_ASM_SEQUENCE_DISPATCH
uint8_t SequenceCommand(uint8_t i,uint16_t input,uint16_t events);
__attribute__((noinline)) uint8_t SequenceCommandFallback(uint8_t i,uint16_t input,uint16_t events){
#else
static __attribute__((noinline)) uint8_t SequenceCommand(uint8_t i,uint16_t input,uint16_t events){
#endif
    uint8_t face=game.fighter[i].x>game.fighter[i^1].x;
    uint8_t dir=DirectionBits(input,face);
    uint8_t bits=AttackBits(events),punch=bits&7,kick=bits>>3,buttons=punch|kick;
    uint8_t identity=FighterIdentity(i);
    if(identity>=13)return FinalCommand(i,identity,dir,punch,kick);
#if !SFA2_ASM_SEQUENCE_DISPATCH
    if(identity>=9)return NextCommand(i,input,events,dir);
#endif
    if(identity==3||identity==4||identity==8)return ChargeCommand(i,identity,dir,punch,kick,AttackBits(input)>>3);
    if(identity>=5){
        uint8_t strength=buttons&1?0:buttons&2?1:2;
        uint8_t qcf=SuperMotionStep(&super_motion[i][0],0,dir,buttons,17);
        uint8_t qcb=SuperMotionStep(&super_motion[i][1],1,dir,(SFA2_FULL_ROSTER&&identity==5)?punch:0,17);
        if((qcf||qcb)&&game.super[i]>=48){
            uint8_t level=SuperLevel(i,buttons);
            if(!SFA2_FULL_ROSTER||identity!=5||punch)return (qcb||kick?45:42)+level-1;
        }
        if((SFA2_FULL_ROSTER&&identity==5)){
            Motion *m=&game.motion[i];
            if(m->random&31)m->random--;else m->random=0;
            uint8_t held=AttackBits(input)&7;
            if(punch&held){m->random=(m->random&224)+32+24;if((m->random>>5)>=5){m->random=0;return 30+strength;}}
            if(MotionSample(m,&m->dp,1,dir,kick))return 33+strength;
            return 255;
        }
        if(identity==7&&MotionSample(&game.motion[i],&game.motion[i].dp,1,dir,punch))return 33+strength;
        if(MotionSample(&game.motion[i],&game.qcb[i],2,dir,buttons))return (identity==7?36:punch?36:39)+strength;
        if(MotionSample(&game.motion[i],&game.motion[i].qcf,0,dir,buttons)){
            if(identity==6)return (punch?30:33)+strength;
            if(punch)return 30+strength;
        }
        return 255;
    }
    uint8_t timeout=ImpactByte(&motion_timeouts[game.motion[i].random>>3]);
    uint8_t qcf=SuperMotionStep(&super_motion[i][0],0,dir,buttons,timeout);
    uint8_t qcb=SuperMotionStep(&super_motion[i][1],1,dir,kick,timeout);
    if((qcf||qcb)&&game.super[i]>=48){
        uint8_t level=SuperLevel(i,buttons);
        return (qcb?48:punch?42:45)+level-1;
    }
    uint8_t strength=buttons&1?0:buttons&2?1:2;
    if(MotionSample(&game.motion[i],&game.motion[i].dp,1,dir,buttons))return (punch?36:39)+strength;
    if(MotionSample(&game.motion[i],&game.motion[i].qcf,0,dir,buttons))return (punch?30:33)+strength;
    return 255;
}
#endif
#if SFA2_SEQUENCE_EXEC
extern void SequenceControl(uint8_t i,uint16_t input,uint16_t edge,uint16_t events);
#else
static __attribute__((noinline)) void SequenceControl(uint8_t i,uint16_t input,uint16_t edge,uint16_t events){
    Fighter *f=&game.fighter[i];
    uint8_t jumping=f->state==G_SUPER&&(sequence_move[i]==4||sequence_move[i]==5);
    uint8_t command=i&&game_mode!=1?255:SequenceCommand(i,input,events);
    if(command==255&&jumping&&f->lift&&!f->air_attack&&!(input&G_CPU_COMMAND)){
        uint8_t button=AttackButton(edge);
        if(button!=255){
            game.normal_move[i]=18+(sequence_move[i]-4)*6+button;
            f->air_attack=13;sequence_action[i].level=2;
            game.special_contacts[i^1]=0;GainSuper(i,button%3);
        }
    }
    uint8_t identity=FighterIdentity(i);
    if(identity>=9&&game.pending_normal[i]){
        if(Ready(f)&&command==255)command=game.pending_special[i]-1;
        if(Ready(f)||!--game.pending_normal[i])game.pending_normal[i]=game.pending_special[i]=0;
    }
    uint8_t rapid=(identity==4&&command>=33&&command<=35)||((SFA2_FULL_ROSTER&&identity==5)&&command>=30&&command<=32);
    uint8_t air=identity==10&&f->lift&&jumping;
    uint8_t hyakki=identity==10&&f->state==G_SUPER&&sequence_move[i]>=84&&sequence_move[i]<=86&&(super_frame[i].flags&16)&&(events&(G_B|G_Y|G_L|G_A|G_X|G_R));
    if(hyakki){command=((events&(G_B|G_Y|G_L))?90:93)+sequence_move[i]-84;air=1;}
    if(identity==13&&f->state==G_SUPER&&sequence_move[i]==47&&(command==72||command==73))air=hyakki=1;
    if(identity==15){
        uint8_t move=sequence_move[i];
        if(f->state==G_SUPER&&((move>=30&&move<=32)||(move>=72&&move<=74))&&(super_frame[i].flags&16)){
            uint16_t button=move%3==0?G_B:move%3==1?G_Y:G_L;
            if(edge&button)command_motion[i].horn[2]=1;
            if(command_motion[i].horn[2]&&(super_frame[i].flags&128)){
                command=move+(move<33?42:3);command_motion[i].horn[2]=0;air=hyakki=1;
            }
        }else command_motion[i].horn[2]=0;
    }
#if SFA2_FULL_ROSTER
    if(identity==17){
        uint8_t move=sequence_move[i];
        if(f->state==G_SUPER&&((move>=30&&move<=32)||(move>=87&&move<=89))){
            /* Original +01FC latches a completed QCF+P until +1F bit 4. */
            if(command>=30&&command<=32)command_motion[i].horn[2]=1;
            if(command_motion[i].horn[2]&&(super_frame[i].flags&16)){
                command=move+(move<33?57:3);command_motion[i].horn[2]=0;air=hyakki=1;
            }
        }else command_motion[i].horn[2]=0;
    }
#endif
    if(SFA2_FULL_ROSTER&&identity==17&&f->state==G_SUPER&&((sequence_move[i]>=33&&sequence_move[i]<=41)||(sequence_move[i]>=72&&sequence_move[i]<=74))&&(super_frame[i].flags&16)&&(events&(sequence_move[i]>=39&&sequence_move[i]<=41?(G_A|G_X|G_R):(G_B|G_Y|G_L)))){
        command=sequence_move[i]+(sequence_move[i]>=72?12:42);air=hyakki=1;
    }
    uint8_t demon=identity==10&&command==82&&f->state==G_SUPER&&sequence_move[i]>=6&&sequence_move[i]<18;
    if(identity!=10&&identity>=9&&command!=255&&jumping){
        game.pending_special[i]=command+1;game.pending_normal[i]=10;return;
    }
    if(!Ready(f)&&!air&&!demon&&!(rapid&&f->state==G_SUPER&&sequence_move[i]>=6&&sequence_move[i]<18))return;
    if(air&&!hyakki&&!(command>=48&&command<=50)&&!(command>=72&&command<=77))return;
    uint8_t move=255,button=AttackButton(edge),strength=game.random%3;
    if(input&G_CPU_COMMAND){
        if(edge&G_Y)move=30+strength;
        if(edge&G_A)move=33+strength;
        if(edge&G_X)move=36+strength;
        if(edge&G_B)move=39+strength;
        if((edge&(G_L|G_R))&&game.super[i]>=48){move=42+(game.random%3)*3;}
    }else if(command!=255)move=command;
    else if(input&G_UP){
        if(i&&game_mode!=1)move=18+game.random%12;
        else {move=4+!!(input&(G_LEFT|G_RIGHT));game.jump_dx[i]=(input&(f->face?G_RIGHT:G_LEFT))?-1:1;}
    }
    else if(button!=255)move=6+button+((input&G_DOWN)?6:0);
    if(move!=255){
        SequenceAction a=SequenceActionAt(i,move);
        if((a.shot!=255&&game.projectile[i].active)||game.super[i]<a.cost)return;
        sequence_action[i].level=a.level|(a.cost?32:0)|((identity==10&&hyakki&&(events&(G_B|G_Y|G_L))&&(events&(G_A|G_X|G_R)))?64:0);sequence_action[i].shot=a.shot;sequence_action[i].contacts=a.contacts;
        game.super[i]-=a.cost;if(a.cost)game_sfx[i]=SFX_SUPER_CHARGE;
        sequence_air_bias[i]=air?(int16_t)f->lift-SequenceFrameAt(i,move,1).lift:0;
        sequence_move[i]=move;game.special_contacts[i^1]=0;State(f,G_SUPER);
        GainSuper(i,a.gain);
        if(a.voice!=VOICE_NONE)Voice(i,a.voice);
    }else{
        uint8_t state=input&G_DOWN?G_CROUCH:(input&(G_LEFT|G_RIGHT))?G_WALK:G_IDLE;
        if(f->state!=state)State(f,state);
    }
}
#endif
/* An air move entered higher than its capture rejoins the descending jump.
 * This height adaptation is provisional; the source move timeline stays intact. */
#if SFA2_SEQUENCE_EXEC
extern void SequenceFinish(uint8_t i);
#else
static __attribute__((noinline)) void SequenceFinish(uint8_t i){
    Fighter *f=&game.fighter[i];
    if(sequence_air_bias[i]>0&&f->lift){
        uint16_t count=SequenceProfileAt(i,4).count,age=count/2;
        while(age<count&&SequenceFrameAt(i,4,age).lift>f->lift)age++;
        sequence_move[i]=4;State(f,G_SUPER);f->age=age;
        sequence_action[i].level=0;sequence_action[i].shot=255;
    }else{f->lift=0;State(f,G_IDLE);}
    sequence_air_bias[i]=0;
}
#endif
/* Manual's escape command: back, down-back, down + punch during knockdown.
 * Use the existing recovered roll poses/velocity. Strength-dependent duration
 * and the 12-update landing buffer are provisional until execution capture. */
#if SFA2_THROWS
extern void RecoveryInput(uint8_t i,uint16_t input,uint16_t edge);
#else
static __attribute__((noinline)) void RecoveryInput(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=&game.fighter[i];ReactionMotion *r=&game.reaction[i];
    OriginalMotion *m=&roll_motion[i];
    uint8_t guard=!f->lift&&(f->state==G_BLOCK||f->state==G_CROUCH_BLOCK);
    if(!f->hp||!game.fighter[i^1].hp||!(guard||(f->state==G_FALL&&r->phase<2)||(f->state==G_DOWNED&&!r->phase))){
        m->step=m->timer=roll_buffer[i]=0;return;
    }
    if(!game.hitstop&&(roll_buffer[i]&63))roll_buffer[i]--;
    if(m->step&&!--m->timer)m->step=0;
    uint8_t dir=DirectionBits(input,f->face);
    if(m->step<3&&dir==(m->step==0?1:m->step==1?5:4)){m->step++;m->timer=17;}
    uint8_t punch=edge&G_B?1:edge&G_Y?2:edge&G_L?3:0;
    if(m->step==3&&(punch||(guard&&(edge&(G_A|G_X|G_R))))){
        if(guard){
            if(!game.hitstop&&game.super[i]>=48){
                State(f,G_SUPER);sequence_move[i]=96+!punch;
                sequence_air_bias[i]=sequence_action[i].level=0;
                sequence_action[i].shot=255;
                game.super[i]-=48;game.special_push[i]=0;
                game.pending_special[i]=game.pending_normal[i]=0;
                game.special_contacts[i^1]=0;
            }
        }else roll_buffer[i]=((punch-1)<<6)|12;
        m->step=m->timer=0;
    }
}
#endif
#if SFA2_THROWS
extern uint8_t BeginRecoveryRoll(uint8_t i);
#else
static uint8_t BeginRecoveryRoll(uint8_t i){
    if(!(roll_buffer[i]&63))return 0;
    Fighter *f=&game.fighter[i];ReactionMotion *r=&game.reaction[i];
    r->profile=7+(roll_buffer[i]>>6);r->phase=6;r->script=20;
    r->height=r->vy=0;r->vx=f->face?-875:875;r->fraction=4096;
    State(f,G_FALL);f->lift=0;f->age=1;roll_buffer[i]=0;return 1;
}
#endif
#if SFA2_THROWS
extern uint8_t RecoveryRolling(uint8_t i);
#else
static uint8_t RecoveryRolling(uint8_t i){return game.fighter[i].state==G_KEN_ROLL||(game.fighter[i].state==G_FALL&&game.reaction[i].phase==6&&game.reaction[i].profile>=7);}
#endif
#if SFA2_THROWS
extern void ThrowEscape(uint8_t i,uint16_t input,uint16_t edge);
#else
static __attribute__((noinline)) void ThrowEscape(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=&game.fighter[i];
    if(f->state==G_THROWN&&game.fighter[i^1].age<InteractionAt(i^1).window&&
       (input&(G_LEFT|G_RIGHT))&&(edge&(G_Y|G_L|G_X|G_R))){
        game.throw_flags|=2;Voice(i,VOICE_THROW_ESCAPE);
    }
}
#endif
#if SFA2_THROWS
extern void TryThrow(uint8_t i,uint16_t input,uint16_t edge);
#else
static __attribute__((noinline)) void TryThrow(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    int16_t distance=a->x-b->x;
    if(!Ready(a)||!a->hp||!b->hp||a->lift||b->lift||
       Displaced(i^1)||Invulnerable(b)||game.knockdown_ticks[i^1]||
       distance< -24||distance>24||!(input&(G_LEFT|G_RIGHT))||
       (input&(G_CPU_COMMAND|G_UP|G_DOWN))||!(edge&(G_Y|G_L|G_X|G_R)))return;
    /* Keep completed motion inputs available to the special recognizer. */
    if(game.motion[i].qcf.step>=2||game.motion[i].dp.step>=2||game.qcb[i].step>=2||
       super_motion[i][0].step>=3||super_motion[i][1].step>=3||(FighterIdentity(i)==10&&command_motion[i].demon.step))return;
    game.throw_flags=(input&G_LEFT)?1:0;
    command_victim_pose=GamePose(i^1);
    a->face=game.throw_flags;State(a,G_THROW);State(b,G_THROWN);
    game.pending_special[i]=game.pending_normal[i]=0;
    game.dizzy_pending&=~(1<<(i^1));game.dizzy[i^1]=game.dizzy_timer[i^1]=0;
    game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
    if(FighterIdentity(i)!=9&&FighterIdentity(i)!=15)Voice(i,VOICE_THROW);
}
#endif
#if SFA2_THROWS
extern void ThrowAdvance(uint8_t i);
#else
static __attribute__((noinline)) void ThrowAdvance(uint8_t i){
    if(game.throw_flags&64){AirThrowAdvance(i);return;}
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
    InteractionProfile p;InteractionLoad(i,&p);
    if(SequenceAge(i)>=p.count){a->lift=0;State(a,G_IDLE);game.throw_flags=0;return;}
    ThrowFrame f;ThrowRead(p.frames+SequenceAge(i)*8,&f,sizeof f);uint8_t face=game.throw_flags&1;
    super_frame[i].flags=f.flags>>4; /* Normalize throw pause to the super flag bit. */
    /* Optional original command-throw calls, packed into spare flag bits. */
    uint8_t cue=f.flags>>5;
    if(cue)Voice(i,cue==1?VOICE_INTRO:cue==5?VOICE_THROW:cue==6?VOICE_SUPER_FINISH:VOICE_ATOMIC+cue-2);
    if(!++a->age)sequence_age_high[i]++;
    a->x=Clamp(a->x+(face?-f.dx:f.dx));a->lift=f.lift;a->face=face^!!(f.flags&2);
    if(b->state==G_THROWN){
        b->x=Clamp(a->x+(face?-f.victim_x:f.victim_x));b->lift=f.victim_lift>0?f.victim_lift:0;b->face=face^!!(f.flags&4);
        b->hit_done=!!(f.flags&8);b->air_attack=f.victim_lift<0?-f.victim_lift:0;
        b->age=f.victim_pose;
        /* Sagat's captured escape is a shorter hold with its own damage. */
        uint8_t damage=(game.throw_flags&2)&&FighterIdentity(i)!=2?f.damage/2:f.damage;
        b->hp=b->hp>damage?b->hp-damage:0;
        if(damage){
            game_sfx[i^1]=SFX_HIT_HARD;Voice(i^1,b->hp?VOICE_HIT1:VOICE_DEFEAT);
            if(!b->hp&&(game.throw_flags&128)&&Charged(i))SuperKO(i);
        }
        if(!(f.flags&1)){
            ReactionInit(&game.reaction[i^1],(int32_t)b->lift*256*7/5,0,face,!(game.throw_flags&2),7);
            game.reaction[i^1].vx=face?-p.vx:p.vx;game.reaction[i^1].vy=p.vy;
            State(b,b->hp?G_FALL:G_KO);b->age=1;
            if(!b->hp)game.reaction[i^1].forced=1;
        }
    }
}
#endif
#if !defined(__AVR__)
/* Native oracle workspace only. Shipping uses the existing walk_cache. */
static uint8_t air_mechanic_scratch[256];
#define walk_cache air_mechanic_scratch
#define AIR_THROW_IN_GAME 1
#include "air_throws.c"
#undef AIR_THROW_IN_GAME
#undef walk_cache
#endif
typedef char GrabScratchFits[COMBAT_GRAB_OFFSET+sizeof(CommandGrab)<=COMBAT_TICK_OFFSET?1:-1];
#if SFA2_THROWS
extern uint8_t CommandGrabAcquire(uint8_t i,uint8_t counter);
#else
static __attribute__((noinline)) uint8_t CommandGrabAcquire(uint8_t i,uint8_t counter){
    if(FighterIdentity(i)<9||!(sequence_action[i].level&128))return 0;
    Fighter *a=&game.fighter[i],*b=&game.fighter[i^1];
#ifdef __AVR__
    /* NormalConnect may run below us at [0,34); keep the grab record separate. */
    CommandGrab *g=(CommandGrab *)(walk_cache+COMBAT_GRAB_OFFSET);
#else
    CommandGrab record,*g=&record;
#endif
retry:;
    CommandGrabLoad(i,sequence_move[i],g);uint16_t age=SequenceAge(i);
    if(SFA2_FULL_ROSTER&&(g->flags&32)){
        if(!counter||age<g->start||age>g->end||!(super_frame[i].flags&16)||!b->hp||a->face==b->face)goto miss;
        uint8_t hit=NormalConnect(i^1);
        NormalImpact impact=b->state==G_SUPER?super_combat[i^1].impact.impact:IsNormal(b)||AirAttack(b)?NormalImpactAt(FighterStyle(i^1),NormalId(i^1),b->state==G_JUMP?b->air_attack:b->age):SpecialImpactAt(FighterStyle(i^1),ProfileId(i^1),b->age).impact;
        int16_t dx=(a->x-b->x)*32/25;
        if((hit&2)&&impact.reaction==6)goto acquired;
        uint8_t descending=0;
        if(b->state==G_JUMP&&b->lift)
            descending=Recoiling(i^1)?game.reaction[i^1].vy<0:MotionFrameAt(FighterStyle(i^1),ProfileId(i^1),b->age+1).lift<MotionFrameAt(FighterStyle(i^1),ProfileId(i^1),b->age?b->age-1:0).lift;
        else if(b->state==G_SUPER&&sequence_move[i^1]>=18&&sequence_move[i^1]<30&&b->lift)
            descending=SequenceFrameAt(i^1,sequence_move[i^1],SequenceAge(i^1)+1).lift<SequenceFrameAt(i^1,sequence_move[i^1],SequenceAge(i^1)?SequenceAge(i^1)-1:0).lift;
        if((hit&1)&&descending&&dx>-53&&dx<53&&a->face==(b->x<a->x))goto acquired;
        goto miss;
    }
    if(counter)return 0;
    if(!g->profile||age<g->start||age>g->end||!b->hp||(Displaced(i^1)&&!((g->flags&16)&&b->state==G_FALL))||Invulnerable(b)||game.knockdown_ticks[i^1])goto miss;
    if(SFA2_FULL_ROSTER&&(g->flags&4)){if(!Connect(i))goto miss;goto acquired;}
    int16_t offset=g->dx;
    if(SFA2_FULL_ROSTER&&(g->flags&8)){
        CommandRead(g->alternate+(age-g->start)*2,&offset,2);
        uint16_t guard=(a->face?G_LEFT:G_RIGHT)|G_DOWN;
        if(Ready(b)&&(game.previous[i^1]&guard)==guard)goto miss;
    }else if(g->alternate&&age>g->start){if(age<g->alternate_start)goto miss;g->rx=g->alternate_rx;}
    /* Original C10558 uses the victim's near pushbox edge; C106F2 uses
     * actor centers. Both compare in original (unscaled) coordinates. */
    int16_t dx=SourceX(a->x)-SourceX(b->x)+(a->face?offset:-offset);
    if(!(g->flags&3)){
        static const int8_t edge[18] FLASH={-10,-10,-10,-14,-13,-13,-11,-10,-13,-20,-11,-17,-9,-13,-9,-10,-13,-21};
        int8_t e=(int8_t)BYTE(edge[FighterIdentity(i^1)]);
        dx-=a->x>b->x?-e:e;
        if(b->lift)goto miss;
    }else{
        if((g->flags&1)&&!b->lift)goto miss;
        int16_t dy=CollisionLift(i^1)-CollisionLift(i)-g->dy;
        if(dy<-(int16_t)g->ry||dy>g->ry)goto miss;
    }
    if(dx<-(int16_t)g->rx||((g->flags&3)?dx>g->rx:dx>=g->rx))goto miss;
acquired:
    if(SFA2_FULL_ROSTER&&(g->flags&32))game.hitstop=12;
    command_throw_profile=!(g->flags&8)&&g->alternate&&age>=g->alternate_start?g->alternate:g->profile;
    command_victim_pose=GamePose(i^1);game.throw_flags=128|a->face;
    State(a,G_THROW);State(b,G_THROWN);
    game.pending_special[i]=game.pending_normal[i]=0;
    game.dizzy_pending&=~(1<<(i^1));game.dizzy[i^1]=game.dizzy_timer[i^1]=0;
    game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
    Voice(i,VOICE_THROW);
    ThrowAdvance(i);return 1;
miss:
    if(sequence_action[i].level&64){
        sequence_action[i].level&=~64;sequence_move[i]+=3;
        sequence_air_bias[i]=(int16_t)a->lift-SequenceFrameAt(i,sequence_move[i],1).lift;
        goto retry;
    }
    return 0;
}
#endif
#if SFA2_THROWS
extern uint8_t TryCommandGrab(uint8_t i);
#else
static uint8_t TryCommandGrab(uint8_t i){return CommandGrabAcquire(i,0);}
#endif
#if SFA2_GAME_CORE
extern uint8_t GameSuperPause(void);
extern void CustomClock(uint8_t owner);
#else
static void CustomClock(uint8_t owner){
    if(game.round_delay||game.match_over)return;
    for(uint8_t i=0;i<2;i++)if((!owner||owner==i+1)&&custom_combos.timer[i]){
        if(--custom_combos.timer[i]&&game.super[i])game.super[i]--;
    }
}
uint8_t GameSuperPause(void){
    for(uint8_t i=0;i<2;i++){
        uint8_t state=game.fighter[i].state,flags=super_frame[i].flags;
        if((state==G_SUPER||state==G_THROW)&&(flags&1))return i+1;
    }
    return 0;
}
#endif

/* Simulation and composition never run together. Reuse the first 200
 * loader/row bytes; selected fighter records start at 200, table cache at 240.
 * Audio/scanout interrupts do not use this scratch. */
typedef struct {NormalImpact impacts[2];SpecialImpact special;uint8_t hit[2],kind[2],normal_hit[2],damage[2],face[2],special_hit[2],chip[2],launch[2];} MeleeScratch;
typedef char MeleeScratchFits[sizeof(MeleeScratch)<=COMBAT_GRAB_OFFSET?1:-1];
#ifdef __AVR__
#define melee (*(MeleeScratch *)(walk_cache+COMBAT_SHAPE_OFFSET))
#else
static MeleeScratch melee;
#endif
#if SFA2_HIT_RESOLUTION
extern void ResolveMelee(const uint16_t *input,uint8_t hits);
#else
static __attribute__((noinline)) void ResolveMelee(const uint16_t *input,uint8_t hits){
    if(SFA2_FULL_ROSTER)for(uint8_t i=0;i<2;i++)
        if((hits&(1<<(i^1)))&&game.fighter[i].state==G_SUPER&&CommandGrabAcquire(i,1))return;
    /* Compute both strikes first so simultaneous attacks can trade. */
    memset(&melee,0,sizeof melee);
    melee.hit[0]=hits&1;melee.hit[1]=hits&2;

    for(uint8_t i=0;i<2;i++){
        Fighter *a=&game.fighter[i];melee.face[i]=a->face;
        melee.kind[i]=a->state==G_CROUCH_KICK?1:a->state==G_JUMP?2:0;
        melee.normal_hit[i]=melee.hit[i]&&(IsNormal(a)||AirAttack(a));
        melee.special_hit[i]=melee.hit[i]&&(a->state==G_UPPERCUT||a->state==G_TATSU||a->state==G_AIR_TATSU||a->state==G_SUPER);
        if(melee.normal_hit[i]||melee.special_hit[i]){

            if(melee.special_hit[i]){
                if(a->state==G_SUPER)melee.special=super_combat[i].impact;
                else if(a->state==G_AIR_TATSU)SpecialImpactLoad(AirFrameAt(FighterStyle(i),game.special_strength[i],a->age,game.air[i].landing).impact,&melee.special);
                else SpecialImpactAtLoad(FighterStyle(i),ProfileId(i),a->age,&melee.special);
                melee.impacts[i]=melee.special.impact;melee.launch[i]=melee.special.launch;
            }else NormalImpactLoad(FighterStyle(i),NormalId(i),a->state==G_JUMP?a->air_attack:a->age,&melee.impacts[i]);
            /* Use the high five bits: taking alternating low-bit samples from
             * this full-period generator would bias the two table draws. */
            game.damage_random=game.damage_random*109+89;uint8_t r1=game.damage_random>>3;
            game.damage_random=game.damage_random*109+89;
            if(melee.special_hit[i]){
                melee.damage[i]=SpecialDamageFrom(&melee.special,a->hp,game.fighter[i^1].hp,game.combo_hits[i^1],r1,game.damage_random>>3,0);
                melee.chip[i]=SpecialDamageFrom(&melee.special,a->hp,game.fighter[i^1].hp,game.combo_hits[i^1],r1,game.damage_random>>3,1);
            }else melee.damage[i]=NormalDamageFrom(&melee.impacts[i],a->hp,game.fighter[i^1].hp,game.combo_hits[i^1],r1,game.damage_random>>3);
        }
    }
    for(uint8_t i=0;i<2;i++)if(melee.hit[i]){
        Fighter *a=&game.fighter[i];
        a->hit_done=(melee.normal_hit[i]||melee.special_hit[i])?128|melee.impacts[i].contact:1;
        Strike(i^1,melee.face[i],melee.damage[i],melee.chip[i],SequenceFighter(i)?sequence_action[i].level&15:melee.special_hit[i]?0:melee.kind[i],input[i^1],&melee.impacts[i],melee.special_hit[i],melee.launch[i]);
    }
}
#endif
#if SFA2_GAME_SCHEDULER
extern void TimeDecision(void);
#else
static __attribute__((noinline)) void TimeDecision(void){
    round_timeout=1;game.round_delay=180;game.hitstop=0;
    presentation_mode=2;presentation_mask=0;
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&game.fighter[i];
        State(f,G_IDLE);f->lift=0;
        game.projectile[i].active=0;
        if(f->hp>game.fighter[i^1].hp){
            if(++f->wins==2)game.match_over=i+1;
            PresentationBegin(i,1);
        }
    }
}
#endif
#if SFA2_HIT_RESOLUTION
extern void StepReaction(uint8_t i);
#else
static __attribute__((noinline)) void StepReaction(uint8_t i){
    Fighter *f=&game.fighter[i];ReactionMotion *r=&game.reaction[i];
    f->x=Clamp(f->x+((r->profile==128&&!r->phase)?AirReactionAdvance(r):ReactionAdvance(r)));
    uint16_t lift=((r->height+255)>>8)*5/7;f->lift=lift>127?127:lift;
}
#endif
/* Projectile resolution follows melee. Its temporary shapes/impact may reuse
 * the same area; both hit decisions are retained before applying either hit. */
typedef struct {ProjectileFrame frame;NormalShape hurt;SpecialImpact impact;uint8_t hit[2];} ProjectileScratch;
typedef char ProjectileScratchFits[sizeof(ProjectileScratch)<=COMBAT_GRAB_OFFSET?1:-1];
#ifdef __AVR__
#define shot_scratch (*(ProjectileScratch *)(walk_cache+COMBAT_SHAPE_OFFSET))
#else
static ProjectileScratch shot_scratch;
#endif
#if SFA2_HIT_RESOLUTION
extern void StepProjectiles(const uint16_t *input,uint8_t ending);
#else
static __attribute__((noinline)) void StepProjectiles(const uint16_t *input,uint8_t ending){
    /* Include the release jump from the caster's center. Keep this short-lived
     * value after melee resolution to avoid growing the AVR's deepest stack. */
    int16_t shot_gap_before=(shot_released&1?game.fighter[0].x+16:game.projectile[0].x)
        -(shot_released&2?game.fighter[1].x+16:game.projectile[1].x);
    for(uint8_t i=0;i<2;i++)if(game.projectile[i].active){
        Projectile *p=&game.projectile[i];
        if(shot_wait[i])shot_wait[i]--;
        if(FighterIdentity(i)==12&&(shot_released&(1<<i))){p->life--;continue;}
        uint16_t fixed=game.shot_fraction[i]+(SequenceFighter(i)?SequenceShotSpeed(i,game.shot_strength[i]):100+(game.shot_strength[i]<3?25*game.shot_strength[i]:0));
        game.shot_fraction[i]=fixed&63;p->x+=p->face?-(fixed>>6):(fixed>>6);
        if(FighterIdentity(i)==10||(SFA2_FULL_ROSTER&&FighterIdentity(i)==17)){
            int16_t vy=SequenceShotWord(i,game.shot_strength[i],19);
            if(vy<0&&shot_y[i]<(uint16_t)-vy)p->active=0;
            else shot_y[i]+=vy;
        }
        if(!--p->life||p->x<-12||p->x>412)p->active=0;
        if(FighterIdentity(i)==12){
            uint16_t rule=SequenceShotWord(i,game.shot_strength[i],19);
            if(game.shot_strength[i]>=3){
                uint8_t dx=rule;p->x=game.fighter[i].x+16+(p->face?-dx:dx);
                if(game.fighter[i].state!=G_SUPER)p->active=0;
            }
            if(254-p->life>=(rule>>8))p->active=0;
        }
    }
    int16_t gap=game.projectile[0].x-game.projectile[1].x;
    shot_released=0;
    if(game.projectile[0].active&&game.projectile[1].active){
        int16_t height=(int16_t)GameShotHeight(0)-GameShotHeight(1);
        if(height>-22&&height<22&&((gap>-24&&gap<24)||
            (shot_gap_before<0&&gap>=0)||(shot_gap_before>0&&gap<=0))){
            uint8_t hits=game.projectile[0].active<game.projectile[1].active?game.projectile[0].active:game.projectile[1].active;
            game.projectile[0].active-=hits;game.projectile[1].active-=hits;
        }
    }
    shot_scratch.hit[0]=shot_scratch.hit[1]=0;
    for(uint8_t i=0;i<2;i++){
        Projectile *p=&game.projectile[i];Fighter *b=&game.fighter[i^1];
        gap=p->x-(b->x+16);
        if(!ending&&p->active&&!shot_wait[i]&&!Invulnerable(b)&&b->hp&&!game.juggle_hits[i^1]){
            shot_scratch.frame=SequenceFighter(i)?SequenceShotFrame(i,game.shot_strength[i]):ShotFrame(FighterStyle(i),game.shot_strength[i],255-p->life);
            FighterShape(i^1,&shot_scratch.hurt);
            OriginalOrigin aa={SourceX((p->x-16)),-(int16_t)GameShotHeight(i),!p->face};
            OriginalOrigin bb={SourceX(b->x),-CollisionLift(i^1),!b->face};
            for(uint8_t slot=0;slot<3;slot++)if((shot_scratch.hurt.mask&(1<<slot))&&SparkOverlap(i^1,&aa,&shot_scratch.frame.box,&bb,&shot_scratch.hurt.boxes[slot])){shot_scratch.hit[i]=1;break;}
        }
    }
    for(uint8_t i=0;i<2;i++)if(shot_scratch.hit[i]){
        Projectile *p=&game.projectile[i];Fighter *b=&game.fighter[i^1];
        SpecialImpact *v=&shot_scratch.impact;
        if(SequenceFighter(i))SequenceShotImpactLoad(i,game.shot_strength[i],v);
        else SpecialImpactLoad(ShotFrame(FighterStyle(i),game.shot_strength[i],255-p->life).impact,v);
        game.damage_random=game.damage_random*109+89;uint8_t r1=game.damage_random>>3;
        game.damage_random=game.damage_random*109+89;uint8_t r2=game.damage_random>>3;
        /* The source reads the projectile object's +3E word (zero), so its
         * low-HP variance column applies independently of its owner's health. */
        uint8_t damage=SpecialDamageFrom(v,0,b->hp,game.combo_hits[i^1],r1,r2,0);
        uint8_t chip=SpecialDamageFrom(v,0,b->hp,game.combo_hits[i^1],r1,r2,1);
        if(SequenceFighter(i)||game.shot_strength[i]>=3){
            --p->active;shot_wait[i]=5;
            if(p->active)v->launch=0;
        }else p->active=0;
        if(FighterIdentity(i)==12&&game.shot_strength[i]>=3&&game.shot_strength[i]<6){
            sequence_move[i]=79+game.shot_strength[i];State(&game.fighter[i],G_SUPER);
        }
        Strike(i^1,p->face,damage,chip,3,input[i^1],&v->impact,1,v->launch);
    }
}
#endif
/* Inputs must survive every simulation phase, but never overlap rendering.
 * Keep them above collision scratch and below the assembly lookup workspace. */
typedef struct {uint16_t input[2],edge[2],events[2];} TickScratch;
typedef char TickScratchFits[COMBAT_TICK_OFFSET+sizeof(TickScratch)<=COMBAT_SEQUENCE_OFFSET?1:-1];
#ifdef __AVR__
#define tick_scratch (*(TickScratch *)(walk_cache+COMBAT_TICK_OFFSET))
#else
static TickScratch tick_scratch;
#endif
#include "hit_resolution_abi.h"
#include "throw_resolution_abi.h"
#include "game_scheduler_abi.h"
#include "simulation_abi.h"
#include "fighter_abi.h"
/* Keep motion/animation temporaries out of the collision/impact call chain.
 * This phase completes before either strike is resolved. */
#if SFA2_STEP_FIGHTER
extern void StepFighter(uint8_t i,uint8_t ending);
#else
SCHEDULER_LOCAL __attribute__((noinline)) void StepFighter(uint8_t i,uint8_t ending){
    const uint16_t *input=tick_scratch.input,*edge=tick_scratch.edge,*events=tick_scratch.events;
    Fighter *f=&game.fighter[i],*other=&game.fighter[i^1];
        uint8_t ready=Ready(f),command=0;
        if(ready){f->face=f->x>other->x;if((edge[i]&G_SELECT)&&!(input[i]&(G_B|G_Y|G_L|G_A|G_X|G_R)))ready-=TryTaunt(i);}
        uint8_t normal_button=!(input[i]&G_CPU_COMMAND)?AttackButton(edge[i]):255;
        if(SequenceFighter(i)){if(!ending)SequenceControl(i,input[i],edge[i],events[i]);}
        else{
        /* Motion recognition is separate from the recovered cancel gate. */
        if(!ending)command=Command(i,input[i],events[i]);
        if(game.pending_special[i]){
            command=game.pending_special[i];
            game.pending_special[i]=0;
        }
        if(f->state==G_JUMP&&!game.air_guard[i]&&!f->air_attack&&(Recoiling(i)||(MotionFrameAt(FighterStyle(i),ProfileId(i),f->age).flags&1))&&(command&31)==G_TATSU){
            AirInit(&game.air[i],f->age,ProfileId(i)-6,f->face,command>>5);
            if(Recoiling(i)){
                ReactionMotion *r=&game.reaction[i];int16_t boost=(command>>5)==0?170:(command>>5)==1?256:341;
                game.air[i]=(AirMotion){r->height,r->vy,r->vx+(r->vx<0?-boost:boost),r->fraction,0};
            }
            game.special_strength[i]=command>>5;game.special_contacts[i^1]=0;
            State(f,G_AIR_TATSU);GainSuper(i,6);Voice(i,VOICE_TATSU);
        }
        uint8_t queued=IsNormal(f)?game.pending_normal[i]:0;
        game.pending_normal[i]=0;
        uint8_t chain=IsNormal(f)&&NormalChainCancelable(FighterStyle(i),NormalId(i),f->age,normal_button);
        if(ready||Cancelable(i)||chain||queued){
            if(!ready&&!Cancelable(i))command=0;
            if(!ready&&(command&31)==G_FIREBALL&&game.projectile[i].active)command=0;
            if(command&&((command&31)!=G_FIREBALL||!game.projectile[i].active)){
                game.special_contacts[i^1]=0;
                game.special_strength[i]=command>>5;f->face=f->x>other->x;State(f,command&31);
                if(f->state!=G_KEN_ROLL){
                    if(f->state==G_SUPER)game.super[i]-=48*(1+game.special_strength[i]%3);
                    else GainSuper(i,f->state==G_FIREBALL?4:f->state==G_UPPERCUT?9:6);
                    Voice(i,f->state==G_SUPER?VOICE_SUPER:f->state==G_FIREBALL?VOICE_FIREBALL:f->state==G_UPPERCUT?VOICE_UPPERCUT:VOICE_TATSU);
                }
            }
            else if(queued){
                game.special_contacts[i^1]=0;
                uint8_t move=queued-1;
                game.normal_move[i]=move;GainSuper(i,move%3);
                State(f,move>=6?(move%6<3?G_CROUCH_PUNCH:G_CROUCH_KICK):(move<3?G_PUNCH:G_KICK));
            }
            else if(!ready&&!chain){} /* Rejected cancel leaves the normal intact. */
            else if(ready&&(input[i]&G_UP)){
                State(f,G_JUMP);game.reaction[i].profile=0;
                game.jump_dx[i]=(input[i]&G_RIGHT?2:0)-(input[i]&G_LEFT?2:0);
            }
            else if(normal_button!=255){
                uint8_t button=normal_button,crouch=!!(input[i]&G_DOWN);
                if(chain)game.pending_normal[i]=button+(crouch?6:0)+1;
                else{
                    game.special_contacts[i^1]=0;
                    game.normal_move[i]=button+(crouch?6:0);GainSuper(i,button%3);
                    State(f,button<3?(crouch?G_CROUCH_PUNCH:G_PUNCH):(crouch?G_CROUCH_KICK:G_KICK));
                }
            }
            else{
                uint8_t next=input[i]&G_DOWN?G_CROUCH:(!!(input[i]&G_LEFT)!=!!(input[i]&G_RIGHT))?G_WALK:G_IDLE;
                if(f->state!=next)State(f,next);
            }
        }
        }
        int8_t profile_dx=0;
        if(f->state==G_KO){
            ReactionMotion *r=&game.reaction[i];
            if(r->phase<2){
                StepReaction(i);
                if(!r->height){game_sfx[i]=SFX_LAND;r->script=r->phase?5:3;r->phase=r->phase?5:4;f->age=4;}
                else if(ReactionAnimation(r,0)&&f->age<255)f->age++;
            }else if(r->phase==4&&f->age&&!--f->age){ReactionBounce(r);f->age=1;}
        }else if(f->state==G_FALL){
            ReactionMotion *r=&game.reaction[i];
            if(r->phase==6){
                if(f->age==(r->profile>=7?22+(r->profile-7)*6:22))r->phase=3;
                else{f->x=Clamp(f->x+ReactionAdvance(r));f->age++;}
                return;
            }
            StepReaction(i);
            if(!r->height){
                if(r->phase==0&&BeginRecoveryRoll(i))return;
                if(r->profile==6){r->phase=6;r->script=20;r->vy=0;r->vx=r->vx<0?-875:875;f->age=1;}
                else if(!r->forced){r->phase=3;profile_dx=0;}
                else{game_sfx[i]=SFX_LAND;State(f,G_DOWNED);f->age=r->phase==1?8:4;r->script=r->phase==1?5:3;}
            }else{
                uint8_t animation=ReactionAnimation(r,0);
                if(animation==2){r->phase=2;r->script=7;f->age=1;}
                else if(animation&&f->age<255)f->age++;
            }
        }else if(f->state==G_DOWNED){
            if(!game.reaction[i].phase&&BeginRecoveryRoll(i))return;
            if(f->age&&!--f->age){
                if(game.reaction[i].phase==0){ReactionBounce(&game.reaction[i]);State(f,G_FALL);f->age=1;}
                else{State(f,G_RISE);f->age=29;}
            }
        }
        if(f->state==G_SUPER){
            if(TryCommandGrab(i))return;
            if(SequenceAge(i)>=(Sequenced(i)?SequenceProfileAt(i,sequence_move[i]).count:SuperProfileAt(FighterStyle(i),game.special_strength[i]).count))SequenceFinish(i);
            else{SuperAdvance(i);f->lift=super_frame[i].lift;profile_dx=f->face?-super_frame[i].dx:super_frame[i].dx;
                if(SequenceFighter(i)&&sequence_move[i]==5&&game.jump_dx[i]<0)profile_dx=-profile_dx;
            }
        }
        if(f->state==G_KEN_ROLL){
            uint8_t moving=21+12*game.special_strength[i];
            if(f->age&&f->age<=moving){
                /* 682/256 source pixels, scaled by 25/32 and rounded from
                 * cumulative position. Each eight updates move 17 pixels. */
                uint8_t dx=2+((f->age&7)==4);
                f->x=Clamp(f->x+(f->face?-dx:dx));
            }
            if(++f->age>moving+8)State(f,G_IDLE);
        }
        if(f->state==G_AIR_TATSU){
            if(game.air[i].landing){if(!--game.air[i].landing)State(f,G_IDLE);}
            else{
                if(f->age){
                    profile_dx=AirAdvance(&game.air[i]);
                    if(game.air[i].landing){
                        uint8_t spin=FighterStyle(i)?20+7*game.special_strength[i]:18+12*game.special_strength[i];
                        game.air[i].landing=3+(f->age<=spin?2:f->age<=spin+(FighterStyle(i)?17:15)?1:0);
                    }
                }
                f->age++;
                f->lift=(((game.air[i].height+255)>>8)*5+3)/7;
            }
        }
        if(Recoiling(i)){
            ReactionMotion *r=&game.reaction[i];
            /* C1:DC55 initializes the guard without decrementing +2E.
             * Preserve that victim-only extra pause, then E3E8's setup tick. */
            if(!r->phase)r->phase=3;
            else if(r->phase==3)r->phase=2;
            else{
                StepReaction(i);
                if(!r->height){
                    r->profile=0;game.air_guard[i]=0;f->air_attack=0;
                    f->age=MotionProfileAt(FighterStyle(i),ProfileId(i)).count-3;
                }else if(!game.air_guard[i]){
                    if(AirAttack(f)&&++f->air_attack>NormalMoveAt(FighterStyle(i),NormalId(i)).total+1)f->air_attack=255;
                    if(!f->air_attack&&normal_button!=255){
                        f->air_attack=1;game.normal_move[i]=18+normal_button;GainSuper(i,normal_button%3);
                    }
                }
            }
        }else if(Profiled(f)){
            uint8_t id=ProfileId(i);
            if(f->age>=MotionProfileAt(FighterStyle(i),id).count){f->lift=0;State(f,G_IDLE);}
            else{
                MotionFrame frame=MotionFrameAt(FighterStyle(i),id,++f->age);
                f->lift=frame.lift;profile_dx=f->face?-frame.dx:frame.dx;
                if((frame.flags&2)&&!game.projectile[i].active){
                    Projectile *p=&game.projectile[i];p->active=1;p->face=f->face;p->life=255;
                    game.shot_fraction[i]=shot_wait[i]=0;game.shot_strength[i]=game.special_strength[i];shot_super&=~(1<<i);
                    shot_released|=1<<i;
                    uint16_t origin=ShotProfile(FighterStyle(i),game.shot_strength[i]).offset*50+32;
                    uint8_t offset=origin>>6;game.shot_fraction[i]=origin&63;
                    p->x=f->x+16+(f->face?-offset:offset);
                }
                if(f->state==G_JUMP){
                    /* The terminal entry occupies total+1, just as it does
                     * for grounded normals. Landing can still interrupt it. */
                    if(AirAttack(f)&&++f->air_attack>NormalMoveAt(FighterStyle(i),NormalId(i)).total+1)f->air_attack=255;
                    if(!(frame.flags&1))f->air_attack=0;
                    else if(!f->air_attack&&!game.air_guard[i]&&AttackButton(edge[i])!=255){
                        game.special_contacts[i^1]=0;
                        GainSuper(i,AttackButton(edge[i])%3);
                        f->air_attack=1;game.normal_move[i]=12+(game.jump_dx[i]?6:0)+AttackButton(edge[i]);
                    }
                }
            }
        }
        if(f->state==G_WALK||Profiled(f)||f->state==G_AIR_TATSU||f->state==G_SUPER){
            int8_t dx=(Profiled(f)||f->state==G_AIR_TATSU||f->state==G_SUPER)?profile_dx:(input[i]&G_RIGHT?2:0)-(input[i]&G_LEFT?2:0);
            int16_t next=Clamp(f->x+dx),distance=next-other->x;
            /* Grounded Tatsumaki retains body separation despite its lift.
             * Close original traces stop at a 21-source-pixel gap. */
            if(f->state==G_TATSU&&!other->lift&&distance>-16&&distance<16){
                next=Clamp(other->x+(f->face?16:-16));distance=next-other->x;
            }
            /* A falling opponent may extend the gap to 128. Permit movement
             * back toward them immediately, even while already beyond 112.
             * Only outward movement is constrained by the matching edge. */
            if((dx>=0||distance>=-112)&&(dx<=0||distance<=112)){
                if(f->lift||other->lift||distance<=-20||distance>=20)f->x=next;
            }
        }
        /* Exit-handler tick remains input-locked; unlock for the next update. */
        if(game.air_guard[i]&&!--game.air_guard[i])f->air_attack=0;
        if(f->state!=G_JUMP||!f->lift)game.air_guard[i]=0;

}
#endif
/* Dispatch throws before allocating normal motion temporaries. Preserve the
 * original held-mask snapshot and player order, including throw release. */
#if SFA2_GAME_SCHEDULER
extern void StepFighters(uint8_t ending);
#else
static __attribute__((noinline)) void StepFighters(uint8_t ending){
    uint8_t held=(game.fighter[0].state==G_THROWN)|(game.fighter[1].state==G_THROWN?2:0);
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&game.fighter[i];
        if(held&(1<<i))continue;
        if(f->state==G_THROW){ThrowAdvance(i);continue;}
        if(f->state==G_THROWN||f->state==G_DIZZY)continue;
        StepFighter(i,ending);
    }
}
#endif
#if SFA2_STEP_PREPARE
extern uint8_t StepPrepare(uint16_t p0,uint16_t p1);
#else
SCHEDULER_LOCAL __attribute__((noinline)) uint8_t StepPrepare(uint16_t p0,uint16_t p1){
    game_sfx[0]=game_sfx[1]=game_meter_event=0;
    if(game_super_ko)game_super_ko--;
    for(uint8_t i=0;i<2;i++)if(game_meter_flash[i])game_meter_flash[i]--;
    game_voice[0]=game_voice[1]=VOICE_NONE;
    uint16_t *input=tick_scratch.input,*edge=tick_scratch.edge,*events=tick_scratch.events;
    input[0]=p0;input[1]=p1;
    for(uint8_t i=0;i<2;i++){events[i]=input[i]^game.previous[i];edge[i]=input[i]&~game.previous[i];game.previous[i]=input[i];}
#ifndef __AVR__
    if(!game_campaign&&(edge[0]&G_START)){if(p0&G_RIGHT){do{game_opponent=(game_opponent+1)%FIGHTER_COUNT;}while(!FighterEnabled(FighterOpponent(game_opponent)));}else if(p0&G_LEFT)game_opponent=0;GameStartFight();game.previous[0]=p0;return 128;}
#endif
    if(game_prefight){
        if(presentation_mode==1)PresentationStep();
        else for(uint8_t i=0;i<2;i++){
            uint8_t period=SequenceFighter(i)?SequenceProfileAt(i,0).count:IdlePeriod(FighterStyle(i));
            game.fighter[i].age=(game.fighter[i].age+1)%period;
        }
        if(game_prefight>1||
#if SFA2_NET
           (game_net_hold?!(game_net_hold&1):!game_fight_voice)
#else
           !game_fight_voice
#endif
        )game_prefight--;
        return 128;
    }
    if(presentation_mode==1){PresentationStep();return 128;}
    if(round_timeout){
        if(presentation_mask)PresentationStep();
        presentation_mode=2;
        if(game.round_delay&&!--game.round_delay&&!game.match_over){Round();if(game_campaign)game_prefight=174;}
        return 128;
    }
    /* The recorded caster startup continues, but the battle scheduler stops.
     * This consumes the existing hold records rather than adding another hold. */
    uint8_t pause=GameSuperPause();
    CustomClock(pause);
    if(pause){
        uint8_t i=pause-1;
        if(game.fighter[i].state==G_THROW){ThrowAdvance(i);return 128;}
        if(TryCommandGrab(i))return 128;
        SuperAdvance(i);SuperFrame f=super_frame[i];game.fighter[i].lift=f.lift;
        game.fighter[i].x=Clamp(game.fighter[i].x+(game.fighter[i].face?-f.dx:f.dx));
        return 128;
    }
    uint8_t ending=game.round_delay||game.match_over;
    if(ending){
        /* C0:3030-303A / 2AE4-2B07: 90 counts, one update per three passes. */
        input[0]=input[1]=edge[0]=edge[1]=events[0]=events[1]=0;
        memset(game.pending_special,0,sizeof(game.pending_special));
        memset(game.pending_normal,0,sizeof(game.pending_normal));
        if(ko_slow){
            if(--ko_divider)return 128;
            ko_divider=3;
            if(!--ko_slow)return 128;
        }else{
        if(!presentation_mode){
            for(uint8_t i=0;i<2;i++)if(game.fighter[i].hp&&Ready(&game.fighter[i])&&!game.fighter[i].lift&&game.reaction[i^1].phase==5){
                presentation_mode=2;PresentationBegin(i,1);game.round_delay=180;
            }
        }else PresentationStep();
        if(game.round_delay){
            if(!--game.round_delay){
                uint8_t settled=1;
                for(uint8_t i=0;i<2;i++)if(!game.fighter[i].hp&&game.reaction[i].phase!=5)settled=0;
                if(!settled)game.round_delay=2;
                else if(!game.match_over){Round();if(game_campaign)game_prefight=174;return 128;}
            }

        }
        }
        if(presentation_mode==2){game.tick++;return 128;}
    }
    for(uint8_t i=0;i<2;i++)RecoveryInput(i,input[i],edge[i]);
    if(game.hitstop){
        /* Freeze simulation, not controller sampling. Complete a cancel motion
         * during impact and retain that command until the first unfrozen tick. */
        for(uint8_t i=0;i<2;i++)if(!SequenceFighter(i)&&!game.pending_special[i]){
            uint8_t command=Command(i,input[i],events[i]);
            if(command&&Cancelable(i)&&!((command&31)==G_FIREBALL&&game.projectile[i].active))game.pending_special[i]=command;
        }
        game.hitstop--;
        return 128;
    }
    if(!ending&&!--round_subsecond){round_subsecond=60;if(game_seconds&&!--game_seconds){TimeDecision();return 128;}}
    game.tick++;
    if(!ending){
        for(uint8_t i=0;i<2;i++){TryThrow(i,input[i],edge[i]);TryAirThrow(i,input[i],edge[i]);}
        for(uint8_t i=0;i<2;i++)ThrowEscape(i,input[i],edge[i]);
    }
    uint8_t recovering=(game.fighter[0].state==G_RISE)|(game.fighter[1].state==G_RISE?2:0);
    /* Recovery completes before input selection. Normal durations include the
     * defender's extra pause/transition ticks after the attacker resumes. */
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&game.fighter[i];
        if(game.knockdown_ticks[i])game.knockdown_ticks[i]--;
        if(game.dizzy_timer[i]&&!--game.dizzy_timer[i])game.dizzy[i]=0;
        if(f->state==G_HIT&&game.hit_age[i]<255)game.hit_age[i]++;
        /* C1:E307/DF92: retain the terminal pose for the exit-handler tick,
         * then restore input handling on the following update. */
        if((f->state==G_RISE&&!f->age)||(f->state==G_FALL&&game.reaction[i].phase==3))State(f,G_IDLE);
        if(Ready(f)&&(game.dizzy_pending&(1<<i))&&f->hp){
            static const uint8_t duration[16] FLASH={30,60,60,60,120,120,120,120,60,60,60,60,120,120,120,180};
            State(f,G_DIZZY);game_sfx[i]=SFX_DIZZY;game.dizzy_pending&=~(1<<i);
            game.dizzy_timer[i]=0;game.dizzy[i]=BYTE(duration[game.damage_random&15]);
            if(game.dizzy_threshold[i]<250)game.dizzy_threshold[i]+=5;
        }
        if(f->state==G_DIZZY){
            uint8_t recover=1+!!(edge[i]&(G_UP|G_DOWN|G_LEFT|G_RIGHT))+!!(edge[i]&(G_B|G_Y|G_L|G_A|G_X|G_R));
            if(game.dizzy[i]<=recover){game.dizzy[i]=0;State(f,G_IDLE);game.knockdown_ticks[i]=20;}
            else{game.dizzy[i]-=recover;f->age+=recover;}
        }
        if(f->state==G_IDLE&&++f->age>=(SequenceFighter(i)?SequenceProfileAt(i,0).count:IdlePeriod(FighterStyle(i))))f->age=0;
        if(game.special_push[i]){
            uint8_t push=game.special_push[i];
            if(f->state!=G_HIT&&f->state!=G_BLOCK&&f->state!=G_CROUCH_BLOCK)game.special_push[i]=0;
            else if(game.push_age[i]++&&game.push_age[i]<=21){
                uint16_t fixed=game.push_fraction[i]+25*ImpactByte(&special_push_steps[((push&7)-1)*20+game.push_age[i]-2]);
                game.push_fraction[i]=fixed&31;
                int16_t next=f->x+((push&128)?-(fixed>>5):(fixed>>5));
                f->x=Clamp(next);
                if(!(push&64))game.fighter[i^1].x=Clamp(game.fighter[i^1].x-(next-f->x));
            }
        }
        if((f->state==G_HIT||f->state==G_BLOCK||f->state==G_CROUCH_BLOCK)&&f->age&&!--f->age)State(f,G_IDLE);
        if(Ready(f)||f->state==G_DIZZY){game.combo_hits[i]=0;game.special_contacts[i]=0;game.juggle_hits[i]=0;}
    }
    return recovering|(ending?4:0);
}
#endif
#if SFA2_FULL_ROSTER
/* C6:DBAD: nine 60-update pulses, then the forced dizzy knockdown
 * after 24 more eligible updates. Global pauses return before this step. */
static __attribute__((noinline)) void GenCountdown(uint8_t i){
    Fighter *f=&game.fighter[i];
    if(!f->hp){gen_countdown[i].timer=0;return;}
    if(!gen_countdown[i].timer||f->state==G_THROWN||f->state==G_THROW)return;
    if(--gen_countdown[i].timer)return;
    if(gen_countdown[i].pulses){
        uint8_t damage=gen_countdown[i].pulses>>4;
        f->hp=f->hp>damage?f->hp-damage:0;
        if(f->hp){
            gen_countdown[i].pulses--;
            gen_countdown[i].timer=(gen_countdown[i].pulses&15)?60:24;
            if(!(gen_countdown[i].pulses&15))gen_countdown[i].pulses=0;
            return;
        }
        Voice(i,VOICE_DEFEAT);
    }else game.dizzy_pending|=1<<i;
    ReactionInit(&game.reaction[i],(int32_t)CollisionLift(i)*256,0,f->face^1,1,7);
    State(f,f->hp?G_FALL:G_KO);f->age=1;
}
#endif
#if SFA2_STEP_FINISH
extern void StepFinish(uint8_t recovering,uint8_t ending);
#else
SCHEDULER_LOCAL __attribute__((noinline)) void StepFinish(uint8_t recovering,uint8_t ending){
    const uint16_t *input=tick_scratch.input;
    /* Original normal handler updates animation BEFORE collision dispatch. */
    for(uint8_t i=0;i<2;i++)if(IsNormal(&game.fighter[i])){
        Fighter *f=&game.fighter[i];
        if(f->age>NormalMoveAt(FighterStyle(i),NormalId(i)).total)State(f,Crouched(f)?G_CROUCH:G_IDLE);
        else f->age++;
    }
    
#if SFA2_FULL_ROSTER
    if(!ending){GenCountdown(0);GenCountdown(1);}
#endif
    uint8_t contacts=Connect(0)?1:0;if(Connect(1))contacts|=2;
    ResolveMelee(input,contacts);
    StepProjectiles(input,ending);
    /* The last wake-up pose remains protected for this collision pass. */
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&game.fighter[i];
        if((recovering&(1<<i))&&f->state==G_RISE&&f->age)f->age--;
    }
    /* A launched/hurt fighter cannot pull a grounded opponent along the stage.
     * Let the midpoint camera follow until the anchor reaches the screen edge. */
    int16_t separation=game.fighter[1].x-game.fighter[0].x;
    uint8_t anchor=GroundAnchor();
    if(Teleporting(0))anchor=2;else if(Teleporting(1))anchor=1;
    if(anchor){
        uint8_t standing=anchor-1,victim=standing^1;
        uint8_t state=game.fighter[victim].state;
        int16_t limit=state==G_FALL||state==G_KO||state==G_DOWNED||state==G_RISE?128:112;
        if(separation>limit||separation< -limit)game.fighter[victim].x=game.fighter[standing].x+(game.fighter[victim].x>game.fighter[standing].x?limit:-limit);
    }else if(game.fighter[0].state==G_THROWN||game.fighter[1].state==G_THROWN){
        /* Attached positions belong to the throw script, not body separation. */
    }else if(separation>112){
        game.fighter[0].x+=(separation-112+1)/2;
        game.fighter[1].x=game.fighter[0].x+112;
    }else if(separation< -112){
        game.fighter[1].x+=(-separation-112+1)/2;
        game.fighter[0].x=game.fighter[1].x+112;
    }
    /* Airborne fighters can cross. Separate their ground pushboxes on landing
     * rather than trapping overlapping fighters behind the movement guard. */
    if(!game.fighter[0].lift&&!game.fighter[1].lift&&game.fighter[0].state!=G_THROWN&&game.fighter[1].state!=G_THROWN&&!RecoveryRolling(0)&&!RecoveryRolling(1)&&!Teleporting(0)&&!Teleporting(1)){
        int16_t distance=game.fighter[1].x-game.fighter[0].x;
        if(distance>-20&&distance<20){
            if(anchor&&(game.fighter[2-anchor].state==G_FALL||game.fighter[2-anchor].state==G_KO||game.fighter[2-anchor].state==G_DOWNED||game.fighter[2-anchor].state==G_RISE)){
                uint8_t standing=anchor-1,victim=standing^1;
                int16_t next=game.fighter[standing].x+((distance<0)==(victim==0)?20:-20);
                if(next<0||next>368)next=game.fighter[standing].x+(next<0?20:-20);
                game.fighter[victim].x=next;
            }else{
            uint8_t first=distance<0;
            int16_t lo=(game.fighter[0].x+game.fighter[1].x)/2-10;
            if(lo<0)lo=0;
            if(lo>348)lo=348;
            game.fighter[first].x=lo;game.fighter[first^1].x=lo+20;
            }
        }
    }
    if(!ending&&((!game.fighter[0].hp&&game.fighter[0].state!=G_THROWN)||(!game.fighter[1].hp&&game.fighter[1].state!=G_THROWN))){
        for(uint8_t i=0;i<2;i++)if(game.fighter[i].hp){
            if(++game.fighter[i].wins==2)game.match_over=i+1;
        }
        ko_slow=90;ko_divider=3; /* Retain lethal-contact hitstop within slowdown. */
        game.round_delay=120; /* Double KO repeats the round without a point. */
        game.projectile[0].active=game.projectile[1].active=0;
    }
}
#endif
/* Sequential phases release their temporaries before deeper lookup/impact
 * calls. The final phase is tail-callable on AVR. */
#if !SFA2_GAME_SCHEDULER
void GameStep(uint16_t p0,uint16_t p1){
    uint8_t phase=StepPrepare(p0,p1);
    if(phase&128)return;
    StepFighters(phase&4);
    StepFinish(phase&3,phase&4);
}
__attribute__((noinline)) void GameTickPair(uint16_t player,uint16_t second){
    /* Only the internally generated CPU stream may carry command shortcuts. */
    player&=~(uint16_t)G_CPU_COMMAND;second&=~(uint16_t)G_CPU_COMMAND;
    game_gui_sound=0;
    uint16_t edge=player&~game.previous[0],edge2=second&~game.previous[1];
    if(game_campaign&&!game_menu){
        if(game_pause){
            uint16_t key=pause_owner?edge2:edge;
            game.previous[0]=player;game.previous[1]=second;
            game_voice[0]=game_voice[1]=VOICE_NONE;game_meter_event=0;
            if(key&(G_UP|G_DOWN)){game_pause=3-game_pause;game_gui_sound=1;}
            if(key&(G_START|G_B|G_A)){
                if(game_pause==2){GameOpenTitle();game.previous[0]=player;}
                else game_pause=0;
                game_gui_sound=2;
            }
            return;
        }
        if((edge|((game_mode==1)?edge2:0))&G_START){
            pause_owner=!(edge&G_START);game_pause=1;game_gui_sound=2;
            game.previous[0]=player;game.previous[1]=second;
            game_voice[0]=game_voice[1]=VOICE_NONE;game_meter_event=0;
            return;
        }
    }
    if(game_menu==3){
        if(game.tick<48){game.tick++;return;}
        game.previous[0]=player;game.previous[1]=second;
        if(game_prefight&&!--game_prefight){if(game.match_over)GameOpenSelect();else{game_menu=0;GameStartFight();}game.previous[0]=player;game.previous[1]=second;}
        return;
    }
    if(game_menu==2){
        game.previous[0]=player;
        if(edge&G_DOWN)game_title_choice=(game_title_choice+1)%3;
        else if(edge&G_UP)game_title_choice=(game_title_choice+2)%3;
        if(!game_title_choice){
            if(edge&G_RIGHT)game_difficulty=(game_difficulty+1)%3;
            else if(edge&G_LEFT)game_difficulty=(game_difficulty+2)%3;
        }
        if(edge&(G_UP|G_DOWN|(!game_title_choice?(G_LEFT|G_RIGHT):0)))game_gui_sound=1;
        if((edge&(G_START|G_B|G_A))&&game_title_choice<2){game_mode=game_title_choice;GameOpenSelect();game.previous[0]=player;game.previous[1]=second;game_gui_sound=2;}
        return;
    }
    if(game_menu){
        if(game_select_slot)edge=edge2;
        game.previous[0]=player;game.previous[1]=second;
        uint8_t selected=game_player;
        if(edge&(G_RIGHT|G_DOWN|G_LEFT|G_UP)){
            uint8_t steps=(edge&(G_DOWN|G_UP))?SELECT_COLUMNS:1;
            do {selected=FighterNext(selected,edge&(G_LEFT|G_UP));} while(--steps);
        }
        if(selected!=game_player){game_player=selected;game.tick=0;game_gui_sound=1;}
        game.tick++;
        if(edge&(G_START|G_A|G_B|G_X|G_Y|G_L|G_R)){
            if(game_mode==1&&!game_select_slot){select_first=game_player;game_select_slot=1;}
            else {
                game_opponent=game_mode==1?(game_player<3?(game_player+2)%3:game_player):0;
                if(game_mode==1)game_player=select_first;
                GameBeginMatch();
            }
            game.previous[0]=player;game.previous[1]=second;game_gui_sound=2;
        }
        return;
    }
    if(game_campaign&&game.match_over&&!game.round_delay&&presentation_mode==2){
        uint8_t next=game_opponent+1;
        while(next<FIGHTER_COUNT&&!FighterEnabled(FighterOpponent(next)))next++;
        if(!game_mode&&game.match_over==1&&next<FIGHTER_COUNT){game_opponent=next;GameBeginMatch();}
        else if(!game_mode&&game.match_over==1){game_menu=3;game_prefight=0;}
        else GameOpenSelect();
        return;
    }
    if(game_mode==1){GameStep(player,second);return;}
    /* Prefight still advances poses and the voice/countdown lock, but CPU
     * decisions are discarded there. Do not run AI against a frozen tick. */
    if(presentation_mode||game_prefight){GameStep(player,0);return;}
    if(game.hitstop||GameSuperPause()){GameStep(player,game.previous[1]);return;}
    /* Retain scheduled decisions, not stale targets. On resumption distance,
     * readiness and cancel legality are evaluated against the current state.
     * Holding the previous CPU buttons produces no new press edges. */
    if(!(game.tick&(game_difficulty==0?31:game_difficulty==1?15:7)))cpu_due|=1;
    if(!(game.tick&(game_difficulty==0?7:3)))cpu_due|=2;
    if(game_cpu_defer){GameStep(player,game.previous[1]);return;}
    Fighter *cpu=&game.fighter[1],*human=&game.fighter[0];
    int16_t distance=cpu->x-human->x;
    uint16_t toward=distance>0?G_LEFT:G_RIGHT,away=distance>0?G_RIGHT:G_LEFT,joy=0;
    if(distance<0)distance=-distance;
    if(distance>36)joy=toward;
    else if((human->state==G_PUNCH||human->state==G_KICK||human->state==G_CROUCH_PUNCH||human->state==G_CROUCH_KICK||human->state==G_JUMP)&&((game.tick>>4)&3)!=0)joy=away|(human->state==G_CROUCH_KICK?G_DOWN:0);
    if(cpu_due&1){
        game.random=game.random*17+43;
        if(game.super[1]>=48&&Ready(cpu)&&distance<80)joy=G_CPU_COMMAND|((game.random&32)?G_L:G_R);
        else if(distance<=24&&(game.random&32))joy=toward|G_Y;
        else if(distance>48&&!game.projectile[1].active)joy|=G_CPU_COMMAND|G_Y;
        else if(distance<48){
#ifdef __AVR__
            joy|=pgm_read_word(buttons+game.random%6);
#else
            joy|=buttons[game.random%6];
#endif
            joy|=(game.random&8)?G_DOWN:0;}
        else if((game.random&7)==0)joy|=G_UP;
    }
    if((cpu_due&2)&&cpu->hit_done&&Cancelable(1))joy=G_CPU_COMMAND|(game.super[1]>=48?G_L:distance<32?G_X:G_Y);
    cpu_due=0;
    if((joy&G_CPU_COMMAND)&&SequenceFighter(1)){
        if((joy&G_Y)&&(game.random&8))joy=G_CPU_COMMAND|G_A;
        if((joy&G_X)&&(game.random&16))joy=G_CPU_COMMAND|G_B;
    }
    if(cpu->state==G_THROWN&&!(game.tick&1))joy=toward|G_Y;
    if(cpu->state==G_DIZZY)joy=(game.tick&1)?G_LEFT|G_B:G_RIGHT|G_A;
    GameStep(player,joy);
}
void GameTick(uint16_t player){GameTickPair(player,0);}
#endif
#if !SFA2_THROWS
uint16_t GamePose(uint8_t i){
    if(presentation_mode==1||(presentation_mode==2&&(presentation_mask&(1<<i))))return presentation_pose[i];
    uint8_t state=game.fighter[i].state;
    if(state==G_THROW||state==G_THROWN||state==G_DIZZY){
        if(state==G_THROWN&&game.fighter[i].age==255)return command_victim_pose;
        uint16_t age=state==G_THROW?SequenceAge(i):game.fighter[i].age;
        uint8_t pose=state==G_DIZZY?DizzyPose(i,age):state==G_THROWN?ThrownPose(i,age):(game.throw_flags&64)?super_frame[i].pose:ThrowAt(i,age?age-1:0).pose;
        return selected_fighters[i].pose_base+pose;
    }
    if(SequenceFighter(i))return selected_fighters[i].pose_base+SequenceCurrent(i).pose;
    Fighter *f=&game.fighter[i];uint8_t step=30,style=FighterStyle(i);
    uint16_t base=selected_fighters[i].pose_base;
    if(game.air_guard[i]||(Recoiling(i)&&!AirAttack(f))||f->state==G_HIT)return base+ReactionFrameAt(style,(game.air_guard[i]||Recoiling(i))?19:game.reaction[i].script,game.air_guard[i]?1:game.hit_age[i]).pose;
    if(f->state==G_KEN_ROLL){
        uint8_t age=f->age?f->age-1:0;
        uint8_t moving=21+12*game.special_strength[i];
        static const uint8_t poses[] FLASH={129,132,101,104,103,102,101};
        uint8_t index=age<8?0:age<14?1:age<18?2:3+(((uint8_t)(age-18)/3)&3);
        return base+(age<moving?BYTE(poses[index]):age<moving+5?116:134);
    }
    if(f->state==G_SUPER)return base+super_frame[i].pose;
    if(f->state==G_AIR_TATSU)return base+AirFrameAt(style,game.special_strength[i],f->age,game.air[i].landing).pose;
    if(IsNormal(f)||AirAttack(f))return base+FighterFrame(i).pose;
    if(f->state==G_BLOCK||f->state==G_CROUCH_BLOCK||f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE){
        uint8_t script=f->state==G_BLOCK?0:f->state==G_CROUCH_BLOCK?1:f->state==G_RISE?8:game.reaction[i].script;
        uint8_t age=f->state==G_RISE?30-f->age:f->state==G_FALL?f->age:1;
        return base+ReactionFrameAt(style,script,age).pose;
    }
    if(Crouched(f))return base+5;
    if(f->state==G_KO)return base+ReactionFrameAt(style,game.reaction[i].script,game.reaction[i].phase<2?f->age:1).pose;
    if(f->state==G_WALK)step=(game.tick/5)&3;
    
    if(Profiled(f))return base+MotionFrameAt(style,ProfileId(i),f->age).pose;
    if(f->state==G_IDLE)return base+IdlePose(style,f->age);
    return style*32+step;
}
#endif


