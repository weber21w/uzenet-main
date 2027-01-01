#include "game.h"
#ifdef PRIMAL_RAGE
#include "primalrage_cadence.h"
#endif
#ifdef PRIMAL_RAGE
#define PRIMAL_PHASE_OPT __attribute__((optimize("tree-forwprop","tree-loop-optimize","move-loop-invariants")))
#else
#define PRIMAL_PHASE_OPT
#endif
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
#ifdef __AVR__
#include <avr/pgmspace.h>
#define FLASH PROGMEM
#define BYTE(x) pgm_read_byte(&(x))
#define WORD(x) pgm_read_word(&(x))
#else
#define FLASH
#define BYTE(x) (x)
#define WORD(x) (x)
#endif
/* Same display-lift saturation at every existing127/255 call site. */
/* Signed16 value, byte ceiling: unsigned comparison chooses the ceiling,
 * then the original sign bit selects zero for every negative value. */
static __attribute__((naked,noinline,noclone,const,section(".primal_pre_lut_code"))) uint8_t PrimalClampLift(int16_t value,uint8_t limit){
    __asm__("cp r22,r24\n\tcpc __zero_reg__,r25\n\tbrcc 1f\n\tmov r24,r22\n1: sbrc r25,7\n\tldi r24,0\n\tret");
}
/* Inputs must survive every simulation phase, but never overlap rendering.
 * Keep them above collision scratch and below the assembly lookup workspace. */
typedef struct {uint16_t input[2],edge[2],events[2];} TickScratch;
typedef char TickScratchFits[COMBAT_TICK_OFFSET+sizeof(TickScratch)<=COMBAT_SEQUENCE_OFFSET?1:-1];
#ifdef __AVR__
#define tick_scratch (*(TickScratch *)(walk_cache+COMBAT_TICK_OFFSET))
#else
static TickScratch tick_scratch;
#endif
/* Two airborne actors can span a raster boundary while fetching combat data.
 * Refill existing streams between simulation phases, with interrupts enabled.
 * This publishes no new audio event and is safe during rollback replay. */
#if defined(PRIMAL_RAGE) && defined(__AVR__)
extern void AudioRefill(void);
#define PRIMAL_AUDIO_SERVICE() AudioRefill()
#else
#define PRIMAL_AUDIO_SERVICE() ((void)0)
#endif
Game game;
#ifndef PRIMAL_RAGE
uint8_t game_cpu_defer;
static uint8_t cpu_due;
#endif
uint8_t game_opponent,game_player;
__attribute__((noinline,section(".primal_status_filler"))) uint8_t FighterIdentity(uint8_t slot){return slot?FighterOpponent(game_opponent):game_player;}
uint8_t game_menu,game_campaign;
uint8_t game_gui_sound;
uint8_t game_mode,game_difficulty=1,game_title_choice,game_pause,game_select_slot;
static uint8_t select_first,pause_owner;
uint16_t game_prefight;
uint8_t game_seconds;
uint8_t game_display_wins[2];
static uint8_t round_subsecond=55,round_timeout;
/* One divider advance per unpaused foreground service, including menus,
 * introductions and endings. Round initialization preserves its phase. */
static __attribute__((noinline)) void PrimalRoundClock(void){
    uint8_t next=round_subsecond-1;
    if(!next)next=110;
    round_subsecond=next;
}
uint8_t game_fight_voice; /* 1 queued, 2 playing; FIGHT holds until playback ends. */
#ifndef __AVR__
SelectedFighter selected_fighters[2];
#endif
/* Only contact attributes stay live; startup cost/gain/voice are consumed once. */
static struct {uint8_t level,shot,contacts;} sequence_action[2];
static uint8_t sequence_move[2];
static __attribute__((noinline,noclone)) uint8_t PrimalJumpMove(uint8_t move){return (move<=5)||((uint8_t)(move-24)<4);}
typedef char PrimalReadyStateValues[(G_IDLE==0&&G_WALK==1&&G_CROUCH==10)?1:-1];
#ifdef PRIMAL_RAGE
static uint8_t PrimalAirborne(uint8_t i);
static uint8_t PrimalLinked(uint8_t i);
#ifdef __AVR__
uint8_t PrimalGuard(uint8_t i,uint16_t input,uint8_t flags);
typedef char PrimalGuardLayout[sizeof(Fighter)==10&&offsetof(Fighter,state)==2&&offsetof(Fighter,face)==4&&offsetof(Fighter,lift)==6&&G_IDLE==0&&G_WALK==1&&G_CROUCH==10&&G_BLOCK==6&&G_CROUCH_BLOCK==13?1:-1];
#else
static uint8_t PrimalGuard(uint8_t i,uint16_t input,uint8_t flags);
#endif
static uint16_t PrimalCpuRecovery(uint16_t input);
static int16_t PrimalFrameDX(uint8_t i,SuperFrame frame,uint8_t move);
static void PrimalRecenter(uint8_t i,uint16_t before);
static uint16_t PrimalCurrentCenter(uint8_t i);
static int16_t PrimalDelta(uint8_t i,int16_t dx);
static uint16_t PrimalCombatIndex(SuperFrame frame,uint8_t move){return frame.combat+((move<73||move>81)?((uint16_t)(frame.flags&32)<<3):0);}
static void PrimalResetMotion(void);
static int32_t PrimalRootY(uint8_t i);
/* Arcade 2.0 contact trace: only the attacking actor holds for four fields.
 * Defender animation, recoil, timer, projectiles and audio keep running. */
static uint8_t primal_contact_pause[2],primal_replay[2];
#include "primalrage_normals_assets.h"
#include "primalrage_contact_clock.h"
typedef struct __attribute__((packed)){uint16_t base;uint8_t counter,interval,next;PrimalContactClock clock;uint8_t timer[2];} PrimalNormal;
/* This state consumes existing pre-palette alignment space. */
static PrimalNormal primal_normals[2] __attribute__((section(".bss.primal_state")))={0};
typedef char PrimalNormalStateFits[sizeof primal_normals==22?1:-1];
static uint8_t PrimalNormalOwned(uint8_t i){return (uint8_t)(sequence_move[i]-6)<12&&GAME_SLOT(game.fighter,i).state==G_SUPER;}
static void PrimalNormalContact(uint8_t i);

#include "primalrage_adaptive.h"
static uint16_t PrimalCpuData(uint16_t offset,uint8_t bytes);
#include "primalrage_damage.h"
#include "primalrage_completion_state.h"
/* Native CPU script clocks and random state are part of deterministic state. */
static struct __attribute__((packed)){
    uint32_t random;uint16_t script,sample;uint8_t timer,active,category;
} primal_cpu __attribute__((section(".bss.primal_state")))={0};
/* Shared arcade gameplay RNG: choices and contact guards consume one stream. */
static uint8_t PrimalCpuRandom(void){
    primal_cpu.random=primal_cpu.random*0xb90d12b9UL+0x38ce051fUL;
    return ((uint32_t)(primal_cpu.random>>16)*100)>>16;
}
/* Sequential foreground readers share the existing sequence lookup slot.
 * The complete CPU bank stays in one 64 KiB SPI page. Add its page offset
 * before widening, avoiding a redundant four-byte address addition. */
typedef char PrimalCpuPageFits[(PRIMAL_AI_BASE&65535UL)+PRIMAL_AI_MODIFIERS_DIRECTORY+16<=65536UL?1:-1];
static __attribute__((noinline,noclone)) uint16_t PrimalCpuData(uint16_t offset,uint8_t bytes){
    AudioRead((PRIMAL_AI_BASE&0xffff0000UL)+(uint16_t)(offset+(uint16_t)PRIMAL_AI_BASE),walk_cache+COMBAT_SEQUENCE_OFFSET,bytes);
    return *(uint16_t *)(walk_cache+COMBAT_SEQUENCE_OFFSET);
}
static uint8_t PrimalGuardFlags(uint8_t attacker,uint8_t move,uint8_t crouching){
    /* PR uses native projectile heights. The inherited fixed-height bytes
     * now locate this attacker's seven matchup/stance contact tables. */
    uint16_t offset=GAME_SLOT(selected_fighters,attacker).high_shot_height|((uint16_t)GAME_SLOT(selected_fighters,attacker).low_shot_height<<8);
    uint16_t index=((uint16_t)FighterIdentity(attacker^1)*128)|((uint8_t)((move&63)*2)|crouching);
    return PrimalCpuData(offset+index,1);
}
static uint16_t PrimalCpuGuardInput(uint16_t input,uint8_t flags,uint8_t away){
    uint8_t row=game_difficulty*8+primal_adaptive.level;
    PrimalCpuData(PRIMAL_AI_GUARD_DIRECTORY+row,1);
    if(PrimalCpuRandom()<=*(volatile uint8_t *)(walk_cache+COMBAT_SEQUENCE_OFFSET)){
        if(flags&1)away|=(flags&2)?G_UP:G_DOWN;
        return away;
    }
    return input;
}
#ifdef __AVR__
uint16_t PrimalCpuPad(uint8_t native);
typedef char PrimalCpuFaceOffset[offsetof(Game,fighter)+sizeof(Fighter)+offsetof(Fighter,face)==14?1:-1];
#else
static uint16_t PrimalCpuPad(uint8_t native){
    if(game.fighter[1].face)native=(native&~48)|((native&16)<<1)|((native&32)>>1);
    return (native&3)|((uint16_t)(native&12)<<6)|((uint16_t)(native&48)<<2)|((native&64)>>1)|((native&128)>>3);
}
#endif
#include "primalrage_commands.h"
#define BODY_GAP 0 /* Native body-center separation runs in StepFinish. */
#else
#define BODY_GAP 20
#define PrimalLinked(i) 0
#endif
static uint8_t sequence_age_high[2];
static uint8_t Sequenced(uint8_t i){return sequence_move[i]>=96||SequenceFighter(i);}
static int8_t sequence_air_bias[2];
uint16_t command_throw_profile;
static uint16_t command_victim_pose;
static __attribute__((noinline)) uint16_t SequenceAge(uint8_t i){return GAME_SLOT(game.fighter,i).age|((uint16_t)sequence_age_high[i]<<8);}
uint8_t game_voice[2]={VOICE_NONE,VOICE_NONE};
uint8_t game_sfx[2],game_meter_flash[2],game_super_ko;
static uint8_t shot_super;
static uint8_t Charged(uint8_t i){
#ifdef PRIMAL_RAGE
    return 0;
#else
    return sequence_move[i]<96&&(!SequenceFighter(i)||(GAME_SLOT(sequence_action,i).level&32));
#endif
}
static void SuperKO(uint8_t i){game_super_ko=150;game_sfx[i]=SFX_SUPER_KO;}
static uint8_t hurt_voice_next[2],ko_slow,ko_divider;
/* PR has no SFA2 KO slowdown; retain its serialized byte as round index. */
#define primal_round_index ko_slow
static OriginalMotion super_motion[2][2];
#ifdef PRIMAL_RAGE
/* The first two bytes own the camera. Six dormant motion bytes hold native
 * Power-command clocks, inside the existing rollback-covered range. */
#define primal_powers(i) ((uint8_t *)super_motion+2+(i)*3)
#define primal_history(i) ((PrimalBasicHistory *)((i)?game.pending_special:game.pending_normal))
typedef char PrimalPowerStorageFits[sizeof(super_motion)==8?1:-1];
typedef char PrimalHistoryStorageFits[sizeof(PrimalBasicHistory)==2&&sizeof(game.pending_normal)==2&&sizeof(game.pending_special)==2&&offsetof(Game,pending_normal)==59&&offsetof(Game,pending_special)==52?1:-1];
#endif
static union {OriginalMotion demon;uint8_t horn[6];} command_motion[2];
static SuperFrame super_frame[2];
static SuperCombat super_combat[2];
static uint8_t shot_wait[2],shot_released;
static uint16_t shot_y[2];
#ifdef PRIMAL_RAGE
#include "primalrage_stun.h"
#endif
#ifdef PRIMAL_RAGE
static uint16_t PrimalShotRemaining(uint8_t i){return GAME_SLOT(game.projectile,i).life|((uint16_t)(game.shot_fraction[i]>>6)<<8);}
static uint16_t PrimalShotDecrement(uint8_t i){uint16_t n=PrimalShotRemaining(i);if(n)n--;GAME_SLOT(game.projectile,i).life=n;game.shot_fraction[i]=(game.shot_fraction[i]&63)|((n>>8)<<6);return n;}
#endif
static void Voice(uint8_t fighter,uint8_t event);
static __attribute__((noinline)) void SequenceVoice(uint8_t i){
#ifdef __AVR__
    /* The entered frame/combat record is already copied out. Reuse the
     * foreground lookup scratch rather than growing the combat stack. */
    uint8_t *cue=walk_cache+COMBAT_SEQUENCE_OFFSET;
#else
    uint8_t cue[4];
#endif
    SequenceRead(i,GAME_SLOT(selected_fighters,i).attributes+SEQUENCE_ACTION_COUNT*sizeof(SequenceAction)+(uint16_t)sequence_move[i]*4,cue,4);
    for(uint8_t n=0;n<4;n+=2)if(cue[n]==GAME_SLOT(game.fighter,i).age)Voice(i,cue[n+1]);
}
static int16_t teleport_step[2];
uint8_t GameShotHeight(uint8_t i){
#ifdef PRIMAL_RAGE
return (shot_y[i]>>8)*7/5;
#else
return (FighterIdentity(i)==10||FighterIdentity(i)==12||(SFA2_FULL_ROSTER&&FighterIdentity(i)==17))?shot_y[i]>>8:FighterShotHeight(i,game.shot_strength[i]);
#endif
}
static int16_t Clamp(int16_t value);
/* Preserve every supplied pose/flag bit; share the directory index only. */
static __attribute__((noinline,noclone,pure)) uint16_t PrimalPoseIndex(uint8_t i,uint8_t pose,uint8_t flags){
    uint16_t relative;
    __asm__("mov %A0,%1\n\tclr %B0\n\tbst %2,4\n\tbld %B0,0\n\tbst %2,6\n\tbld %B0,1"
            : "=&r"(relative) : "r"(pose),"r"(flags) : "cc");
    return GAME_SLOT(selected_fighters,i).pose_base+relative;
}
static void SuperAdvance(uint8_t i){
    uint8_t move=sequence_move[i],age=++GAME_SLOT(game.fighter,i).age;
    if(!age)sequence_age_high[i]++;
    if(PrimalJumpMove(move)&&age>1)walk_cache[158]=(uint8_t)PrimalCurrentCenter(i);
    SuperFrame next=Sequenced(i)?SequenceFrameAt(i,move,SequenceAge(i)):SuperFrameAt(FighterStyle(i),game.special_strength[i],GAME_SLOT(game.fighter,i).age);
#ifdef PRIMAL_RAGE
    if(PrimalJumpMove(move)){
        teleport_step[i]=PrimalFrameDX(i,next,move);
        int16_t speed=*(int16_t *)(walk_cache+94); /* Already fetched by PrimalFrameDX. */
        int16_t reference=GAME_SLOT(game.fighter,i).face?-speed:speed;
        if(age==1||reference!=GAME_SLOT(game.air,i).vy)GAME_SLOT(game.air,i).vx=reference;
        GAME_SLOT(game.air,i).vy=reference;
        teleport_step[i]+= (GAME_SLOT(game.fighter,i).face?-GAME_SLOT(game.air,i).vx:GAME_SLOT(game.air,i).vx)-speed;
        int16_t height=*(int16_t *)(walk_cache+92); /* Same eight-byte motion record. */
        GAME_SLOT(game.air,i).height=height;GAME_SLOT(game.air,i).landing=1;
    }
#endif
    /* Air normals replace pose/combat, never the running jump trajectory.
     * Captures include twelve jump updates before the attack button. */
    Fighter *jumper=&GAME_SLOT(game.fighter,i);
    if(jumper->air_attack&&jumper->air_attack!=255){
        SuperFrame attack=SequenceFrameAt(i,game.normal_move[i],jumper->air_attack++);
        if(!attack.lift||!next.lift)jumper->air_attack=255;
        else {attack.lift=next.lift;attack.dx=next.dx;next=attack;}
    }
#ifndef PRIMAL_RAGE
    if(FighterIdentity(i)==12&&move>=78&&move<=81){
        Fighter *f=&GAME_SLOT(game.fighter,i);
        if(f->age==1){teleport_step[i]=(GAME_SLOT(game.fighter,i^1).x-f->x)*(f->face?-1:1)+next.dx;sequence_air_bias[i]=0;}
        next.dx=0;
        if((next.flags&64)&&f->age!=24){
            int16_t step=teleport_step[i]+sequence_air_bias[i];next.dx=step>>4;sequence_air_bias[i]=step&15;
        }
        if(next.flags&128){f->face=f->x>GAME_SLOT(game.fighter,i^1).x;sequence_air_bias[i]=0;}
    }
#endif
#ifdef PRIMAL_RAGE
    if(move>=82&&move<=94&&!next.lift&&(GAME_SLOT(sequence_action,i).level&64))sequence_air_bias[i]=0;
#endif
    if(sequence_air_bias[i]
#ifndef PRIMAL_RAGE
       &&!(next.flags&64)
#endif
       ){int16_t lift=(int16_t)next.lift+sequence_air_bias[i];next.lift=PrimalClampLift(lift,127);}
    if(age==1||next.combat!=GAME_SLOT(super_frame,i).combat
#ifdef PRIMAL_RAGE
       ||((next.flags^GAME_SLOT(super_frame,i).flags)&32)
#endif
      ){
        if(Sequenced(i))SequenceCombatRead(i,
#ifdef PRIMAL_RAGE
            PrimalCombatIndex(next,move),
#else
            next.combat,
#endif
            &GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));
        else SuperCombatRead(next.combat,0,&GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));
    }
#ifdef PRIMAL_RAGE
    if(move>=30||move>=82&&move<=94||FighterIdentity(i)==3&&(move==150||move==151)){
        uint8_t face=game.special_strength[i]&1;jumper->face=face^!!(next.flags&8);
        if(next.flags&4){jumper->x=Clamp(GAME_SLOT(game.fighter,i^1).x+(face?-next.dx:next.dx));next.dx=0;}
    }
#endif
    GAME_SLOT(super_frame,i)=next;
    if(PrimalJumpMove(move))PrimalRecenter(i,walk_cache[158]);
#ifndef PRIMAL_RAGE
    if(GAME_SLOT(sequence_action,i).level&SEQUENCE_VOICE_CUE)SequenceVoice(i);
#endif
#ifndef PRIMAL_RAGE
    if(next.flags&32)GAME_SLOT(game.projectile,i).active=0;
#endif
    /* Release belongs to the entered frame, including the pause-exit frame. */
    if(next.flags&2){
        if(!SequenceFighter(i))Voice(i,VOICE_FIREBALL);
        Fighter *f=&GAME_SLOT(game.fighter,i);Projectile *p=&GAME_SLOT(game.projectile,i);
        p->active=SequenceFighter(i)?GAME_SLOT(sequence_action,i).contacts:3+game.special_strength[i];
#ifndef PRIMAL_RAGE
        shot_super=(shot_super&~(1<<i))|(Charged(i)?1<<i:0);
#endif
        p->face=f->face;p->life=255;
        game.shot_strength[i]=SequenceFighter(i)?GAME_SLOT(sequence_action,i).shot:3+game.special_strength[i];
#ifdef PRIMAL_RAGE
        int16_t dx=SequenceShotWord(i,game.shot_strength[i],19);
        p->x=f->x+16+(f->face?-dx:dx);
        uint16_t life=SequenceShotWord(i,game.shot_strength[i],25);p->life=life;game.shot_fraction[i]=(life>>8)<<6;
        shot_y[i]=SequenceShotWord(i,game.shot_strength[i],21)<<8;
#else
        uint8_t dx=PrimalFighter(i)?30:FighterIdentity(i)==12?SequenceShotWord(i,game.shot_strength[i],19):38;
        p->x=f->x+16+(f->face?-dx:dx);
        if(FighterIdentity(i)==10||FighterIdentity(i)==12||(SFA2_FULL_ROSTER&&FighterIdentity(i)==17))shot_y[i]=(SequenceShotWord(i,game.shot_strength[i],21)+(uint16_t)f->lift*7/5)<<8;
#endif
#ifdef PRIMAL_RAGE
        shot_wait[i]=0;
#else
        game.shot_fraction[i]=shot_wait[i]=0;
#endif
        shot_released|=1<<i;
    }
}
uint8_t game_meter_event;
static void Voice(uint8_t fighter,uint8_t event){
    if(PrimalFighter(fighter))return;
    if(event==VOICE_SUPER&&!SequenceFighter(fighter))game_sfx[fighter]=SFX_SUPER_CHARGE;
    if(game_voice[fighter]==VOICE_NONE||VoicePriority(event)>=VoicePriority(game_voice[fighter]))game_voice[fighter]=event;
}
static __attribute__((noinline)) int16_t Clamp(int16_t x){
#ifdef PRIMAL_RAGE
return x< -128?-128:x>496?496:x; /* Body centers, not sprite roots, own the arena edges. */
#else
return x<0?0:x>368?368:x;
#endif
}
static OriginalMotion roll_motion[2];
static uint8_t roll_buffer[2]; /* Strength in bits 6..7, remaining input window below. */
#if SFA2_NET || SFA2_ROLLBACK
/* Explicit simulation ranges: no pointers, row caches, UART, local audio
 * cursors or wall-clock/CPU scheduling. Reset the same ranges at session start
 * so dormant state from previous offline matches cannot cause false desyncs. */
