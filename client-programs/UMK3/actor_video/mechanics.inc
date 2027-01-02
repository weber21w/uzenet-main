/* Reused MK combat state machine with PS1 normal timing and damage data. */
#include "mechanics_assets.h"
#include "strike_assets.h"
#include "close_assets.h"
#include "close_windows.h"
#include "special_reference.h"
#include "psx_special_assets.h"
#include "psx_commands.h"
#include "psx_sky_assets.h"
#include "dynamics_assets.h"
#include "slide_assets.h"
#include "skull_reference.h"
static u16 shot_fraction[2];
/* A forming slave and an older free projectile are separate native objects. */
s16 mk_cast_x[2],mk_cast_y[2];
u16 mk_cast_fraction[2];
enum { ACT_FALL=4,ACT_UPPER,ACT_SWEEP,ACT_LOW,ACT_AIR_PUNCH,ACT_AIR_KICK,
       ACT_THROW,ACT_SHOT,ACT_RUSH,ACT_EXTRA,ACT_FROZEN,ACT_SPEARED,ACT_ROUNDHOUSE,ACT_THROWN,ACT_PULL,ACT_COMBO };
u8 mk_strike_kind[2]; /* HP, LP, HK, LK, uppercut, roundhouse, crouch HK/LK */
/* Cast producers assign canonical subtypes; this helper is used by shots. */
static u8 PsxSkyCast(u8 i){return mk_strike_kind[i]>=17;}
/* Bit2 is native p_power4; bit0 retains object M_NOCOL across takeovers.
 * Only Kano sets p_power4 and only Sonya writes M_NOCOL in this roster.
 * Source reaction chores/back_to_normal clear both together. */
/* Persistent shot identity: 1..7 normal fighters, 8 Goro, 9 Shang. */
u8 mk_projectile_flip[2];
s16 mk_projectile_x[2];
s16 mk_projectile_y[2];
u8 mk_timer=99,mk_timeout;
static u8 clock_fraction;
u16 mk_lk_stamp[2],mk_zap_stamp[2];
static __attribute__((noinline)) u16 PsxElapsed(u16 stamp){return stamp?mk_input_clock-stamp:0x780;}
/* Oldest of the last three accepted direction closes, in native55Hz ticks.
 * Clear of FATFS/frozen shading and the projectile drawing cache. */
_Static_assert(sizeof(FATFS)+80<=122,"Third command age overlaps frozen shading");
#define motion_third_age (walk_cache+122)
__asm__(".global mk_motion_third_age\n.set mk_motion_third_age, walk_cache+122");
volatile u8 mk_input_phase,mk_input_tick;
typedef struct __attribute__((packed)){u32 offset;u8 width,height;} PsxShotDraw;
typedef struct __attribute__((packed)){PsxShotDraw draw;s16 x,y;} SpriteDraw;
_Static_assert(sizeof(SpriteDraw)==10,"Captured sprite ABI");
/* FATFS and its frozen-pixel scratch end before this resident drawing cache. */
enum { SHOT_DRAW_SLOTS=5 };
__asm__(".global mk_shot_slots\n.set mk_shot_slots,5\n.global mk_shot_stride\n.set mk_shot_stride,10");
SpriteDraw shot_draw[SHOT_DRAW_SLOTS] __asm__("mk_shot_draw");
/* Independent frozen copies do not consume either free-projectile slot.
 * X is the full translated native root; Y is relative to Sub-Zero's floor. */
typedef struct __attribute__((packed)){s32 x,y;u16 picture;u8 age,death;} MkClone;
MkClone mk_clone[2];
static u8 clone_first; /* Z0 ties: newest equal-Y object is behind the older. */
_Static_assert(sizeof(MkClone)==12,"Independent clone state ABI");
/* Bomb x speeds are exact multiples of 1/256 pixel, including both
   bounces. Keep their fractional roots independently of the normal net. */
typedef struct __attribute__((packed)){s16 x,y;u16 fraction,speed;u8 age,flags,path;} MkBomb;
MkBomb mk_bomb[2]; /* flags: facing bit0, owner bit1, spent collision bit2 */
_Static_assert(sizeof(MkBomb)==11,"Independent bomb state ABI");
static u8 BombLive(const MkBomb *b){return b->age&&b->age<=PSX_BOMB_FIELDS+1+PSX_BOMB_STRIKES&&!(b->flags&4);}
static u8 PsxBombCast(u8 i){return mk_fighter[i]==4&&mk_strike_kind[i]>=13;}
static u8 ShotWidth(u8 i){return shot_draw[i].draw.width;}
static u8 ShotHeight(u8 i){return shot_draw[i].draw.height;}
/* Once a shot is gone, sky_break times its impact picture. Records 7..9 hold
 * Kano, Sub-Zero and Sonya art; 11 and 12 share the explosion that ends
 * Liu's dragon and Sektor's rockets. */
static u8 RocketPicture(u8 i);
/* Impacts are kinds 7..13 (6+fighter); Cyrax's net and bomb and Stryker's
   grenade follow as 14, 15 and 16. */
static u8 ShotKind(u8 i){return mk_projectile[i]?mk_projectile[i]-1:sky_break[i]?6+mk_fighter[i]:255;}
static __attribute__((noinline)) u8 ShotPhase(u8 i){
    u8 kind=ShotKind(i);
    if(kind==6)return RocketPicture(i);
    u8 age=mk_projectile_age[i];
    if(!mk_projectile[i]){kind=18;age=sky_break[i];}
    else if(kind==4)age=sky_break[i];
    u8 phase;Read(PSX_SHOT_PHASES+((u16)kind<<8)+age,&phase,1);return phase;
}
static u16 ClockField(void){
    /* The kernel reads two bytes without masking interrupts. Retry a torn read
       without delaying the video ISR. */
    u16 n;do{n=GetVsyncCounter();}while(n!=GetVsyncCounter());return n;
}
static u8 AirAttack(u8 i){return mk_action[i]==ACT_AIR_PUNCH||mk_action[i]==ACT_AIR_KICK;}
static u8 BackHeld(u8 i,u16 keys){return !!(keys&(NativeOtherRight(i)?BTN_LEFT:BTN_RIGHT));}
#include "psx_combo_assets.h"
static u8 PsxOwnSlot(u8 i);
/* FATFS is inactive during simulation and is remounted before every load.
 * Banner ink starts after FATFS; frozen picture IDs occupy bytes114..121. */
