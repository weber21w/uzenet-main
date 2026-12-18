static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) AudioRoundReady(void){
#if MK_NET
    if(mk_net_active)return !mk_net_hold;
#endif
    return mk_sfx==255;
}
#include "combat_assets.h"
#include "hit_cache.h"
static u16 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) HitPose(u8 fighter,u8 tick){u16 p;SpiRamReadInto(MK_HIT_CACHE>>16,(u16)MK_HIT_CACHE+(fighter*50+tick)*2,&p,2);return p;}
#include "ending_assets.h"
#include "fall_assets.h"
static void __attribute__((noinline)) ReadEnding(u8 f,u8 a,u8 n,MkEndingStep *p){TableRead(MK_ENDING_TABLE,7*62*3UL,((u16)f*62+(u16)a*31+n)*3,p,3);}
MK_STATE u8 mk_launch_height[2];
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) FallHeight(u8 i,u8 height){
    if(mk_launch_height[i]&&!height)AudioHit(MK_FLOOR_SFX,i);
    mk_launch_height[i]=height;
}
MK_STATE static s8 launch_velocity[2],launch_dx[2];
#include "movement_assets.h"
#include "combat_art_fixes.h"
#include "physics_assets.h"
#include "dizzy_assets.h"
/* Basic round rules. Native animation timing; authored contact windows and
 * horizontal hurt ranges, not a claim to reproduce the original combat engine. */
MK_STATE u8 mk_action[2],mk_action_tick[2],mk_hit_latched[2];
extern u8 mk_contact_hold[2];
MK_STATE u16 mk_hits[2],mk_damage[2];
volatile u16 mk_pose_shown[2];
MK_STATE static u8 attack_facing[2];
MK_STATE u8 mk_round_state,mk_endurance_entering;
MK_STATE_INIT u8 mk_round_winner=255;
MK_STATE s16 mk_entrance_x;
MK_STATE u16 mk_round_tick,mk_round_number;
/* 0 fight, 1 knockdown, 2 winner, 3 round card, 4 fight card,
 * 5 finish window, 6 flawless, 7 match complete. First to two rounds. */
