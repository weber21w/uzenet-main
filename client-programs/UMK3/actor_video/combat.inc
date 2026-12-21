#include "combat_assets.h"
#include "ending_assets.h" /* Shared MkEndingStep type for retained tables. */
volatile u8 mk_launch_height[2];
#include "movement_assets.h"
#include "psx_ground_assets.h"
#include "physics_assets.h"
#include "dizzy_assets.h"
/* Reused round rules and contact loop. Native normals, hurt boxes and
 * victim reactions use the recovered PS1 data; movement follows UMK3. */
/* Combat processes own these fields; interrupts never read or write them. */
u8 mk_action[2],mk_action_tick[2],mk_hit_latched[2];
volatile u16 mk_hits[2];
u16 mk_damage[2];
static u8 attack_facing[2];
u8 mk_round_state,mk_round_winner=255;
u16 mk_round_tick,mk_round_number;
/* 0 fight, 1 knockdown, 2 winner, 3 round card, 4 fight card,
 * 5 finish window, 6 flawless, 7 match complete. First to two rounds. */
u8 mk_round_wins[2],mk_match_done,mk_flawless;
/* Announcer clips finish at each console's own audio pace. The network ROM
   waits on the agreed hold bit both consoles send with their pads instead. */
#if MK_NETWORK
extern u8 mk_net_hold;
#define MK_SFX_IDLE (!mk_net_hold)
#else
#define MK_SFX_IDLE (mk_sfx==255)
#endif
SIZE_TUNED("no-ssa-phiopt") static u8 CanControl(u8 i){return !mk_round_state||(mk_round_state==5&&i==mk_round_winner);}
static u8 RoundCue(void){
    if(mk_round_state==3)return mk_round_number;
    if(mk_round_state==4)return 4;
    if(mk_round_state==5)return FighterHas(1-mk_round_winner,FT_FEMALE)?6:5;
    if(mk_round_state==6)return 7;
    if(mk_round_state==2)return mk_round_winner==255?8:9+mk_fighter[mk_round_winner];
    return 0;
}
volatile u8 mk_ending_step[2],mk_ending_tick[2],mk_ending_done[2];
/* Stances and native jump trajectory are shared with airborne attacks. */
u8 mk_stance[2],mk_movement_step[2],mk_movement_tick[2],mk_movement_done[2];
volatile u8 mk_jump_height[2],mk_guard_stun[2];
volatile u8 mk_button_mode[2]={1,1};
volatile u16 mk_blocks[2];
static s8 jump_dx[2];
static u8 position_fraction[2],damage_fraction[2];
static void MoveFraction(u8 i,s8 amount);
#include "psx_movement_assets.h"
volatile u16 mk_motion_remainder[2],mk_jump_fraction[2];
volatile u8 mk_native_jump[2],mk_walk_tick[2],mk_jump_fields[2];
volatile s8 mk_native_y[2];
static u16 native_jump_saved[2],native_walk_saved[2];
typedef struct {u16 faceid;u8 animation,picture;} PsxPicture;
_Static_assert(sizeof(PsxPicture)==4,"Native picture return ABI");
static PsxPicture PsxPictureAt(u8,u8);
static void NativeIdleEnter(u8 i);
static void NativeIdleStop(u8 i);
static const PsxGroundRule *NativeGroundRule(u8 i,u8 state);
static u16 NativeGroundFrame(u8 i,u8 state,u8 age);
static void NativeGroundControl(u8 i,u16 keys);
static void NativeGroundEntry(u8 i,u16 keys);
static void NativeGroundBegin(u8 i,u8 state);
/* Simulation owns the compositor row until the next drawing pass. */
#define native_velocity ((s32 *)(row+52))
#define command_velocity ((s32 *)(walk_cache+28)) /* MKGAME p1/p2_xvel. */
#define object_velocity ((s32 *)(walk_cache+158)) /* Previous obj->oxvel. */
_Static_assert(sizeof(FATFS)>=36,"Requested velocities overlap frozen scratch");
/* Integration now applies each velocity once; the debug delta is the same. */
#define native_applied native_velocity
volatile u8 mk_no_repell;
static s32 NativeX(u8 i){
    /* Reassemble disjoint 16.16 words instead of shifting a signed long
       seventeen times on the AVR. SetX keeps the low13 remainder bits. */
    union {s32 value;u16 half[2];} x;
    u8 fraction=position_fraction[i];
    x.half[0]=((u16)fraction<<13)|mk_motion_remainder[i];
    x.half[1]=(u16)mk_x[i]*2U+(fraction>>3);
    return x.value;
}
static __attribute__((noinline)) u8 NativeOtherRight(u8 i){return NativeX(1-i)>NativeX(i);}
/* Turn i towards the opponent; returns the new facing. */
static __attribute__((noinline)) u8 FaceOther(u8 i){return attack_facing[i]=!NativeOtherRight(i);}
static void NativeSetX(u8 i,s32 x){
    union {s32 value;u16 half[2];} p={.value=x};
    mk_x[i]=(s16)p.half[1]>>1;
    position_fraction[i]=((p.half[1]&1)<<3)|(p.half[0]>>13);
    mk_motion_remainder[i]=p.half[0]&8191;
}
/* i's X becomes t's X plus dx pixels (i may be t). */
static __attribute__((noinline)) void NativeBeside(u8 i,u8 t,s16 dx){NativeSetX(i,NativeX(t)+(s32)dx*65536L);}
static void MoveFraction(u8 i,s8 amount){NativeSetX(i,NativeX(i)+(s32)amount*8192L);}
/* MoveFraction along i's facing: positive is forward. */
static __attribute__((noinline)) void MoveForward(u8 i,s8 amount){MoveFraction(i,attack_facing[i]?-amount:amount);}
/* Processes change velocity; MKINIT integrates objects after dispatch. */
static void NativeMove(u8 i,s32 velocity){command_velocity[i]=native_velocity[i]=velocity;}
static void NativeStop(u8 i){object_velocity[i]=0;NativeMove(i,0);}
static void NativePhysics(void){
    extern volatile u8 mk_reaction[2];
    for(u8 i=0;i<2;i++){
        if(mk_reaction[i]==56)continue; /* collapse_on_ground sets M_NOEDGE. */
        s32 p=NativeX(i),v=native_velocity[i];s16 x=p>>16;
        s16 left=StageLeft()-2,right=StageRight()+233;
        if(x<=left){p=(s32)left*65536L+(u16)p;if(v<0)v=0;}
        else if(x>=right){p=(s32)right*65536L+(u16)p;if(v>0)v=0;}
        NativeSetX(i,p+v);object_velocity[i]=native_velocity[i]=v;
    }
}
static void NativeJumpStart(u8 i,u16 keys);
static u8 NativeJumpInput(u8 i,u16 edge);
static u8 PsxOwnSlot(u8 i);
#include "run.inc"
static void WalkAdvance(u8 i){
    if(++mk_walk_tick[i]>FighterByte(i,FIGHTER(walk_wrap)))mk_walk_tick[i]=1;
}
static void WalkMove(u8 i,s8 direction){
    u8 facing=attack_facing[i];
    u8 action=((direction<0)==facing)?2:1;
    if(oldmotion[i]!=action){
        native_walk_saved[i]=PsxPictureAt(i,1).faceid;mk_walk_tick[i]=0;
        u8 slot=PsxOwnSlot(i);
        s32 velocity=(s32)(action==2?pgm_read_word(psx_walk_q12+slot):PSX_BACK_Q12)<<4;
        NativeMove(i,direction<0?-velocity:velocity);
    }else WalkAdvance(i);
}
static u8 AirAttack(u8 i);
static u8 PsxControlled(u8 i);
static void MovementInput(u8 i,u16 keys,u16 edge){
    if(!CanControl(i))return;
    if(mk_guard_stun[i]&&!mk_reaction[i])mk_guard_stun[i]--;
    if(PsxControlled(i))return;
    if(NativeJumpInput(i,edge))return;
    if(mk_action[i]&&!AirAttack(i)){mk_stance[i]=mk_jump_height[i]=mk_guard_stun[i]=0;return;}
    if(mk_reaction[i])return;
    NativeGroundControl(i,keys);

}
/* Every live airborne stance belongs to NativeJumpInput or a controlled
 * PS1 action. The inherited MK1 table jump no longer has an entry point. */