_Static_assert(sizeof(PsxComboNode)==23,"Native combo rule ABI");
static __attribute__((noinline)) const PsxComboNode *PsxComboAt(u8 i,u8 node){
    Read(PSX_COMBO_TABLE+((u16)psx_combo_starts[PsxOwnSlot(i)]+node)*23,walk_cache,23);
    return (PsxComboNode *)walk_cache;
}
/* Emulator-controlled rule override; real matches leave this zero. */
volatile u8 mk_no_combos;
u8 mk_combo_last[2],mk_combo_node[2];
#define mk_clone_stamp ((u16 *)(walk_cache+130))
/* Sub-Zero alone uses the clone timer. Cyrax/Stryker use their otherwise
   unused seats for l_block_fk; Cyrax also shares Kano's unused zap timer. */
#define mk_block_fk_stamp mk_clone_stamp
#define mk_net_stamp mk_zap_stamp
#define special_kind (walk_cache+128) /* Exported variant chosen before process visits. */
#define special_choice (walk_cache+166) /* Switch-process choices before fighter visits. */
#define mk_unthrowable (walk_cache+156) /* Native M_NOFLIP, distinct from image facing. */
u16 mk_combo_pose[2];
static void PsxComboBegin(u8 i,u8 knee);
static u8 ThrowGetup(u8 i);
static u8 NativeInputMode(u8 i);
static void PsxTakeoverStop(u8 i);
static void PsxGetupExit(u8 i,u16 keys,u8 entry);
#include "psx_leg_assets.h"
#include "psx_liu_bike_assets.h"
static __attribute__((noinline)) u8 PsxPairedAction(u8 i){return mk_action[i]==ACT_RUSH?mk_strike_kind[i]:0;}
#define PsxBike(i) (PsxPairedAction(i)==13)
#define PsxLiuBike(i) (PsxPairedAction(i)==15)
#define PsxAirThrow(i) (PsxPairedAction(i)==17)
#define PsxAirSlamFlight(i) ((u8)(PsxPairedAction(i)-18)<2)
static __attribute__((noinline)) u8 PsxRoboGrab(u8 i){return (u8)(PsxPairedAction(i)-20)<2;}
static void AirSlamLand(u8 i);
static void StartAction(u8 i,u8 action);
#define PsxClone(i) (PsxPairedAction(i)==16)
static void CloneStart(u8 i);
#define PsxLeg(i) (PsxPairedAction(i)==14)
/* Stryker's baton toss shares the leg grab's kind 14; his rules, victim
   rules and strike follow Sonya's in each table (source_zoom). */
#define ZoomOwner(i) (mk_fighter[i]==7)
static u8 PsxNoCol(u8 i);
static void PairedContact(u8 i,u8 blocked);
#include "psx_normals.inc"
#include "psx_casts.inc"
#include "psx_collision.inc"
#include "freeze_state.inc"
#include "psx_reactions.inc"
#include "psx_actions.inc"
static void PsxTakeoverStop(u8 i){
    NativeStop(i);mk_button_mode[i]=0;react_edge[i]|=16;
    /* Supported ccp3 callers are grounded punches or restricted specials.
       Keep the current root/picture but cancel the special's queued gravity. */
    if(PsxControlled(i))prop_frame[i].collision&=0x7fff;
}
#include "psx_movement.inc"
#include "psx_ground.inc"
/* mframew returns on the wake after its last displayed field. Crouch
 * attacks finish retract_strike/back_to_normal and jump straight to JOYD3
 * or JOY_BACK_UP; they never execute reaction_exit's stop_me here. */
static void PsxNormalFinish(u8 i,u16 keys){
    u8 kind=PsxNormalKind(i);
    if(kind<2||kind>=13)return;
    const PsxNormal *r=PsxNormalRule(i);
    if(PsxNormalAge(i,mk_action_tick[i])<r->length[PsxNormalOutcome(i)])return;
    if(kind==6||kind==7||kind==11){
        native_walk_saved[i]=dispatch_pose[i];
        PsxBackToNormal(i);
        if(keys&BTN_DOWN){NativeDuckHold(i);mk_movement_step[i]=255;mk_movement_done[i]=1;}
        else NativeGroundBegin(i,5);
    }else NativeIdleEnter(i);
    mk_action[i]=mk_combo_phase[i]=0;sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
}

static void PsxGetupExit(u8 i,u16 keys,u8 entry){
    s32 actual=object_velocity[i];
    PsxReactionFinish(i);
    /* gup2 jumps directly into JOY, bypassing reaction_exit's stop_me.
     * do_duck/do_flip stop themselves; the last-duck/upright entries do not. */
    object_velocity[i]=actual;
    if(keys&BTN_DOWN){
        if(entry&1){NativeDuckHold(i);mk_movement_done[i]=(entry&2)?1:2;}
        else NativeGroundBegin(i,1);
    }else{FaceOther(i);NativeJumpStart(i,keys);}
}
/* Group0 is shared by ordinary ground and air attacks. Reuse the Run voice
   group's cached index and existing quick samples; no new asset table. */