#ifdef __AVR__
const struct {uint8_t *p;uint8_t n;} primal_net_roots[] __attribute__((used,section(".primal_net_roots")))={
#define NET_STATE(v) {(uint8_t *)&(v),sizeof(v)}
    NET_STATE(game),NET_STATE(game_player),NET_STATE(game_opponent),
    NET_STATE(game_menu),NET_STATE(game_mode),NET_STATE(game_difficulty),
    NET_STATE(game_campaign),NET_STATE(game_pause),NET_STATE(game_select_slot),
    NET_STATE(select_first),NET_STATE(pause_owner),NET_STATE(game_prefight),
    NET_STATE(game_seconds),NET_STATE(round_subsecond),NET_STATE(round_timeout),
    NET_STATE(sequence_action),NET_STATE(sequence_move),NET_STATE(sequence_age_high),
    
#ifdef PRIMAL_RAGE
    NET_STATE(primal_normals),NET_STATE(primal_contact_pause),NET_STATE(primal_replay),NET_STATE(primal_combo),NET_STATE(primal_damage_status),NET_STATE(primal_commands),
    NET_STATE(primal_tribes),NET_STATE(primal_eat_target),NET_STATE(primal_finish),NET_STATE(primal_cpu),NET_STATE(primal_adaptive),
#endif
    NET_STATE(sequence_air_bias),NET_STATE(command_throw_profile),NET_STATE(command_victim_pose),
    NET_STATE(shot_super),NET_STATE(ko_slow),NET_STATE(ko_divider),
#ifndef PRIMAL_RAGE
    NET_STATE(roll_motion),NET_STATE(roll_buffer),
#endif
    NET_STATE(super_motion),NET_STATE(command_motion),
    NET_STATE(super_frame),NET_STATE(super_combat),
    NET_STATE(shot_wait),NET_STATE(shot_released),NET_STATE(shot_y),NET_STATE(teleport_step),
    NET_STATE(presentation_mode),NET_STATE(presentation_mask),NET_STATE(presentation_cursor),
    NET_STATE(presentation_wait),NET_STATE(presentation_pose)
#if SFA2_ROLLBACK
    ,NET_STATE(game_title_choice),NET_STATE(game_display_wins),NET_STATE(game_meter_flash),NET_STATE(game_super_ko),
    NET_STATE(hurt_voice_next),NET_STATE(game_voice),NET_STATE(game_sfx),
    NET_STATE(game_meter_event),NET_STATE(game_gui_sound)
#endif
#undef NET_STATE
};
const struct {uint8_t *p;uint8_t n;} net_state[] FLASH __attribute__((used,externally_visible))={
    {(uint8_t *)&game_voice,sizeof(game_voice)+sizeof(round_subsecond)+sizeof(game_difficulty)},
    {(uint8_t *)&primal_damage_status,sizeof(primal_damage_status)+sizeof(primal_commands)+sizeof(primal_eat_target)+sizeof(primal_tribes)+sizeof(primal_cpu)+sizeof(primal_adaptive)+sizeof(primal_finish)+sizeof(primal_combo)+sizeof(primal_normals)},
    {(uint8_t *)&command_victim_pose,sizeof(command_victim_pose)+sizeof(command_throw_profile)},
    {(uint8_t *)&presentation_pose,sizeof(presentation_pose)+sizeof(presentation_wait)+sizeof(shot_super)+sizeof(game_meter_event)+sizeof(ko_divider)+sizeof(command_motion)+sizeof(presentation_cursor)+sizeof(sequence_age_high)+sizeof(teleport_step)+sizeof(game_seconds)+sizeof(ko_slow)+sizeof(game_meter_flash)+sizeof(game_super_ko)+sizeof(super_motion)+sizeof(game_display_wins)+sizeof(presentation_mask)+sizeof(round_timeout)+sizeof(primal_replay)+sizeof(game_opponent)+sizeof(select_first)+sizeof(game_player)+sizeof(game_select_slot)+sizeof(game_title_choice)+sizeof(presentation_mode)+sizeof(game_prefight)+sizeof(game_gui_sound)+sizeof(pause_owner)+sizeof(game_menu)+sizeof(game_campaign)+sizeof(game_pause)+sizeof(sequence_air_bias)+sizeof(hurt_voice_next)},
    {(uint8_t *)&game_mode,sizeof(game_mode)+sizeof(super_frame)},
    {(uint8_t *)&primal_contact_pause,sizeof(primal_contact_pause)+sizeof(sequence_action)+sizeof(super_combat)+sizeof(game_sfx)},
    {(uint8_t *)&sequence_move,sizeof(sequence_move)},
    {(uint8_t *)&shot_y,sizeof(shot_y)+sizeof(shot_wait)+sizeof(shot_released)},
    {(uint8_t *)&game,sizeof(game)},
};
typedef char PrimalStateRangeFits0[(sizeof(game_voice)+sizeof(round_subsecond)+sizeof(game_difficulty))<=255?1:-1];
typedef char PrimalStateRangeFits1[(sizeof(primal_damage_status)+sizeof(primal_commands)+sizeof(primal_eat_target)+sizeof(primal_tribes)+sizeof(primal_cpu)+sizeof(primal_adaptive)+sizeof(primal_finish)+sizeof(primal_combo)+sizeof(primal_normals))<=255?1:-1];
typedef char PrimalStateRangeFits2[(sizeof(command_victim_pose)+sizeof(command_throw_profile))<=255?1:-1];
typedef char PrimalStateRangeFits3[(sizeof(presentation_pose)+sizeof(presentation_wait)+sizeof(shot_super)+sizeof(game_meter_event)+sizeof(ko_divider)+sizeof(command_motion)+sizeof(presentation_cursor)+sizeof(sequence_age_high)+sizeof(teleport_step)+sizeof(game_seconds)+sizeof(ko_slow)+sizeof(game_meter_flash)+sizeof(game_super_ko)+sizeof(super_motion)+sizeof(game_display_wins)+sizeof(presentation_mask)+sizeof(round_timeout)+sizeof(primal_replay)+sizeof(game_opponent)+sizeof(select_first)+sizeof(game_player)+sizeof(game_select_slot)+sizeof(game_title_choice)+sizeof(presentation_mode)+sizeof(game_prefight)+sizeof(game_gui_sound)+sizeof(pause_owner)+sizeof(game_menu)+sizeof(game_campaign)+sizeof(game_pause)+sizeof(sequence_air_bias)+sizeof(hurt_voice_next))<=255?1:-1];
typedef char PrimalStateRangeFits4[(sizeof(game_mode)+sizeof(super_frame))<=255?1:-1];
typedef char PrimalStateRangeFits5[(sizeof(primal_contact_pause)+sizeof(sequence_action)+sizeof(super_combat)+sizeof(game_sfx))<=255?1:-1];
typedef char PrimalStateRangeFits6[(sizeof(sequence_move))<=255?1:-1];
typedef char PrimalStateRangeFits7[(sizeof(shot_y)+sizeof(shot_wait)+sizeof(shot_released))<=255?1:-1];
typedef char PrimalStateRangeFits8[(sizeof(game))<=255?1:-1];
#else
const struct {uint8_t *p;uint8_t n;} net_state[] FLASH __attribute__((used,externally_visible))={
    {(uint8_t *)&game_voice,sizeof(game_voice)},
    {(uint8_t *)&round_subsecond,sizeof(round_subsecond)},
    {(uint8_t *)&game_difficulty,sizeof(game_difficulty)},
    {(uint8_t *)&primal_damage_status,sizeof(primal_damage_status)},
    {(uint8_t *)&primal_commands,sizeof(primal_commands)},
    {(uint8_t *)&primal_eat_target,sizeof(primal_eat_target)},
    {(uint8_t *)&primal_tribes,sizeof(primal_tribes)},
    {(uint8_t *)&primal_cpu,sizeof(primal_cpu)},
    {(uint8_t *)&primal_adaptive,sizeof(primal_adaptive)},
    {(uint8_t *)&primal_finish,sizeof(primal_finish)},
    {(uint8_t *)&primal_combo,sizeof(primal_combo)},
    {(uint8_t *)&primal_normals,sizeof(primal_normals)},
    {(uint8_t *)&command_victim_pose,sizeof(command_victim_pose)},
    {(uint8_t *)&command_throw_profile,sizeof(command_throw_profile)},
    {(uint8_t *)&presentation_pose,sizeof(presentation_pose)},
    {(uint8_t *)&presentation_wait,sizeof(presentation_wait)},
    {(uint8_t *)&shot_super,sizeof(shot_super)},
    {(uint8_t *)&game_meter_event,sizeof(game_meter_event)},
    {(uint8_t *)&ko_divider,sizeof(ko_divider)},
    {(uint8_t *)&command_motion,sizeof(command_motion)},
    {(uint8_t *)&presentation_cursor,sizeof(presentation_cursor)},
    {(uint8_t *)&sequence_age_high,sizeof(sequence_age_high)},
    {(uint8_t *)&teleport_step,sizeof(teleport_step)},
    {(uint8_t *)&game_seconds,sizeof(game_seconds)},
    {(uint8_t *)&ko_slow,sizeof(ko_slow)},
    {(uint8_t *)&game_meter_flash,sizeof(game_meter_flash)},
    {(uint8_t *)&game_super_ko,sizeof(game_super_ko)},
    {(uint8_t *)&super_motion,sizeof(super_motion)},
    {(uint8_t *)&game_display_wins,sizeof(game_display_wins)},
    {(uint8_t *)&presentation_mask,sizeof(presentation_mask)},
    {(uint8_t *)&round_timeout,sizeof(round_timeout)},
    {(uint8_t *)&primal_replay,sizeof(primal_replay)},
    {(uint8_t *)&game_opponent,sizeof(game_opponent)},
    {(uint8_t *)&select_first,sizeof(select_first)},
    {(uint8_t *)&game_player,sizeof(game_player)},
    {(uint8_t *)&game_select_slot,sizeof(game_select_slot)},
    {(uint8_t *)&game_title_choice,sizeof(game_title_choice)},
    {(uint8_t *)&presentation_mode,sizeof(presentation_mode)},
    {(uint8_t *)&game_prefight,sizeof(game_prefight)},
    {(uint8_t *)&game_gui_sound,sizeof(game_gui_sound)},
    {(uint8_t *)&pause_owner,sizeof(pause_owner)},
    {(uint8_t *)&game_menu,sizeof(game_menu)},
    {(uint8_t *)&game_campaign,sizeof(game_campaign)},
    {(uint8_t *)&game_pause,sizeof(game_pause)},
    {(uint8_t *)&sequence_air_bias,sizeof(sequence_air_bias)},
    {(uint8_t *)&hurt_voice_next,sizeof(hurt_voice_next)},
    {(uint8_t *)&game_mode,sizeof(game_mode)},
    {(uint8_t *)&super_frame,sizeof(super_frame)},
    {(uint8_t *)&primal_contact_pause,sizeof(primal_contact_pause)},
    {(uint8_t *)&sequence_action,sizeof(sequence_action)},
    {(uint8_t *)&super_combat,sizeof(super_combat)},
    {(uint8_t *)&game_sfx,sizeof(game_sfx)},
    {(uint8_t *)&sequence_move,sizeof(sequence_move)},
    {(uint8_t *)&shot_y,sizeof(shot_y)},
    {(uint8_t *)&shot_wait,sizeof(shot_wait)},
    {(uint8_t *)&shot_released,sizeof(shot_released)},
    {(uint8_t *)&game,sizeof(game)},
};
#endif
const uint8_t net_state_count FLASH __attribute__((used,externally_visible))=sizeof(net_state)/sizeof(net_state[0]);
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
#endif
#endif
#if defined(PRIMAL_RAGE) || SFA2_ROLLBACK
void GameRollbackClearEvents(void){
    game_voice[0]=game_voice[1]=VOICE_NONE;
    game_sfx[0]=game_sfx[1]=game_meter_event=game_gui_sound=0;
}
#endif
/* Foreground scratch retains P2's physical point and last valid pose for the first
 * partial-reset field. Round's sequence reads use [176,191), never this area. */
typedef struct __attribute__((packed)){int32_t y;int16_t x;SuperFrame frame;} PrimalResetPoint;
typedef char PrimalResetPointFits[112+sizeof(PrimalResetPoint)<COMBAT_TICK_OFFSET?1:-1];
#define primal_reset_point ((PrimalResetPoint *)(walk_cache+112))
static uint16_t PrimalCurrentCenter(uint8_t i);
static SuperFrame SequenceCurrent(uint8_t i);
static uint8_t PrimalBodyFlags(uint8_t i);
static int32_t PrimalBodyY(uint8_t i,uint16_t center,uint8_t flags);
static int32_t PrimalBodyX(uint8_t i,uint16_t center);
static void PrimalLongShift(uint8_t i,int32_t dx);
typedef struct __attribute__((packed)){uint8_t *address;uint8_t bytes;} PrimalClearRange;
static const PrimalClearRange primal_round_clear[] __attribute__((section(".primal_round_ranges"),used))={
    {(uint8_t *)(game_sfx),sizeof game_sfx},
    {(uint8_t *)(game_meter_flash),sizeof game_meter_flash},
    {(uint8_t *)(&game.projectile),offsetof(Game,normal_move)-offsetof(Game,projectile)},
    {(uint8_t *)(&game.pending_normal),offsetof(Game,push_fraction)-offsetof(Game,pending_normal)},
    {(uint8_t *)(&game.special_hurt),offsetof(Game,super)-offsetof(Game,special_hurt)},
    {(uint8_t *)(&game.dizzy),sizeof(Game)-offsetof(Game,dizzy)},
    {(uint8_t *)(sequence_age_high),sizeof sequence_age_high},
    {(uint8_t *)(sequence_air_bias),sizeof sequence_air_bias},
    {(uint8_t *)(sequence_move),sizeof(sequence_move)},
    {(uint8_t *)(primal_normals),sizeof primal_normals},
    {(uint8_t *)(primal_contact_pause),sizeof primal_contact_pause},
    {(uint8_t *)(primal_replay),sizeof primal_replay},
    {(uint8_t *)(primal_commands),sizeof primal_commands},
    {(uint8_t *)(sequence_action),sizeof(sequence_action)},
    {(uint8_t *)(super_frame),sizeof(super_frame)},
    {(uint8_t *)(shot_wait),sizeof(shot_wait)},
    {(uint8_t *)(primal_finish),sizeof primal_finish},
    {(uint8_t *)(&primal_cpu),sizeof primal_cpu},
    {(uint8_t *)(primal_eat_target),sizeof primal_eat_target},
};
typedef char PrimalClearFits0[(sizeof game_sfx)>0&&(sizeof game_sfx)<=255?1:-1];
typedef char PrimalClearFits1[(sizeof game_meter_flash)>0&&(sizeof game_meter_flash)<=255?1:-1];
typedef char PrimalClearFits2[(offsetof(Game,normal_move)-offsetof(Game,projectile))>0&&(offsetof(Game,normal_move)-offsetof(Game,projectile))<=255?1:-1];
typedef char PrimalClearFits3[(offsetof(Game,push_fraction)-offsetof(Game,pending_normal))>0&&(offsetof(Game,push_fraction)-offsetof(Game,pending_normal))<=255?1:-1];
typedef char PrimalClearFits4[(offsetof(Game,super)-offsetof(Game,special_hurt))>0&&(offsetof(Game,super)-offsetof(Game,special_hurt))<=255?1:-1];
typedef char PrimalClearFits5[(sizeof(Game)-offsetof(Game,dizzy))>0&&(sizeof(Game)-offsetof(Game,dizzy))<=255?1:-1];
typedef char PrimalClearFits6[(sizeof sequence_age_high)>0&&(sizeof sequence_age_high)<=255?1:-1];
typedef char PrimalClearFits7[(sizeof sequence_air_bias)>0&&(sizeof sequence_air_bias)<=255?1:-1];
typedef char PrimalClearFits8[(sizeof(sequence_move))>0&&(sizeof(sequence_move))<=255?1:-1];
typedef char PrimalClearFits9[(sizeof primal_normals)>0&&(sizeof primal_normals)<=255?1:-1];
typedef char PrimalClearFits10[(sizeof primal_contact_pause)>0&&(sizeof primal_contact_pause)<=255?1:-1];
typedef char PrimalClearFits11[(sizeof primal_replay)>0&&(sizeof primal_replay)<=255?1:-1];
typedef char PrimalClearFits12[(sizeof primal_commands)>0&&(sizeof primal_commands)<=255?1:-1];
typedef char PrimalClearFits13[(sizeof(sequence_action))>0&&(sizeof(sequence_action))<=255?1:-1];
typedef char PrimalClearFits14[(sizeof(super_frame))>0&&(sizeof(super_frame))<=255?1:-1];
typedef char PrimalClearFits15[(sizeof(shot_wait))>0&&(sizeof(shot_wait))<=255?1:-1];
typedef char PrimalClearFits16[(sizeof primal_finish)>0&&(sizeof primal_finish)<=255?1:-1];
typedef char PrimalClearFits17[(sizeof primal_cpu)>0&&(sizeof primal_cpu)<=255?1:-1];
typedef char PrimalClearFits18[(sizeof primal_eat_target)>0&&(sizeof primal_eat_target)<=255?1:-1];

/* Same positive byte ranges, caller-clobbered registers only. Foreground
 * interrupts remain enabled throughout this leaf zero-fill loop. */