static u16 MovementPose(u8 i){
    if(!mk_movement_done[i]){
        const PsxGroundRule *r=NativeGroundRule(i,mk_stance[i]);
        if(++mk_movement_step[i]>=r->length)mk_movement_done[i]=1;
    }
    return 0;
}
static void PsxVictoryStep(u8 i);
static void WinnerBegin(u8 i);
#include "mechanics.inc"
static void CombatReset(void);
static void CombatInput(u8 i,u16 edge,u8 mode){ExtendedInput(i,CombatKeys(i),edge,mode);}
static void RoundBegin(void){
    CombatReset();mk_front_player=0;mk_camera=(s32)StageInitial()*65536L;mk_round_state=3;mk_round_tick=0;mk_round_winner=255;mk_flawless=0;
    if(mk_round_number<3)mk_round_number++;
    NativeSetX(0,(s32)(StageInitial()+76-48)*65536L);NativeSetX(1,(s32)(StageInitial()+243-48)*65536L);
    for(u8 i=0;i<2;i++){
        sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;direction[i]=i;attack_facing[i]=i;native_walk_saved[i]=i?0x8000:0;
        previous2[i]=previous[i]=CombatKeys(i);
        mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;mk_zap_stamp[i]=mk_invisible[i]=0;
    }
}
static void RoundAdvance(void){
    if(mk_round_winner!=255&&mk_round_wins[mk_round_winner]>=2){mk_round_state=7;mk_match_done=1;return;}
    if(mk_round_winner==255&&mk_round_number)mk_round_number--;
    RoundBegin();
}
static void WinnerBegin(u8 i){
    /* Native victory calls init_special: no attack, reaction or airborne
       controller may keep selecting the finisher's last picture. */
    mk_front_player=i;PsxReactionCancel(i);RunReset(i);
    mk_action[i]=mk_action_tick[i]=mk_hit_latched[i]=mk_stance[i]=0;
    mk_native_jump[i]=mk_native_y[i]=mk_jump_height[i]=mk_launch_height[i]=0;
    mk_guard_stun[i]=mk_stun[i]=0;
    mk_skill_step[i]=mk_skill_tick[i]=mk_prop_ready[i]=0;
    mk_combo_phase[i]=mk_combo_outcome[i]=mk_combo_buttons[i]=mk_combo_hits[i]=0;
    mk_punch_pending[i]=mk_punch_variant[i]=mk_damage_scale[i]=0;
    mk_throw_owner=0;mk_projectile[0]=mk_projectile[1]=sky_break[0]=sky_break[1]=0;
    mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
}
static void RoundStep(void){
    MechanicsClock();
    if(!mk_round_state)return;
    mk_round_tick++;
    if(mk_round_state==3&&mk_round_tick>=60){
        mk_round_state=4;mk_round_tick=0;AudioEffect(MK_FIGHT_SFX);
    }else if(mk_round_state==4&&mk_round_tick>=45&&MK_SFX_IDLE){
        mk_round_state=0;mk_round_tick=0;
        __asm__ __volatile__(".global mk_fight_ready\nmk_fight_ready:" ::: "memory");
    }else if(mk_round_state==5&&mk_round_tick>=240){
        mk_round_state=1;mk_round_tick=0;
        for(u8 i=0;i<2;i++){mk_action[i]=mk_stance[i]=mk_jump_height[i]=0;mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;}
    }else if(mk_round_state==1&&mk_round_tick>=30&&
       (mk_damage[0]<100||mk_ending_done[0])&&(mk_damage[1]<100||mk_ending_done[1])){
        mk_round_state=2;mk_round_tick=0;
        if(mk_round_winner!=255){
            mk_round_wins[mk_round_winner]++;
            mk_flawless=mk_damage[mk_round_winner]==0;
            WinnerBegin(mk_round_winner);
            if(mk_roster[mk_round_winner]<=MK_FIGHTERS)AudioEffect(FighterSfx(mk_fighter[mk_round_winner],MK_WINS_SFX_BASE));
        }
    }else if(mk_round_state==2&&mk_round_tick>=120&&MK_SFX_IDLE&&mk_ending_done[0]&&mk_ending_done[1]){
        if(mk_flawless){mk_round_state=6;mk_round_tick=0;AudioEffect(MK_FLAWLESS_SFX);}
        else RoundAdvance();
    }else if(mk_round_state==6&&mk_round_tick>=90&&MK_SFX_IDLE)RoundAdvance();
}
static void CombatReset(void){
    mk_clone[0].age=mk_clone[1].age=mk_clone[0].death=mk_clone[1].death=0;
    mk_clone_stamp[0]=mk_clone_stamp[1]=0;
    mk_no_repell=0;react_pending[0]=react_pending[1]=0;dispatch_first=(MK_NETWORK?mk_game_ticks:GetVsyncCounter())&1;
    mk_punch_pending[0]=mk_punch_pending[1]=mk_punch_variant[0]=mk_punch_variant[1]=punch_low[0]=punch_low[1]=0;
    position_fraction[0]=position_fraction[1]=0;damage_fraction[0]=damage_fraction[1]=60;
    BloodReset();memset((void *)mk_launch_height,0,2);
    for(u8 i=0;i<2;i++){
        mk_button_mode[i]=1;
        mk_combo_phase[i]=mk_combo_outcome[i]=mk_combo_buttons[i]=mk_combo_hits[i]=mk_damage_scale[i]=mk_no_block[i]=mk_unthrowable[i]=mk_air_chain[i]=0;
        RunReset(i);mk_native_jump[i]=mk_native_y[i]=mk_walk_tick[i]=0;mk_motion_remainder[i]=mk_jump_fraction[i]=0;
        react_edge[i]=mk_reaction[i]=mk_react_age[i]=mk_react_elapsed[i]=0;
        mk_react_blocks[i]=0;
        mk_psx_fraction[i]=83;
    native_power[i]=0;
        motion_third_age[i]=motion_total[i]=motion_last_age[i]=0;
        mk_skill_step[i]=mk_skill_tick[i]=mk_stun[i]=mk_projectile[i]=mk_projectile_age[i]=sky_break[i]=mk_combo_damage[i]=0;
        motion_history[i]=motion_age[i]=0;
    }
    mk_throw_owner=0;mk_timer=99;mk_timeout=clock_fraction=0;
    memset((void *)mk_stance,0,sizeof mk_stance);memset((void *)mk_guard_stun,0,sizeof mk_guard_stun);
    memset((void *)mk_jump_height,0,sizeof mk_jump_height);memset((void *)mk_blocks,0,sizeof mk_blocks);
    memset((void *)mk_movement_step,0,sizeof mk_movement_step);memset((void *)mk_movement_tick,0,sizeof mk_movement_tick);
    memset((void *)mk_movement_done,0,sizeof mk_movement_done);
    memset((void *)mk_action,0,sizeof mk_action);memset((void *)mk_action_tick,0,sizeof mk_action_tick);
    memset((void *)mk_hit_latched,0,sizeof mk_hit_latched);
    memset((void *)mk_hits,0,sizeof mk_hits);memset((void *)mk_damage,0,sizeof mk_damage);
}