static __attribute__((noinline)) void AirQuickVoice(u8 i){
    u8 group=FighterByte(i,FIGHTER(run_sfx))-MK_RUN_VOICE_BASE;
    if(group!=MK_JUMP_SILENT_GROUP)audio_sfx_request=MK_QUICK_VOICE_BASE+group*2+(mk_game_ticks&1);
}
/* The native Run field already identifies this fighter's voice group. */
static __attribute__((noinline)) void WastedVoice(u8 i,u8 lane){
    u8 group=FighterByte(i,FIGHTER(run_sfx))-MK_RUN_VOICE_BASE;
    AudioHit(MK_WASTED_VOICE_BASE+group*2+(mk_game_ticks&1),lane);
}
static void StartAction(u8 i,u8 action){
    if((action==ACT_SHOT&&mk_strike_kind[i]==16)||(action==ACT_RUSH&&(mk_strike_kind[i]>=16||FighterHas(i,FT_TELEPORT_PUNCH))))PsxFlightOrigin(i);
    if(action==ACT_AIR_PUNCH||action==ACT_AIR_KICK){air_saved[i]=dispatch_pose[i];AirQuickVoice(i);}
    if(action==ACT_RUSH)prop_saved[i]=dispatch_pose[i];
    PsxReactionCancel(i);
    /* MOVES init_special sets M_NOBLOCK; JOY ordinary punches and MKSTAT
       air_strike do not. The held throw victim is initialized separately. */
    mk_no_block[i]=action!=ACT_AIR_PUNCH&&action!=ACT_AIR_KICK&&(action!=1||mk_strike_kind[i]>=2);
    mk_combo_phase[i]=0;
    mk_button_mode[i]=0;
    mk_action[i]=action;mk_action_tick[i]=mk_hit_latched[i]=0;
    mk_skill_step[i]=mk_skill_tick[i]=0;
    mk_punch_pending[i]=0;mk_punch_variant[i]=mk_strike_kind[i]&1;
    attack_facing[i]=action==1&&mk_strike_kind[i]<2?dispatch_face[i]:!NativeOtherRight(i);
    if(!AirAttack(i)){if(action!=ACT_THROWN)mk_front_player=i;mk_native_jump[i]=mk_stance[i]=mk_jump_height[i]=0;NativeStop(i);}
    mk_prop_ready[i]=0;
    if(action==ACT_SHOT)cast_rule[i].length=0;
    if(action==ACT_RUSH){
        PsxPropStart(i);
        if(PsxAirThrow(i)){PsxPropRead(i);PairedContact(i,0);}
        else if(PsxAirSlamFlight(i))mk_skill_step[i]=NativeOtherRight(i)?1:3;
        else if(PsxClone(i))CloneStart(i);
        else if(PsxBike(i)){
            AudioHit(MK_SONYA_BIKE_SFX,1);
            /* Repeating the move restarts its own speech. Other dialogue
               keeps the existing announcer priority on this two-SFX mixer. */
            if(audio_sfx_current[0]==MK_SONYA_BIKE_VOICE_SFX)AudioCancel(0);
            AudioHit(MK_SONYA_BIKE_VOICE_SFX,0);
        }else AudioHit(PsxLiuBike(i)?MK_LIU_BIKE_SFX:PsxLeg(i)?(ZoomOwner(i)?MK_ZOOM_SFX:MK_SONYA_LEG_SFX):FighterSfx(mk_fighter[i],MK_RUSH_SFX_BASE),PsxLiuBike(i)?0:i);
    }
    if(action==ACT_EXTRA){native_power[i]=4;AudioHit(MK_KANO_SWIPE_SFX,i);}
    if(action==ACT_SHOT)AudioHit(FighterHas(i,FT_HOMING)?MK_ROCKET_CAST_SFX:FighterSfx(mk_fighter[i],MK_SPECIAL_SFX_BASE),i);
}
static u8 PsxAirborne(u8 i);
#include "throws.inc"
static u8 PsxAirborne(u8 i){
    /* MKUTIL is_he_airborn tests integer Y OR nonzero vertical velocity. */
    if(PsxLift(i))return 1;
    if(react_edge[i]&32)return !!prop_frame[i].velocity;
    if(mk_action[i]==ACT_THROW&&(throw_rule.owner_flags&PSX_CYRAX_BODY)&&mk_throw_tick==14)return 1;
    if(mk_native_jump[i])return mk_movement_step[i]<=mk_jump_fields[i];
    if(PsxControlled(i))return !!(prop_frame[i].collision&0x8000);
    if(mk_reaction[i])return react_rule[i].landing&&mk_react_age[i]<react_rule[i].landing;
    return mk_throw_owner&&i!=mk_throw_owner-1&&(((throw_edge&32)&&!FighterHas(mk_throw_owner-1,FT_BIKE_CARRY))||((throw_edge&8)&&throw_victim_tick<=throw_rule.land));
}
/* Cyrax's low-descending-target guard reads object velocity, not height
   alone. Base jumps and reaction flights have source-derived apex clocks. */