static __attribute__((naked,noinline,noclone)) void PrimalRoundClear(void){
    __asm__("ldi r30,lo8(primal_round_clear)\n\tldi r31,hi8(primal_round_clear)\n\t"
            "ldi r18,19\n"
            "1: lpm r26,Z+\n\tlpm r27,Z+\n\tlpm r19,Z+\n"
            "2: st X+,__zero_reg__\n\tdec r19\n\tbrne 2b\n\tdec r18\n\tbrne 1b\n\tret");
}
typedef char PrimalClearAsmLayout[sizeof(PrimalClearRange)==3&&sizeof(primal_round_clear)/sizeof(primal_round_clear[0])==19?1:-1];
PRIMAL_PHASE_OPT static __attribute__((noinline,noclone)) void Round(uint8_t partial){
    if(partial){
        uint16_t center=PrimalCurrentCenter(1);
        primal_reset_point->frame=SequenceCurrent(1);
        primal_reset_point->x=PrimalBodyX(1,center);
        primal_reset_point->y=PrimalBodyY(1,center,PrimalBodyFlags(1));
        primal_round_index++;
    }

    PrimalRoundClear();
    shot_super=game_super_ko=0;
#ifndef PRIMAL_RAGE
    game_cpu_defer=cpu_due=0;
#endif
    
#ifdef PRIMAL_RAGE
    
    
    
    
    game.combo_hits[0]=game.combo_hits[1]=0;
#else
    memset(game.dizzy,0,sizeof game.dizzy);
    memset(game.dizzy_timer,0,sizeof game.dizzy_timer);
    memset(game.jump_dx,0,sizeof(game.jump_dx));
    memset(game.pending_special,0,sizeof(game.pending_special));
    memset(game.pending_normal,0,sizeof(game.pending_normal));
    memset(game.projectile,0,sizeof(game.projectile));
    memset(game.motion,0,sizeof(game.motion));
    memset(game.special_strength,0,sizeof(game.special_strength));
    memset(game.qcb,0,sizeof(game.qcb));
    memset(game.shot_fraction,0,sizeof(game.shot_fraction));
    memset(game.shot_strength,0,sizeof(game.shot_strength));
    memset(game.special_contacts,0,sizeof(game.special_contacts));
    memset(game.knockdown_ticks,0,sizeof(game.knockdown_ticks));
    memset(game.special_push,0,sizeof(game.special_push));
    memset(game.special_hurt,0,sizeof(game.special_hurt));
    memset(game.air_guard,0,sizeof(game.air_guard));
    memset(game.hit_age,0,sizeof(game.hit_age));
    memset(game.air,0,sizeof(game.air));
    memset(game.juggle_hits,0,sizeof(game.juggle_hits));
    memset(game.reaction,0,sizeof(game.reaction));
    memset(game.combo_hits,0,sizeof(game.combo_hits));
#endif
    if(!partial)game_seconds=60;round_timeout=0;
#ifndef PRIMAL_RAGE
    memset(command_motion,0,sizeof command_motion);memset(roll_motion,0,sizeof roll_motion);memset(roll_buffer,0,sizeof roll_buffer);memset(super_motion,0,sizeof super_motion);
#endif
    
    
    game.dizzy_pending=game.throw_flags=0;
    presentation_mode=presentation_mask=0;
    for(uint8_t i=0;i<2;i++){
        uint8_t wins=GAME_SLOT(game.fighter,i).wins,hp=GAME_SLOT(game.fighter,i).hp;
        game_display_wins[i]=wins;
        memset(&GAME_SLOT(game.fighter,i),0,sizeof(Fighter));
        GAME_SLOT(game.fighter,i).wins=wins;GAME_SLOT(game.fighter,i).hp=partial?hp:G_MAX_HP;
        GAME_SLOT(game.fighter,i).x=i?160:64;GAME_SLOT(game.fighter,i).face=i;
        #ifdef PRIMAL_RAGE
        game.dizzy_threshold[i]=68;
#else
        game.dizzy_threshold[i]=InteractionAt(i).threshold;
#endif
    }
    game.round_delay=game.hitstop=0;
    if(!partial)ko_divider=1; /* Own staged-reset policy: restart P2 pose on its next service. */
    if(!primal_round_index)primal_round_index=1;
    
#ifdef PRIMAL_RAGE
    
#endif
    
    
    
    
    
    
    
    game.motion[0].random=FighterIdentity(0)>=3?0:37;game.motion[1].random=FighterIdentity(1)>=3?0:83;
    
    
    
    shot_released=game_meter_event=0;
    
    
    
    
    
    
    
#ifdef PRIMAL_RAGE
    if(!partial){
        memset(primal_combo,0,sizeof primal_combo);
        memset(primal_damage_status,0,sizeof primal_damage_status);
    }
    
    
#endif
    
    
    
    
#ifdef PRIMAL_RAGE
    PrimalAiBegin();
    PrimalResetMotion();
    for(uint8_t i=0;i<2;i++){primal_tribes[i]=(PrimalTribe){GAME_SLOT(game.fighter,i).x-32,7,0,0,(uint8_t)((FighterIdentity(i)+i*3)%6)};}
    if(partial){
        round_timeout=5;
        /* Preserve the displayed frame if its restart is deferred. Native
         * journals show both readiness cases; their scheduling rule remains
         * a separate integration requirement, not a fighter-type table. */
        if(ko_divider&1)super_frame[1]=primal_reset_point->frame;
        for(uint8_t i=0;i<2;i++)
            PrimalLongShift(i,(i?primal_reset_point->x:-6144)-PrimalBodyX(i,PrimalCurrentCenter(i)));
        uint16_t center=PrimalCurrentCenter(1);
        GAME_SLOT(game.reaction,1).height=primal_reset_point->y-(int16_t)(int8_t)(center>>8)*64;
    }
#endif
}
void GameReset(void){primal_round_index=0;game_prefight=0;game_fight_voice=0;FighterSelect();hurt_voice_next[0]=hurt_voice_next[1]=0;game_voice[0]=game_voice[1]=VOICE_NONE;memset(&game,0,sizeof(game));game.random=37;game.damage_random=37;Round(0);}
void GameReloadFighters(void){FighterSelect();}
/* Combat fixtures may reset directly; every user-visible new fight starts here. */
void GameStartFight(void){GameReset();presentation_mode=1;PresentationBegin(0,0);PresentationBegin(1,0);if(game_campaign)game_prefight=284;}
static void MenuReset(void);
static void GameBeginMatch(void){
    MenuReset();
#ifdef PRIMAL_RAGE
    game_menu=4;game_prefight=150;
#else
    game_menu=3;game_prefight=423;
#endif
}
uint8_t GameRoundBanner(void){
    if(game_menu==2)return 8+game_difficulty+game_title_choice*3;
#ifndef PRIMAL_RAGE
    if(game_menu==1)return 17+game_select_slot;
#endif
    if(game_pause)return 5+game_pause;
#ifndef PRIMAL_RAGE
    if(!game_menu&&ko_slow)return 5;
#endif
    if(game_menu||!game_prefight)return 0;
    uint8_t round=primal_round_index-1;
    uint16_t elapsed=(round?174:284)-game_prefight;
    if(elapsed<(round?2:131))return 0;
    if(elapsed<(round?144:254))return round<3?round+1:3;
    return 4;
}
static void MenuReset(void){
    memset(&game,0,sizeof game);game_prefight=game_fight_voice=0;
    game_pause=0;ko_slow=game_super_ko=0;
    memset(game_sfx,0,sizeof game_sfx);memset(game_meter_flash,0,sizeof game_meter_flash);
    presentation_mode=presentation_mask=game_meter_event=0;
    game_voice[0]=game_voice[1]=VOICE_NONE;
}
void GameOpenSelect(void){game_menu=1;game_select_slot=0;if(!FighterEnabled(game_player))game_player=0;MenuReset();}
void GameOpenTitle(void){
#ifdef PRIMAL_RAGE
    primal_adaptive.stage=0;
#endif
    game_menu=2;MenuReset();
}
static __attribute__((noinline)) void State(Fighter *f,uint8_t state){
#ifdef PRIMAL_RAGE
if(state!=G_PRIMAL_REACTION)primal_replay[f!=game.fighter]=0;
#endif
f->state=state;f->age=0;f->hit_done=0;f->air_attack=0;sequence_age_high[f!=game.fighter]=(state==G_IDLE?64:0);if(state!=G_SUPER
#ifdef PRIMAL_RAGE
&&state!=G_PRIMAL_REACTION
#endif
&&sequence_move[f!=game.fighter]>=96)sequence_move[f!=game.fighter]=0;}
#ifdef PRIMAL_RAGE
static uint8_t Kind(Fighter *f){return 0;}
#else
static uint8_t Kind(Fighter *f){return f->state==G_CROUCH_PUNCH?4:f->state==G_CROUCH_KICK?5:f->state==G_KICK?1:f->state==G_JUMP?2:f->state==G_UPPERCUT?3:0;}
#endif
static uint8_t Crouched(Fighter *f){return f->state>=G_CROUCH&&f->state<=G_CROUCH_BLOCK;}
static __attribute__((noinline,noclone)) uint8_t PrimalGuardState(Fighter *f){return f->state==G_BLOCK||f->state==G_CROUCH_BLOCK;}
static __attribute__((noinline,noclone)) uint8_t Ready(Fighter *f){uint8_t state=f->state;return (state<2)|(state==G_CROUCH);}
static uint8_t ProfileId(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    if(f->state==G_JUMP)return 6+(!game.jump_dx[i]?0:((game.jump_dx[i]>0)!=f->face)?1:2);
    return (f->state==G_TATSU?9:f->state==G_UPPERCUT?3:0)+game.special_strength[i];
}
#ifdef PRIMAL_RAGE
static uint8_t Profiled(Fighter *f){return 0;}
#else
static uint8_t Profiled(Fighter *f){return f->state==G_JUMP||f->state==G_FIREBALL||f->state==G_UPPERCUT||f->state==G_TATSU;}
#endif
#ifdef PRIMAL_RAGE
static uint8_t Recoiling(uint8_t i){return 0;}
#else
static uint8_t Recoiling(uint8_t i){return GAME_SLOT(game.fighter,i).state==G_JUMP&&GAME_SLOT(game.reaction,i).profile==4;}
#endif
static uint8_t Displaced(uint8_t i){
    uint8_t s=GAME_SLOT(game.fighter,i).state;
    return s==G_PRIMAL_REACTION||s==G_HIT||s==G_BLOCK||s==G_CROUCH_BLOCK||s==G_FALL||s==G_DOWNED||s==G_RISE||s==G_KO||Recoiling(i);
}
/* One-based grounded anchor; zero keeps the ordinary two-fighter constraint. */
static uint8_t GroundAnchor(void){
    for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).lift&&(GAME_SLOT(game.fighter,i).state==G_FALL||GAME_SLOT(game.fighter,i).state==G_KO||GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION)&&!GAME_SLOT(game.fighter,i^1).lift)return (i^1)+1;
    for(uint8_t i=0;i<2;i++)if(Displaced(i)&&!Displaced(i^1)&&!GAME_SLOT(game.fighter,i^1).lift)return (i^1)+1;
    return 0;
}
#ifdef PRIMAL_RAGE
static uint8_t AirAttack(Fighter *f){return 0;}
#else
static uint8_t AirAttack(Fighter *f){return f->state==G_JUMP&&f->air_attack&&f->air_attack!=255;}
#endif
static uint8_t Teleporting(uint8_t i){
#ifdef PRIMAL_RAGE
return GAME_SLOT(game.fighter,i).state==G_SUPER&&(FighterIdentity(i)==2||FighterIdentity(i)==6)&&PrimalNativeMove(i)==34&&!(GAME_SLOT(super_combat,i).shape.mask&7);
#else
return GAME_SLOT(game.fighter,i).state==G_SUPER&&(GAME_SLOT(super_frame,i).flags&64);
#endif
}
static uint8_t Invulnerable(Fighter *f){
#ifdef PRIMAL_RAGE
    if(GAME_SLOT(primal_combo,(f!=game.fighter)).damage&128)return 1;
#endif
    if(f->state==G_THROW||f->state==G_THROWN)return 1;
    if(f->state==G_SUPER||f->state==G_PRIMAL_REACTION)return !(GAME_SLOT(super_combat,(f!=game.fighter)).shape.mask&7);
#ifndef PRIMAL_RAGE
    if(f->state==G_UPPERCUT){
        uint8_t i=(f!=game.fighter),mask;MotionFrame frame=MotionFrameAt(FighterStyle(i),ProfileId(i),f->age);
        NormalRead(&mask,&motion_shapes[frame.shape].mask,1);return !(mask&7);
    }
#endif
#ifdef PRIMAL_RAGE
    if(f->state==G_FALL&&GAME_SLOT(game.reaction,(f!=game.fighter)).script>=154)return GAME_SLOT(game.reaction,(f!=game.fighter)).script==156;
    return (f->state==G_FALL&&!f->lift)||f->state==G_RISE||
        (f->state==G_DOWNED&&GAME_SLOT(game.reaction,(f!=game.fighter)).script!=74);
#else
    return (f->state==G_FALL&&!f->lift)||f->state==G_DOWNED||f->state==G_RISE;
#endif
}
#ifdef PRIMAL_RAGE
static uint8_t IsNormal(Fighter *f){return 0;}
#else
static uint8_t IsNormal(Fighter *f){return f->state==G_PUNCH||f->state==G_KICK||f->state==G_CROUCH_PUNCH||f->state==G_CROUCH_KICK;}
#endif
static uint8_t NormalId(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t id=game.normal_move[i];
    uint8_t base=f->state==G_CROUCH_PUNCH?6:f->state==G_CROUCH_KICK?9:f->state==G_KICK?3:f->state==G_JUMP?12:0;
    uint8_t limit=base==12?12:3,relative=id-base;
    return relative<limit?id:base;
}
static uint8_t AttackButton(uint16_t edge){
    if(edge&G_B)return 0;
    if(edge&G_Y)return 1;
    if(edge&G_L)return 2;
    if(edge&G_A)return 3;
    if(edge&G_X)return 4;
    if(edge&G_R)return 5;
    return 255;
}
static inline uint8_t NormalButton(uint16_t input,uint16_t edge){
#ifdef PRIMAL_RAGE
    /* A newly completed Quick+Fierce pair selects the heavy normal.
     * Releasing one button leaves the other held without a new attack. */
    const uint16_t high=G_B|G_Y,low=G_A|G_X;
    if((edge&high)&&(input&high)==high)return 2;
    if((edge&low)&&(input&low)==low)return 5;
#else
    (void)input;
#endif
    return AttackButton(edge);
}
static uint8_t Cancelable(uint8_t i){
    return IsNormal(&GAME_SLOT(game.fighter,i))&&NormalSpecialCancelable(NormalId(i),GAME_SLOT(game.fighter,i).age);
}
static OriginalNormalEntry FighterFrame(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    return NormalFrameAt(FighterStyle(i),NormalId(i),f->state==G_JUMP?f->air_attack:f->age);
}
static SuperFrame SequenceCurrent(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t move=0,age=f->age+1;
    if(round_timeout==5&&i&&(ko_divider&1))return GAME_SLOT(super_frame,i);
    if(f->state==G_SUPER||f->state==G_PRIMAL_REACTION||(round_timeout==2&&GAME_SLOT(game.reaction,i).script==154))return GAME_SLOT(super_frame,i);
#ifdef PRIMAL_RAGE
    if(f->state==G_DOWNED||f->state==G_KO||f->state==G_FALL||f->state==G_RISE)
        return SequenceFrameAt(i,GAME_SLOT(game.reaction,i).script,f->age);
#endif
    if(f->state==G_WALK){
#ifdef PRIMAL_RAGE
        move=sequence_move[i];age=f->age?f->age:1;
#else
        move=game.previous[i]&(f->face?G_RIGHT:G_LEFT)?2:1;age=game.tick%SequenceProfileAt(i,move).count+1;
#endif
    }
    else if(Crouched(f)&&f->state!=G_CROUCH_BLOCK){move=3;
#ifdef PRIMAL_RAGE
        age=f->age?f->age:1;
#else
        age=1;
#endif
    }
    else if(f->state==G_IDLE
#ifndef PRIMAL_RAGE
            ||f->state==G_DIZZY
#endif
           )age=f->age+1;
    else{
        uint8_t script=f->state==G_BLOCK?0:f->state==G_CROUCH_BLOCK?1:f->state==G_RISE?8:GAME_SLOT(game.reaction,i).script;
        move=51+script;age=f->state==G_HIT?game.hit_age[i]:f->state==G_RISE?30-f->age:f->state==G_KO&&GAME_SLOT(game.reaction,i).phase==5?255:f->state==G_FALL||f->state==G_KO?f->age:1;
        if(script==20&&age)age=(age-1)%12+1;
    }
    return SequenceFrameAt(i,move,age);
}
static void FighterShape(uint8_t i,NormalShape *shape){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    if(f->state==G_SUPER||f->state==G_PRIMAL_REACTION){*shape=GAME_SLOT(super_combat,i).shape;return;}
    if(SequenceFighter(i)){SuperFrame f=SequenceCurrent(i);SequenceCombatRead(i,
#ifdef PRIMAL_RAGE
      PrimalCombatIndex(f,GAME_SLOT(game.fighter,i).state==G_FALL||GAME_SLOT(game.fighter,i).state==G_DOWNED||GAME_SLOT(game.fighter,i).state==G_KO||GAME_SLOT(game.fighter,i).state==G_RISE?GAME_SLOT(game.reaction,i).script:sequence_move[i]),
#else
      f.combat,
#endif
      shape,sizeof *shape);return;}
    if(game.air_guard[i]||(Recoiling(i)&&!AirAttack(f))||(f->state==G_HIT&&!game.special_hurt[i])){
        ReactionFrame frame=ReactionFrameAt(FighterStyle(i),(game.air_guard[i]||Recoiling(i))?19:GAME_SLOT(game.reaction,i).script,game.air_guard[i]?1:game.hit_age[i]);
        NormalRead(shape,&reaction_shapes[frame.shape],sizeof *shape);return;
    }
    if(f->state==G_FALL||f->state==G_BLOCK||f->state==G_CROUCH_BLOCK){
        ReactionFrame frame=ReactionFrameAt(FighterStyle(i),f->state==G_FALL?GAME_SLOT(game.reaction,i).script:f->state==G_CROUCH_BLOCK?1:0,f->state==G_FALL?f->age:1);
        NormalRead(shape,&reaction_shapes[frame.shape],sizeof *shape);return;
    }
    if(f->state==G_AIR_TATSU){
        AirFrame frame=AirFrameAt(FighterStyle(i),game.special_strength[i],f->age,GAME_SLOT(game.air,i).landing);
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
static int16_t CollisionLift(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);
#ifndef PRIMAL_RAGE
    if(f->state==G_FALL||Recoiling(i))return (GAME_SLOT(game.reaction,i).height+255)>>8;
#endif
#ifndef PRIMAL_RAGE
    if(f->state==G_AIR_TATSU)return (GAME_SLOT(game.air,i).height+255)>>8;
    if(f->state==G_TATSU||f->state==G_UPPERCUT){
        MotionFrame frame=MotionFrameAt(FighterStyle(i),ProfileId(i),f->age);
        return ((uint16_t)frame.lift*7+((frame.flags>>2)&7)-3)/5;
    }
#endif
    return (int16_t)f->lift*7/5;
}
#if defined(PRIMAL_RAGE) && defined(__AVR__)
#include "primalrage_collision.h"
#endif
typedef char CollisionScratchFits[2*sizeof(NormalShape)<=COMBAT_GRAB_OFFSET?1:-1];
static uint8_t NormalConnect(uint8_t i){
#if defined(PRIMAL_RAGE) && defined(__AVR__)
    return PrimalConnect(i,0);
#else
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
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
    OriginalOrigin aa={(a->x*32+12)/25,-CollisionLift(i),!a->face};
    OriginalOrigin bb={(b->x*32+12)/25,-CollisionLift(i^1),!b->face};
    uint8_t hits=0;
    for(uint8_t slot=0;slot<3;slot++)
        if((hurt->mask&(1<<slot))&&OriginalOverlap(aa,attack->boxes[3],bb,hurt->boxes[slot])){
            if(!SFA2_FULL_ROSTER)return 1;
            hits|=1<<slot;
        }
    return hits;
#endif
}
/* Original QCF/DP/QCB parsers run before state eligibility, including hitstop.
 * The timeout distribution is original; the random stream is independent. */
static uint8_t MotionSample(Motion *m,OriginalMotion *track,uint8_t dp,uint8_t dir,uint8_t events){
    uint8_t seed=m->random*109+89,timeout,old=track->step;
    NormalRead(&timeout,&motion_timeouts[seed>>3],1);
    uint8_t result=OriginalMotionStep(track,dp,dir,events,timeout);
    if(track->step>old||(old==2&&result))m->random=seed;
    return result;
}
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
static __attribute__((noinline)) uint8_t SuperLevel(uint8_t i,uint8_t buttons){
    uint8_t level=(buttons&1)+((buttons>>1)&1)+((buttons>>2)&1),available=game.super[i]/48;
    return level>available?available:level;
}
static uint8_t Command(uint8_t i,uint16_t input,uint16_t events){
    Fighter *f=&GAME_SLOT(game.fighter,i);Motion *m=&GAME_SLOT(game.motion,i);
    uint8_t face=f->x>GAME_SLOT(game.fighter,i^1).x;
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
    if(MotionSample(m,&GAME_SLOT(game.qcb,i),2,dir,kicks))return G_TATSU|(strength<<5);
    return 0;
}
static void GainSuper(uint8_t i,uint8_t amount){
#ifndef PRIMAL_RAGE
    if(!GAME_SLOT(game.fighter,i^1).hp)return;
    uint8_t old=game.super[i]/48;
    uint16_t value=game.super[i]+amount;game.super[i]=value>G_MAX_SUPER?G_MAX_SUPER:value;
    if(game.super[i]/48>old){game_meter_event|=1<<i;game_meter_flash[i]=32;}
#endif
}
/* Both contact paths supply recovered impact data; no fallback hit profile. */
#ifdef PRIMAL_RAGE
#include "primalrage_ground_recoil.h"
#include "primalrage_motion.h"
#include "primalrage_normals.h"
/* Full arcade clips own flight, sliding landing and wake-up. No interrupt
 * masking or pulse waits: one actor step per field, included in rollback.
 * Air paths retain sampled animation timing; a starting-height bias fades out
 * during descent to adapt the arcade's pose-dependent floor to our flat arena. */
static __attribute__((noinline)) void PrimalReaction(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    if(r->phase==5)return;
    if(r->script>=154&&r->script<=156){PrimalAirAdvance(i);return;}
    if(f->age>=SequenceProfileAt(i,r->script).count){
        if((r->script==74||r->script==77||r->script==80)&&f->state==G_KO){r->phase=5;return;}
        if(r->script==75){
            uint16_t before=PrimalCurrentCenter(i);
            f->lift=0;State(f,G_IDLE);
            if(round_timeout==2)PrimalRecenter(i,before);
            return;
        }
        r->script=r->script==73?74:r->script==76?77:r->script==79?80:75;
        if(f->state!=G_KO)State(f,r->script==75?G_RISE:G_DOWNED);
        f->age=0;
        if(r->script==75)PrimalDamageStatusBegin(i);
        if(r->script!=75)game_sfx[i]=SFX_LAND;
    }
    if(r->script==75){PrimalRiseAdvance(i,round_timeout==2?PrimalCurrentCenter(i):0);return;}
    SuperFrame frame=SequenceFrameAt(i,r->script,++f->age);
    int16_t lift=frame.lift;
    if(r->script==76||r->script==79){
        uint8_t weight=(frame.flags&15)|((frame.flags>>1)&16);
        lift+=(int16_t)sequence_air_bias[i]*weight/16;
    }
    f->x=Clamp(f->x+(r->vx>0?frame.dx:-frame.dx));
    f->lift=PrimalClampLift(lift,255);
}
#endif

static uint8_t Strike(uint8_t target,uint8_t face,uint8_t damage,uint8_t chip,uint8_t level,uint16_t input,const NormalImpact *normal,uint8_t special,uint8_t launch){
    Fighter *b=&GAME_SLOT(game.fighter,target);
    Fighter *attacker=&GAME_SLOT(game.fighter,target^1);
    uint16_t away=face?G_LEFT:G_RIGHT;
#ifdef PRIMAL_RAGE
    uint8_t grounded=!PrimalAirborne(target)&&b->state!=G_JUMP;
    uint8_t air_block=0; /* Arcade air contacts enter recoil, never SFA2 air guard. */
#else
    uint8_t air_block=b->state==G_JUMP&&b->lift&&(!b->air_attack||b->air_attack==255)&&
        (level==3||attacker->lift)&&!(launch&128)&&
        (input&away)&&!(input&(away==G_LEFT?G_RIGHT:G_LEFT));
#endif
#ifdef PRIMAL_RAGE
#endif
    uint8_t crouching=Crouched(b);
#ifdef PRIMAL_RAGE
    /* Live native stance belongs to the playing command, and survives a
     * second hit during recoil. Keep the draw-state predicate separate. */
    if(b->state==G_SUPER||b->state==G_PRIMAL_REACTION)crouching=!!(GAME_SLOT(super_combat,target).shape.boxes[1].half_width&64);
    else if(b->state==G_HIT)crouching=GAME_SLOT(game.reaction,target).script>=16;
    uint8_t flags=PrimalGuardFlags(target^1,level==3?32+game.shot_strength[target^1]:PrimalNativeMove(target^1),crouching);
    uint8_t ready=PrimalGuard(target^1,away,0);
    if(!game_mode&&target==1&&ready)input=PrimalCpuGuardInput(input,flags,away);
    uint8_t blocked=PrimalGuard(target^1,input,flags);
#else
    uint8_t blocked=!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
        (level!=1||(input&G_DOWN))&&(level!=2||!(input&G_DOWN))&&
        (input&away)&&!(input&(away==G_LEFT?G_RIGHT:G_LEFT));
    blocked|=air_block;
#endif
#ifdef PRIMAL_RAGE
    if(level!=3&&attacker->state==G_SUPER&&!PrimalNormalOwned(target^1)&&sequence_move[target^1]>=6&&
       sequence_move[target^1]<=44&&!game.normal_move[target^1])
        game.normal_move[target^1]=attacker->age+2;
    /* Air overlays need normal_move for their clip. Reuse the dormant
     * reaction script byte for the same contact gate while jumping. */
    if(level!=3&&attacker->state==G_SUPER&&PrimalJumpMove(sequence_move[target^1])&&
       attacker->air_attack&&attacker->air_attack!=255&&!GAME_SLOT(game.reaction,target^1).script)
        GAME_SLOT(game.reaction,target^1).script=attacker->age+2;
#endif
    uint8_t sound_strength=normal->strength;
#ifndef PRIMAL_RAGE
    if(sound_strength>2)sound_strength=2;
#endif
    game_sfx[target]=blocked?SFX_BLOCK_LIGHT+sound_strength:SFX_HIT_LIGHT+sound_strength+(sound_strength==2&&(game.tick&1));
#ifdef PRIMAL_RAGE
    /* PR records contain only ordinary/knockdown reactions (0/4) and
     * sound strengths 0..2, checked against every packaged attack. */
    uint8_t fall=!blocked&&(level==4||normal->reaction==4||!grounded);
#else
    uint8_t fall=!blocked&&(level==4||normal->reaction==4||(special&&(normal->reaction==7||normal->reaction==11||normal->reaction==12||normal->reaction==19))||b->lift||b->state==G_JUMP);
#endif
#ifdef PRIMAL_RAGE
    {
        uint8_t dizzy=PrimalDazed(target)?0:game.dizzy[target]+(blocked?normal->low_variance:normal->dizzy);
        game.dizzy[target]=dizzy>68?68:dizzy;
        if(!blocked&&dizzy>=game.dizzy_threshold[target])game.dizzy_pending|=1<<target;
    }
#else
    if(!blocked){
        /* C0:A768-A792: accumulate attack byte 8, expire after 210 updates.
         * C0:AB69 converts the threshold-crossing contact into a knockdown. */
        uint16_t dizzy=(b->state==G_DIZZY?0:game.dizzy[target])+normal->dizzy;
        game.dizzy[target]=dizzy>255?255:dizzy;game.dizzy_timer[target]=210;
        if(dizzy>=game.dizzy_threshold[target]){
            game.dizzy_pending|=1<<target;game.dizzy[target]=game.dizzy_timer[target]=0;fall=1;
        }
    }
#endif
    /* C0:A3E0-A409: recoil direction is independent of guard facing. */
    if(!blocked&&level!=3&&attacker->state==G_SUPER){
        uint8_t flags=GAME_SLOT(super_frame,target^1).flags;
        if(flags&8)face=attacker->x>=b->x;
        else if(flags&4)face^=1;
    }
#ifndef PRIMAL_RAGE
    if(fall){
        int32_t height=b->state==G_FALL?GAME_SLOT(game.reaction,target).height:b->state==G_AIR_TATSU?GAME_SLOT(game.air,target).height:(int32_t)CollisionLift(target)*256;
        uint8_t reaction=normal->reaction;
        uint8_t forced=(game.dizzy_pending&(1<<target))|| (reaction==11?0:!b->lift||reaction==4||(special&&(launch&64)));
        ReactionInit(&GAME_SLOT(game.reaction,target),height,special?launch&63:reaction==4?7:0,face,forced,reaction);
    }
#endif
    if(blocked)damage=chip;
    /* C0:AAA2-AAEB: attack byte 15, halved on guard; victim gets 3 on hit.
     * C0:A64A awards meter before applying this contact's damage. */
    uint8_t gain=normal->meter;
    GainSuper(target^1,blocked?gain>>1:gain);GainSuper(target,blocked?0:3);
#ifdef PRIMAL_RAGE
    PrimalLife(target,damage,blocked);
#else
    b->hp=b->hp>damage?b->hp-damage:0;
#endif
    if(!b->hp){
#ifndef PRIMAL_RAGE
        if(level==3?(shot_super&(1<<(target^1))):attacker->state==G_SUPER&&Charged(target^1))SuperKO(target^1);
#endif
        Voice(target,VOICE_DEFEAT);
#ifndef PRIMAL_RAGE
        if(!fall)ReactionInit(&GAME_SLOT(game.reaction,target),(int32_t)CollisionLift(target)*256,0,face,1,7);
#endif
        GAME_SLOT(game.reaction,target).forced=1;fall=1;
    }
    else if(!blocked&&damage){
        Voice(target,VOICE_HIT1+hurt_voice_next[target]);
        if(++hurt_voice_next[target]==3)hurt_voice_next[target]=0;
    }
    int16_t pushed=b->x+((special||air_block
#ifdef PRIMAL_RAGE
        ||!grounded
#endif
        )?0:(face?-4:4));
    b->x=Clamp(pushed);
    if(!fall&&!air_block)b->lift=0;
    /* At a wall, transfer the blocked displacement back to the melee attacker.
     * Projectile impacts must not move their distant owner. level 3 is a shot. */
    if(level!=3){
        Fighter *a=&GAME_SLOT(game.fighter,target^1);
        a->x=Clamp(a->x-(pushed-b->x));
    }
    uint8_t pause=normal->pause;
#ifdef PRIMAL_RAGE
    primal_contact_pause[target]=0; /* An interrupted attacker recoils now. */
    if(level!=3&&attacker->state==G_SUPER){if(PrimalNormalOwned(target^1))PrimalNormalContact(target^1);else primal_contact_pause[target^1]=pause;}
    GAME_SLOT(primal_normals,target).clock.hold=GAME_SLOT(primal_normals,target).clock.window=0;
    /* Native stance and low/fast flags select the hurt command list. Its
     * signed attack modifier changes the animation interval, not hit pause. */
    uint8_t recovery=16+((flags>>2)&31);
    if(blocked)recovery=flags&128?1:29;
#else
    if(game.hitstop<pause)game.hitstop=pause;
    uint8_t recovery=special?ImpactByte(&special_recovery[normal->strength])-blocked:NormalRecovery(*normal,blocked);
#endif
    game.air_guard[target]=air_block&&b->hp?23:0;
    if(game.air_guard[target]){
        int32_t h=Recoiling(target)?GAME_SLOT(game.reaction,target).height:AirBegin(b->age,ProfileId(target)-6,b->face,0).height;
        GAME_SLOT(game.reaction,target)=(ReactionMotion){h,222,face?-875:875,4096,4,0,0,19};
        b->air_attack=0;
    }
    if(!air_block||!b->hp){
        State(b,b->hp?(fall?G_FALL:blocked?(input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK):G_HIT):G_KO);
        b->age=fall?1:recovery;
    }
    if(b->state==G_HIT){
#ifdef PRIMAL_RAGE
        /* PR's generated impacts use native grounded/knockdown reactions
         * (0/4). The inherited SFA2 reaction-2 branch is unreachable. */
        GAME_SLOT(game.reaction,target).script=10+(crouching?6:0)+sound_strength;
#else
        GAME_SLOT(game.reaction,target).script=10+(crouching?6:normal->reaction==2?3:0)+sound_strength;
#endif
        game.hit_age[target]=1;
    }
    if(!blocked&&game.combo_hits[target]<31)game.combo_hits[target]++;
#ifdef PRIMAL_RAGE
    if(!blocked&&game.combo_hits[target]>=13)GAME_SLOT(primal_combo,target).damage|=128;
#endif
    if(blocked){
#ifdef PRIMAL_RAGE
        /* Native $167A4 uses a one-field guard for attack flag $20. This
         * counter has no native contact-limit role; retain this flag until
         * the next guard contact, without extending rollback state. */
        game.special_contacts[target]=0;
        if(target==1)tick_scratch.input[1]=PrimalCpuRecovery(input);
        game.special_contacts[target]=flags&128;
#else
        game.special_contacts[target]=0;
#endif
    }
#ifndef PRIMAL_RAGE
    else if(level!=3&&game.special_contacts[target]<255)game.special_contacts[target]++;
#endif
#ifdef PRIMAL_RAGE
    if(!fall)game.juggle_hits[target]=0;
#endif
    if(fall&&game.juggle_hits[target]<255)game.juggle_hits[target]++;

    game.knockdown_ticks[target]=0;
#ifdef PRIMAL_RAGE
    game.special_push[target]=0;
    uint8_t source_identity=FighterIdentity(target^1);
    if(!fall&&!air_block&&PrimalGroundRecoilAllowed(source_identity,game.combo_hits[target]>1,blocked)){
        game.special_push[target]=attacker->face?-normal->meter:normal->meter;
    }
#else
    game.special_push[target]=special&&!fall&&!air_block?(normal->strength+1)|(face?128:0)|(level==3?64:0):0;
#endif
    #ifdef PRIMAL_RAGE
    /* Native recoil countdown owns only special_push; old age/fraction are unused. */
#else
    game.push_fraction[target]=16;game.push_age[target]=blocked?1:0;
#endif
#ifdef PRIMAL_RAGE
    game.special_hurt[target]=0;
#else
    game.special_hurt[target]=special&&!blocked&&normal->reaction==9?(normal->strength==3?2:1):0;
#endif
#ifdef PRIMAL_RAGE
    if(fall&&grounded){
        ReactionMotion *r=&GAME_SLOT(game.reaction,target);
        r->script=73;r->phase=0;r->vx=face?1:-1;
        sequence_air_bias[target]=0;
        b->age=0;PrimalReaction(target); /* Include the native contact field. */
    }
    /* Return the contact decision to the caller. Native playback starts
     * after this large strike frame has unwound, leaving room for the ISR. */
    return (face&1)|((special&&!blocked&&grounded&&!(game.dizzy_pending&(1<<target)))?2:0)|((!blocked&&fall&&!grounded)?4:0);
#else
    return 0;
#endif
}
static uint8_t Connect(uint8_t i){
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
    if(game.round_delay||game.match_over||!a->hp||!b->hp||Invulnerable(b))return 0;
    if(a->state==G_SUPER){
        SuperCombat *c=&GAME_SLOT(super_combat,i);NormalImpact *v=&c->impact.impact;
        if(!v->contact){
#ifndef PRIMAL_RAGE
            a->hit_done&=128;
#endif
            return 0;
        }
#ifndef PRIMAL_RAGE
        if(game.juggle_hits[i^1]>c->juggle)return 0;
#endif
#ifndef PRIMAL_RAGE
        if(game.special_contacts[i^1]>c->impact.limit)return 0;
#endif
        if((a->hit_done&128)&&(a->hit_done&127)==v->contact)return 0;
        return NormalConnect(i);
    }
#ifndef PRIMAL_RAGE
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
        SpecialImpact v=a->state==G_AIR_TATSU?SpecialImpactId(AirFrameAt(FighterStyle(i),game.special_strength[i],a->age,GAME_SLOT(game.air,i).landing).impact):SpecialImpactAt(FighterStyle(i),ProfileId(i),a->age);
        if(game.juggle_hits[i^1])return 0; /* Ordinary special descriptors: allowance 0. */
        if(!v.impact.contact){a->hit_done&=128;return 0;}
        if((a->hit_done&128)&&(a->hit_done&127)==v.impact.contact)return 0;
        if(game.special_contacts[i^1]>v.limit)return 0;
        return NormalConnect(i);
    }
#endif
    /* Every attack above uses recovered collision records. */
    return 0;
}
/* Shared sequence engine; human motions and CPU commands select the same records. */
static void ChargeHold(OriginalMotion *m,uint8_t held){
    if(held){if(m->step<60)m->step++;m->timer=12;}
    else if(m->timer)m->timer--;else m->step=0;
}
static uint8_t ChargeCommand(uint8_t i,uint8_t identity,uint8_t dir,uint8_t punch,uint8_t kick,uint8_t pressed_kick){
    Motion *m=&GAME_SLOT(game.motion,i);uint8_t buttons=punch|kick;
    uint8_t strength=buttons&1?0:buttons&2?1:2;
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
    OriginalMotion *half=&GAME_SLOT(game.qcb,i);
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
/* C60F67: initialize a 32-update charge, then release a complete chord.
 * C61C9C checks triples before pairs; C61D60 fixes the duration tier at zero. */
static __attribute__((noinline)) uint8_t HornCommand(uint8_t i,uint16_t input){
    static const uint16_t buttons[6] FLASH={G_B,G_Y,G_L,G_A,G_X,G_R};
    uint8_t charged=0,held=0;
    for(uint8_t n=0;n<6;n++){
#ifdef __AVR__
        uint16_t button=pgm_read_word(&buttons[n]);
#else
        uint16_t button=buttons[n];
#endif
        uint8_t *counter=&GAME_SLOT(command_motion,i).horn[n];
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
static __attribute__((noinline)) uint8_t NextCommand(uint8_t i,uint16_t input,uint16_t events,uint8_t dir){
    uint8_t id=FighterIdentity(i),bits=AttackBits(events),p=bits&7,k=bits>>3,b=p|k;
    uint8_t strength=b&1?0:b&2?1:2,level=SuperLevel(i,b);
    Motion *m=&GAME_SLOT(game.motion,i);Fighter *f=&GAME_SLOT(game.fighter,i);
    uint8_t horn=id==9?HornCommand(i,input):255;
    if(id==12){
        if(SuperMotionStep(&super_motion[i][0],0,dir,b,17)&&level)return (p?42:45)+level-1;
        OriginalMotion *half=&super_motion[i][1];
        if(half->timer&&!--half->timer)half->step=0;
        static const uint8_t dirs[5] FLASH={2,6,4,5,1};
        if(half->step<5&&dir==BYTE(dirs[half->step])){half->step++;half->timer=17;}
        if(half->step==5&&b){half->step=0;return (p?33:36)+strength;}
        if(!m->dp.step){if(dir==1)m->random|=128;else if(dir==2)m->random&=127;}
        uint8_t reverse=m->random&128,dpdir=reverse?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
        if(OriginalMotionStep(&m->dp,1,dpdir,b,17)&&((p&(p-1))||(k&(k-1))))return (k?80:78)+!!reverse;
        if(OriginalMotionStep(&m->qcf,0,dir,p,17))return 30+strength;
        return 255;
    }
    if(id==10){
        OriginalMotion *d=&GAME_SLOT(command_motion,i).demon,*h=&super_motion[i][1];
        if(d->timer&&!--d->timer)d->step=0;
        uint8_t event=d->step<2?(events&input&G_B)!=0:d->step==2?(dir&2)!=0:d->step==3?(events&input&G_A)!=0:(events&input&G_L)!=0;
        if(event){d->timer=24;if(++d->step==5){d->step=0;if(game.super[i]>=144)return 82;}}
        if(h->timer&&!--h->timer)h->step=0;
        static const uint8_t half[5] FLASH={2,6,4,5,1};
        if(h->step<10&&dir==BYTE(half[h->step%5])){h->step++;h->timer=17;}
        if(h->step>=5&&p){uint8_t two=h->step==10;h->step=0;if(two&&level)return 42+level-1;return 33+strength;}
        if(SuperMotionStep(&super_motion[i][0],0,dir,p,17)&&level)return (f->lift?48:45)+level-1;
        if(!m->dp.step){if(dir==1)m->random|=128;else if(dir==2)m->random&=127;}
        uint8_t reverse=m->random&128,dpdir=reverse?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
        if(OriginalMotionStep(&m->dp,1,dpdir,b,17)){
            if((p&(p-1))||(k&(k-1)))return (k?80:78)+!!reverse;
            if(p&&!reverse)return 36+strength;
        }
        if(OriginalMotionStep(&GAME_SLOT(game.qcb,i),2,dir,b,17))return (p?87:f->lift?75:39)+strength;
        if(OriginalMotionStep(&m->qcf,0,dir,p,17))return (f->lift?72:dir&8?84:30)+strength;
        return 255;
    }
    uint8_t circles=CircleStep(&GAME_SLOT(game.qcb,i),dir);
    if(SuperMotionStep(&super_motion[i][1],0,dir,id==9?b:k,17)&&level)return (id==9&&k?48:45)+level-1;
    if(circles&&b){
        GAME_SLOT(game.qcb,i).step=GAME_SLOT(game.qcb,i).timer=0;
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
        OriginalMotion *latch=&GAME_SLOT(game.qcb,i);
        if(latch->timer)latch->timer--;else latch->step=0;
        uint8_t bits=p|(k<<3);
        for(uint8_t n=0;n<6;n++){
            uint8_t v=GAME_SLOT(command_motion,i).horn[n];
            if(bits&(1<<n)){
                uint8_t count=v>>4;
                GAME_SLOT(command_motion,i).horn[n]=((count<5?count+1:5)<<4)+15-3*(n%3);
                if(count==5){
                    if(GAME_SLOT(game.fighter,i).state==G_SUPER&&sequence_move[i]==47){latch->step=1+(n>=3);latch->timer=24;}
                    break;
                }
            }else if(v&15)GAME_SLOT(command_motion,i).horn[n]=(v&15)==1?0:v-1;
        }
        if(GAME_SLOT(game.fighter,i).state==G_SUPER&&sequence_move[i]==47&&latch->step&&(GAME_SLOT(super_frame,i).flags&16)){
            uint8_t move=71+latch->step;latch->step=latch->timer=0;return move;
        }
    }
    if(SFA2_FULL_ROSTER&&id==17&&GAME_SLOT(game.fighter,i).state==G_SUPER&&
       ((sequence_move[i]>=30&&sequence_move[i]<=32)||(sequence_move[i]>=87&&sequence_move[i]<=89)))
        return OriginalMotionStep(&GAME_SLOT(game.motion,i).qcf,0,dir,p,17)?30+strength:255;
    uint8_t kind=255;
    if(SuperMotionStep(&super_motion[i][0],id==13?2:0,dir,b,17))kind=6;
    if(id!=13&&SuperMotionStep(&super_motion[i][1],1,dir,b,17))kind=8;
    if(kind!=255&&level){uint8_t move=BYTE(moves[row][kind+!p]);if(move!=255)return move+level-1;}
    OriginalMotion *extra=id==13?&super_motion[i][1]:&GAME_SLOT(command_motion,i).demon;
    if(SFA2_FULL_ROSTER&&id==16){
        uint8_t circles=CircleStep(extra,dir);
        if(circles&&b){extra->step=extra->timer=0;if(circles==2&&p&&level)return 45+level-1;return (p?33:36)+strength;}
    }else if(id==13||(SFA2_FULL_ROSTER&&id==14)){
        static const uint8_t half[5] FLASH={2,6,4,5,1};
        uint8_t d=SFA2_FULL_ROSTER&&id==14?((dir&12)|((dir&1)<<1)|((dir&2)>>1)):dir;
        if(extra->timer&&!--extra->timer)extra->step=0;
        if(extra->step<5&&d==BYTE(half[extra->step])){extra->step++;extra->timer=17;}
        if(extra->step==5&&(!SFA2_FULL_ROSTER||id==13?k:p)){extra->step=0;return (!SFA2_FULL_ROSTER||id==13?36:30)+strength;}
    }
    if(SFA2_FULL_ROSTER&&id==17&&p==7)return 72;
    if(OriginalMotionStep(&GAME_SLOT(game.motion,i).dp,1,dir,b,17))kind=2;
    else if(id!=13&&OriginalMotionStep(&GAME_SLOT(game.qcb,i),2,dir,b,17))kind=4;
    else if(OriginalMotionStep(&GAME_SLOT(game.motion,i).qcf,0,dir,b,17))kind=0;
    else return 255;
    uint8_t move=BYTE(moves[row][kind+!p]);return move==255?255:move+strength;
}
static __attribute__((noinline)) uint8_t SequenceCommand(uint8_t i,uint16_t input,uint16_t events){
    uint8_t face=GAME_SLOT(game.fighter,i).x>GAME_SLOT(game.fighter,i^1).x;
    uint8_t dir=DirectionBits(input,face);
    uint8_t bits=AttackBits(events),punch=bits&7,kick=bits>>3,buttons=punch|kick;
    uint8_t identity=FighterIdentity(i);
    if(identity>=13)return FinalCommand(i,identity,dir,punch,kick);
    if(identity>=9)return NextCommand(i,input,events,dir);
    if(identity==3||identity==4||identity==8)return ChargeCommand(i,identity,dir,punch,kick,AttackBits(input)>>3);
    if(identity>=5){
        uint8_t strength=buttons&1?0:buttons&2?1:2;
        uint8_t qcf=SuperMotionStep(&super_motion[i][0],0,dir,buttons,17);
        uint8_t qcb=SuperMotionStep(&super_motion[i][1],1,dir,identity==5?punch:0,17);
        if((qcf||qcb)&&game.super[i]>=48){
            uint8_t level=SuperLevel(i,buttons);
            if(identity!=5||punch)return (qcb||kick?45:42)+level-1;
        }
        if(identity==5){
            Motion *m=&GAME_SLOT(game.motion,i);
            if(m->random&31)m->random--;else m->random=0;
            uint8_t held=AttackBits(input)&7;
            if(punch&held){m->random=(m->random&224)+32+24;if((m->random>>5)>=5){m->random=0;return 30+strength;}}
            if(MotionSample(m,&m->dp,1,dir,kick))return 33+strength;
            return 255;
        }
        if(identity==7&&MotionSample(&GAME_SLOT(game.motion,i),&GAME_SLOT(game.motion,i).dp,1,dir,punch))return 33+strength;
        if(MotionSample(&GAME_SLOT(game.motion,i),&GAME_SLOT(game.qcb,i),2,dir,buttons))return (identity==7?36:punch?36:39)+strength;
        if(MotionSample(&GAME_SLOT(game.motion,i),&GAME_SLOT(game.motion,i).qcf,0,dir,buttons)){
            if(identity==6)return (punch?30:33)+strength;
            if(punch)return 30+strength;
        }
        return 255;
    }
    uint8_t timeout=ImpactByte(&motion_timeouts[GAME_SLOT(game.motion,i).random>>3]);
    uint8_t qcf=SuperMotionStep(&super_motion[i][0],0,dir,buttons,timeout);
    uint8_t qcb=SuperMotionStep(&super_motion[i][1],1,dir,kick,timeout);
    if((qcf||qcb)&&game.super[i]>=48){
        uint8_t level=SuperLevel(i,buttons);
        return (qcb?48:punch?42:45)+level-1;
    }
    uint8_t strength=buttons&1?0:buttons&2?1:2;
    if(MotionSample(&GAME_SLOT(game.motion,i),&GAME_SLOT(game.motion,i).dp,1,dir,buttons))return (punch?36:39)+strength;
    if(MotionSample(&GAME_SLOT(game.motion,i),&GAME_SLOT(game.motion,i).qcf,0,dir,buttons))return (punch?30:33)+strength;
    return 255;
}
#ifdef PRIMAL_RAGE
/* Human normals retain native edge history. The CPU's scripted raw sample
 * bypasses history; Power patterns have independent ready/expiry clocks.
 * The two existing pending arrays and six dormant motion bytes already roll
 * back. Ordinary attacks do not consume or erase native button history. */
static __attribute__((noinline,optimize("tree-forwprop"))) uint16_t PrimalBuffer(uint8_t i,uint16_t input,uint16_t edge){
    uint16_t sample=PrimalCommandsUpdate(i,input,edge);
    /* PR stores recent Down history in the dormant SFA jump direction. */
    int8_t *down=&game.jump_dx[i];
    if(sample&0x4000)*down=10;else if(*down)--*down;
    PrimalBasicStep(primal_history(i),sample);
    PrimalBasicPowersStep(primal_powers(i),sample);
    return sample;
}
static inline __attribute__((always_inline)) uint8_t PrimalNormalRequest(uint8_t i,uint16_t sample,uint8_t stance,uint8_t near){
    return PrimalBasicNormal(primal_history(i),sample,i&&!game_mode,stance,near);
}
/* Existing animation profiles still fold close variants onto their far
 * counterparts. Keep this remaining parity gap explicit at the adapter;
 * the native selector/history and Power clocks do not use this encoding. */
static uint8_t PrimalBasicProfile(uint8_t native){
    static const uint8_t profiles[16] FLASH={6,7,9,10,6,7,9,10,12,13,15,16,18,19,21,22};
    return BYTE(profiles[native]);
}
static __attribute__((noinline)) PRIMAL_PHASE_OPT void PrimalControl(uint8_t i,uint16_t input,uint16_t sample){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    uint8_t guard=PrimalGuardState(f),ready=Ready(f)|(guard&(f->age>=63)),move=255;
    uint8_t jumping=f->state==G_SUPER&&PrimalJumpMove(sequence_move[i])&&f->lift;
    uint8_t stamp=jumping?(f->air_attack!=255?GAME_SLOT(game.reaction,i).script:0):sequence_move[i]>=6?game.normal_move[i]:0;
    uint8_t gate=PrimalNormalOwned(i)?GAME_SLOT(primal_normals,i).clock.window&&GAME_SLOT(primal_normals,i).clock.window<10:f->state==G_SUPER&&stamp&&f->age>=stamp&&f->age-stamp<9;
    if((input&G_CPU_COMMAND)&&(ready||(jumping&&!f->air_attack))){move=(input>>8)&63;goto primal_start_move;}
    move=PrimalSpecialSelect(i,ready,gate,jumping);
    if(move!=255)goto primal_start_move;
    uint8_t free_air=jumping&&!f->air_attack;
    uint8_t power=0;
    /* The native dispatcher considers regular commands before the six Power
     * patterns. A rejected first regular command cannot fall through to Power.
     * All 448 native cancel rows allow Power only from primary moves 0..15. */
    if(!GAME_SLOT(game.motion,i).qcf.step&&(ready||free_air||(gate&&PrimalNativeMove(i)<16))){
        uint8_t *clocks=primal_powers(i),index=PrimalBasicPowerFirst(clocks);
        if(index!=255){
            PrimalBasicPowerConsume(clocks,index);power=1;
            move=8+(index&1?3:0)+(jumping?12:(sample&0x4000)?6:0);
        }
    }
    if(move==255){
        if(ready||free_air){
            uint8_t native=PrimalNormalRequest(i,sample,jumping<<1,0);
            if(native!=255)move=PrimalBasicProfile(native);
        }
    }
    if(jumping){
        if(move!=255){
            game.normal_move[i]=move;
            f->air_attack=1;f->hit_done=0;GAME_SLOT(game.reaction,i).script=0;
            GAME_SLOT(sequence_action,i).level=2;game_voice[i]=VOICE_PRIMAL_ATTACK+move-18;
        }
        return;
    }
    if(!ready&&move==255)return;
    if(!power&&ready&&(input&G_UP)&&!PrimalSpecialChord(input)){
        move=!(input&(G_LEFT|G_RIGHT))?4:(input&(f->face?G_RIGHT:G_LEFT))?24:5;
        if(game.jump_dx[i])move=move==24?27:move+21;
    }
    if(move==255){
        if(guard){
            if(f->age!=63){
                if(f->age>=130&&f->age!=160&&
                   (f->age==130||!(sample&0x1000)||(sample&15)))
                    f->age=69+(f->state==G_BLOCK&&FighterIdentity(i)==1?3:0);
                return;
            }
            input&=G_DOWN;
            walk_cache[158]=(uint8_t)PrimalCurrentCenter(i);
        }
        if(PrimalSpecialChord(input))return;
        uint8_t state=input&G_DOWN?G_CROUCH:input&(G_LEFT|G_RIGHT)?G_WALK:G_IDLE;
        uint8_t walk=input&(f->face?G_RIGHT:G_LEFT)?2:1;
        if(f->state==G_WALK){
            uint8_t previous=sequence_move[i];
            if(previous<28&&(state!=G_WALK||walk!=previous)&&!(SequenceCurrent(i).flags&1))sequence_move[i]=previous+27;
            return;
        }
        if(f->state!=state){
            State(f,state);
            if(state==G_WALK)sequence_move[i]=walk;
            else{if(guard&&state==G_CROUCH)f->age=6;PrimalRecenter(i,walk_cache[158]);}
        }
        return;
    }
primal_start_move:;
    if(move==45){PrimalEatBegin(i);return;}
    if(move==50||move==51){PrimalFinishBegin(i,move);return;}
    /* Native dispatch measures the live body roots before rebasing the pose.
     * Supplied close Power Kicks are installed except Armadon (missing pictures). */
    uint8_t close=0;
    if(move==11&&FighterIdentity(i)!=5){
        int32_t gap=PrimalBodyGap(i,PrimalCurrentCenter(i));
        if((uint32_t)gap+6336UL<=12672UL)close=128;
    }
    /* Consumed by NormalStart in this same actor step; no interrupt uses it. */
    walk_cache[158]=(uint8_t)PrimalCurrentCenter(i);
    SequenceAction a=SequenceActionAt(i,move);
    if(a.shot!=255&&GAME_SLOT(game.projectile,i).active)return;
    sequence_move[i]=move;GAME_SLOT(sequence_action,i).level=a.level|close;
    GAME_SLOT(sequence_action,i).shot=a.shot;GAME_SLOT(sequence_action,i).contacts=a.contacts;
    sequence_air_bias[i]=0;
    if(move>=30&&f->lift){sequence_air_bias[i]=(int16_t)f->lift-SequenceFrameAt(i,move,1).lift;GAME_SLOT(sequence_action,i).level|=64;}
    if(PrimalJumpMove(move)){GAME_SLOT(game.reaction,i).script=0;GAME_SLOT(game.air,i).landing=0;}
    if(move>=6)game.normal_move[i]=0;
    game.special_strength[i]=f->face;
    game_voice[i]=PrimalJumpMove(move)?VOICE_PRIMAL_JUMP:VOICE_PRIMAL_ATTACK+(move>=30?6:(uint8_t)(move-6)%6);
    State(f,G_SUPER);
}
#endif
static __attribute__((noinline)) void SequenceControl(uint8_t i,uint16_t input,uint16_t edge,uint16_t events){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    uint8_t jumping=f->state==G_SUPER&&(sequence_move[i]==4||sequence_move[i]==5);
    uint8_t command=i&&game_mode!=1?255:SequenceCommand(i,input,events);
    if(command==255&&jumping&&f->lift&&!f->air_attack&&!(input&G_CPU_COMMAND)){
        uint8_t button=NormalButton(input,edge);
        if(button!=255){
            game.normal_move[i]=18+(sequence_move[i]-4)*6+button;
            f->air_attack=13;GAME_SLOT(sequence_action,i).level=2;
            game.special_contacts[i^1]=0;GainSuper(i,button%3);
        }
    }
    uint8_t identity=FighterIdentity(i);
    if(identity>=9&&game.pending_normal[i]){
        if(Ready(f)&&command==255)command=game.pending_special[i]-1;
        if(Ready(f)||!--game.pending_normal[i])game.pending_normal[i]=game.pending_special[i]=0;
    }
    uint8_t rapid=(identity==4&&command>=33&&command<=35)||(identity==5&&command>=30&&command<=32);
    uint8_t air=identity==10&&f->lift&&jumping;
    uint8_t hyakki=identity==10&&f->state==G_SUPER&&sequence_move[i]>=84&&sequence_move[i]<=86&&(GAME_SLOT(super_frame,i).flags&16)&&(events&(G_B|G_Y|G_L|G_A|G_X|G_R));
    if(hyakki){command=((events&(G_B|G_Y|G_L))?90:93)+sequence_move[i]-84;air=1;}
    if(identity==13&&f->state==G_SUPER&&sequence_move[i]==47&&(command==72||command==73))air=hyakki=1;
    if(identity==15){
        uint8_t move=sequence_move[i];
        if(f->state==G_SUPER&&((move>=30&&move<=32)||(move>=72&&move<=74))&&(GAME_SLOT(super_frame,i).flags&16)){
            uint16_t button=move%3==0?G_B:move%3==1?G_Y:G_L;
            if(edge&button)GAME_SLOT(command_motion,i).horn[2]=1;
            if(GAME_SLOT(command_motion,i).horn[2]&&(GAME_SLOT(super_frame,i).flags&128)){
                command=move+(move<33?42:3);GAME_SLOT(command_motion,i).horn[2]=0;air=hyakki=1;
            }
        }else GAME_SLOT(command_motion,i).horn[2]=0;
    }
#if SFA2_FULL_ROSTER
    if(identity==17){
        uint8_t move=sequence_move[i];
        if(f->state==G_SUPER&&((move>=30&&move<=32)||(move>=87&&move<=89))){
            /* Original +01FC latches a completed QCF+P until +1F bit 4. */
            if(command>=30&&command<=32)GAME_SLOT(command_motion,i).horn[2]=1;
            if(GAME_SLOT(command_motion,i).horn[2]&&(GAME_SLOT(super_frame,i).flags&16)){
                command=move+(move<33?57:3);GAME_SLOT(command_motion,i).horn[2]=0;air=hyakki=1;
            }
        }else GAME_SLOT(command_motion,i).horn[2]=0;
    }
#endif
    if(SFA2_FULL_ROSTER&&identity==17&&f->state==G_SUPER&&((sequence_move[i]>=33&&sequence_move[i]<=41)||(sequence_move[i]>=72&&sequence_move[i]<=74))&&(GAME_SLOT(super_frame,i).flags&16)&&(events&(sequence_move[i]>=39&&sequence_move[i]<=41?(G_A|G_X|G_R):(G_B|G_Y|G_L)))){
        command=sequence_move[i]+(sequence_move[i]>=72?12:42);air=hyakki=1;
    }
    uint8_t demon=identity==10&&command==82&&f->state==G_SUPER&&sequence_move[i]>=6&&sequence_move[i]<18;
    if(identity!=10&&identity>=9&&command!=255&&jumping){
        game.pending_special[i]=command+1;game.pending_normal[i]=10;return;
    }
    if(!Ready(f)&&!air&&!demon&&!(rapid&&f->state==G_SUPER&&sequence_move[i]>=6&&sequence_move[i]<18))return;
    if(air&&!hyakki&&!(command>=48&&command<=50)&&!(command>=72&&command<=77))return;
    uint8_t move=255,button=NormalButton(input,edge),strength=game.random%3;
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
        if((a.shot!=255&&GAME_SLOT(game.projectile,i).active)||game.super[i]<a.cost)return;
        GAME_SLOT(sequence_action,i).level=a.level|(a.cost?32:0)|((identity==10&&hyakki&&(events&(G_B|G_Y|G_L))&&(events&(G_A|G_X|G_R)))?64:0);GAME_SLOT(sequence_action,i).shot=a.shot;GAME_SLOT(sequence_action,i).contacts=a.contacts;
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
/* An air move entered higher than its capture rejoins the descending jump.
 * This height adaptation is provisional; the source move timeline stays intact. */
static __attribute__((noinline)) void SequenceFinish(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);
#ifdef PRIMAL_RAGE
    if(f->lift){
#else
    if((sequence_air_bias[i]>0||(GAME_SLOT(sequence_action,i).level&64))&&f->lift){
#endif
        uint16_t count=SequenceProfileAt(i,4).count,age=count/2;
        while(age<count&&SequenceFrameAt(i,4,age).lift>f->lift)age++;
        sequence_move[i]=4;State(f,G_SUPER);f->age=age;
        GAME_SLOT(sequence_action,i).level=0;GAME_SLOT(sequence_action,i).shot=255;
    }else{
        f->lift=0;
#ifdef PRIMAL_RAGE
        uint8_t jump=PrimalJumpMove(sequence_move[i]);
        uint8_t center=0;if(jump)center=PrimalCurrentCenter(i);
        State(f,sequence_move[i]>=12&&sequence_move[i]<=17?G_CROUCH:G_IDLE);
        if(jump)PrimalRecenter(i,center);
#else
        State(f,G_IDLE);
#endif
    }
    sequence_air_bias[i]=0;
}
/* Manual's escape command: back, down-back, down + punch during knockdown.
 * Use the existing recovered roll poses/velocity. Strength-dependent duration
 * and the 12-update landing buffer are provisional until execution capture. */
static __attribute__((noinline)) void RecoveryInput(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    OriginalMotion *m=&roll_motion[i];
    uint8_t guard=!f->lift&&(f->state==G_BLOCK||f->state==G_CROUCH_BLOCK);
    if(!f->hp||!GAME_SLOT(game.fighter,i^1).hp||!(guard||(f->state==G_FALL&&r->phase<2)||(f->state==G_DOWNED&&!r->phase))){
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
                sequence_air_bias[i]=GAME_SLOT(sequence_action,i).level=0;
                GAME_SLOT(sequence_action,i).shot=255;
                game.super[i]-=48;game.special_push[i]=0;
                game.pending_special[i]=game.pending_normal[i]=0;
                game.special_contacts[i^1]=0;
            }
        }else roll_buffer[i]=((punch-1)<<6)|12;
        m->step=m->timer=0;
    }
}
static uint8_t BeginRecoveryRoll(uint8_t i){
    if(!(roll_buffer[i]&63))return 0;
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    r->profile=7+(roll_buffer[i]>>6);r->phase=6;r->script=20;
    r->height=r->vy=0;r->vx=f->face?-875:875;r->fraction=4096;
    State(f,G_FALL);f->lift=0;f->age=1;roll_buffer[i]=0;return 1;
}
static uint8_t RecoveryRolling(uint8_t i){return GAME_SLOT(game.fighter,i).state==G_FALL&&GAME_SLOT(game.reaction,i).phase==6&&GAME_SLOT(game.reaction,i).profile>=7;}
static __attribute__((noinline)) void ThrowEscape(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    if(f->state==G_THROWN&&GAME_SLOT(game.fighter,i^1).age<InteractionAt(i^1).window&&
       (input&(G_LEFT|G_RIGHT))&&(edge&(G_Y|G_L|G_X|G_R))){
        game.throw_flags|=2;Voice(i,VOICE_THROW_ESCAPE);
    }
}
static __attribute__((noinline)) void TryThrow(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
    int16_t distance=a->x-b->x;
    if(PrimalFighter(i))return;
    if(!Ready(a)||!a->hp||!b->hp||a->lift||b->lift||
       Displaced(i^1)||Invulnerable(b)||game.knockdown_ticks[i^1]||
       distance< -24||distance>24||!(input&(G_LEFT|G_RIGHT))||
       (input&(G_CPU_COMMAND|G_UP|G_DOWN))||!(edge&(G_Y|G_L|G_X|G_R)))return;
    /* Keep completed motion inputs available to the special recognizer. */
    if(GAME_SLOT(game.motion,i).qcf.step>=2||GAME_SLOT(game.motion,i).dp.step>=2||GAME_SLOT(game.qcb,i).step>=2||
       super_motion[i][0].step>=3||super_motion[i][1].step>=3||(FighterIdentity(i)==10&&GAME_SLOT(command_motion,i).demon.step))return;
    game.throw_flags=(input&G_LEFT)?1:0;
    command_victim_pose=GamePose(i^1);
    a->face=game.throw_flags;State(a,G_THROW);State(b,G_THROWN);
    game.pending_special[i]=game.pending_normal[i]=0;
    game.dizzy_pending&=~(1<<(i^1));game.dizzy[i^1]=game.dizzy_timer[i^1]=0;
    game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
    Voice(i,VOICE_THROW);
}
static __attribute__((noinline)) void ThrowAdvance(uint8_t i){
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
    InteractionProfile p;InteractionLoad(i,&p);
    if(SequenceAge(i)>=p.count){a->lift=0;State(a,G_IDLE);game.throw_flags=0;return;}
    ThrowFrame f;ThrowRead(p.frames+SequenceAge(i)*8,&f,sizeof f);uint8_t face=game.throw_flags&1;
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
            ReactionInit(&GAME_SLOT(game.reaction,i^1),(int32_t)b->lift*256*7/5,0,face,!(game.throw_flags&2),7);
            GAME_SLOT(game.reaction,i^1).vx=face?-p.vx:p.vx;GAME_SLOT(game.reaction,i^1).vy=p.vy;
            State(b,b->hp?G_FALL:G_KO);b->age=1;
            if(!b->hp)GAME_SLOT(game.reaction,i^1).forced=1;
        }
    }
}
typedef char GrabScratchFits[COMBAT_GRAB_OFFSET+sizeof(CommandGrab)<=COMBAT_TICK_OFFSET?1:-1];
static __attribute__((noinline)) uint8_t CommandGrabAcquire(uint8_t i,uint8_t counter){
    if(PrimalFighter(i)||FighterIdentity(i)<9||!(GAME_SLOT(sequence_action,i).level&128))return 0;
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
#ifdef __AVR__
    /* NormalConnect may run below us at [0,34); keep the grab record separate. */
    CommandGrab *g=(CommandGrab *)(walk_cache+COMBAT_GRAB_OFFSET);
#else
    CommandGrab record,*g=&record;
#endif
retry:;
    CommandGrabLoad(i,sequence_move[i],g);uint16_t age=SequenceAge(i);
    if(SFA2_FULL_ROSTER&&(g->flags&32)){
        if(!counter||age<g->start||age>g->end||!(GAME_SLOT(super_frame,i).flags&16)||!b->hp||a->face==b->face)goto miss;
        uint8_t hit=NormalConnect(i^1);
        NormalImpact impact=b->state==G_SUPER?GAME_SLOT(super_combat,i^1).impact.impact:IsNormal(b)||AirAttack(b)?NormalImpactAt(FighterStyle(i^1),NormalId(i^1),b->state==G_JUMP?b->air_attack:b->age):SpecialImpactAt(FighterStyle(i^1),ProfileId(i^1),b->age).impact;
        int16_t dx=(a->x-b->x)*32/25;
        if((hit&2)&&impact.reaction==6)goto acquired;
        uint8_t descending=0;
        if(b->state==G_JUMP&&b->lift)
            descending=Recoiling(i^1)?GAME_SLOT(game.reaction,i^1).vy<0:MotionFrameAt(FighterStyle(i^1),ProfileId(i^1),b->age+1).lift<MotionFrameAt(FighterStyle(i^1),ProfileId(i^1),b->age?b->age-1:0).lift;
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
    int16_t dx=(a->x*32+12)/25-(b->x*32+12)/25+(a->face?offset:-offset);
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
    if(GAME_SLOT(sequence_action,i).level&64){
        GAME_SLOT(sequence_action,i).level&=~64;sequence_move[i]+=3;
        sequence_air_bias[i]=(int16_t)a->lift-SequenceFrameAt(i,sequence_move[i],1).lift;
        goto retry;
    }
    return 0;
}
static uint8_t TryCommandGrab(uint8_t i){return CommandGrabAcquire(i,0);}
uint8_t GameSuperPause(void){
#ifdef PRIMAL_RAGE
    /* Native attackers never carry the SFA caster-freeze bit. Bit zero in
     * PR victim/get-up profiles is protection and belongs to their own clock. */
    return 0;
#else
    if(game.throw_flags&128)for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).state==G_THROW&&(ThrowAt(i,SequenceAge(i)?SequenceAge(i)-1:0).flags&16))return i+1;
    for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).state==G_SUPER&&(GAME_SLOT(super_frame,i).flags&1))return i+1;
    return 0;