MK_STATE u8 mk_round_wins[2],mk_match_done,mk_flawless;
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) CanControl(u8 i){u8 state=mk_round_state;return !(i&&mk_endurance_entering)&&(!state||(state==5&&i==mk_round_winner));}
static u8 __attribute__((noinline)) RoundCue(void){
    if(mk_round_state==3)return mk_round_number;
    if(mk_round_state==4)return 4;
    if(mk_round_state==5)return mk_fighter[1-mk_round_winner]==3?6:5;
    if(mk_round_state==6)return 7;
    if(mk_round_state==8&&mk_fatal_tick>=240)return 16;
    if(mk_round_state==2)return mk_round_winner==255?8:mk_roster[mk_round_winner]>=7?17+mk_roster[mk_round_winner]-7:9+mk_fighter[mk_round_winner]%7;
    return 0;
}
MK_STATE u8 mk_ending_step[2],mk_ending_tick[2],mk_ending_done[2];
/* Stances and native jump trajectory are shared with airborne attacks. */
MK_STATE u8 mk_stance[2],mk_movement_step[2],mk_movement_tick[2],mk_movement_done[2];
MK_STATE u8 mk_jump_height[2],mk_guard_stun[2];
MK_STATE u16 mk_blocks[2];
MK_STATE DRAW_LINK s8 jump_dx[2];
MK_STATE DRAW_LINK u8 jump_action[2];
MK_STATE DRAW_LINK MkMovementStep movement_current[2];
#if MK_ASM_SPAN
extern u8 MovementAction(u8 i);
#else
static u8 MovementAction(u8 i){
    if(mk_stance[i]==4&&jump_dx[i]&&!(i&&mk_endurance_entering))return jump_action[i];
    return mk_stance[i]-1;
}
#endif
static void ReadMovement(u8 i){
    /* High cursor bit selects the contact fall; keep its cached height. */
    if(mk_movement_tick[i]&128)return;
    AudioRead(MK_MOVEMENT_TABLE+(u32)(pgm_read_word(&mk_movement_offsets[mk_fighter[i]%7][MovementAction(i)])+mk_movement_step[i])*4,&movement_current[i],4);
}
MK_STATE DRAW_LINK u8 position_fraction[2];
MK_STATE static u8 damage_fraction[2];
#if MK_ASM_SPAN
extern void MoveFraction(u8 i,s8 amount);
#else
static void MoveFraction(u8 i,s8 amount){
    s16 p=(s16)mk_x[i]*16+position_fraction[i]+amount;
    if(i&&mk_endurance_entering){mk_entrance_x+=amount;p=mk_entrance_x;}
    if(p<0)p=0;if(p>112*16)p=112*16;
    mk_x[i]=p>>4;position_fraction[i]=p&15;
}
#endif
#if MK_ASM_SPAN
extern void WalkMove(u8 i,s8 direction);
#else
static void WalkMove(u8 i,s8 direction){
    u8 facing=mk_x[i]>mk_x[1-i]||(i&&mk_x[i]==mk_x[1-i]);
    u8 action=((direction<0)==facing)?2:1,f=mk_fighter[i]%7;
    u8 phase=(oldfighter[i]==f&&oldmotion[i]==action)?sample[i]:0;
    u8 speed=(pgm_read_byte(&mk_walk_active[f][action-1][phase>>3])>>(phase&7))&1;
    speed*=action==1?12:15;
    MoveFraction(i,direction<0?-speed:speed);
}
#endif
static u8 AirAttack(u8 i);
static void __attribute__((always_inline)) MovementInput(u8 i,u16 keys){
    if(!CanControl(i)&&!(i&&mk_endurance_entering)&&mk_stance[i]!=4)return;
    if(!CanControl(i))keys=0;
    if(mk_guard_stun[i])mk_guard_stun[i]--;
    if(mk_action[i]&&!AirAttack(i)){mk_stance[i]=mk_jump_height[i]=mk_guard_stun[i]=0;return;}
    /* Native bosses have no duck/block/jumping normal attacks. Goro's leap
       is an attack; Shang gains normal movement only while morphed. */
    if((mk_roster[i]==7||mk_roster[i]==8)&&!mk_morph[i]){mk_stance[i]=mk_jump_height[i]=0;return;}
    u8 next=mk_stance[i];
    if(next==4&&mk_movement_done[i]){next=0;if(AirAttack(i))mk_action[i]=0;}
    if(next!=4){
        if(mk_guard_stun[i])next=mk_stance[i];
        else if(keys&BTN_X)next=keys&BTN_DOWN?3:2;
        else if(keys&BTN_DOWN)next=1;
        else if(keys&BTN_UP){next=4;attack_facing[i]=mk_x[i]>mk_x[1-i]||(i&&mk_x[i]==mk_x[1-i]);jump_dx[i]=(keys&BTN_LEFT)?-24:(keys&BTN_RIGHT)?24:0;jump_action[i]=4+((jump_dx[i]<0)!=attack_facing[i]);}
        else next=0;
    }
    if(next!=mk_stance[i]||(next==4&&mk_movement_done[i])){
        mk_stance[i]=next;mk_movement_step[i]=mk_movement_tick[i]=mk_movement_done[i]=0;
    }
    if(next)ReadMovement(i);
    u8 height=next==4?(movement_current[i].height&127):0;
    if(height&&!mk_jump_height[i]&&!(i&&mk_endurance_entering))AudioHit(pgm_read_byte(&mk_jump_sfx[mk_fighter[i]]),i);
    mk_jump_height[i]=height;
}
#if MK_ASM_SPAN
extern u16 MovementPose(u8 i);
#else
static u16 MovementPose(u8 i){
    u8 fighter=mk_fighter[i]%7,action=MovementAction(i);
    MkMovementStep step=movement_current[i];
    /* Diagonal kick contact holds the arc, independently of victim flight. */
    u8 hold=mk_contact_hold[i];
    if(hold){mk_contact_hold[i]=hold-1;return step.pose;}
    if(mk_movement_done[i])return step.pose;
    if(mk_movement_tick[i]&128){
        /* Zero launch speed, native gravity $9000, vertical scale 4/7.
         * Rounded cumulative drop is 9*n*(n+1)/56 destination pixels. */
        static const u8 drop[] PROGMEM={0,1,1,1,2,2,2,3,2,4,3,4,4,5,5,5,5};
        u8 h=step.height&127;
        if(!h){mk_movement_done[i]=1;return step.pose;}
        u8 n=mk_movement_tick[i]++&127,d=pgm_read_byte(drop+n);
        movement_current[i].height=h>d?h-d:0;
        if(h<=d)mk_contact_hold[i]=2;
        return step.pose;
    }
    if(!mk_movement_done[i]&&++mk_movement_tick[i]>=step.ticks){
        mk_movement_tick[i]=0;
        if(mk_movement_step[i]+1<pgm_read_byte(&mk_movement_lengths[fighter][action]))mk_movement_step[i]++;
        else mk_movement_done[i]=1;
    }
    return step.pose;
}
#endif
static u16 EndingPose(u8 i){
    u8 fighter=mk_fighter[i]%7,action=mk_damage[i]>=100||((!mk_round_state||mk_round_state==5)&&mk_action[i]==4)?0:1;
    MkEndingStep step;ReadEnding(fighter,action,mk_ending_step[i],&step);
    if(!mk_ending_done[i]&&++mk_ending_tick[i]>=step.ticks){
        if(mk_launch_height[i]&&mk_ending_step[i]+2>=pgm_read_byte(&mk_ending_lengths[fighter][action]))return step.pose;
        mk_ending_tick[i]=0;
        if(mk_ending_step[i]+1<pgm_read_byte(&mk_ending_lengths[fighter][action]))mk_ending_step[i]++;
        else mk_ending_done[i]=1;
    }
    return step.pose;
}
static u16 DizzyPose(u8 i);
#include "mechanics.inc"
static void CombatReset(void);
static void CombatInput(u8 i,u16 edge){ExtendedInput(i,CombatKeys(i),edge);}
static void __attribute__((noinline)) CombatContacts(void){
    ExtendedContacts();DamageStep();
    if(!mk_round_state)ResolveRound();
}
static void RoundBegin(void){
    mk_endurance_leg=0;
    if(EnduranceMatch()){
        mk_fighter[1]=mk_roster[1]=EnduranceOpponent(0);
        if(victim_art_loaded!=255)victim_art_loaded=mk_fighter[0]*7+mk_fighter[1];
    }
    CombatReset();mk_camera=48;mk_round_state=3;mk_round_tick=0;mk_round_winner=255;mk_flawless=0;
    if(mk_round_number<3)mk_round_number++;mk_x[0]=16;mk_x[1]=96;
    for(u8 i=0;i<2;i++){
        sample[i]=subframe[i]=mk_hold[i]=0;oldmotion[i]=255;direction[i]=i;
        previous[i]=CombatKeys(i);
        mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
    }
}
static u16 DizzyPose(u8 i){
    MkEndingStep step;u8 fighter=mk_fighter[i]%7;
    if(mk_ending_step[i]>=pgm_read_byte(&mk_dizzy_lengths[fighter]))mk_ending_step[i]=mk_ending_tick[i]=0;
    TableRead(MK_DIZZY_LOOKUP,7*4*3UL,((u16)fighter*4+mk_ending_step[i])*3,&step,3);
    if(++mk_ending_tick[i]>=step.ticks){mk_ending_tick[i]=0;if(++mk_ending_step[i]>=pgm_read_byte(&mk_dizzy_lengths[fighter]))mk_ending_step[i]=0;}
    return step.pose;
}
static void RoundAdvance(void){
    if(mk_round_winner!=255&&mk_round_wins[mk_round_winner]>=2){mk_round_state=7;mk_match_done=1;return;}
    if(mk_round_winner==255&&mk_round_number)mk_round_number--;
    RoundBegin();
}
static void __attribute__((always_inline)) RoundStep(void){
    MechanicsClock();
    if(mk_endurance_entering&&mk_movement_done[1]){mk_endurance_entering=0;mk_stance[1]=mk_jump_height[1]=0;}
    if(mk_round_state==8){FatalityStep();return;}
    if(!mk_round_state)return;
    mk_round_tick++;
    if(mk_round_state==11){
        u8 loser=1-mk_round_winner;
        if(!mk_launch_height[loser]&&mk_ending_done[loser]&&!mk_throw_owner&&!TorpedoRecoil(mk_round_winner))BeginFinish();
        return;
    }
    if(mk_round_state==9&&mk_ending_done[1]){mk_round_state=10;mk_round_tick=0;}
    else if(mk_round_state==10&&mk_round_tick>=40){
        /* Both opponents and both throw caches were loaded at match entry.
           Preserve health (including fractional damage), clock and score. */
        u16 health=mk_damage[0];u8 fraction=damage_fraction[0],timer=mk_timer,seconds=clock_fraction;
        CombatReset();mk_damage[0]=health;damage_fraction[0]=fraction;mk_timer=timer;clock_fraction=seconds;
        mk_endurance_leg=1;mk_fighter[1]=mk_roster[1]=EnduranceOpponent(1);
        if(victim_art_loaded!=255)victim_art_loaded=mk_fighter[0]*7+mk_fighter[1];
        mk_x[1]=mk_x[0]<56?112:0;mk_round_state=0;mk_round_tick=0;mk_round_winner=255;
        for(u8 i=0;i<2;i++){sample[i]=subframe[i]=0;oldmotion[i]=255;previous[i]=CombatKeys(i);mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;}
        /* Native $637a waits 40 process ticks; $6438 enters a directional
           jump at 2.25 source pixels/tick (18 in scaled Q4 coordinates).
           Existing jump art supplies the vertical arc until directional
           entrance animation is exported. */
        mk_endurance_entering=1;mk_stance[1]=4;attack_facing[1]=mk_x[1]>mk_x[0];jump_dx[1]=attack_facing[1]?-18:18;
        /* Native roots are viewport -30 / +350; subtract scaled root 24. */
        mk_entrance_x=attack_facing[1]?151*16:-39*16;
        __asm__ __volatile__(".global mk_endurance_ready\nmk_endurance_ready:" ::: "memory");
    }else if(mk_round_state==3&&mk_round_tick>=60){
        mk_round_state=4;mk_round_tick=0;AudioEffect(MK_FIGHT_SFX);
    }else if(mk_round_state==4&&mk_round_tick>=45&&AudioRoundReady()){
        mk_round_state=0;mk_round_tick=0;
        __asm__ __volatile__(".global mk_fight_ready\nmk_fight_ready:" ::: "memory");
    }else if(mk_round_state==5&&mk_round_tick>=240){
        mk_round_state=1;mk_round_tick=0;
        for(u8 i=0;i<2;i++){mk_action[i]=mk_stance[i]=mk_jump_height[i]=0;mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;}
    }else if(mk_round_state==1&&mk_round_tick>=30&&mk_stance[0]!=4&&mk_stance[1]!=4&&
       (mk_damage[0]<100||mk_ending_done[0])&&(mk_damage[1]<100||mk_ending_done[1])){
        mk_round_state=2;mk_round_tick=0;
        if(mk_round_winner!=255){
            mk_round_wins[mk_round_winner]++;
            mk_flawless=mk_damage[mk_round_winner]==0;
            mk_ending_step[mk_round_winner]=mk_ending_tick[mk_round_winner]=mk_ending_done[mk_round_winner]=0;
            if(mk_roster[mk_round_winner]<7)AudioEffect(MK_WINS_SFX_BASE+mk_fighter[mk_round_winner]%7);
        }
    }else if(mk_round_state==2&&mk_round_tick>=120&&AudioRoundReady()&&mk_ending_done[0]&&mk_ending_done[1]){
        if(mk_flawless){mk_round_state=6;mk_round_tick=0;AudioEffect(MK_FLAWLESS_SFX);}
        else RoundAdvance();
    }else if(mk_round_state==6&&mk_round_tick>=90&&AudioRoundReady())RoundAdvance();
}
static void CombatReset(void){
    mk_endurance_entering=0;
    ring_punch_age[0]=ring_punch_age[1]=ring_back[0]=ring_back[1]=0;
    punch_queue_age[0]=punch_queue_age[1]=punch_low[0]=punch_low[1]=0;
    position_fraction[0]=position_fraction[1]=0;damage_fraction[0]=damage_fraction[1]=60;
    BloodReset();memset((void *)mk_launch_height,0,2);memset(launch_velocity,0,2);
    for(u8 i=0;i<2;i++){
        mk_pending_damage[i]=0;mk_contact_hold[i]=0;mk_boss_burst[i]=2;
        mk_torpedo_drain[i]=mk_skill_step[i]=mk_skill_tick[i]=mk_stun[i]=mk_projectile[i]=mk_projectile_age[i]=0;
        motion_history[i]=motion_last[i]=motion_age[i]=motion_edge[i]=0;
    }
    mk_throw_owner=0;mk_timer=99;mk_timeout=clock_fraction=0;clock_field=ClockField();
    memset((void *)mk_stance,0,sizeof mk_stance);memset((void *)mk_guard_stun,0,sizeof mk_guard_stun);
    memset((void *)mk_jump_height,0,sizeof mk_jump_height);memset((void *)mk_blocks,0,sizeof mk_blocks);
    memset((void *)mk_movement_step,0,sizeof mk_movement_step);memset((void *)mk_movement_tick,0,sizeof mk_movement_tick);
    memset((void *)mk_movement_done,0,sizeof mk_movement_done);
    memset((void *)mk_action,0,sizeof mk_action);memset((void *)mk_action_tick,0,sizeof mk_action_tick);
    memset((void *)mk_hit_latched,0,sizeof mk_hit_latched);
    memset((void *)mk_hits,0,sizeof mk_hits);memset((void *)mk_damage,0,sizeof mk_damage);
}