static __attribute__((noinline)) u8 PsxDescending(u8 i){
    if(react_edge[i]&16)return 0;
    if(react_edge[i]&32)return prop_frame[i].velocity>0;
    if(mk_native_jump[i])return mk_movement_step[i]>=21;
    if(PsxRoboGrab(i))return prop_frame[i].velocity>0;
    if(PsxControlled(i))return prop_frame[i].post_y>prop_frame[i].y||(prop_frame[i].post_y==prop_frame[i].y&&prop_frame[i].post_fraction>prop_frame[i].fraction);
    if(mk_reaction[i])return mk_react_age[i]>=react_rule[i].descent;
    /* With two fighters, a controllable Cyrax can only be pursuing his
       own released body/air-slam victim: their positive-vy wakes are21/13. */
    return mk_action[i]==ACT_THROWN&&(throw_edge&8)&&throw_victim_tick>=throw_rule.release+((throw_rule.owner_flags&1)?13:21);
}
#include "psx_clone.inc"
#include "psx_combos.inc"
static void MotionInput(u8 i,u16 keys,u16 close){
    /* MKSONY mk_vblank_int: button queue timestamps use irq_tick*55/60.
       Process sleeps (and animation/stamina updates) still use video fields. */
    /* Prepare recovered the phase captured with this FIFO sample. */
    /* MKINIT queue_and_jump records closes before the move handler.
       get_tsl returns0x780 when the timestamp itself is zero. */
    if(close&BTN_SR)mk_lk_stamp[i]=mk_input_clock;
    if(mk_input_elapsed>1){
        motion_age[i]=motion_history[i]=0;
    }else if(mk_input_elapsed){
        if(motion_history[i]&&motion_total[i]<240)motion_total[i]++;
        if(motion_history[i]&&motion_third_age[i]<240)motion_third_age[i]++;
        if(motion_last_age[i]<240)motion_last_age[i]++;
        if(motion_age[i]&&!--motion_age[i])motion_history[i]=0;
    }
    /* queue_and_jump queues accepted direction closes during reactions too.
       MKSONY pushes bits low-to-high, MKINIT pops high-to-low, and MKOS
       inserts new processes after the current one: Up, Right, Down, Left. */
    const u8 *directions=runtime_rules+MK_RULE_DIRECTIONS;
    for(u8 n=0;n<4;n++)if(close&directions[n]){
        u8 d=n==0?4:n==2?2:n==3?3:1;
        motion_third_age[i]=motion_total[i];
        motion_total[i]=motion_history[i]?motion_last_age[i]:0;motion_last_age[i]=0;
        motion_history[i]=(motion_history[i]<<4)|d;motion_age[i]=mk_round_state==5?60:PSX_COMMAND_MAX_WINDOW+1;
    }
}
/* Commands recovered from SCUS_94201 SMOVE/scom tables; see specials.json. */
typedef struct __attribute__((packed)){u16 history,mask,legal,trigger;u8 window,result,flags,kind[2];} PsxCommand;
_Static_assert(sizeof(PsxCommand)==13,"Native command record layout");
SIZE_TUNED("no-ipa-cp") static __attribute__((noinline)) u8 SpecialInput(u8 i,u16 keys,u16 edge){
    if(PsxRoboGrab(i)){
        if((mk_prop_ready[i]&64)&&(edge&BTN_SL)&&PsxDistance()<=64&&(u16)(PsxRootY(i)-PsxRootY(1-i)+40)<=80){special_kind[i]=17;return ACT_RUSH;}
        return 0;
    }
    u8 released=!(keys&BTN_SR)&&(previous[i]&BTN_SR);
    if(!(edge&(BTN_A|BTN_SL|BTN_B|BTN_SR|BTN_X|MK_KEY_RUN))&&!released)return 0; /* Run triggers Smoke's invisibility. */
    if(FighterHas(i,FT_AIR_GRAB)&&(edge&BTN_X)){
        s16 own=PsxRootY(i),other=PsxRootY(1-i);
        u8 smoke=FighterSmoke(i),range=68+smoke*6;
        if(own<=PSX_GLOBAL_GROUND_Y-136&&other<PSX_GLOBAL_GROUND_Y-156+smoke&&(u16)(own-other+range)<=range*2&&PsxDistance()<=64+smoke*6&&mk_reaction[1-i]!=38){special_kind[i]=17;return ACT_RUSH;}
    }
    u8 airborne=PsxAirborne(i);
    u16 m=motion_history[i],buttons=keys&(BTN_A|BTN_SL|BTN_B|BTN_SR|BTN_X|MK_KEY_RUN);
    /* MOVES chooses facing from the full positions at this switch visit. */
    if(!NativeOtherRight(i))m^=(m&0x111)<<1;
    u32 address=PSX_COMMAND_PROGRAMS+(u16)PsxOwnSlot(i)*78;
    for(u8 n=0;n<6;n++,address+=13){
        PsxCommand c;Read(address,&c,13);if(!c.result)break;
        if(airborne&&!(c.flags&128))continue;
        u8 accept;
        if(c.flags&32)accept=released&&PsxElapsed(mk_lk_stamp[i])>=c.window&&!(buttons&~c.legal);
        else if(c.flags&16)accept=BackHeld(i,keys)&&buttons==(BTN_SL|BTN_X|BTN_SR)&&(edge&(BTN_SL|BTN_X|BTN_SR));
        else if(c.flags&8)accept=(keys&(BTN_DOWN|BTN_SL|BTN_X))==(BTN_DOWN|BTN_SL|BTN_X)&&(edge&(BTN_SL|BTN_X))&&!LegRejected(1-i);
        else{
            u8 age=c.flags&1?motion_third_age[i]:motion_total[i];
            accept=(m&c.mask)==c.history&&age<=c.window&&!(buttons&~c.legal)&&(edge&c.trigger);
        }
        if(!accept||((c.flags&2)&&mk_combo_hits[1-i]>=2))continue;
        if((c.flags&64)&&(PsxElapsed(mk_zap_stamp[i])<=64||PsxSweepState(1-i)==1))continue;
        if((c.flags&4)&&mk_reaction[1-i]==55&&mk_react_age[1-i]<react_rule[1-i].getup)continue;
        u8 kind=c.kind[airborne];
        if(FighterHas(i,FT_CLONE)){
            if((c.result&63)==ACT_SHOT&&mk_clone[i].age)continue;
            if(kind==16&&(mk_combo_hits[1-i]||PsxElapsed(mk_clone_stamp[i])<256||mk_action[1-i]==ACT_FROZEN))continue;
        }
        if(FighterHas(i,FT_HOMING)&&(c.result==ACT_SHOT?mk_projectile[i]:mk_reaction[1-i]==59))continue;
        /* Bombs have their own PID_ROBO_BOMB children. The bomb producer
           tests the global limit after opening, and still plays a dud cast. */
        if(FighterHas(i,FT_BOMB)&&(c.result&63)==ACT_SHOT){
            u8 caught=PsxCaughtNet(1-i);
            if(c.trigger==BTN_B&&(!(keys&BTN_SR)||PsxElapsed(mk_lk_stamp[i])<=16||caught))continue;
            /* UMK3 MOVES q_robo_net: raw native55Hz cooldowns, three-hit
               ceiling and no second net on ACT_CAUGHT_NET. */
            if(!kind&&(mk_projectile[i]||mk_combo_hits[1-i]>=3||caught||PsxElapsed(mk_net_stamp[i])<80||PsxElapsed(mk_block_fk_stamp[i])<48))continue;
        }
        if(ZoomOwner(i)&&kind==14&&PsxElapsed(mk_block_fk_stamp[i])<32)continue;
        if(kind==20&&(!PsxAirborne(1-i)||((u16)(PsxLift(1-i)+39)<79&&PsxDescending(1-i))))continue;
        special_kind[i]=kind;
        return c.result|((airborne&&(c.flags&128))?64:0);
    }
    return 0;
}
SIZE_TUNED("no-tree-forwprop") static __attribute__((noinline)) void ExtendedInput(u8 i,u16 keys,u16 edge,u8 mode){
    if(mk_action[i]==ACT_COMBO){if(CanControl(i))PsxComboInput(i,keys,edge);return;}
    if(CanControl(i)&&AirAttack(i)&&mk_skill_step[i]==1&&mk_action_tick[i]<=8&&PsxAirKind(i)!=3){
        PsxAirComboInput(i,edge);return;
    }
    /* MKSONY pushes low-to-high bits; MKINIT/MKOS dispatch in that order.
       Last simultaneous close: LP, LK/HK, HP, Block/Run. Directions do not
       enter the button-close queue. Resolve only after this field's strike. */
    if(CanControl(i)&&mk_action[i]==1&&mk_strike_kind[i]<2&&!(keys&BTN_SELECT)){
        u8 button=0;
        if(edge&(BTN_X|MK_KEY_RUN))button=3;
        if(edge&BTN_A)button=1;
        if(edge&(BTN_B|BTN_SR))button=3;
        if(edge&BTN_SL)button=2;
        if(button)mk_punch_pending[i]=button;
    }
    if(!CanControl(i)||mk_action[i]||mk_guard_stun[i]||(keys&BTN_SELECT))return;
    if(special_choice[i])return; /* A matched command owns this close through later transfers. */
    u8 action=0;
    if(!action){
        u8 ordinary=mode&3;if(!ordinary)return;
        /* MKINIT remapped close order: LP, LK, HK, HP, Block, Run. */
        u8 button=edge&BTN_SL?0:edge&BTN_SR?1:edge&BTN_B?2:edge&BTN_A?3:edge&BTN_X?4:5;
        if(button==5)return;
        u8 air=ordinary==3&&mk_stance[i]==4;
        u8 duck=ordinary==2||(ordinary==3&&(keys&BTN_DOWN));
        if(air){
            if(mk_native_jump[i]&&jump_dx[i]&&mk_movement_step[i]>=20&&mk_native_y[i]>-20)return;
            if((u8)(button-1)<2)action=ACT_AIR_KICK;
            else if(button==0||button==3)action=ACT_AIR_PUNCH;
        }else if(button==4){NativeGroundBegin(i,duck?3:2);return;}
        else{
            /* LP,LK,HK,HP across forward/neutral, back and duck contexts.
               Packed native action/kind pairs preserve the close priority. */
#define INPUT_PAIR(a,k) ((u16)(a)|((u16)(k)<<8))
            static const u16 normal_inputs[3][4] PROGMEM={
                {INPUT_PAIR(1,1),INPUT_PAIR(2,3),INPUT_PAIR(2,2),INPUT_PAIR(1,0)},
                {INPUT_PAIR(1,1),INPUT_PAIR(ACT_SWEEP,10),INPUT_PAIR(ACT_ROUNDHOUSE,5),INPUT_PAIR(1,0)},
                {INPUT_PAIR(ACT_LOW,11),INPUT_PAIR(ACT_LOW,7),INPUT_PAIR(ACT_LOW,6),INPUT_PAIR(ACT_UPPER,4)}
            };
#undef INPUT_PAIR
            if(button==0||button==3)punch_low[i]=button==0;
            u8 context=duck?2:BackHeld(i,keys)?1:0;
            u16 input=pgm_read_word(&normal_inputs[context][button]);
            action=input;mk_strike_kind[i]=input>>8;
        }
    }
    /* MKJOY elbow_check/knee_check: SCX(0x4a), then 1/2 viewport. */
    u16 gap=PsxDistance();
    if(gap<=59&&!PsxAirborne(1-i)){
        if(action==1&&!punch_low[i])mk_strike_kind[i]=8;
        else if(action==2||action==ACT_SWEEP){action=2;mk_strike_kind[i]=9;}
    }
    if(action==1&&punch_low[i]&&ThrowEligible(i)){
        ThrowStart(i);return;
    }
    if(action==ACT_THROW)return;
    if(action)StartAction(i,action);
}
#include "psx_rockets.inc"
/* The rope stays on its victim until he is in, then is gone. */
static __attribute__((noinline)) u8 SpearPull(u8 i){
    u8 t=i^1;
    if(mk_reaction[t]!=62||!FighterSmoke(i))return 0;
    u8 pull=mk_react_age[t]<PSX_SPEAR_DIZZY;
    if(!pull&&mk_projectile[i])mk_action_tick[i]=PSX_SPEAR_CLOSE;
    mk_projectile[i]=pull?18:0;mk_projectile_x[i]=PsxRootX(t)+(mk_projectile_flip[i]?56:-56); /* The tip at his front. */
    return pull;
}
static void BombStart(u8 i){
    u8 n=0;
    if(BombLive(&mk_bomb[n]))n=1;
    if(mk_projectile[i]||BombLive(&mk_bomb[n])){mk_prop_ready[i]=32;cast_rule[i].length-=4;return;}
    MkBomb *b=&mk_bomb[n];
    b->x=mk_cast_x[i];b->y=mk_cast_y[i];b->fraction=mk_cast_fraction[i];
    b->speed=PsxDistance()<<(mk_strike_kind[i]==13?2:3);
    Read(PSX_BOMB_CLASS_LOOKUP+(mk_jump_fraction[i]>>8),&b->path,1);
    Read(PSX_BOMB_CLASS_PAGES+((u16)b->path<<8)+(u8)mk_jump_fraction[i],&b->path,1);
    b->flags=attack_facing[i]|(i<<1);b->age=0;
    /* Age zero is the creating child's first visit, before its first sleep. */
    b->age=1;
}
static __attribute__((noinline)) void MechanicsStep(u8 i,u8 entering){
    /* Native reactions, paired victims and frozen actors own every live
       launcher height. The standalone MK1 launch process has no producer. */
    if(mk_round_state&&mk_round_state!=1&&mk_round_state!=5&&!CpuOwns(i))return;
    PsxNormalMove(i);PsxComboMove(i);PsxPropStep(i);
    u8 a=mk_action[i],tick=mk_action_tick[i];
    if(a==ACT_FROZEN&&!entering)PsxFreezeStep(i);
    if(a==ACT_SHOT){
        if(FighterHas(i,FT_ZAP_STAMP)&&tick==PSX_KANO_ZAP_STAMP)mk_zap_stamp[i]=mk_input_clock;
        if(tick==(PsxAirCast(i)?8:FighterByte(i,FIGHTER(cast_tick))))PsxCastSlave(i);
        if(tick==PsxCastRelease(i)){
            if(PsxBombCast(i)){BombStart(i);return;}
            /* do_proj_robo_net stamps after robo_open_chest, immediately
               before creating its independent projectile object. */
            if(FighterHas(i,FT_BOMB)&&!mk_strike_kind[i])mk_net_stamp[i]=mk_input_clock;
            if(PsxSkyCast(i)){
                s8 dx=mk_strike_kind[i]==17?0:76;
                if((mk_strike_kind[i]==19)==!!NativeOtherRight(i))dx=-dx;
                mk_cast_x[i]=PsxRootX(1-i)+dx;
                mk_cast_y[i]=0xfd00U|pgm_read_byte(psx_sky_initial_low+mk_stage);
                mk_cast_fraction[i]=mk_jump_fraction[i];
            }
            mk_projectile_x[i]=mk_cast_x[i];mk_projectile_y[i]=mk_cast_y[i];shot_fraction[i]=mk_cast_fraction[i];mk_projectile_flip[i]=attack_facing[i];
            mk_projectile[i]=PsxSkyCast(i)?5:FighterByte(i,FIGHTER(shot)); /* Shot kind 4 is the sky ice. */mk_projectile_age[i]=sky_break[i]=0;
            if(mk_projectile[i]==17)mk_clone[i].x=PSX_GRENADE_SPEED; /* swat_bomb_proc: set_proj_vel */
            if(FighterHas(i,FT_HOMING))RocketStart(i);
        }
        /* Sky SLADD/SLANI rematches the source slave after the child is
           released too. Bit15 in its body program records those visits. */
        if(PsxSkyCast(i)&&(PsxCastFrame(i,tick)&0x8000))PsxCastSlave(i);
    }
}
/* MKZAP kano_zap_proc/sonya_zap_proc/sz_zap_hit/make_dragon_explode after
 * contact, native pixels. Age 0 or 1 is a forming or preflight contact. */