#endif
}
/* Simulation and composition never run together. Reuse the first 200
 * loader/row bytes; selected fighter records start at 200, table cache at 240.
 * Audio/scanout interrupts do not use this scratch. */
#ifdef PRIMAL_RAGE
#include "primalrage_special_runtime.h"
#endif
typedef struct {NormalImpact impacts[2];SpecialImpact special;uint8_t hit[2],kind[2],normal_hit[2],damage[2],face[2],special_hit[2],chip[2],launch[2];} MeleeScratch;
typedef char MeleeScratchFits[sizeof(MeleeScratch)<=COMBAT_GRAB_OFFSET?1:-1];
#ifdef __AVR__
#define melee (*(MeleeScratch *)(walk_cache+COMBAT_SHAPE_OFFSET))
#else
static MeleeScratch melee;
#endif
static __attribute__((noinline)) PRIMAL_PHASE_OPT void ResolveMelee(const uint16_t *input,uint8_t hits){
#ifndef PRIMAL_RAGE
    if(SFA2_FULL_ROSTER)for(uint8_t i=0;i<2;i++)
        if((hits&(1<<(i^1)))&&GAME_SLOT(game.fighter,i).state==G_SUPER&&CommandGrabAcquire(i,1))return;
#endif
    /* Compute both strikes first so simultaneous attacks can trade. */
    memset(&melee,0,sizeof melee);
    melee.hit[0]=hits&1;melee.hit[1]=hits&2;
    melee.kind[0]=Kind(&game.fighter[0]);melee.kind[1]=Kind(&game.fighter[1]);
    for(uint8_t i=0;i<2;i++){
        Fighter *a=&GAME_SLOT(game.fighter,i);melee.face[i]=a->face;
#ifdef PRIMAL_RAGE
        melee.special_hit[i]=melee.hit[i];
        if(melee.hit[i]){
            melee.special=GAME_SLOT(super_combat,i).impact;
            melee.impacts[i]=melee.special.impact;melee.launch[i]=melee.special.launch;
#else
        melee.normal_hit[i]=melee.hit[i]&&(IsNormal(a)||AirAttack(a));
        melee.special_hit[i]=melee.hit[i]&&(a->state==G_UPPERCUT||a->state==G_TATSU||a->state==G_AIR_TATSU||a->state==G_SUPER);
        if(melee.normal_hit[i]||melee.special_hit[i]){

            if(melee.special_hit[i]){
                if(a->state==G_SUPER)melee.special=GAME_SLOT(super_combat,i).impact;
                else if(a->state==G_AIR_TATSU)SpecialImpactLoad(AirFrameAt(FighterStyle(i),game.special_strength[i],a->age,GAME_SLOT(game.air,i).landing).impact,&melee.special);
                else SpecialImpactAtLoad(FighterStyle(i),ProfileId(i),a->age,&melee.special);
                melee.impacts[i]=melee.special.impact;melee.launch[i]=melee.special.launch;
            }else NormalImpactLoad(FighterStyle(i),NormalId(i),a->state==G_JUMP?a->air_attack:a->age,&melee.impacts[i]);
#endif
#ifdef PRIMAL_RAGE
            uint8_t move=PrimalNativeMove(i);
            if(!PrimalRepeat(i,move,GAME_SLOT(super_combat,i).juggle)){
                melee.hit[i]=0;a->hit_done=129;continue;
            }
            uint16_t impact=PrimalImpact(i^1,melee.impacts[i].base,melee.impacts[i].dizzy);
            melee.damage[i]=impact;melee.impacts[i].dizzy=impact>>8;
            melee.chip[i]=melee.special.chip;
#else
            /* Use the high five bits: taking alternating low-bit samples from
             * this full-period generator would bias the two table draws. */
            game.damage_random=game.damage_random*109+89;uint8_t r1=game.damage_random>>3;
            game.damage_random=game.damage_random*109+89;
            if(melee.special_hit[i]){
                melee.damage[i]=SpecialDamageFrom(&melee.special,a->hp,GAME_SLOT(game.fighter,i^1).hp,game.combo_hits[i^1],r1,game.damage_random>>3,0);
                melee.chip[i]=SpecialDamageFrom(&melee.special,a->hp,GAME_SLOT(game.fighter,i^1).hp,game.combo_hits[i^1],r1,game.damage_random>>3,1);
            }else melee.damage[i]=NormalDamageFrom(&melee.impacts[i],a->hp,GAME_SLOT(game.fighter,i^1).hp,game.combo_hits[i^1],r1,game.damage_random>>3);
#endif
        }
    }
    for(uint8_t i=0;i<2;i++)if(melee.hit[i]){
        Fighter *a=&GAME_SLOT(game.fighter,i);
        a->hit_done=(melee.normal_hit[i]||melee.special_hit[i])?128|melee.impacts[i].contact:1;
#ifdef PRIMAL_RAGE
        int16_t origin=GAME_SLOT(game.fighter,i^1).x;
        uint16_t center=PrimalCurrentCenter(i^1);
        GAME_SLOT(game.reaction,i^1).height=PrimalRootY(i^1);
        uint8_t replay=
#endif
        Strike(i^1,melee.face[i],melee.damage[i],melee.chip[i],SequenceFighter(i)?GAME_SLOT(sequence_action,i).level&15:melee.special_hit[i]?0:melee.kind[i]==5?1:melee.kind[i]==2?2:0,input[i^1],&melee.impacts[i],melee.special_hit[i],melee.launch[i]);
#ifdef PRIMAL_RAGE
        if(replay&4)PrimalAirInit(i^1,replay&1,center);
        if(replay&2)PrimalHitReplay(i,replay&1,PrimalNativeMove(i),origin);
        if(game.special_push[i^1]&&PrimalNormalOwned(i)){
            uint16_t root=PrimalBodyX(i^1,center);
            if((uint16_t)(root+29823U)>=59647U){
                int8_t push=game.special_push[i^1];if(push>0)push=-push;GAME_SLOT(game.air,i).vx=(int16_t)push*10;
                GAME_SLOT(game.air,i).landing=10;
            }
        }
        uint8_t hurt=GAME_SLOT(game.fighter,i^1).state;
        if(hurt==G_HIT||hurt==G_BLOCK||hurt==G_CROUCH_BLOCK)PrimalRecenter(i^1,center);
        if(a->state==G_SUPER&&GAME_SLOT(game.fighter,i^1).state!=G_BLOCK&&GAME_SLOT(game.fighter,i^1).state!=G_CROUCH_BLOCK)PrimalSourceContact(i,0,1,PrimalNativeMove(i));
        else if(a->state==G_SUPER&&!PrimalNormalOwned(i)&&!primal_contact_pause[i])primal_contact_pause[i]=4;
#endif
    }
}
#ifdef PRIMAL_RAGE
static void PrimalNormalPrefix(void){
    normal_prefix=normal_prefix_reaction=0;
    for(uint8_t i=0;i<2;i++)if(PrimalNormalOwned(i)){normal_prefix|=1<<i;PrimalNormalRegions(i,1);}
    uint8_t contacts=0;
    for(uint8_t i=0;i<2;i++)if((normal_prefix&(1<<i))&&Connect(i))contacts|=1<<i;
    if(contacts)ResolveMelee(tick_scratch.input,contacts);
    for(uint8_t i=0;i<2;i++){
        uint8_t state=GAME_SLOT(game.fighter,i).state;
        if((contacts&(1<<(i^1)))&&(state==G_FALL||state==G_KO||state==G_PRIMAL_REACTION))normal_prefix_reaction|=1<<i;
        if(PrimalNormalOwned(i))PrimalNormalRegions(i,0);
    }
}
#endif
/* Idle owns a physical body point even when its supplied art pivot moves. */
/* Idle age selects one of30 supplied poses, three packed fields each.
 * While idle, sequence_age_high stores callback countdown0..30, reverse bit5
 * and the one-time initial field bit6. Entering another state clears it. */
PRIMAL_PHASE_OPT static __attribute__((noinline)) void PrimalIdleAdvance(uint8_t i){
    uint8_t state=sequence_age_high[i];
    if(state&64){sequence_age_high[i]=state&63;return;}
    Fighter *f=&GAME_SLOT(game.fighter,i);
    uint8_t age=f->age,index=((uint16_t)age*171)>>9;
    if((uint8_t)(age-index*3)<2){f->age=age+1;return;}
    uint16_t center=PrimalCurrentCenter(i);
    if(!(state&31))state=(PrimalIdleCoin()?0:32)|30;
    else state--;
    int8_t next=index;
    if(state&32)next--;else next++;
    if(next<0)next=29;else if(next>=30)next=0;
    f->age=next*3;sequence_age_high[i]=state;
    PrimalRecenter(i,center);
}
PRIMAL_PHASE_OPT static __attribute__((noinline,noclone)) void PrimalResultBegin(uint8_t kind){
    round_timeout=kind;game.round_delay=240;game.hitstop=0;
    presentation_mode=2;presentation_mask=0;
    if(kind==8){
        for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).hp)PresentationBegin(i,1);
    }else PrimalAiRound(game.fighter[0].hp==game.fighter[1].hp?2:game.fighter[0].hp<game.fighter[1].hp);
}
/* Timer zero dispatches here on the following service. Native forced
 * launch initializes age0 without advancing an actor animation that field. */
PRIMAL_PHASE_OPT static __attribute__((noinline)) void PrimalTimeoutBegin(void){
    round_timeout=2;game.hitstop=0;presentation_mode=presentation_mask=0;
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
        uint16_t center=PrimalCurrentCenter(i);
        int32_t distance=(int32_t)PrimalAnchor(&super_motion[0][0])-PrimalBodyX(i,center);
        if(distance<0)distance=-distance;
        int16_t velocity=(6144-distance)>>6;
        r->vx=f->face?velocity:-velocity;
        r->height=PrimalRootY(i);game.dizzy[i]=0;
        if(primal_damage_status[i])primal_damage_status[i]=1;
        GAME_SLOT(game.projectile,i).active=0;
        if(f->hp>GAME_SLOT(game.fighter,i^1).hp&&++f->wins==2)game.match_over=i+1;
        State(f,G_FALL);PrimalAirInit(i,f->face^1,center);
        PRIMAL_AUDIO_SERVICE();
    }
}
PRIMAL_PHASE_OPT static __attribute__((noinline)) void PrimalTimeoutStep(void){
    uint8_t active=0;PrimalMotionBegin();
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);
        if(GAME_SLOT(game.reaction,i).phase==5||f->state==G_IDLE)continue;
        PrimalReaction(i);PRIMAL_AUDIO_SERVICE();
        if(GAME_SLOT(game.reaction,i).phase!=5&&f->state!=G_IDLE)active=1;
    }
    PrimalPushBodies();game.tick++;
    if(!active)round_timeout=3;
}
static __attribute__((noinline)) void StepReaction(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    f->x=Clamp(f->x+ReactionAdvance(r));
    uint16_t lift=((r->height+255)>>8)*5/7;f->lift=lift>127?127:lift;
}
/* Projectile resolution follows melee. Its temporary shapes/impact may reuse
 * the same area; both hit decisions are retained before applying either hit. */