SIZE_TUNED("no-tree-coalesce-vars") static void ShotImpact(u8 i){
    u8 age=mk_projectile_age[i],early=age<2,flipped=mk_projectile_flip[i];s16 dx=10;
    if(FighterHas(i,FT_BOMB)||FighterSmoke(i))return; /* The net and the spear have no impact; slot 6+4 is the bomb blast. */
    if(FighterHas(i,FT_HOMING)||FighterGrenade(i)){dx=mk_projectile_flip[i]=0;AudioHit(FighterGrenade(i)?MK_GRENADE_BLAST_SFX:MK_ROCKET_BOOM_SFX,i);}
    else if(FighterHas(i,FT_DRAGON)){
        /* One dragon width ahead, and the blast itself is never mirrored. The
           forming pictures end 13 pixels inside their check box's far edge. */
        dx=((age-2)>>2)&1?86:80;
        if(early)dx=(flipped?mk_attack_root[i][0]-mk_attack_box[i].left:mk_attack_box[i].right-mk_attack_root[i][0])-13;
        mk_projectile_y[i]+=13;mk_projectile_flip[i]=0;
    }else if(FighterHas(i,FT_CLONE)){mk_projectile_x[i]=PsxRootX(1-i);dx=-115;}
    else if(early){dx=(s8)FighterByte(i,FIGHTER(early_dx));mk_projectile_y[i]+=(s8)FighterByte(i,FIGHTER(early_dy));}
    mk_projectile_x[i]+=flipped?-dx:dx;sky_break[i]=1;
}
/* MKZAP rbomb4/bomb_gravity/bgrav9: a fall and two bounces from the
   exported path (x speed halves at each bounce), 0x40 still fields, then
   robo_bomb_explode's blast and five bgravb strike checks. Stryker's low
   and high grenade paths (swat_bomb_proc) follow the bomb's rows; a grenade
   that strikes nothing falls until it leaves the screen. */