typedef struct {ProjectileFrame frame;NormalShape hurt;SpecialImpact impact;} ProjectileScratch;
typedef char ProjectileScratchFits[sizeof(ProjectileScratch)<=COMBAT_GRAB_OFFSET?1:-1];
#ifdef __AVR__
#define shot_scratch (*(ProjectileScratch *)(walk_cache+COMBAT_SHAPE_OFFSET))
#else
static ProjectileScratch shot_scratch;
#endif
static __attribute__((noinline)) void StepProjectiles(const uint16_t *input,uint8_t ending){
    /* Include the release jump from the caster's center. Keep this short-lived
     * value after melee resolution to avoid growing the AVR's deepest stack. */
    int16_t shot_gap_before=(shot_released&1?game.fighter[0].x+16:game.projectile[0].x)
        -(shot_released&2?game.fighter[1].x+16:game.projectile[1].x);
    for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.projectile,i).active){
        Projectile *p=&GAME_SLOT(game.projectile,i);
        if(shot_wait[i])shot_wait[i]--;
#ifdef PRIMAL_RAGE
        uint16_t profile=SequenceShotWord(i,game.shot_strength[i],23),count=SequenceShotWord(i,game.shot_strength[i],25),age=count-PrimalShotRemaining(i);
        uint8_t *record=walk_cache+COMBAT_GRAB_OFFSET;
        SequenceRead(i,profile+age*8,record,8);
        int8_t dx=record[6];p->x+=p->face?-dx:dx;shot_y[i]=(uint16_t)record[2]<<8;
        if(!PrimalShotDecrement(i)||p->x<-12||p->x>412)p->active=0;
#else
        if(FighterIdentity(i)==12&&(shot_released&(1<<i))){p->life--;continue;}
#ifdef PRIMAL_RAGE
        if(!(shot_released&(1<<i))){
#endif
        uint16_t fixed=game.shot_fraction[i]+(SequenceFighter(i)?SequenceShotSpeed(i,game.shot_strength[i]):100+(game.shot_strength[i]<3?25*game.shot_strength[i]:0));
        game.shot_fraction[i]=fixed&63;p->x+=p->face?-(fixed>>6):(fixed>>6);
        if(FighterIdentity(i)==10||(SFA2_FULL_ROSTER&&FighterIdentity(i)==17)){
            int16_t vy=SequenceShotWord(i,game.shot_strength[i],19);
            if(vy<0&&shot_y[i]<(uint16_t)-vy)p->active=0;
            else shot_y[i]+=vy;
        }
#ifdef PRIMAL_RAGE
        }
#endif
        if(!--p->life||p->x<-12||p->x>412)p->active=0;
#ifdef PRIMAL_RAGE
        if(p->active){
            uint16_t profile=SequenceShotWord(i,game.shot_strength[i],23),count=SequenceShotWord(i,game.shot_strength[i],25);
            uint8_t lift;SequenceRead(i,profile+(count-1-p->life)*6+2,&lift,1);shot_y[i]=(uint16_t)lift<<8;
        }
#endif
        if(FighterIdentity(i)==12){
            uint16_t rule=SequenceShotWord(i,game.shot_strength[i],19);
            if(game.shot_strength[i]>=3){
                uint8_t dx=rule;p->x=GAME_SLOT(game.fighter,i).x+16+(p->face?-dx:dx);
                if(GAME_SLOT(game.fighter,i).state!=G_SUPER)p->active=0;
            }
            if(254-p->life>=(rule>>8))p->active=0;
        }
#endif
    }
    int16_t gap=game.projectile[0].x-game.projectile[1].x;
    shot_released=0;
    if(game.projectile[0].active&&game.projectile[1].active){
#ifdef PRIMAL_RAGE
        int16_t height=(int8_t)(shot_y[0]>>8)-(int8_t)(shot_y[1]>>8);
#else
        int16_t height=(int16_t)GameShotHeight(0)-GameShotHeight(1);
#endif
        if(height>-22&&height<22&&((gap>-24&&gap<24)||
            (shot_gap_before<0&&gap>=0)||(shot_gap_before>0&&gap<=0))){
            uint8_t hits=game.projectile[0].active<game.projectile[1].active?game.projectile[0].active:game.projectile[1].active;
            game.projectile[0].active-=hits;game.projectile[1].active-=hits;
        }
    }
    uint8_t shot_hits=0; /* Collision owns the shared scratch until both decisions finish. */
    for(uint8_t i=0;i<2;i++){
        Projectile *p=&GAME_SLOT(game.projectile,i);Fighter *b=&GAME_SLOT(game.fighter,i^1);
        gap=p->x-(b->x+16);
        if(!ending&&p->active&&!shot_wait[i]&&!Invulnerable(b)&&b->hp
#ifndef PRIMAL_RAGE
            &&!game.juggle_hits[i^1]
#endif
            ){
#if defined(PRIMAL_RAGE) && defined(__AVR__)
            if(PrimalConnect(i,1))shot_hits|=1<<i;
#else
            shot_scratch.frame=SequenceFighter(i)?SequenceShotFrame(i,game.shot_strength[i]):ShotFrame(FighterStyle(i),game.shot_strength[i],255-p->life);
            FighterShape(i^1,&shot_scratch.hurt);
            OriginalOrigin aa={((p->x-16)*32+12)/25,-(int16_t)GameShotHeight(i),!p->face};
            OriginalOrigin bb={(b->x*32+12)/25,-CollisionLift(i^1),!b->face};
            for(uint8_t slot=0;slot<3;slot++)if((shot_scratch.hurt.mask&(1<<slot))&&OriginalOverlap(aa,shot_scratch.frame.box,bb,shot_scratch.hurt.boxes[slot]))shot_hits|=1<<i;
#endif
        }
    }
    for(uint8_t i=0;i<2;i++)if(shot_hits&(1<<i)){
        Projectile *p=&GAME_SLOT(game.projectile,i);Fighter *b=&GAME_SLOT(game.fighter,i^1);
        SpecialImpact *v=&shot_scratch.impact;
        if(SequenceFighter(i))SequenceShotImpactLoad(i,game.shot_strength[i],v);
        else SpecialImpactLoad(ShotFrame(FighterStyle(i),game.shot_strength[i],255-p->life).impact,v);
#ifdef PRIMAL_RAGE
        /* Fast Fireball shares its native special move's repeat counter. */
        uint8_t repeat;SequenceShotRead(i,game.shot_strength[i],28,&repeat,1);
        if(!PrimalRepeat(i,32+game.shot_strength[i],repeat)){p->active=0;continue;}
        uint16_t impact=PrimalImpact(i^1,v->impact.base,v->impact.dizzy);
        uint8_t damage=impact,chip=v->chip;v->impact.dizzy=impact>>8;
#else
        game.damage_random=game.damage_random*109+89;uint8_t r1=game.damage_random>>3;
        game.damage_random=game.damage_random*109+89;uint8_t r2=game.damage_random>>3;
        /* The source reads the projectile object's +3E word (zero), so its
         * low-HP variance column applies independently of its owner's health. */
        uint8_t damage=SpecialDamageFrom(v,0,b->hp,game.combo_hits[i^1],r1,r2,0);
        uint8_t chip=SpecialDamageFrom(v,0,b->hp,game.combo_hits[i^1],r1,r2,1);
#endif
        if(SequenceFighter(i)||game.shot_strength[i]>=3){
            --p->active;shot_wait[i]=5;
            if(p->active)v->launch=0;
        }else p->active=0;
#ifndef PRIMAL_RAGE
        if(FighterIdentity(i)==12&&game.shot_strength[i]>=3&&game.shot_strength[i]<6){
            sequence_move[i]=79+game.shot_strength[i];State(&GAME_SLOT(game.fighter,i),G_SUPER);
        }
#endif
#ifdef PRIMAL_RAGE
        if(FighterIdentity(i)==3&&game.shot_strength[i]==10){
            PrimalInfoRead(i,42);
            if(!PrimalGuard(i,input[i^1],((PrimalSpecialInfo *)(walk_cache+COMBAT_GRAB_OFFSET))->flags)){
                PrimalSourceContact(i,1,0,42);game_sfx[i^1]=SFX_HIT_MED;continue;
            }
        }
#endif
#ifdef PRIMAL_RAGE
        int16_t origin=b->x;uint16_t center=PrimalCurrentCenter(i^1);GAME_SLOT(game.reaction,i^1).height=PrimalRootY(i^1);uint8_t replay=
#endif
        Strike(i^1,p->face,damage,chip,3,input[i^1],&v->impact,1,v->launch);
#ifdef PRIMAL_RAGE
        if(replay&4)PrimalAirInit(i^1,replay&1,center);
        if(replay&2)PrimalHitReplay(i,replay&1,32+game.shot_strength[i],origin);
#endif
    }
}
/* Keep motion/animation temporaries out of the collision/impact call chain.
 * This phase completes before either strike is resolved. */