static __attribute__((noinline)) void PathStep(u8 i,u16 n,s16 *x,s16 *y,u16 *fraction,s32 velocity,u8 face){
    s8 row[2];Read(PSX_BOMB_PATH+n*2,row,2);
    *y+=row[0];
    if(row[1]&16)AudioHit(MK_BOMB_CLANG_SFX+(row[1]>>5),i); /* bomb_gravity klang 1/2 */
    if((row[1]&3)<3){
        s32 v=velocity>>(row[1]&3),q=(s32)*fraction+(face?-v:v);
        *x+=q>>16;*fraction=q;
    }
}
static void ProjectileStep(u8 i){
    if(!mk_projectile[i]){
        if(sky_break[i]&&++sky_break[i]>((pgm_read_byte(psx_shot_meta+6+mk_fighter[i])&252)+4))sky_break[i]=0;
        return;
    }
    mk_projectile_age[i]++;
    if(mk_projectile[i]==7){RocketStep(i);return;}
    if(mk_projectile[i]==17){
        u16 n=mk_projectile_age[i]-1+PSX_GRENADE_ROW+(mk_strike_kind[i]?PSX_GRENADE_STRIDE:0);
        PathStep(i,n,&mk_projectile_x[i],&mk_projectile_y[i],&shot_fraction[i],mk_clone[i].x,mk_projectile_flip[i]);return;
    }
    if(mk_projectile[i]==5){
        if(sky_break[i]){if((++sky_break[i]&127)>=28)mk_projectile[i]=sky_break[i]=0;}
        else if(mk_projectile_age[i]==9){mk_projectile_y[i]+=217;AudioHit(MK_SKY_DOWN_SFX,i);}
    }
    if(mk_projectile_age[i]==2&&mk_projectile[i]==2){
        mk_projectile_x[i]+=mk_projectile_flip[i]?-64:64;mk_projectile_y[i]+=27;
    }
}
SIZE_TUNED("no-tree-vrp,no-gcse") static void ProjectilePhysics(void){
    for(u8 i=0;i<2;i++)if(ShotKind(i)!=255){
        if(mk_projectile[i]==17)continue; /* GrenadeStep moves the grenade. */
        u8 sky=mk_projectile[i]==5,rocket=mk_projectile[i]==7;
        if(rocket)RocketClimb(i);
        s32 v=rocket?mk_clone[i].x:!mk_projectile[i]?(FighterHas(i,FT_RING_DRIFT)?0x19999L:0):sky?(sky_break[i]&128?0x36666L:sky_break[i]||mk_projectile_age[i]<9?0:0x95999L):mk_projectile[i]==3||mk_projectile[i]==18?0x80000L:mk_projectile[i]==15?0x4ccccL:0x66666L;
        s32 q=(s32)shot_fraction[i]+(!sky&&!rocket&&mk_projectile_flip[i]?-v:v);
        s16 *axis=sky?mk_projectile_y:mk_projectile_x;
        axis[i]+=q>>16;shot_fraction[i]=q;
    }
}
/* Every reachable normal belongs to the four native fighter tables. */
static u16 StrikePose(u8 i){return PsxNormalAdvance(i);}
static u16 SkillPose(u8 i){
    if(mk_action[i]==ACT_COMBO)return PsxComboAdvance(i);
    if(PsxNormalKind(i)<13)return PsxNormalAdvance(i);
    if(PsxControlled(i)||AirAttack(i))return PsxActionAdvance(i);
    u8 a=mk_action[i];
    if(a==ACT_FROZEN)return 0;
    /* Native ACT_FALL always owns a reaction; FighterPose returned before
       SkillPose. The inherited standalone MK1 fall has no producer. */
    if(a==ACT_SHOT){
        /* Smoke holds his open chest while the rope pulls his victim in. */
        if(!SpearPull(i))mk_action_tick[i]++;
        return 0;
    }
    mk_action[i]=0;return 0;
}
SIZE_TUNED("no-tree-vrp") static void ResolveRound(void){
    if(mk_damage[0]<100&&mk_damage[1]<100)return;
    u8 was_finish=mk_round_state==5;mk_round_state=1;mk_round_tick=0;
    mk_bomb[0].age=mk_bomb[1].age=0;
    mk_round_winner=mk_damage[0]>=100?(mk_damage[1]>=100?255:1):0;
    for(u8 i=0;i<2;i++){if(mk_projectile[i])mk_projectile[i]=sky_break[i]=0;if(mk_action[i]!=ACT_FALL)mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;}
    if(!was_finish&&mk_round_winner!=255&&mk_round_wins[mk_round_winner]==1){
        mk_round_state=5;
        /* MKMAIN finish_him_sequence changes winner_status, not the winner's
           process. Let its attack/reaction return through native recovery.
           MKCANNED dizzy_dude disables the loser's buttons and blocking. */
        for(u8 i=0;i<2;i++){
            if(i!=mk_round_winner){
                react_pending[i]=mk_reaction[i]=mk_action[i]=0;mk_button_mode[i]=0;
                mk_native_jump[i]=mk_stance[i]=mk_jump_height[i]=mk_launch_height[i]=0;
                mk_punch_pending[i]=0;
                mk_no_block[i]=1;mk_combo_hits[i]=mk_react_blocks[i]=mk_damage_scale[i]=0;
            }
            mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
        }
        AudioEffect(FighterHas(1-mk_round_winner,FT_FEMALE)?MK_FINISH_HER_SFX:MK_FINISH_HIM_SFX);
    }
}
/* Each collision check belongs to its MKOS fighter/projectile process visit. */
static void ExtendedContact(u8 i,u8 hit){
        u8 target=1-i,a=hit,shot=a>=32,normal=!shot&&PsxNormalAction(a),combo=a==ACT_COMBO;
        const PsxExtendedStrike *extra=normal?0:combo?PsxComboStrike(i):PsxExtendedRule(i,a,shot);
        const PsxStrike *strike=(const PsxStrike *)mk_strike_scratch;
        /* Normal body collision just loaded the timing rule and strike.
           Extended/shot paths loaded extra above into the same scratch. */
        const PsxNormal *rule=normal?mk_normal_rule:0;
        u8 strength=normal?rule->damage:extra->damage;
        u8 chip=normal?rule->chip:extra->chip;
        if(!shot)mk_hit_latched[i]=1;
        u16 defend=CombatKeys(target);
        u8 airborne=PsxAirborne(target);
        u8 blocked=(defend&BTN_X)&&!mk_no_block[target]&&!airborne&&(!(strike->flags&2)||(defend&BTN_DOWN));
        /* Human is_he_blocking uses raw controls and object flags. Drones
           must actually be in their high/low block action. */
        u8 guarded=target&&!mk_game_mode?(!mk_action[target]&&mk_stance[target]>=2&&mk_stance[target]<=3&&(!(strike->flags&2)||mk_stance[target]==3)):blocked;
        /* MKSTAT update_l_block_fk runs on blocked angled air punches and
           kicks, including a guard defeated by chip. Keep Sub-Zero's
           independent decoy timestamp intact. */
        if(guarded&&(u8)(a-ACT_AIR_PUNCH)<2&&jump_dx[i]&&(FighterHas(target,FT_BOMB)||FighterGrenade(target)))mk_block_fk_stamp[target]=mk_input_clock;
        if(guarded&&a!=32+16&&PsxChipSurvives(target,chip)){ /* r_robo_bomb blocks too. */
            mk_blocks[target]++;mk_damage[target]+=PsxPointDamage(target,chip);
            if(normal)PsxNormalContact(i,1);
            else if(combo)PsxComboContact(i);
            else if(!shot)PsxActionContact(i,a,1);
            react_pending[target]=15+strike->block;
            AudioHit(shot&&mk_projectile[i]==5?MK_SKY_HIT_SFX+1:a==1?7:8,i);return;
        }
        /* strike_check leaves f_block set when raw chip defeats the guard. */
        if(normal)PsxNormalContact(i,guarded);
        u8 damage=PsxPointDamage(target,strength);
        mk_hits[i]++;if(mk_damage[target]<100)mk_damage[target]+=damage;
        if(strength&&damage&&a!=ACT_SWEEP&&a!=ACT_LOW&&!(a==1&&punch_low[i])&&!(a==2&&(mk_strike_kind[i]==3||mk_strike_kind[i]==9)))BloodHit(target,attack_facing[i],a==ACT_UPPER||a==ACT_ROUNDHOUSE||a==ACT_EXTRA,0);
        u8 reaction=strike->hit;
        if(combo)PsxComboContact(i);
        else if(!normal&&!shot)PsxActionContact(i,a,guarded);
        if(combo&&airborne&&reaction>=40&&reaction<=43)reaction=47;
        else if(airborne&&(reaction==9||reaction==32||reaction==37||(normal&&reaction!=8&&reaction!=12)))
            reaction=(normal&&(reaction==2||reaction==3))?10:reaction==5?51:reaction==7?52:13;
        /* A free projectile owns its strike_check and victim fastxfer even
           while the firing fighter is running a paired capture process. */
        if(shot||PsxPairedAction(i)<13||guarded)react_pending[target]=reaction==255?255:reaction+1;
        AudioHit(shot&&mk_projectile[i]==5?MK_SKY_HIT_SFX+guarded:a==1||a==ACT_AIR_PUNCH?7:8,i);
}
/* The normal ROM is smaller without these two options. */
#if MK_NETWORK
SIZE_TUNED("no-tree-vrp,no-thread-jumps")
#endif
static __attribute__((noinline)) void ExtendedContacts(u8 i,u8 projectile){
    if(mk_round_state&&mk_round_state!=5)return;
    u8 a=mk_action[i],hit=0;
    if(projectile){
        if(mk_projectile[i]&&PsxProjectileCollision(i)){hit=32+mk_projectile[i];if(mk_projectile[i]!=5){mk_projectile[i]=0;ShotImpact(i);}}
    }else if(CanControl(i)&&!mk_hit_latched[i]){
        if(PsxNormalKind(i)<13){
            const PsxNormal *r=PsxNormalRule(i);u8 age=mk_action_tick[i];
            if((CpuRapidOwns(i)?CpuRapidCheck(i):age>=r->start&&age<=r->end)&&PsxBodyCollision(i))hit=a;
        }else if(a==ACT_COMBO){
            if(mk_combo_phase[i]==2&&mk_action_tick[i]==PsxComboAt(i,mk_combo_node[i])->start&&PsxBodyCollision(i))hit=a;
        }else if((a==ACT_RUSH||(AirAttack(i)&&native_power[1-i]<4))&&PsxActionActive(i)&&PsxBodyCollision(i))hit=a;
        else if(PsxCastCollision(i)){
            hit=33+mk_fighter[i];
            /* An older free shot still owns these fields; it keeps flying. */
            if(!mk_projectile[i]){mk_projectile_age[i]=0;mk_projectile_flip[i]=attack_facing[i];
                mk_projectile_x[i]=mk_cast_x[i];mk_projectile_y[i]=mk_cast_y[i];ShotImpact(i);}
        }
    }
    if(hit){dispatch_hit=1;ExtendedContact(i,hit);}
}