static __attribute__((noinline)) PRIMAL_PHASE_OPT void StepFighter(uint8_t i,uint8_t ending){
    const uint16_t *input=tick_scratch.input,*edge=tick_scratch.edge,*events=tick_scratch.events;
    Fighter *f=&GAME_SLOT(game.fighter,i),*other=&GAME_SLOT(game.fighter,i^1);
#ifdef PRIMAL_RAGE
    if(f->state==G_PRIMAL_REACTION)return;
    if(PrimalNormalOwned(i))PrimalNormalClock(i);
    else if(primal_contact_pause[i]){primal_contact_pause[i]--;return;}
    if(f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE||f->state==G_KO){PrimalReaction(i);return;}
    uint8_t guard=PrimalGuardState(f);
    if(Ready(f))PrimalTurn(i);
    if(!ending)PrimalControl(i,input[i],events[i]);
    if(guard&&!PrimalGuardState(f)){
        int8_t push=game.special_push[i];game.special_push[i]=0;
        PrimalShift(i,(int16_t)push*10);
    }
    int8_t dx=0;
    if(PrimalNormalOwned(i)){PrimalNormalAdvance(i);return;}
    if(f->state==G_SUPER){
        if(PrimalBag(i,edge[i]))return;
        PrimalHeld(i,input[i]);if(f->state!=G_SUPER)return;
        if(SequenceAge(i)>=SequenceProfileAt(i,sequence_move[i]).count)SequenceFinish(i);
        else{
            uint8_t airborne=f->lift;
            SuperAdvance(i);f->lift=GAME_SLOT(super_frame,i).lift;
            if(PrimalJumpMove(sequence_move[i]))dx=PrimalDelta(i,f->face?-teleport_step[i]:teleport_step[i]);
            else dx=(game.special_strength[i]&1)?-GAME_SLOT(super_frame,i).dx:GAME_SLOT(super_frame,i).dx;
            if(airborne&&!f->lift)game_sfx[i]=SFX_LAND;
        }
    }else if(f->state==G_WALK)dx=PrimalWalk(i);
    else if(f->state==G_CROUCH&&f->age<SequenceProfileAt(i,3).count){uint16_t center=PrimalCurrentCenter(i);f->age++;PrimalRecenter(i,center);}
    f->x=Clamp(f->x+dx);game.air_guard[i]=0;
#else
        uint8_t ready=Ready(f),command=0;
        if(ready){f->face=f->x>other->x;if((edge[i]&G_SELECT)&&!(input[i]&(G_B|G_Y|G_L|G_A|G_X|G_R)))Voice(i,VOICE_TAUNT);}
        uint8_t button_pressed=NormalButton(input[i],edge[i]);
        uint8_t normal_button=!(input[i]&G_CPU_COMMAND)?button_pressed:255;
#ifdef PRIMAL_RAGE
        if(PrimalFighter(i)){if(!ending)PrimalControl(i,input[i],events[i]);}
        else
#endif
        if(SequenceFighter(i)){if(!ending)SequenceControl(i,input[i],edge[i],events[i]);}
        else{
        /* Motion recognition is separate from the recovered cancel gate. */
        if(!ending)command=Command(i,input[i],events[i]);
        if(game.pending_special[i]){
            command=game.pending_special[i];
            game.pending_special[i]=0;
        }
        if(f->state==G_JUMP&&!game.air_guard[i]&&!f->air_attack&&(Recoiling(i)||(MotionFrameAt(FighterStyle(i),ProfileId(i),f->age).flags&1))&&(command&31)==G_TATSU){
            AirInit(&GAME_SLOT(game.air,i),f->age,ProfileId(i)-6,f->face,command>>5);
            if(Recoiling(i)){
                ReactionMotion *r=&GAME_SLOT(game.reaction,i);int16_t boost=(command>>5)==0?170:(command>>5)==1?256:341;
                GAME_SLOT(game.air,i)=(AirMotion){r->height,r->vy,r->vx+(r->vx<0?-boost:boost),r->fraction,0};
            }
            game.special_strength[i]=command>>5;game.special_contacts[i^1]=0;
            State(f,G_AIR_TATSU);GainSuper(i,6);Voice(i,VOICE_TATSU);
        }
        uint8_t queued=IsNormal(f)?game.pending_normal[i]:0;
        game.pending_normal[i]=0;
        uint8_t chain=IsNormal(f)&&NormalChainCancelable(FighterStyle(i),NormalId(i),f->age,normal_button);
        if(ready||Cancelable(i)||chain||queued){
            if(!ready&&!Cancelable(i))command=0;
            if(!ready&&(command&31)==G_FIREBALL&&GAME_SLOT(game.projectile,i).active)command=0;
            if(command&&((command&31)!=G_FIREBALL||!GAME_SLOT(game.projectile,i).active)){
                game.special_contacts[i^1]=0;
                game.special_strength[i]=command>>5;f->face=f->x>other->x;State(f,command&31);
                if(f->state==G_SUPER)game.super[i]-=48*(1+game.special_strength[i]%3);
                else GainSuper(i,f->state==G_FIREBALL?4:f->state==G_UPPERCUT?9:6);
                Voice(i,f->state==G_SUPER?VOICE_SUPER:f->state==G_FIREBALL?VOICE_FIREBALL:f->state==G_UPPERCUT?VOICE_UPPERCUT:VOICE_TATSU);
            }
            else if(queued){
                game.special_contacts[i^1]=0;
                uint8_t move=queued-1;
                game.normal_move[i]=move;GainSuper(i,move%3);
                State(f,move>=6?(move%6<3?G_CROUCH_PUNCH:G_CROUCH_KICK):(move<3?G_PUNCH:G_KICK));
            }
            else if(!ready&&!chain){} /* Rejected cancel leaves the normal intact. */
            else if(ready&&(input[i]&G_UP)){
                State(f,G_JUMP);GAME_SLOT(game.reaction,i).profile=0;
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
#ifndef PRIMAL_RAGE
        if(f->state==G_KO){
            ReactionMotion *r=&GAME_SLOT(game.reaction,i);
            if(r->phase<2){
                StepReaction(i);
                if(!r->height){game_sfx[i]=SFX_LAND;r->script=r->phase?5:3;r->phase=r->phase?5:4;f->age=4;}
                else if(ReactionAnimation(r,0)&&f->age<255)f->age++;
            }else if(r->phase==4&&f->age&&!--f->age){ReactionBounce(r);f->age=1;}
        }else if(f->state==G_FALL){
            ReactionMotion *r=&GAME_SLOT(game.reaction,i);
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
            if(!GAME_SLOT(game.reaction,i).phase&&BeginRecoveryRoll(i))return;
            if(f->age&&!--f->age){
                if(GAME_SLOT(game.reaction,i).phase==0){ReactionBounce(&GAME_SLOT(game.reaction,i));State(f,G_FALL);f->age=1;}
                else{State(f,G_RISE);f->age=29;}
            }
        }
#endif
        if(f->state==G_SUPER){
            if(TryCommandGrab(i))return;
#ifdef PRIMAL_RAGE
            if(PrimalBag(i,edge[i]))return;
            PrimalHeld(i,input[i]);if(f->state!=G_SUPER)return;
#endif
            if(SequenceAge(i)>=(Sequenced(i)?SequenceProfileAt(i,sequence_move[i]).count:SuperProfileAt(FighterStyle(i),game.special_strength[i]).count))SequenceFinish(i);
            else{
#ifdef PRIMAL_RAGE
                uint8_t airborne=f->lift;
#endif
                SuperAdvance(i);f->lift=GAME_SLOT(super_frame,i).lift;profile_dx=f->face?-GAME_SLOT(super_frame,i).dx:GAME_SLOT(super_frame,i).dx;
#ifdef PRIMAL_RAGE
                if(PrimalJumpMove(sequence_move[i]))profile_dx=PrimalDelta(i,f->face?-teleport_step[i]:teleport_step[i]);
                else if(PrimalNativeMove(i)>=32)profile_dx=(game.special_strength[i]&1)?-GAME_SLOT(super_frame,i).dx:GAME_SLOT(super_frame,i).dx;
#endif
#ifdef PRIMAL_RAGE
                if(airborne&&!f->lift&&PrimalFighter(i))game_sfx[i]=SFX_LAND;
#endif
#ifndef PRIMAL_RAGE
                if(SequenceFighter(i)&&sequence_move[i]==5&&game.jump_dx[i]<0)profile_dx=-profile_dx;
#endif
            }
        }
        if(f->state==G_AIR_TATSU){
            if(GAME_SLOT(game.air,i).landing){if(!--GAME_SLOT(game.air,i).landing)State(f,G_IDLE);}
            else{
                if(f->age){
                    profile_dx=AirAdvance(&GAME_SLOT(game.air,i));
                    if(GAME_SLOT(game.air,i).landing){
                        uint8_t spin=FighterStyle(i)?20+7*game.special_strength[i]:18+12*game.special_strength[i];
                        GAME_SLOT(game.air,i).landing=3+(f->age<=spin?2:f->age<=spin+(FighterStyle(i)?17:15)?1:0);
                    }
                }
                f->age++;
                f->lift=(((GAME_SLOT(game.air,i).height+255)>>8)*5+3)/7;
            }
        }
        if(Recoiling(i)){
            ReactionMotion *r=&GAME_SLOT(game.reaction,i);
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
                if((frame.flags&2)&&!GAME_SLOT(game.projectile,i).active){
                    Projectile *p=&GAME_SLOT(game.projectile,i);p->active=1;p->face=f->face;p->life=255;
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
                    else if(!f->air_attack&&!game.air_guard[i]&&button_pressed!=255){
                        game.special_contacts[i^1]=0;
                        GainSuper(i,button_pressed%3);
                        f->air_attack=1;game.normal_move[i]=12+(game.jump_dx[i]?6:0)+button_pressed;
                    }
                }
            }
        }
        if(f->state==G_WALK||Profiled(f)||f->state==G_AIR_TATSU||f->state==G_SUPER){
            int8_t dx=(Profiled(f)||f->state==G_AIR_TATSU||f->state==G_SUPER)?profile_dx:(input[i]&G_RIGHT?2:0)-(input[i]&G_LEFT?2:0);
#ifdef PRIMAL_RAGE
            if(f->state==G_WALK&&PrimalFighter(i)){
                dx=PrimalWalk(i);
            }
#endif
            int16_t next=Clamp(f->x+dx),distance=next-other->x;
            /* Grounded Tatsumaki retains body separation despite its lift.
             * Close original traces stop at a 21-source-pixel gap. */
            if(f->state==G_TATSU&&!other->lift&&distance>-16&&distance<16){
                next=Clamp(other->x+(f->face?16:-16));distance=next-other->x;
            }
            /* A falling opponent may extend the gap to 128. Permit movement
             * back toward them immediately, even while already beyond 112.
             * Only outward movement is constrained by the matching edge. */
            if(
#ifdef PRIMAL_RAGE
               1
#else
               (dx>=0||distance>=-112)&&(dx<=0||distance<=112)
#endif
               ){
#ifndef PRIMAL_RAGE
                if(f->lift||other->lift||distance<=-BODY_GAP||distance>=BODY_GAP)
#endif
                    f->x=next; /* Primal contact displaces bodies in StepFinish. */
            }
        }
        /* Exit-handler tick remains input-locked; unlock for the next update. */
        if(game.air_guard[i]&&!--game.air_guard[i])f->air_attack=0;
        if(f->state!=G_JUMP||!f->lift)game.air_guard[i]=0;

#endif
}
/* Dispatch throws before allocating normal motion temporaries. Preserve the
 * original held-mask snapshot and player order, including throw release. */
static __attribute__((noinline)) void StepFighters(uint8_t ending){
#ifndef PRIMAL_RAGE
    uint8_t held=(game.fighter[0].state==G_THROWN)|(game.fighter[1].state==G_THROWN?2:0);
#endif
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);
#ifndef PRIMAL_RAGE
        if(held&(1<<i))continue;
        if(f->state==G_THROW){ThrowAdvance(i);continue;}
        if(f->state==G_THROWN)continue;
#endif
#ifndef PRIMAL_RAGE
        if(f->state==G_DIZZY)continue;
#endif
#ifdef PRIMAL_RAGE
        if(normal_prefix_reaction&(1<<i))continue;
#endif
        StepFighter(i,ending);
        PRIMAL_AUDIO_SERVICE();
    }
}
PRIMAL_PHASE_OPT static __attribute__((noinline)) uint8_t StepPrepare(uint16_t p0,uint16_t p1){
#ifdef PRIMAL_RAGE
    GameRollbackClearEvents();
#else
    game_sfx[0]=game_sfx[1]=game_meter_event=0;
#endif
    if(game_super_ko)game_super_ko--;
    for(uint8_t i=0;i<2;i++)if(game_meter_flash[i])game_meter_flash[i]--;
#ifndef PRIMAL_RAGE
    game_voice[0]=game_voice[1]=VOICE_NONE;
#endif
    uint16_t *input=tick_scratch.input,*edge=tick_scratch.edge,*events=tick_scratch.events;
    input[0]=p0;input[1]=p1;
    for(uint8_t i=0;i<2;i++){events[i]=input[i]^game.previous[i];edge[i]=input[i]&~game.previous[i];game.previous[i]=input[i];}
#ifdef PRIMAL_RAGE
    if(!game_mode)edge[1]=PrimalCpuPad(primal_cpu.sample);
#endif
    if(!game_campaign&&(edge[0]&G_START)){if(p0&G_RIGHT)game_opponent=(game_opponent+1)%FIGHTER_COUNT;else if(p0&G_LEFT)game_opponent=0;GameStartFight();game.previous[0]=p0;return 128;}
    if(round_timeout==5){
        uint16_t before=PrimalCurrentCenter(1);
        PrimalLongShift(1,6144-PrimalBodyX(1,PrimalCurrentCenter(1)));
        GAME_SLOT(game.reaction,1).height=0;
        round_timeout=6;game_prefight=123;PrimalRecenter(1,before);
        for(uint8_t i=0;i<2;i++)PrimalIdleAdvance(i);
        return 128;
    }
    if(round_timeout==6){
        round_timeout=0;
        memset(primal_damage_status,0,sizeof primal_damage_status);
        memset(primal_combo,0,sizeof primal_combo);
        for(uint8_t i=0;i<2;i++)GAME_SLOT(game.fighter,i).hp=144;
    }
    if(game_prefight){
        if(presentation_mode==1)PresentationStep();
        else for(uint8_t i=0;i<2;i++)PrimalIdleAdvance(i);
        if(primal_round_index>1||game_prefight>1||
#if SFA2_NET
           (game_net_hold?!(game_net_hold&1):!game_fight_voice)
#else
           !game_fight_voice
#endif
        )if(!--game_prefight)game_seconds=60;
        return 128;
    }
    if(presentation_mode==1){PresentationStep();return 128;}
    if(round_timeout){
        if(round_timeout==1){PrimalTimeoutBegin();return 128;}
        if(round_timeout==2){PrimalTimeoutStep();return 128;}
        if(round_timeout==3)PrimalResultBegin(4);
        else{
            if(!game.round_delay){
                if(!game.match_over)Round(1);
                return 128;
            }
            game.round_delay--;
        }
        if(round_timeout==4){
            PrimalDamageStatusTick();
            for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).state==G_IDLE)PrimalIdleAdvance(i);
        }else game.tick++;
        return 128;
    }
    /* The recorded caster startup continues, but the battle scheduler stops.
     * This consumes the existing hold records rather than adding another hold. */
    uint8_t pause=GameSuperPause();
    if(pause){
        uint8_t i=pause-1;
#ifndef PRIMAL_RAGE
        if(GAME_SLOT(game.fighter,i).state==G_THROW){ThrowAdvance(i);return 128;}
        if(TryCommandGrab(i))return 128;
#endif
        SuperAdvance(i);SuperFrame f=GAME_SLOT(super_frame,i);GAME_SLOT(game.fighter,i).lift=f.lift;
        GAME_SLOT(game.fighter,i).x=Clamp(GAME_SLOT(game.fighter,i).x+(GAME_SLOT(game.fighter,i).face?-f.dx:f.dx));
        return 128;
    }
    uint8_t ending=game.round_delay||game.match_over;
    if(ending){
        input[0]=input[1]=edge[0]=edge[1]=events[0]=events[1]=0;
        memset(game.pending_special,0,sizeof(game.pending_special));
        memset(game.pending_normal,0,sizeof(game.pending_normal));
        uint8_t settled=1;
        for(uint8_t i=0;i<2;i++){
            Fighter *f=&GAME_SLOT(game.fighter,i);
            if(f->hp?!(Ready(f)&&!f->lift):GAME_SLOT(game.reaction,i).phase!=5)settled=0;
        }
        if(settled){
            PrimalResultBegin(8);
            /* This is the final actor service. Following KO result fields
             * freeze an existing boost; timeout expires its forced one. */
            PrimalDamageStatusTick();game.tick++;return 128;
        }
    }
#ifdef PRIMAL_RAGE
    if(!ending)for(uint8_t i=0;i<2;i++)events[i]=PrimalBuffer(i,input[i],edge[i]);
#endif
    for(uint8_t i=0;i<2;i++)if(!PrimalFighter(i))RecoveryInput(i,input[i],edge[i]);
#ifndef PRIMAL_RAGE
    if(game.hitstop){
        /* Freeze simulation, not controller sampling. Complete a cancel motion
         * during impact and retain that command until the first unfrozen tick. */
        for(uint8_t i=0;i<2;i++)if(!SequenceFighter(i)&&!game.pending_special[i]){
            uint8_t command=Command(i,input[i],events[i]);
            if(command&&Cancelable(i)&&!((command&31)==G_FIREBALL&&GAME_SLOT(game.projectile,i).active))game.pending_special[i]=command;
        }
        game.hitstop--;
        return 128;
    }
#endif
    if(!ending&&(round_subsecond==55||round_subsecond==110)&&game_seconds&&!--game_seconds)round_timeout=1;
    game.tick++;
#ifndef PRIMAL_RAGE
    if(!ending){
        for(uint8_t i=0;i<2;i++)TryThrow(i,input[i],edge[i]);
        for(uint8_t i=0;i<2;i++)ThrowEscape(i,input[i],edge[i]);
    }
#endif
#ifdef PRIMAL_RAGE
    PrimalDamageStatusTick();
#endif
    uint8_t recovering=(game.fighter[0].state==G_RISE)|(game.fighter[1].state==G_RISE?2:0);
    /* Recovery completes before input selection. Normal durations include the
     * defender's extra pause/transition ticks after the attacker resumes. */
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);
        if(game.knockdown_ticks[i])game.knockdown_ticks[i]--;
#ifndef PRIMAL_RAGE
        if(f->state!=G_PRIMAL_REACTION&&game.dizzy_timer[i]&&!--game.dizzy_timer[i])game.dizzy[i]=0;
#endif

#ifndef PRIMAL_RAGE
        if(f->state==G_HIT&&game.hit_age[i]<255)game.hit_age[i]++;
#endif
        /* C1:E307/DF92: retain the terminal pose for the exit-handler tick,
         * then restore input handling on the following update. */
        if((f->state==G_RISE&&!f->age)||(f->state==G_FALL&&GAME_SLOT(game.reaction,i).phase==3))State(f,G_IDLE);
#ifndef PRIMAL_RAGE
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
#endif
        if(f->state==G_IDLE)PrimalIdleAdvance(i);