static void BombStep(u8 n){
    MkBomb *b=&mk_bomb[n];u8 i=(b->flags>>1)&1,age=b->age;
    if(age<=PSX_BOMB_FIELDS){
        /* The child sleeps before adding gravity. Its creation field only
           integrates X. Exported row zero also has zero vertical delta. */
        PathStep(i,(u16)b->path*PSX_BOMB_FIELDS+age-1,&b->x,&b->y,&b->fraction,(s32)b->speed*256L,b->flags&1);
    }else if(age==PSX_BOMB_FIELDS+1)AudioHit(MK_ROCKET_BOOM_SFX,i);
    else if(BombLive(b)){
        if((!mk_round_state||mk_round_state==5)&&PsxStrikeBox(i,&PsxExtendedRule(i,48,1)->box,b->x,b->y,b->flags&1)){
            b->flags|=4;dispatch_hit=1;ExtendedContact(i,48);
        }
    }
    /* Checked ANIM_GROUND_EXP: nine pictures, four sleeps apiece. */
    b->age=age>=PSX_BOMB_FIELDS+1+36?0:age+1;
}
static void ProjectileVisit(u8 i){ProjectileStep(i);ExtendedContacts(i,1);}
static void ChildVisits(u8 i){
    /* create_proj_proc inserts immediately after its owner: newest child
       first. Merge independent bombs and the normal projectile by age. */
    u8 first=mk_bomb[0].age<=mk_bomb[1].age?0:1,done=0;
    for(u8 k=0;k<2;k++){
        u8 n=first^k;MkBomb *b=&mk_bomb[n];
        if(!b->age||((b->flags>>1)&1)!=i)continue;
        if(!done&&(u16)mk_projectile_age[i]+1<=b->age){ProjectileVisit(i);done=1;}
        BombStep(n);
    }
    if(!done)ProjectileVisit(i);
}