#ifndef PRIMAL_RAGE
        if(game.special_push[i]){
            uint8_t push=game.special_push[i];
            if(f->state!=G_HIT&&f->state!=G_BLOCK&&f->state!=G_CROUCH_BLOCK)game.special_push[i]=0;
#ifdef PRIMAL_RAGE
            else if(game.push_age[i]<30){
                /* Arcade recoil: 300/64 pixels initially, minus 10/64 each
                 * field. At 40% scale that is 120/64, minus 4/64. */
                uint16_t fixed=game.push_fraction[i]+120-4*game.push_age[i]++;
                game.push_fraction[i]=fixed&63;
#else
            else if(game.push_age[i]++&&game.push_age[i]<=21){
                uint16_t fixed=game.push_fraction[i]+25*ImpactByte(&special_push_steps[((push&7)-1)*20+game.push_age[i]-2]);
                game.push_fraction[i]=fixed&31;
#endif
#ifdef PRIMAL_RAGE
                int16_t next=f->x+((push&128)?-(fixed>>6):(fixed>>6));
#else
                int16_t next=f->x+((push&128)?-(fixed>>5):(fixed>>5));
#endif
                f->x=Clamp(next);
                if(!(push&64))GAME_SLOT(game.fighter,i^1).x=Clamp(GAME_SLOT(game.fighter,i^1).x-(next-f->x));
            }
        }
#endif
#ifdef PRIMAL_RAGE
        if((f->state==G_HIT||PrimalGuardState(f))&&f->age){uint16_t center=PrimalCurrentCenter(i);if(f->state==G_HIT)game.hit_age[i]++;if(!--f->age){if(f->state==G_HIT)State(f,G_IDLE);else f->age=160;}PrimalRecenter(i,center);}
#else
        if((f->state==G_HIT||f->state==G_BLOCK||f->state==G_CROUCH_BLOCK)&&f->age&&!--f->age)State(f,G_IDLE);
#endif
#ifdef PRIMAL_RAGE
        /* Native pending dizzy enters on the final recoil field, before the
         * newly ready actor can accept another ordinary command. */
        if(Ready(f)&&(game.dizzy_pending&(1<<i))&&f->hp){
            PrimalDizzy(i);game_sfx[i]=SFX_DIZZY;game.dizzy_pending&=~(1<<i);
        }
#endif
        if(Ready(f)||
#ifdef PRIMAL_RAGE
          PrimalDazed(i)
#else
          f->state==G_DIZZY
#endif
        ){game.combo_hits[i]=0;
#ifdef PRIMAL_RAGE
            memset(GAME_SLOT(primal_combo,i).repeats,0,15);GAME_SLOT(game.reaction,i).forced=0;
#endif
#ifndef PRIMAL_RAGE
            game.special_contacts[i]=0;
#endif
            game.juggle_hits[i]=0;}
    }
    return recovering|(ending?4:0);
}
static __attribute__((noinline)) void StepFinish(uint8_t recovering,uint8_t ending){
    const uint16_t *input=tick_scratch.input;
    /* Original normal handler updates animation BEFORE collision dispatch. */
    for(uint8_t i=0;i<2;i++)if(IsNormal(&GAME_SLOT(game.fighter,i))){
        Fighter *f=&GAME_SLOT(game.fighter,i);
        if(f->age>NormalMoveAt(FighterStyle(i),NormalId(i)).total)State(f,Crouched(f)?G_CROUCH:G_IDLE);
        else f->age++;
    }
#ifdef PRIMAL_RAGE
    for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION&&!(normal_prefix_reaction&(1<<i)))PrimalReplayAdvance(i,tick_scratch.edge[i]);
    PrimalCallbacks(input);
#endif
    uint8_t contacts=0;
    for(uint8_t i=0;i<2;i++)if(
#ifdef PRIMAL_RAGE
        !(normal_prefix&(1<<i))&&!PrimalNormalOwned(i)&&
#endif
        Connect(i))contacts|=1<<i;
    PRIMAL_AUDIO_SERVICE();
    ResolveMelee(input,contacts);
    StepProjectiles(input,ending);
    /* The last wake-up pose remains protected for this collision pass. */
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);
#ifndef PRIMAL_RAGE
        if((recovering&(1<<i))&&f->state==G_RISE&&f->age)f->age--;
#endif
    }
#ifdef PRIMAL_RAGE
    PrimalPushBodies();
    for(uint8_t i=0;i<2;i++)PrimalStun(i,tick_scratch.edge[i]);
#else
    /* A launched/hurt fighter cannot pull a grounded opponent along the stage.
     * Let the midpoint camera follow until the anchor reaches the screen edge. */
    int16_t separation=game.fighter[1].x-game.fighter[0].x;
    uint8_t anchor=GroundAnchor();
    if(Teleporting(0))anchor=2;else if(Teleporting(1))anchor=1;
#ifdef PRIMAL_RAGE
    if(PrimalLinked(0)||PrimalLinked(1)){}else
#endif
    if(anchor){
        uint8_t standing=anchor-1,victim=standing^1;
        uint8_t state=GAME_SLOT(game.fighter,victim).state;
        int16_t limit=state==G_FALL||state==G_KO||state==G_DOWNED||state==G_RISE||state==G_PRIMAL_REACTION?128:112;
        if(separation>limit||separation< -limit)GAME_SLOT(game.fighter,victim).x=GAME_SLOT(game.fighter,standing).x+(GAME_SLOT(game.fighter,victim).x>GAME_SLOT(game.fighter,standing).x?limit:-limit);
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
    if(!game.fighter[0].lift&&!game.fighter[1].lift&&game.fighter[0].state!=G_THROWN&&game.fighter[1].state!=G_THROWN&&!PrimalLinked(0)&&!PrimalLinked(1)&&!RecoveryRolling(0)&&!RecoveryRolling(1)&&!Teleporting(0)&&!Teleporting(1)){
        int16_t distance=game.fighter[1].x-game.fighter[0].x;
        uint8_t gap=BODY_GAP;
        if(distance>-gap&&distance<gap){
            if(anchor&&(GAME_SLOT(game.fighter,2-anchor).state==G_FALL||GAME_SLOT(game.fighter,2-anchor).state==G_KO||GAME_SLOT(game.fighter,2-anchor).state==G_DOWNED||GAME_SLOT(game.fighter,2-anchor).state==G_RISE||GAME_SLOT(game.fighter,2-anchor).state==G_PRIMAL_REACTION)){
                uint8_t standing=anchor-1,victim=standing^1;
                int16_t next=GAME_SLOT(game.fighter,standing).x+((distance<0)==(victim==0)?gap:-gap);
                if(next<0||next>368)next=GAME_SLOT(game.fighter,standing).x+(next<0?gap:-gap);
                GAME_SLOT(game.fighter,victim).x=next;
            }else{
            uint8_t first=distance<0;
            int16_t lo=(game.fighter[0].x+game.fighter[1].x-gap)/2;
            if(lo<0)lo=0;
            if(lo>368-gap)lo=368-gap;
            GAME_SLOT(game.fighter,first).x=lo;GAME_SLOT(game.fighter,first^1).x=lo+gap;
            }
        }
    }
#endif
    if(!ending&&((!game.fighter[0].hp&&game.fighter[0].state!=G_THROWN&&game.fighter[0].state!=G_PRIMAL_REACTION)||(!game.fighter[1].hp&&game.fighter[1].state!=G_THROWN&&game.fighter[1].state!=G_PRIMAL_REACTION))){
        for(uint8_t i=0;i<2;i++)if(GAME_SLOT(game.fighter,i).hp){
            if(++GAME_SLOT(game.fighter,i).wins==2)game.match_over=i+1;
        }
#ifndef PRIMAL_RAGE
        ko_slow=90;ko_divider=3; /* Retain lethal-contact hitstop within slowdown. */
#endif
#ifdef PRIMAL_RAGE
        PrimalAiRound(!game.fighter[0].hp&&!game.fighter[1].hp?2:!game.fighter[0].hp);
#endif
        game.round_delay=120; /* Double KO repeats the round without a point. */
        game.projectile[0].active=game.projectile[1].active=0;
    }
}
/* Sequential phases release their temporaries before deeper lookup/impact
 * calls. The final phase is tail-callable on AVR. */
#ifdef PRIMAL_RAGE
#include "primalrage_worshippers.h"
#include "primalrage_endgame.h"
#endif
void GameStep(uint16_t p0,uint16_t p1){
    PrimalRoundClock();
#ifdef PRIMAL_RAGE
    if(PrimalEndStep(p0,p1)){
        /* Private playback bypasses StepPrepare; still consume releases so a
         * resumed movie accepts the next pause and both peers keep history. */
        game.previous[0]=p0;game.previous[1]=p1;return;
    }
#endif
    uint8_t phase=StepPrepare(p0,p1);
    if(phase&128)return;
#ifdef PRIMAL_RAGE
    PrimalMotionBegin();
    PrimalNormalPrefix();
#endif
    StepFighters(phase&4);
    StepFinish(phase&3,phase&4);
#ifdef PRIMAL_RAGE
    PrimalWorldStep();
#endif
}
#ifdef PRIMAL_RAGE
#include "primalrage_ai.h"
#endif
#ifdef PRIMAL_RAGE
static __attribute__((noinline)) PRIMAL_PHASE_OPT void GameNativeTickPair(uint16_t player,uint16_t second)
#else
__attribute__((noinline)) PRIMAL_PHASE_OPT void GameTickPair(uint16_t player,uint16_t second)
#endif
{    /* Only the internally generated CPU stream may carry command shortcuts. */
    player&=~(uint16_t)G_CPU_COMMAND;second&=~(uint16_t)G_CPU_COMMAND;
#ifdef PRIMAL_RAGE
    GameRollbackClearEvents();
#else
    game_gui_sound=0;
#endif
    uint16_t edge=player&~game.previous[0],edge2=second&~game.previous[1];
    if(game_campaign&&!game_menu){
        if(game_pause){
            uint16_t key=pause_owner?edge2:edge;
            game.previous[0]=player;game.previous[1]=second;
            
#ifndef PRIMAL_RAGE
game_voice[0]=game_voice[1]=VOICE_NONE;game_meter_event=0;
#endif

            if(key&(G_UP|G_DOWN)){game_pause=3-game_pause;game_gui_sound=1;}
            if(key&(G_START|G_B|G_A)){
                if(game_pause==2){GameOpenTitle();game.previous[0]=player;}
                else{
                    game_pause=0;
#ifdef PRIMAL_RAGE
                    /* Restart fractional time after the user-held pause.
                     * Paused polling must not accumulate movie deferrals. */
                    game.push_age[0]=game.push_age[1]=0;
#endif
                }
                game_gui_sound=2;
            }
            return;
        }
        if((edge|((game_mode==1)?edge2:0))&G_START){
            pause_owner=!(edge&G_START);game_pause=1;game_gui_sound=2;
            game.previous[0]=player;game.previous[1]=second;
            
#ifndef PRIMAL_RAGE
game_voice[0]=game_voice[1]=VOICE_NONE;game_meter_event=0;
#endif

            return;
        }
    }
#ifdef PRIMAL_RAGE
    if(game_menu==4||game_menu==5){
        game.previous[0]=player;game.previous[1]=second;
        if(--game_prefight){PrimalRoundClock();return;}
        if(game_menu==4){game_menu=3;game_prefight=423;{PrimalRoundClock();return;}}
        /* Leave the result intact for campaign progression below. */
        game_menu=0;
    }else if(game_campaign&&!game_menu&&game.match_over&&!game.round_delay&&presentation_mode==2){
        game_menu=5;game_prefight=150;{PrimalRoundClock();return;}
    }
#endif
    if(game_menu==3){
        if(game.tick<48){game.tick++;{PrimalRoundClock();return;}}
        game.previous[0]=player;game.previous[1]=second;
        if(game_prefight&&!--game_prefight){game_menu=0;GameStartFight();game.previous[0]=player;game.previous[1]=second;}
        {PrimalRoundClock();return;}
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
        if((edge&TITLE_CONFIRM)&&game_title_choice<2){game_mode=game_title_choice;GameOpenSelect();game.previous[0]=player;game.previous[1]=second;game_gui_sound=2;}
        {PrimalRoundClock();return;}
    }
    if(game_menu){
        if(game_select_slot)edge=edge2;
        game.previous[0]=player;game.previous[1]=second;
        uint8_t selected=game_player;
        if(edge&(G_RIGHT|G_DOWN|G_LEFT|G_UP)){
#ifdef PRIMAL_RAGE
            /* Four portraits above three. Switch rows at the nearest column. */
            if(edge&(G_DOWN|G_UP))selected=selected>=4?selected-4:selected==3?6:selected+4;
            else selected=FighterNext(selected,edge&G_LEFT);
#else
            uint8_t steps=(edge&(G_DOWN|G_UP))?SELECT_COLUMNS:1;
            do {selected=FighterNext(selected,edge&(G_LEFT|G_UP));} while(--steps);
#endif
        }
        if(selected!=game_player){game_player=selected;game.tick=0;game_gui_sound=1;}
        game.tick++;
        if(edge&(G_START|G_A|G_B|G_X|G_Y|G_L|G_R)){
            if(game_mode==1&&!game_select_slot){select_first=game_player;game_select_slot=1;}
            else {
                if(
#ifdef PRIMAL_RAGE
                    !(primal_adaptive.stage&64)||game_mode
#else
                    1
#endif
                )game_opponent=game_mode==1?(game_player<3?(game_player+2)%3:game_player):0;
#ifdef PRIMAL_RAGE
                if(!game_mode&&!(primal_adaptive.stage&64)&&PrimalIdentity(game_player))game_opponent=game_player==0?6:2;
#endif
#ifdef PRIMAL_RAGE
                primal_adaptive.stage&=~64;
#endif
                if(game_mode==1)game_player=select_first;
                GameBeginMatch();
            }
            game.previous[0]=player;game.previous[1]=second;game_gui_sound=2;
        }
        {PrimalRoundClock();return;}
    }
    if(game_campaign&&game.match_over&&!game.round_delay&&presentation_mode==2){
        uint8_t next=game_opponent+1;
        while(next<FIGHTER_COUNT&&!FighterEnabled(FighterOpponent(next)))next++;
#ifdef PRIMAL_RAGE
        PrimalAiMatch();
        if(next>=PRIMAL_FIGHTERS)next=0;
        if(!game_mode&&game.match_over==1&&primal_adaptive.stage){
            game_opponent=next;GameBeginMatch();
        }
#else
        if(!game_mode&&game.match_over==1&&next<FIGHTER_COUNT){game_opponent=next;GameBeginMatch();}
#endif
        else GameOpenSelect();
        {PrimalRoundClock();return;}
    }
    if(game_mode==1){GameStep(player,second);return;}
    /* Prefight still advances poses and the voice/countdown lock, but CPU
     * decisions are discarded there. Do not run AI against a frozen tick. */
    if(presentation_mode||game_prefight){GameStep(player,0);return;}
#ifndef PRIMAL_RAGE
    if(game.hitstop||GameSuperPause()){GameStep(player,game.previous[1]);return;}
#endif /* PR uses per-command native holds; global hitstop is never seeded. */
#ifdef PRIMAL_RAGE
    GameStep(player,PrimalCpuRecovery(PrimalCpu(player)));
#else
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
        else if(distance<48){static const uint16_t buttons[6] FLASH={G_B,G_Y,G_L,G_A,G_X,G_R};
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
#endif
}
#ifdef PRIMAL_RAGE
__attribute__((noinline)) PRIMAL_PHASE_OPT void GameTickPair(uint16_t player,uint16_t second){
#ifdef PRIMAL_RAGE
    /* PR recoil no longer uses push_age; Game snapshots already own it. */
    uint16_t phase=(game.push_age[0]|((uint16_t)game.push_age[1]<<8))+1;
    if(phase==456){game.push_age[0]=game.push_age[1]=0;GameRollbackClearEvents();
    /* No projectiles exist during private playback. This serialized word
     * also advances on the deferred arcade step. Ordinary movie advances
     * own their increment, so entering/resuming pause adds no sound time. */
    if(primal_finish[0]==PRIMAL_FINISH_PLAY&&!game_pause)game.projectile[0].x++;
    return;}
    game.push_age[0]=phase;game.push_age[1]=phase>>8;
#endif

    GameNativeTickPair(player,second);
}
#endif
void GameTick(uint16_t player){GameTickPair(player,0);}
uint16_t GamePose(uint8_t i){
#ifdef PRIMAL_RAGE
    if(GAME_SLOT(game.fighter,i).state==G_PRIMAL_FINISHER)return 0x4000|GAME_SLOT(game.air,i).height;
    SuperFrame frame=presentation_mode==2&&(presentation_mask&(1<<i))
        ?SequenceFrameAt(i,72,game.round_delay?241-game.round_delay:240)
        :SequenceCurrent(i);
    /* Primal Rage stores pose bit 8 in the unused sequence flag bit 4. */
    return (PrimalPoseIndex(i,frame.pose,frame.flags))|((GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION&&(primal_replay[i]&32))?PRIMAL_POSE_FROZEN:0);
#endif
    if(presentation_mode==1||(presentation_mode==2&&(presentation_mask&(1<<i))))return presentation_pose[i];
    uint8_t state=GAME_SLOT(game.fighter,i).state;
#ifdef PRIMAL_RAGE
    if(state==G_DIZZY)return GAME_SLOT(selected_fighters,i).pose_base+DizzyPose(i,GAME_SLOT(game.fighter,i).age);
#else
    if(state==G_THROW||state==G_THROWN||state==G_DIZZY){
        if(state==G_THROWN&&GAME_SLOT(game.fighter,i).age==255)return command_victim_pose;
        uint16_t age=state==G_THROW?SequenceAge(i):GAME_SLOT(game.fighter,i).age;
        uint8_t pose=state==G_DIZZY?DizzyPose(i,age):state==G_THROWN?ThrownPose(i,age):ThrowAt(i,age?age-1:0).pose;
        return GAME_SLOT(selected_fighters,i).pose_base+pose;
    }
#endif
    if(SequenceFighter(i))return GAME_SLOT(selected_fighters,i).pose_base+SequenceCurrent(i).pose;
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t step=30,style=FighterStyle(i);
    uint16_t base=64+(style?G_RYU_POSES:0);
    if(game.air_guard[i]||(Recoiling(i)&&!AirAttack(f))||f->state==G_HIT)return base+ReactionFrameAt(style,(game.air_guard[i]||Recoiling(i))?19:GAME_SLOT(game.reaction,i).script,game.air_guard[i]?1:game.hit_age[i]).pose;
    if(f->state==G_SUPER)return base+GAME_SLOT(super_frame,i).pose;
    if(f->state==G_AIR_TATSU)return base+AirFrameAt(style,game.special_strength[i],f->age,GAME_SLOT(game.air,i).landing).pose;
    if(IsNormal(f)||AirAttack(f))return base+FighterFrame(i).pose;
    if(f->state==G_BLOCK||f->state==G_CROUCH_BLOCK||f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE){
        uint8_t script=f->state==G_BLOCK?0:f->state==G_CROUCH_BLOCK?1:f->state==G_RISE?8:GAME_SLOT(game.reaction,i).script;
        uint8_t age=f->state==G_RISE?30-f->age:f->state==G_FALL?f->age:1;
        return base+ReactionFrameAt(style,script,age).pose;
    }
    if(Crouched(f))return base+5;
    if(f->state==G_KO)return base+ReactionFrameAt(style,GAME_SLOT(game.reaction,i).script,GAME_SLOT(game.reaction,i).phase<2?f->age:1).pose;
    if(f->state==G_WALK)step=(game.tick/5)&3;
    
    if(Profiled(f))return base+MotionFrameAt(style,ProfileId(i),f->age).pose;
    if(f->state==G_IDLE)return base+IdlePose(style,f->age);
    return style*32+step;
}



#ifdef PRIMAL_RAGE
uint8_t GamePrimalEffect(uint8_t i,PrimalEffect *out){
    if(GamePrimalFinishing())return PrimalFinishEffect(i,out);
    uint8_t strength;uint16_t age;
    Projectile *p=&GAME_SLOT(game.projectile,i);
    if(p->active){strength=game.shot_strength[i];age=SequenceShotWord(i,strength,25)-1-PrimalShotRemaining(i);out->x=p->x-16;out->face=p->face;}
    else{
        if(GAME_SLOT(game.fighter,i).state!=G_SUPER)return PrimalFollowers(i,out);
        uint8_t native=PrimalNativeMove(i);if(native<32||native>44)return PrimalFollowers(i,out);
        strength=native-32;age=SequenceAge(i);if(age)age--;
        if(sequence_move[i]>=95&&sequence_move[i]<=97){
            PrimalInfoRead(i,native);age+=((PrimalSpecialInfo *)(walk_cache+COMBAT_GRAB_OFFSET))->loop_start;
        }
        uint8_t free;SequenceShotRead(i,strength,27,&free,1);if(free)return PrimalFollowers(i,out);
        out->x=GAME_SLOT(game.fighter,i).x;out->face=GAME_SLOT(game.fighter,i).face;
    }
    uint16_t profile=SequenceShotWord(i,strength,23),count=SequenceShotWord(i,strength,25);
    if(!profile||age>=count)return PrimalFollowers(i,out);
    /* Format: descriptor offset LE16, screen lift s8, valid u8, relative X s16. */
    uint8_t record[8];SequenceRead(i,profile+age*8,record,8);
    out->descriptor=record[0]|((uint16_t)record[1]<<8);
    if(out->descriptor==65535)return PrimalFollowers(i,out);
    out->lift=(int8_t)record[2];
    if(!p->active){int16_t dx=record[4]|((uint16_t)record[5]<<8);out->x+=out->face?-dx:dx;}
    return 1;
}
#endif