SIZE_TUNED("no-tree-vrp") static __attribute__((noinline)) void MechanicsClock(void){
    /* MKMAIN master_mercy_entry: eleven process_sleep(3) calls per digit.
       Each invocation consumes one queued gameplay field, including catch-up.
       mode_of_play==1 doubles this for two-on-two, not human versus CPU. */
    if(mk_round_state)return;
    if(mk_timer&&++clock_fraction>=33){clock_fraction=0;mk_timer--;}
    if(mk_timer)return;
    mk_timeout=1;mk_round_state=2;mk_round_tick=0;
    mk_bomb[0].age=mk_bomb[1].age=0;
    /* round_is_over compares full native bars. The HUD fraction preserves
       ordering when two different native strengths round to the same bar. */
    s16 difference=mk_damage[0]-mk_damage[1];
    if(!difference)difference=(s16)mk_psx_fraction[0]-mk_psx_fraction[1];
    mk_round_winner=difference?difference>0:255;
    mk_flawless=0;
    for(u8 i=0;i<2;i++){
        mk_native_jump[i]=mk_action[i]=mk_stance[i]=mk_jump_height[i]=mk_projectile[i]=sky_break[i]=0;motion_third_age[i]=motion_total[i]=motion_last_age[i]=0;
        mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
    }
    if(mk_round_winner!=255){WinnerBegin(mk_round_winner);mk_round_wins[mk_round_winner]++;AudioEffect(FighterSfx(mk_fighter[mk_round_winner],MK_WINS_SFX_BASE));}
}
static __attribute__((noinline)) void GroundSeparation(u8 left){

    s32 p=NativeX(0),q=NativeX(1);
    s16 gap=(q>>16)-(p>>16);u8 right=gap>=0;if(gap<0)gap=-gap;
    s32 v=native_velocity[0],w=native_velocity[1];
    if(!mk_no_repell){
        PsxBox a=PsxHurt(0,128),b=PsxHurt(1,128);
        if(!(a.bottom-38<b.top||b.bottom-38<a.top)){
            if(gap<48){v=right?-0x30000L:0x30000L;w=-v;}
            else if(gap<51){
                if(v&&((v>0)==right)){if(w&&((w>0)!=right))v=w=0;else w=v=v>>1;}
                else if(w&&((w<0)==right)){if(v&&((v>0)==right))v=w=0;else v=w=w>>1;}
            }
        }
    }
    /* stuff_a6a7 applies the screen-distance cap even during crossover and
       no-repell intervals, without discarding either fighter's fraction. */
    /* MKREPELL stuff_a6a7 also exempts either M_NOEDGE corpse from the
       inter-player distance cap, not just the individual stage walls. */
    if(gap>243&&mk_reaction[0]!=56&&mk_reaction[1]!=56){
        if(v&&((v<0)==right))v=0;if(w&&((w>0)==right))w=0;
        s16 error=gap-243;
        if(error>3){s32 correction=(s32)(error>>1)*65536L;if(!right)correction=-correction;p+=correction;q-=correction;}
    }
    NativeSetX(0,p);NativeSetX(1,q);
    native_velocity[0]=v;native_velocity[1]=w;

}
