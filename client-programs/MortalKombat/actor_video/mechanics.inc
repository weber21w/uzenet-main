/* Authored MK combat rules over the ROM's poses, using the SFA2 compositor. */
#include "rush_assets.h"
#include "mechanics_assets.h"
#include "strike_assets.h"
#include "damage_queue_assets.h"
#include "strike_compact.h"
#include "punch_chain_assets.h"
#include "close_assets.h"
#include "contact_windows.h"
#include "special_reference.h"
#include "shot_block_reference.h"
#include "dynamics_assets.h"
#include "slide_assets.h"
#include "skull_reference.h"
#include "teleport_reference.h"
#include "recovery_assets.h"
#include "torpedo_miss_assets.h"
#include "torpedo_hit_assets.h"
#include "sweep_rules.h"
#define MECH_EXTENT (1024*3UL) /* 63 indexed runs end at record 564 */
/* Fixed-height native entry probes, median video-field boundaries. */
static const u8 mk_air_kick_windows[7][2] PROGMEM={{8,25},{7,24},{8,25},{8,24},{8,25},{7,25},{8,25}};
MK_STATE static s16 teleport_x[2];
MK_STATE static u8 shot_fraction[2];
/* Native Sonya ring: previous HP, followed by Back and a fresh punch. */
MK_STATE static u8 ring_punch_age[2],ring_back[2];
enum { ACT_FALL=4,ACT_UPPER,ACT_SWEEP,ACT_LOW,ACT_AIR_PUNCH,ACT_AIR_KICK,
       ACT_THROW,ACT_SHOT,ACT_RUSH,ACT_EXTRA,ACT_FROZEN,ACT_SPEARED,ACT_ROUNDHOUSE,ACT_THROWN,ACT_PULL };
MK_STATE u8 mk_strike_kind[2]; /* HP, LP, HK, LK, uppercut, roundhouse, crouch HK/LK */
MK_STATE u8 mk_contact_hold[2],mk_boss_burst[2];
MK_STATE_INIT static u32 boss_random=73;
MK_STATE static u8 punch_low[2],finish_ready;
MK_STATE static u8 punch_queue[2],punch_queue_age[2];
MK_STATE u16 mk_pending_damage[2];
MK_STATE u8 mk_skill_step[2],mk_skill_tick[2],mk_stun[2],mk_torpedo_drain[2];
/* Persistent shot identity: 1..7 normal fighters, 8 Goro, 9 Shang. */
MK_STATE u8 mk_projectile[2],mk_projectile_age[2],mk_projectile_flip[2];
MK_STATE s16 mk_projectile_x[2];
MK_STATE u8 mk_timeout;
MK_STATE_INIT u8 mk_timer=99;
static u16 clock_field;
MK_STATE static u16 motion_history[2];
MK_STATE static u8 clock_fraction,motion_last[2],motion_age[2],motion_edge[2];
MK_STATE static u8 reptile_ice[2];
static u16 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) ClockField(void){
    /* The kernel reads two bytes without masking interrupts. Retry a torn read
       without delaying the video ISR. */
    u16 n;do{n=GetVsyncCounter();}while(n!=GetVsyncCounter());return n;
}
/* A landed or blocked rush plays its native follow-through (step 128 up). */
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) TorpedoRecoil(u8 i){if(mk_action[i]!=ACT_RUSH)return 0;return mk_skill_step[i]&128;}
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) NativeBoss(u8 i){return (u8)(mk_roster[i]-7)<2&&!mk_morph[i];}
static u8 __attribute__((always_inline)) AirAttack(u8 i){return (u8)(mk_action[i]-ACT_AIR_PUNCH)<2;}
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) FinishAction(u8 i){mk_action[i]=0;sample[i]=subframe[i]=0;oldmotion[i]=255;}
/* Preserve fractional native health across both full hits and chip damage. */
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) ScaledDamage(u8 target,u16 native){
    u16 scaled=native+damage_fraction[target];
    damage_fraction[target]=scaled%120;return scaled/120;
}
/* The original $4944 accumulates native HP in the victim's independent queue.
   The returned projection chooses reaction art; only DamageStep changes HP. */
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) QueueDamage(u8 target,u8 native){
    mk_pending_damage[target]+=native;
    return ((u16)native*100+damage_fraction[target])/120;
}
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) QueuedLethal(u8 target){
    return mk_pending_damage[target]>=120||mk_damage[target]*120+damage_fraction[target]+mk_pending_damage[target]*100>=12000;
}
#if MK_ASM_SPAN
extern u8 BackHeld(u8 i,u16 keys);
#else
static u8 BackHeld(u8 i,u16 keys){return keys&(mk_x[i]>mk_x[1-i]?BTN_RIGHT:BTN_LEFT)?1:0;}
#endif
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) MoveBy(u8 i,s8 amount){s16 p=(s16)mk_x[i]+amount;mk_x[i]=p<0?0:p>112?112:p;}
static void StartAction(u8 i,u8 action){
    mk_contact_hold[i]=0;
    if(action==ACT_SHOT&&mk_roster[i]==8&&!mk_morph[i]){
        /* Native $21b4 PRNG and $e342 range reduction, then $10cb4 +1. */
        u32 n=boss_random-2;u16 high=n>>16,low=(u16)(boss_random-1)+high;
        boss_random=n-(((u32)low<<16)|high);
        mk_boss_burst[i]=2+(((u32)(u16)boss_random*3)>>16);
    }
    mk_action[i]=action;mk_action_tick[i]=mk_hit_latched[i]=0;
    if((action==1||action==2)&&(mk_roster[i]<7||mk_morph[i]||mk_roster[i]==9))AudioHit(pgm_read_byte(&mk_effort_sfx[mk_fighter[i]]),i);
    if(action==ACT_RUSH&&mk_fighter[i]==6)teleport_x[i]=(s16)mk_x[i]*16;
    if(action==ACT_RUSH&&mk_fighter[i]==5){
        /* The flying kick's climb is chosen from the launch distance. */
        u8 d=Gap();
        jump_dx[i]=d<15?0:d>105?9:(u8)(d-15)/10;
    }
    mk_skill_step[i]=mk_skill_tick[i]=0;
    if(NativeBoss(i))mk_strike_kind[i]=0;
    attack_facing[i]=mk_x[i]>mk_x[1-i]||(i&&mk_x[i]==mk_x[1-i]);
    if(!AirAttack(i))mk_stance[i]=mk_jump_height[i]=0;
    motion_history[i]=motion_age[i]=0;
}
typedef struct __attribute__((packed)){u32 address;u8 length,ko;} MkRecovery;
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) ReadRecovery(u8 f,u8 mode,MkRecovery *r){
    if(mode==11){f=22;mode=10;}
    /* Rush falls (modes 12 and 13), then four attackers' follow-throughs. */
    if(mode>=12||f>=23){TableRead(MK_RUSH_DIRECTORY,MK_RUSH_ENTRIES,(u8)(mode>=12?(mode-12)*7+f:f-9)*6,r,6);return;}
    TableRead(MK_RECOVERY_DIRECTORY,32*MK_RECOVERY_MODES*(unsigned long)MK_RECOVERY_DESCRIPTOR_BYTES,((u16)f*MK_RECOVERY_MODES+mode)*MK_RECOVERY_DESCRIPTOR_BYTES,r,6);
}
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) IdlePose(u8 f,u8 tick){u8 p;SpiRamReadInto(MK_IDLE_LOOKUP>>16,(u16)MK_IDLE_LOOKUP+(u16)f*60+tick,&p,1);return p;}
static void ShiftCamera(s8 d);
#include "throws.inc"
static void MotionInput(u8 i,u16 keys){
    motion_edge[i]=0;
    if(!CanControl(i)||mk_action[i]==ACT_FALL||mk_action[i]==ACT_FROZEN||mk_action[i]==ACT_SPEARED){motion_history[i]=motion_age[i]=motion_last[i]=0;return;}
    if(motion_age[i]&&!--motion_age[i])motion_history[i]=0;
    u8 d=(keys&BTN_DOWN)?2:(keys&BTN_UP)?4:(keys&(BTN_LEFT|BTN_RIGHT))?(BackHeld(i,keys)?3:1):0;
    if(d&&d!=motion_last[i]){motion_history[i]=(motion_history[i]<<4)|d;motion_age[i]=mk_round_state==5?60:24;motion_edge[i]=d;if(d==3&&ring_punch_age[i])ring_back[i]=1;}
    motion_last[i]=d;
}
static u8 SpecialInput(u8 i,u16 keys,u16 edge){
    u8 f=mk_fighter[i],m=motion_history[i],p=edge&(BTN_A|BTN_SL)?1:0,k=edge&(BTN_B|BTN_SR)?1:0;
    if(NativeBoss(i))return m==0x21&&p?ACT_SHOT:0;
    if(mk_roster[i]==9){reptile_ice[i]=m==0x21&&p;if(reptile_ice[i])return ACT_SHOT;}
    /* Up begins a jump in MovementInput; recognize teleport on that first pose. */
    if(f==4&&m==0x24&&motion_edge[i]&&!mk_movement_step[i])return ACT_EXTRA;
    if(mk_jump_height[i])return 0;
    if(f==0){if(p&&(keys&BTN_X))return ACT_EXTRA;if(m==0x31||m==0x13){if(p)return ACT_SHOT;if(k)return ACT_RUSH;}}
    if(f==1){if(m==0x31&&(keys&BTN_X)&&motion_edge[i])return ACT_SHOT;if(motion_history[i]==0x2341&&motion_edge[i])return ACT_RUSH;}
    if(f==2){if(BackHeld(i,keys)&&(keys&BTN_B)&&(keys&BTN_SR)&&k)return ACT_RUSH;if(m==0x21&&p)return ACT_SHOT;}
    if(f==3){if((keys&BTN_DOWN)&&(keys&(BTN_A|BTN_SL))&&(keys&(BTN_B|BTN_SR))&&(p||k))return ACT_EXTRA;if(m==0x13&&p)return ACT_RUSH;}
    if(f==4){if(m==0x24&&motion_edge[i])return ACT_EXTRA;if((motion_history[i]&0xfff)==0x331&&motion_edge[i])return ACT_RUSH;if(m==0x21&&p)return ACT_SHOT;}
    if(f==5&&m==0x11){if(p)return ACT_SHOT;if(k)return ACT_RUSH;}
    if(f==6&&p){if(m==0x33)return ACT_SHOT;if(m==0x23)return ACT_RUSH;}
    return 0;
}
static void ExtendedInput(u8 i,u16 keys,u16 edge){
    if(mk_round_state==5&&!finish_ready){
        if(i==mk_round_winner&&!(keys&(BTN_A|BTN_SL|BTN_B|BTN_SR|BTN_Y)))finish_ready=1;
        return;
    }
    if(ring_punch_age[i])ring_punch_age[i]--;
    if(mk_fighter[i]==3&&CanControl(i)&&!mk_guard_stun[i]&&!(keys&(BTN_DOWN|BTN_X|BTN_SELECT))){
        if((edge&(BTN_A|BTN_SL))&&ring_punch_age[i]&&ring_back[i]&&BackHeld(i,keys)&&mk_action[i]<=1&&!mk_projectile[i]){
            ring_punch_age[i]=ring_back[i]=0;StartAction(i,ACT_SHOT);return;
        }
        if(edge&BTN_A){ring_punch_age[i]=24;ring_back[i]=0;}
        else if(edge&(BTN_SL|BTN_B|BTN_SR))ring_punch_age[i]=0;
    }else if(edge&(BTN_A|BTN_SL|BTN_B|BTN_SR|BTN_X))ring_punch_age[i]=0;
    /* Short edge-triggered buffer: no idle gap after recovery, no autofire.
       Kicks retain their discrete press/release behavior. */
    if(punch_queue_age[i])punch_queue_age[i]--;
    if(!CanControl(i)||mk_guard_stun[i]||(mk_action[i]&&mk_action[i]!=1)||(keys&(BTN_DOWN|BTN_X|BTN_SELECT)))punch_queue_age[i]=0;
    if(CanControl(i)&&mk_action[i]==1&&!(keys&(BTN_DOWN|BTN_X|BTN_SELECT))&&(edge&(BTN_A|BTN_SL))){
        punch_queue[i]=(edge&BTN_A)?1:2;punch_queue_age[i]=12;
    }
    if(mk_action[i]==1&&mk_strike_kind[i]<2&&punch_queue_age[i]&&(mk_roster[i]<7||mk_morph[i]||mk_roster[i]==9)){
        u8 phase=mk_skill_step[i];
        u8 duration=pgm_read_byte(&mk_punch_steps[mk_fighter[i]][mk_strike_kind[i]][phase&128?2+(phase&1):1]);
        if(mk_action_tick[i]>=duration){
            StartAction(i,1);mk_skill_step[i]=phase&128?phase^1:128;
            mk_strike_kind[i]=punch_low[i]=punch_queue[i]==2;punch_queue_age[i]=0;return;
        }
    }
    if(!mk_action[i]&&punch_queue_age[i]){
        if(!(edge&(BTN_B|BTN_SR|BTN_Y)))edge|=punch_queue[i]==1?BTN_A:BTN_SL;
        punch_queue_age[i]=0;
    }
    if(!CanControl(i)||mk_action[i]||mk_guard_stun[i]||(keys&BTN_SELECT))return;
    if(FatalityInput(i,keys,edge))return;
    if((mk_roster[i]==7||mk_roster[i]==8)&&!mk_morph[i]){
        u8 a=0;
        if(mk_roster[i]==8){
            if(edge&(BTN_A|BTN_SL))a=ACT_SHOT;
        }else{
            if(edge&BTN_UP)a=ACT_EXTRA;
            else if((motion_history[i]&255)==0x21&&(edge&(BTN_A|BTN_SL)))a=ACT_SHOT;
            else if((edge&BTN_Y)||((motion_history[i]&255)==0x11&&(edge&(BTN_A|BTN_SL))))a=ACT_THROW;
            else if(edge&(BTN_A|BTN_SL))a=1;
            else if(edge&(BTN_B|BTN_SR))a=2;
        }
        if(a&&!(a==ACT_SHOT&&mk_projectile[i]))StartAction(i,a);
        return;
    }
    u8 action=SpecialInput(i,keys,edge);
    if(action==ACT_SHOT&&mk_projectile[i])return;
    if(!action){
        if(mk_stance[i]==4){if(edge&(BTN_B|BTN_SR))action=ACT_AIR_KICK;else if(edge&(BTN_A|BTN_SL))action=ACT_AIR_PUNCH;}
        else if((edge&BTN_Y)&&!(keys&BTN_SELECT))action=ACT_THROW;
        else if(mk_stance[i]==2||mk_stance[i]==3)return;
        else if(edge&(BTN_B|BTN_SR)){
            u8 high=!!(edge&BTN_B);mk_strike_kind[i]=high?2:3;
            if(keys&BTN_DOWN){action=ACT_LOW;mk_strike_kind[i]=high?6:7;}
            else if(BackHeld(i,keys)){action=high?ACT_ROUNDHOUSE:ACT_SWEEP;mk_strike_kind[i]=5;}
            else action=2;
        }else if(edge&(BTN_A|BTN_SL)){
            punch_low[i]=!(edge&BTN_A);
            mk_strike_kind[i]=(edge&BTN_A)?0:1;action=1;
            if(keys&BTN_DOWN){action=ACT_UPPER;mk_strike_kind[i]=4;}
        }
    }
    if(action==ACT_LOW&&mk_fighter[i]==0&&mk_strike_kind[i]==6)action=ACT_EXTRA;
    if(action==ACT_EXTRA&&mk_fighter[i]==0)mk_strike_kind[i]=6;
    /* Source proximity substitutions use a 48-source-pixel root distance. */
    u8 gap=Gap();
    if(gap<=24&&!mk_jump_height[1-i]){
        if(action==1)mk_strike_kind[i]=8;
        else if(action==ACT_SWEEP||(action==2&&mk_strike_kind[i]==3)){action=2;mk_strike_kind[i]=9;}
    }
    if((action==ACT_THROW||(action==2&&mk_strike_kind[i]==2&&gap<=24))&&!mk_throw_owner&&gap<=24&&!mk_stance[1-i]&&!mk_action[1-i]&&!BackHeld(1-i,CombatKeys(1-i))&&!(NativeBoss(1-i))){
        ThrowStart(i);mk_hit_latched[i]=1;return;
    }
    if(action==ACT_THROW)return;
    if(action)StartAction(i,action);
}
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) Fall(u8 i){
    StartAction(i,ACT_FALL);mk_stun[i]=0;
    mk_ending_step[i]=pgm_read_byte(&mk_fall_first[mk_fighter[i]]);mk_ending_tick[i]=mk_ending_done[i]=0;
}
/* Goro's leap and grab follow native fields (native-boss-cpu-goro.json). The
   grab owns its victim until the throw, or releases it if interrupted:
   lift 0-31, optional squeezes 32-61 (3 HP each), lift 62-93, throw 94-179. */
static void GoroStep(u8 i){
    if(mk_roster[i]!=7)return;
    u8 t=1-i,tick=mk_action_tick[i],a=mk_action[i];
    if(a==ACT_EXTRA){
        u8 n=tick-15;
        if(n&&n<30){
            mk_jump_height[i]=(u16)n*(30-n)*7/32;
            /* Speed is chosen once at launch, from the native 77/68-pixel
               distances. Only a ducking target is flown past at full speed;
               54 averages the native mid-flight pause for the others. */
            if(n==1){
                u8 d=Gap();
                s8 v=d>=38?(mk_stance[t]&1)?84:54:d>=34?36:0;
                jump_dx[i]=mk_x[i]<mk_x[t]?v:-v;
            }
            if(!mk_hit_latched[i])MoveFraction(i,jump_dx[i]);
        }else mk_jump_height[i]=0;
    }
    if(a!=ACT_THROW||mk_hit_latched[i]!=2)return;
    mk_action[t]=ACT_SPEARED;mk_stun[t]=3;mk_skill_step[t]=3;
    static const struct{u8 end;s8 dx;u8 height;} carry[6] PROGMEM={{32,33,2},{77,0,13},{96,33,2},{104,18,15},{118,6,26},{255,-27,15}};
    u8 n=0;while(tick>=pgm_read_byte(&carry[n].end))n++;
    s8 dx=pgm_read_byte(&carry[n].dx);
    mk_x[t]=mk_x[i];MoveBy(t,attack_facing[i]?-dx:dx);
    mk_launch_height[t]=pgm_read_byte(&carry[n].height);launch_velocity[t]=0;
    /* Decide after every squeeze; the loop re-enters at 32. */
    if(tick==32&&(((u8)mk_game_ticks+mk_skill_step[i]*5)&15)>=6)mk_action_tick[i]=94;
    if(tick==45&&mk_skill_step[i]==6)mk_action_tick[i]=61;
    if(tick==61||tick==62){
        QueueDamage(t,3);mk_hits[i]++;BloodHit(t,attack_facing[i],0,0);AudioHit(7,t);
        if(tick==61){mk_skill_step[i]++;mk_action_tick[i]=31;}
    }
    if(tick>=126){
        /* Lands 69 logical pixels behind him, as the native victim does. */
        MoveBy(t,attack_facing[i]?12:-12);
        mk_hit_latched[i]=1;QueueDamage(t,20);mk_hits[i]++;
        Fall(t);mk_launch_height[t]=1;launch_velocity[t]=7;launch_dx[t]=attack_facing[i]?2:-2;
        AudioHit(8,t);
    }
}
/* One native field, including its captured root displacement: Raiden's
   missed torpedo, or Sonya's square wave (with height; recoil follows miss). */
static u16 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) TorpedoMissStep(u8 i,u8 move){
    struct __attribute__((packed)){u16 pose;s8 dx;u8 height;} step;
    if(mk_fighter[i]==3){
        TableRead(MK_WAVE_TABLE,MK_WAVE_FIELDS*4UL,(u16)mk_action_tick[i]*4,&step,4);
        mk_jump_height[i]=step.height;
    }else TableRead(MK_TORPEDO_MISS_TABLE,256*3UL,(u16)mk_action_tick[i]*3,&step,3);
    if(move)MoveFraction(i,attack_facing[i]?-step.dx:step.dx);
    return step.pose;
}
static void __attribute__((noinline)) MechanicsStep(void){
    BloodStep();ThrowStep();
    for(u8 i=0;i<2;i++){
        if(TorpedoRecoil(i)){mk_jump_height[i]=mk_launch_height[i];mk_stance[i]=4;continue;}
        if(mk_action[i]==ACT_RUSH&&mk_fighter[i]==3)TorpedoMissStep(i,1);
        if(mk_action[i]!=ACT_THROWN&&!(mk_action[i]==ACT_FALL&&mk_skill_step[i])&&(mk_launch_height[i]||launch_velocity[i])){
        /* Sentinel selects the captured skull flight; mk_stun is its cursor. */
        if(launch_velocity[i]>=124){
            u8 tick=mk_stun[i]++,row=127-launch_velocity[i];
            /* Native drop per field from the contact height: 127 the captured
               skull flight, 126 Sonya's wave, 125 any other air hit, 124 the
               flying kick. All but the skull end in the captured rise. */
            if(!mk_launch_height[i]){
                if(!row){launch_velocity[i]=mk_stun[i]=0;MoveFraction(i,launch_dx[i]);}
                else if(tick>=33&&mk_damage[i]<100){
                    MkRecovery r;ReadRecovery(mk_fighter[i],0,&r);
                    mk_skill_step[i]=1;mk_skill_tick[i]=r.length-22;launch_velocity[i]=mk_stun[i]=0;
                }
                continue;
            }
            s8 d;TableRead(MK_AIR_FLIGHT,MK_AIR_FLIGHT_BYTES,(u8)(row*64+tick),&d,1);
            s16 h=(s16)mk_launch_height[i]-d;
            if(h<=0){h=0;if(row>1)mk_stun[i]=24;}
            FallHeight(i,h);
            if(tick)MoveFraction(i,launch_dx[i]);
            continue;
        }
        s16 h=(s16)mk_launch_height[i]+launch_velocity[i];launch_velocity[i]--;
        if(h<=0){FallHeight(i,0);launch_velocity[i]=0;}
        else{mk_launch_height[i]=h;MoveBy(i,launch_dx[i]);}
    }
    }
    if(mk_round_state&&mk_round_state!=5)return;
    for(u8 i=0;i<2;i++){
        u8 a=mk_action[i],f=mk_fighter[i],tick=mk_action_tick[i];
        GoroStep(i);
        if(a==ACT_SPEARED&&mk_skill_step[i]!=3){
            if(!mk_skill_step[i]&&mk_stun[i]&&!--mk_stun[i])mk_skill_step[i]=1;
            if(mk_skill_step[i]==1){
                s16 d=(s16)mk_x[1-i]-mk_x[i];u8 phase=mk_skill_tick[i]++%20;
                if((d>24||d< -24)&&phase!=8&&phase!=13)MoveFraction(i,d<0?-48:48);
                d=(s16)mk_x[1-i]-mk_x[i];
                if(d<=24&&d>=-24){mk_skill_step[i]=2;mk_stun[i]=MK_SPEAR_RECOVER;mk_ending_step[i]=mk_ending_tick[i]=0;}
            }else if(mk_skill_step[i]==2&&mk_stun[i]&&!--mk_stun[i])mk_action[i]=0;
        }else if(a==ACT_FROZEN||a==ACT_SPEARED){if(mk_stun[i]&&!--mk_stun[i])mk_action[i]=0;}

        u8 boss=NativeBoss(i),cast=mk_roster[i]==9&&reptile_ice[i]?2:f;
        if((a==ACT_SHOT&&!boss)||(a==ACT_RUSH&&!mk_hit_latched[i])){
            /* Each shot and rush has one native cast sound, on its own field. */
            if(a==ACT_RUSH)cast=f+7;
            if(tick==pgm_read_byte(&mk_cast_sound[cast]))AudioHit(MK_SPECIAL_SFX_BASE+cast,i);
        }
        if(a==ACT_SHOT){
        if(boss&&tick==(mk_roster[i]==7?0:12))AudioHit(MK_BOSS_CAST_SFX_BASE+mk_roster[i]-7,i);
        u8 spawn=pgm_read_byte(&mk_shot_spawn[f]);
        if(boss?(tick==pgm_read_byte(&mk_boss_cast_release[mk_roster[i]-7])||(mk_roster[i]==8&&(tick==67||(tick==108&&mk_boss_burst[i]>=3)||(tick==149&&mk_boss_burst[i]>=4)))):(tick==spawn&&!mk_projectile[i])){
            mk_projectile[i]=(boss?mk_roster[i]:cast)+1;mk_projectile_flip[i]=attack_facing[i];mk_projectile_age[i]=shot_fraction[i]=0;
            mk_projectile_x[i]=(s16)mk_x[i]+(attack_facing[i]?boss?0:-24:40);
        }
        }
        if(a==ACT_RUSH&&!mk_hit_latched[i]){
            if(f==6){
                /* Retreat, then wrap only after crossing the viewport edge.
                   Native velocity is 8.875 source pixels, scaled to 71 Q4. */
                u8 t=tick+1;
                if(t<=24){
                    if(t>=2&&t%11!=10)teleport_x[i]+=attack_facing[i]?71:-71;
                    if(attack_facing[i]?teleport_x[i]>136*16:teleport_x[i]<-24*16)teleport_x[i]+=attack_facing[i]?-2808:2808;
                }else if(teleport_x[i]<0)teleport_x[i]+=71;
                else if(teleport_x[i]>112*16)teleport_x[i]-=71;
                s16 p=teleport_x[i]>>4;mk_x[i]=p<0?0:p>112?112:p;
                TableRead(MK_KICK_FLIGHT,MK_KICK_FLIGHT_BYTES,480+t,(void *)&mk_jump_height[i],1);
            }else if(f==3);
            else if(f==5){
                u8 h;TableRead(MK_KICK_FLIGHT,MK_KICK_FLIGHT_BYTES,(u16)(u8)jump_dx[i]*48+tick,&h,1);
                if(h==255)FinishAction(i);
                else{if(h)MoveFraction(i,attack_facing[i]?-60:60);mk_jump_height[i]=h;}
            }else if(f==4){
                if(tick<MK_TORPEDO_MISS_FIELDS)TorpedoMissStep(i,1);
            }else if(tick>=pgm_read_byte(&mk_special_motion[f][4])&&tick<pgm_read_byte(&mk_special_motion[f][5])&&tick%11!=7&&(f!=2||tick!=3)){
                s8 v=pgm_read_byte(&mk_special_motion[f][3]);
                if(f==2){
                    u8 target=1-i;s16 gap=(s16)mk_x[target]-mk_x[i];if(attack_facing[i])gap=-gap;
                    if(gap>=0&&gap<=22&&!mk_jump_height[target]&&!mk_launch_height[target]&&mk_action[target]!=ACT_FALL){
                        v>>=1;MoveFraction(target,attack_facing[i]?-v:v);
                    }
                }
                MoveFraction(i,attack_facing[i]?-v:v);
            }
        }
        if(a==ACT_EXTRA&&f==4&&tick==12){
            s16 p=(s16)mk_x[1-i]+(attack_facing[i]?-32:32);mk_x[i]=p<0?0:p>112?112:p;attack_facing[i]=mk_x[i]>mk_x[1-i];
        }
        if(mk_projectile[i]){
            u8 kind=mk_projectile[i]-1,age=mk_projectile_age[i],hold=kind==8?MK_SHANG_SHOT_CHARGE:kind==7?0:pgm_read_byte(&mk_special_motion[kind][1])-pgm_read_byte(&mk_shot_spawn[kind]);
            if(age>=hold&&(kind==8?age:(u8)(age-hold))%11!=(kind>=7?3:pgm_read_byte(&mk_special_motion[kind][2]))){
                u8 speed=kind>=7?pgm_read_byte(&mk_boss_shot_speed[kind-7]):pgm_read_byte(&mk_special_motion[kind][0]);
                u8 q=speed+shot_fraction[i];shot_fraction[i]=q&15;
                mk_projectile_x[i]+=mk_projectile_flip[i]?-(s8)(q>>4):(q>>4);
            }
            if(++mk_projectile_age[i]>=48+hold||mk_projectile_x[i]<-32||mk_projectile_x[i]>160)mk_projectile[i]=0;
        }
    }
    for(u8 i=0;i<2;i++)if(mk_action[i]==ACT_PULL&&(mk_action[1-i]!=ACT_SPEARED||++mk_action_tick[i]>=81))mk_action[i]=0; /* Native: fixed from contact. */
    /* Opposing shots cancel at their crossing; both players may still trade a hit. */
    if(mk_projectile[0]&&mk_projectile[1]&&mk_projectile_flip[0]!=mk_projectile_flip[1]){
        s16 d=mk_projectile_x[1]-mk_projectile_x[0];if(d>-20&&d<20)mk_projectile[0]=mk_projectile[1]=0;
    }
}
static u16 StrikePose(u8 i){
    u8 f=mk_fighter[i],kind=mk_strike_kind[i];MkEndingStep step;
    if(kind<2&&(mk_skill_step[i]&128)){
        u16 first=f*50+pgm_read_byte(&mk_punch_steps[f][kind][0]);u8 phase=mk_skill_step[i]&1;
        u8 n=pgm_read_byte(&mk_punch_steps[f][kind][2+phase]);
        if(phase)first+=pgm_read_byte(&mk_punch_steps[f][kind][2]);
        u8 tick=mk_action_tick[i];if(tick>=n)tick=n-1;
        Read(MK_PUNCH_CHAIN+(first+tick)*2UL,&step.pose,2);
        if(++mk_action_tick[i]>=n&&!punch_queue_age[i]){mk_action[i]=0;oldmotion[i]=255;}
        return step.pose;
    }
    if(kind>=8){
        u8 k=kind-8,t=mk_action_tick[i];u16 p;
        TableRead(MK_CLOSE_SEQUENCE,7*80*2UL,((u16)f*80+(u16)k*40+t)*2,&p,2);
        if(++mk_action_tick[i]>=pgm_read_byte(&mk_close_rules[f][k][2])){
            FinishAction(i);
        }
        return p;
    }
    struct {u16 first;u8 length,recovery;} rule;
    TableRead(MK_STRIKE_RULES,8*8*4UL,((u16)f*8+kind)*4,&rule,4);
    if(mk_contact_hold[i]==18){
        /* Contact replaces the remaining miss window; it does not add a
           global freeze. Seek the held extension in the sampled pose stream. */
        mk_action_tick[i]=pgm_read_byte(&mk_high_kick_end[f]);
        mk_skill_step[i]=pgm_read_byte(&mk_kick_contact_cursor[f][0]);
        mk_skill_tick[i]=pgm_read_byte(&mk_kick_contact_cursor[f][1]);
    }
    u16 packed;Read(MK_STRIKE_PACKED+(rule.first+mk_skill_step[i])*2UL,&packed,2);
    step.pose=packed&2047;step.ticks=(packed>>11)*2;
    if(mk_contact_hold[i]&&--mk_contact_hold[i])return step.pose;
    mk_action_tick[i]++;
    if(mk_action_tick[i]>=rule.recovery){
        FinishAction(i);return step.pose;
    }
    if(++mk_skill_tick[i]>=step.ticks){
        mk_skill_tick[i]=0;
        if(mk_skill_step[i]+1<rule.length)mk_skill_step[i]++;
    }
    return step.pose;
}
static u16 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) RecoveryPose(u8 i,u8 f,u8 mode){
    u8 t=mk_skill_tick[i];
    if((u8)(mode-6)<2){f=NativeBoss(1-i)?7:mk_fighter[1-i];if(f>=7)f=7;}
    struct __attribute__((packed)){u16 pose;u8 height;s8 dx;} step;
    MkRecovery recovery;ReadRecovery(f,mode,&recovery);
    if((u8)(mode-9)<3){
        Read(recovery.address+5+(u16)mk_ending_step[i]*3,&step,3);
        if(t+1<recovery.length&&++mk_ending_tick[i]>=step.height){mk_ending_tick[i]=0;mk_ending_step[i]++;}
        step.height=step.dx=0;
    }else if(mode<2||mode==8)Read(recovery.address+(u16)t*4,&step,4);
    else if(mode!=3){
        Read(recovery.address+(u16)t*3,&step,3);step.dx=step.height;step.height=step.pose>>11;step.pose&=2047;
    }else{
        u8 code;Read(recovery.address+32+t,&code,1);
        Read(recovery.address+(u8)(code&15)*2,&step.pose,2);
        if(code>>4)AudioHit(57+(code>>4),i);
        step.height=step.dx=0;
    }
    if(t==1){
        if(mode==1)AudioHit(pgm_read_byte(&mk_knee_sfx[f]),i);
        else if(!mode&&f<7)AudioHit(pgm_read_byte(&mk_uppercut_sfx[f]),i);
    }
    if(t&&mode!=8)FallHeight(i,step.height);else mk_launch_height[i]=step.height;
    MoveFraction(i,attack_facing[i]?-step.dx:step.dx);
    if(mk_damage[i]>=100&&t>=recovery.ko)mk_ending_done[i]=1;
    else if(++mk_skill_tick[i]>=recovery.length)mk_action[i]=0;
    return step.pose;
}
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) MechanicsIndex(u8 f,u8 a,void *p){u8 index=(f*9+a)*3;TableRead(MK_MECHANICS_INDEX,256+3UL,index,p,3);}
static u16 SkillPose(u8 i){
    u8 f=mk_fighter[i],a=mk_action[i];
    if(a==ACT_UPPER||a==ACT_ROUNDHOUSE||a==ACT_LOW||(a==ACT_EXTRA&&f==0))return StrikePose(i);
    if(a==ACT_PULL){MkEndingStep index;MechanicsIndex(f,6,&index);u16 p;TableRead(MK_MECHANICS_TABLE,MECH_EXTENT,(u16)index.pose*3,&p,2);return p;}
    if(a==ACT_FROZEN)return pose[i];
    if(a==ACT_SPEARED&&mk_skill_step[i]==2)return DizzyPose(i);
    if(a==ACT_SPEARED&&mk_skill_step[i]==1){
        /* The native pull holds the leaning-back knockback drawing. */
        static const u16 pull_pose[7] PROGMEM={284,297,305,314,328,345,376};
        return pgm_read_word(&pull_pose[f]);
    }
    if(a==ACT_SPEARED)return HitPose(f,0);
    if(a==ACT_FALL){
        if(mk_skill_step[i]){
            return RecoveryPose(i,f,mk_skill_step[i]-1);
        }
        u16 p=EndingPose(i);
        if(!mk_launch_height[i]&&!launch_velocity[i]&&mk_ending_done[i]&&++mk_stun[i]>=12){mk_action[i]=0;mk_stun[i]=0;}
        return p;
    }
    if(TorpedoRecoil(i)){
        u16 p=RecoveryPose(i,mk_skill_step[i]-121,8);mk_jump_height[i]=mk_launch_height[i];mk_stance[i]=mk_launch_height[i]?4:0;
        if(!mk_action[i])FinishAction(i);
        return p;
    }
    if(a==ACT_RUSH&&f==6){
        u8 t=mk_action_tick[i]++;u16 p=t<24?1048:t<26?1050:1051+(t-26)/3;
        if(mk_action_tick[i]>=29){mk_action[i]=mk_jump_height[i]=0;oldmotion[i]=255;}
        return p;
    }
    if(a==ACT_RUSH&&f==2){
        if(mk_skill_step[i]>=7)return RecoveryPose(i,f,mk_skill_step[i]-1);
        u8 tick=mk_action_tick[i]++;
        if(mk_action_tick[i]>=59){mk_action[i]=0;oldmotion[i]=255;}
        return !tick?pose[i]:tick<6||tick>=55?MK_SLIDE_START:MK_SLIDE_HOLD;
    }
    if(a==ACT_AIR_KICK&&jump_dx[i]){
        u8 tick=mk_action_tick[i]++;u16 p=HitPose(f,34+(tick<16?tick:15));
        return p?p:movement_current[i].pose;
    }
    if(a==ACT_RUSH&&f==3){
        u16 p=TorpedoMissStep(i,0);u8 tick=++mk_action_tick[i];
        if(tick==MK_WAVE_MISS_FIELDS||tick>=MK_WAVE_FIELDS){mk_jump_height[i]=0;FinishAction(i);}
        return p;
    }
    if(a==ACT_RUSH&&f==4){
        if(mk_throw_owner==i+1&&(throw_fighter&128)){mk_action_tick[i]++;return MK_TORPEDO_CARRY_POSE;}
        if(!mk_hit_latched[i]){
            u16 p=TorpedoMissStep(i,0);mk_action_tick[i]++;
            if(mk_action_tick[i]>=MK_TORPEDO_MISS_FIELDS-1)flip[i]=mk_x[i]<mk_x[1-i];
            if(mk_action_tick[i]>=MK_TORPEDO_MISS_FIELDS)FinishAction(i);
            return p;
        }
    }
    if(a==ACT_RUSH&&f==5){
        u8 t=mk_action_tick[i]++;
        /* Landed past the opponent: the turn still belongs to the move. */
        if(t>=7&&!mk_jump_height[i])return IdlePose(f,0);
        return MK_KICK_POSE+(t<5?0:t<7?1:2);
    }
    MkEndingStep step,index;MechanicsIndex(f,a-ACT_UPPER,&index);
    TableRead(MK_MECHANICS_TABLE,MECH_EXTENT,(index.pose+mk_skill_step[i])*3,&step,3);
    mk_action_tick[i]++;
    u8 duration=a==ACT_SHOT?pgm_read_byte(&mk_native_cast_recovery[f]):a!=ACT_RUSH?0:f?50:51;
    if(duration&&mk_action_tick[i]>=duration){FinishAction(i);}
    else if(++mk_skill_tick[i]>=step.ticks){
        mk_skill_tick[i]=0;
        if(mk_skill_step[i]+1<index.ticks)mk_skill_step[i]++;
        else if(!duration){FinishAction(i);}
    }
    if(duration==50&&mk_action_tick[i]>43)return IdlePose(f,0);
    return step.pose;
}
static void BeginFinish(void){
    mk_round_state=5;mk_round_tick=0;finish_ready=0;
    for(u8 i=0;i<2;i++){
        if(i!=mk_round_winner||mk_action[i]!=ACT_UPPER)mk_action[i]=0;
        mk_stance[i]=mk_jump_height[i]=mk_launch_height[i]=0;
        launch_velocity[i]=0;punch_queue_age[i]=ring_punch_age[i]=ring_back[i]=0;motion_history[i]=motion_age[i]=0;
        mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
    }
    AudioEffect(mk_fighter[1-mk_round_winner]==3?MK_FINISH_HER_SFX:MK_FINISH_HIM_SFX);
}
static void ResolveRound(void){
    if(mk_damage[0]<100&&mk_damage[1]<100)return;
    u8 was_finish=mk_round_state==5;mk_round_state=1;mk_round_tick=0;
    mk_round_winner=mk_damage[0]>=100?(mk_damage[1]>=100?255:1):0;
    for(u8 i=0;i<2;i++){mk_projectile[i]=0;if(mk_action[i]!=ACT_FALL)mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;}
    if(EnduranceMatch()&&!mk_endurance_leg&&mk_round_winner==0){mk_round_state=9;return;}
    if(!was_finish&&mk_round_winner!=255&&mk_roster[1-mk_round_winner]<7&&mk_round_wins[mk_round_winner]==1){
        if(mk_action[1-mk_round_winner]==ACT_FALL||(mk_throw_owner&&throw_fighter>=7))mk_round_state=11;
        else BeginFinish();
    }
}
/* Native carry starts with the victim 37 pixels ahead. */
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) CarryStart(u8 i){mk_x[1-i]=mk_x[i];MoveBy(1-i,attack_facing[i]?-37:37);}
/* Per action: 1 uses a measured strike window, 2 knocks down, 4 never touches. */
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) ActionFlags(u8 i,u8 a){
    static const u8 flags[19] PROGMEM={4,1,1,4,4,3,2,1,0,0,2,4,2,2,4,4,1,4,4};
    if(a>18)return 0;
    return a==ACT_EXTRA&&!mk_fighter[i]?3:pgm_read_byte(flags+a);
}
static void __attribute__((noinline)) ExtendedContacts(void){
    if(mk_round_state&&mk_round_state!=5)return;
    u8 hit[2]={0,0};
    for(u8 i=0;i<2;i++){
        u8 target=1-i,a=mk_action[i];s16 d=(s16)mk_x[target]-mk_x[i];
        if(a==ACT_RUSH&&mk_fighter[i]==6&&(mk_action_tick[i]<2||teleport_x[i]<0||teleport_x[i]>112*16))continue;
        if(mk_endurance_entering)d=i?(s16)mk_x[0]-(mk_entrance_x>>4):(mk_entrance_x>>4)-mk_x[0];
        if(attack_facing[i]^(a==ACT_RUSH&&mk_fighter[i]==6))d=-d;
        u8 flags=ActionFlags(i,a);
        if(CanControl(i)&&!(flags&4)&&!mk_hit_latched[i]){
            u8 start=6,end=18,reach=32,tick=mk_action_tick[i],sonya=mk_fighter[i]==3,wave=sonya&&a==ACT_RUSH,leg=sonya&&a==ACT_EXTRA&&mk_roster[i]!=7;
            if(flags&1){
                u8 kind=mk_strike_kind[i],window[3];if(a>2&&kind>=8)kind=0;
                TableRead(MK_CONTACT_WINDOWS,256+3UL,(u8)(mk_fighter[i]*30+kind*3),window,3);
                start=window[0];end=window[1];reach=window[2];
            }
            if(a==1&&mk_strike_kind[i]<2&&(mk_skill_step[i]&128)){start=7;end=11;}
            if(a==ACT_SWEEP){u8 rule=pgm_read_byte(&mk_sweep_rules[mk_fighter[i]]);start=end=22+(rule>>7);reach=rule&63;}
            if(a==ACT_THROW){start=5;end=8;reach=22;}
            if(a==ACT_RUSH){u8 f=mk_fighter[i];start=pgm_read_byte(&mk_rush_contact[f][0]);end=pgm_read_byte(&mk_special_motion[f][5]);reach=pgm_read_byte(&mk_rush_contact[f][1]);
                if(f==4)end=MK_TORPEDO_MISS_CONTACT_END;
                /* Only the slide and the torpedo reach a ducking fighter. */
                else if(f!=2&&(mk_stance[target]&1))continue;
                /* Launched close, the flying kick passes over its target. */
                if(f==5&&d<25)continue;
                /* Bodies cannot pass: at arm's length any rush connects at once. */
                if(d<8)start=1;}
            if(leg){start=end=8;reach=40;if(mk_jump_height[target])continue;}
            if(mk_roster[i]==7){
                /* Native: only the grab reaches a ducking fighter. The leap
                   connects on either side once he is over his target. */
                if(a==ACT_THROW){start=end=14;reach=40;}
                else if(mk_stance[target]&1)continue;
                else if(a==ACT_EXTRA){start=25;end=44;reach=7;if(d<0)d=-d;}
                else{start=a==1?16:11;end=start+4;reach=42;}
            }
            if(a==ACT_EXTRA&&mk_fighter[i]==4)continue;
            if(mk_action[target]==ACT_FALL||mk_action[target]==ACT_THROWN)continue;
            if(a==ACT_THROW&&(mk_jump_height[target]||(mk_roster[i]!=7&&((mk_stance[target]&&mk_stance[target]!=2)||BackHeld(target,CombatKeys(target))))))continue;
            s16 height=(s16)mk_jump_height[i]-mk_jump_height[target];
            if((height>32||height< -32)&&(a!=ACT_EXTRA||mk_roster[i]!=7))continue;
            /* Native wave fist: airborne targets 14..39 ahead, at most 27 below.
               It passes over grounded fighters and whoever is already inside. */
            if(wave&&(!mk_jump_height[target]||height>27||d<14))continue;
            if((a==1||(a==2&&mk_strike_kind[i]==2))&&(mk_stance[target]==1||mk_stance[target]==3))continue;
            if(a==ACT_AIR_KICK&&jump_dx[i]){
                if(!mk_jump_height[i])continue;
                const u8 *w=mk_air_kick_windows[mk_fighter[i]];
                start=pgm_read_byte(w);end=pgm_read_byte(w+1);
            }
            if(tick>=start&&tick<=end&&d>=0&&d<=reach){
                /* Native never trades blows: on the same field player 1's attack
                   lands first and cancels player 2's strike. */
                if(hit[0]&&(flags&1))continue;
                hit[i]=a;
            }
        }
    }
    for(u8 i=0;i<2;i++){
        u8 target=1-i;
        /* MechanicsStep already advanced age: native contact ages are 12 and 22+. */
        if(mk_projectile[i]&&(mk_projectile[i]!=9||mk_projectile_age[i]==13||mk_projectile_age[i]>=23)&&mk_action[target]!=ACT_FALL&&mk_action[target]!=ACT_THROWN&&mk_jump_height[target]<(mk_projectile[i]==3||mk_projectile[i]==7?20:28)&&mk_stance[target]!=1){
            /* Distance still to cover between the native roots. */
            u8 kind=mk_projectile[i]-1,reach=45,near=10,age=mk_projectile_age[i];s16 tx=target==1&&mk_endurance_entering?(mk_entrance_x>>4):(s16)mk_x[target];
            s16 gap=mk_projectile_flip[i]?mk_projectile_x[i]+24-tx:tx+40-mk_projectile_x[i];
            if(kind<7){
                reach=pgm_read_byte(&mk_shot_reach[kind]);
                /* A shot in flight has already passed whoever lands this close. */
                if(age>20)near=30;
                /* Lightning grows from the hand; the fireball starts short. */
                if(kind==4&&age<8)reach=32+age*5;else if(kind==5&&age<5)reach=31;
            }else if(mk_projectile_flip[i])reach=53;
            if(gap>near&&gap<=reach){hit[i]=16+mk_projectile[i];mk_projectile[i]=0;}
        }
    }
    for(u8 i=0;i<2;i++)if(hit[i]){
        u8 target=1-i,a=hit[i],shot=a>=17,kind=shot?a-17:0,flags=shot?0:ActionFlags(i,a);
        u8 facing=attack_facing[i]^(a==ACT_RUSH&&mk_fighter[i]==6);
        if(target==1)mk_endurance_entering=0;
        if(TorpedoRecoil(target))mk_launch_height[target]=0;
        /* Value 2 identifies the low slide without another live contact flag. */
        u8 low=a==ACT_RUSH&&mk_fighter[i]==2?2:a==ACT_SWEEP||a==ACT_LOW;
        u8 overhead=a==ACT_AIR_PUNCH||a==ACT_AIR_KICK;
        u8 grab=a==ACT_THROW||(a==ACT_EXTRA&&(mk_fighter[i]==0||mk_fighter[i]==3));
        if(mk_roster[i]==7&&a==ACT_THROW){
            mk_hit_latched[i]=2;mk_action[target]=ACT_SPEARED;mk_stun[target]=3;mk_skill_step[target]=3;
            continue;
        }
        if(a==ACT_EXTRA&&mk_fighter[i]==3&&mk_roster[i]!=7&&!NativeBoss(target)){
            ThrowStart(i);mk_hit_latched[i]=1;mk_guard_stun[target]=0;throw_fighter=7+mk_fighter[target];ThrowStep();continue;
        }
        u8 rush=mk_fighter[i];if(a!=ACT_RUSH||(u8)(rush-2)<3)rush=255;
        if(!shot)mk_hit_latched[i]=1;
        if(rush!=255){mk_action_tick[i]=32;mk_skill_step[i]=144+(rush<2?rush:rush-3);mk_skill_tick[i]=0;}
        if(a==2&&mk_strike_kind[i]==2&&mk_roster[i]!=7)mk_contact_hold[i]=18;
        if(a==ACT_AIR_KICK&&jump_dx[i]){
            /* Native seven-process-tick wait occupies eight or nine fields. */
            mk_contact_hold[i]=8;mk_movement_tick[i]=128;
            movement_current[i].height&=127;
        }
        /* Native Goro guards from ten fields after a standing hit. */
        if(!(shot&&kind==8)&&!grab&&((mk_roster[target]==7&&mk_action[target]==3&&mk_action_tick[target]>=10)||(!mk_action[target]&&((mk_stance[target]==2&&!low)||(mk_stance[target]==3&&!overhead))))){
            mk_blocks[target]++;mk_guard_stun[target]=shot?14:10;
            if(mk_roster[i]==7)QueueDamage(target,shot?8:a==1?12:a==2?9:18);
            else if((shot&&kind<7)||(a==ACT_AIR_KICK&&jump_dx[i])||a==ACT_SWEEP){
                QueueDamage(target,shot?pgm_read_byte(&mk_shot_chip[kind]):a==ACT_SWEEP?4:6);
            }else if(shot&&mk_damage[target]<99)mk_damage[target]++; /* Other shots await native chip probes. */
            else if((flags&1)&&a!=ACT_EXTRA&&mk_strike_kind[i]<10){
                u8 k=mk_strike_kind[i],chip=pgm_read_byte(&mk_native_strike_chip[mk_fighter[i]][k>>1]);
                QueueDamage(target,k&1?chip>>4:chip&15);
            }
            if(!shot&&a==ACT_RUSH){
                QueueDamage(target,pgm_read_byte(&mk_native_rush_chip[mk_fighter[i]]));
                mk_action_tick[i]=32;
                if(mk_fighter[i]==4){mk_skill_step[i]=128;mk_skill_tick[i]=0;}
                if(low==2){
                    mk_skill_step[i]=8;mk_skill_tick[i]=0;
                }
            }
            AudioHit(a==1?7:8,target);continue;
        }
        u8 carry=a==ACT_RUSH&&mk_fighter[i]==4&&!NativeBoss(target);
        u8 prior_fraction=damage_fraction[target],lethal=0,drain_skip=0,native=0;
        /* Normals, airborne kicks and sweeps use their measured values below. */
        u8 damage=a==ACT_AIR_PUNCH?7:a==ACT_THROW||a==ACT_RUSH?12:14;
        if(shot)damage=kind==8?20:kind==7?12:kind==2?0:kind==6?4:10;
        else if(a==ACT_AIR_KICK||a==ACT_SWEEP){
            native=a==ACT_SWEEP?15:jump_dx[i]?23:8;
        }
        else if(mk_roster[i]!=7&&(flags&1)){
            native=mk_strike_kind[i]>=8?pgm_read_byte(&mk_close_rules[mk_fighter[i]][mk_strike_kind[i]-8][1]):pgm_read_byte(&mk_strike_damage[mk_fighter[i]][mk_strike_kind[i]]);
        }
        if(mk_roster[i]<7||mk_morph[i]||mk_roster[i]==9){
            native=shot?(kind<7?pgm_read_byte(&mk_native_shot_damage[kind]):0):a==ACT_RUSH?pgm_read_byte(&mk_native_rush_damage[mk_fighter[i]]):native;
        }
        else if(mk_roster[i]==7)native=shot?32:a==2?30:36;
        if(native)damage=QueueDamage(target,native);
        if(low==2){mk_skill_step[i]=7;mk_skill_tick[i]=0;}
        mk_hits[i]++;
        if(carry){
            lethal=QueuedLethal(target);
            static const u8 pauses[7] PROGMEM={0,64,96,0,96,64,64};
            drain_skip=pgm_read_byte(pauses+mk_fighter[target]);
            if(lethal)drain_skip=(mk_fighter[target]==4||(mk_fighter[target]==2&&(mk_damage[target]<93||(mk_damage[target]==93&&prior_fraction<40))))?32:0;
        }else if(!native&&mk_damage[target]<100)mk_damage[target]+=damage;
        u8 wave=a==ACT_RUSH&&mk_fighter[i]==3;
        if(damage&&!wave&&a!=ACT_SWEEP&&a!=ACT_LOW&&!(a==1&&punch_low[i])&&!(a==2&&(mk_strike_kind[i]==3||mk_strike_kind[i]==9)))BloodHit(target,facing,a==ACT_UPPER||a==ACT_ROUNDHOUSE,0);
        u8 airborne=mk_jump_height[target];mk_stance[target]=mk_jump_height[target]=0;mk_guard_stun[target]=0;
        mk_contact_hold[target]=0;
        if(shot&&(kind==2||kind==6)&&mk_round_state!=5){
            /* Native DOUBLE ICE BACKFIRE frees the victim and freezes the caster. */
            if(kind==2&&mk_action[target]==ACT_FROZEN){mk_action[target]=0;mk_action[i]=ACT_FROZEN;mk_stun[i]=MK_FREEZE_FIELDS;mk_stance[i]=mk_jump_height[i]=0;}
            else{mk_action[target]=kind==2?ACT_FROZEN:ACT_SPEARED;mk_stun[target]=kind==2?MK_FREEZE_FIELDS:MK_SPEAR_HOLD;mk_skill_step[target]=mk_skill_tick[target]=0;
                if(kind==6){StartAction(i,ACT_PULL);}}
        }else if(shot&&kind==8){
            Fall(target);mk_launch_height[target]=1;launch_velocity[target]=127;
            launch_dx[target]=mk_projectile_flip[i]?-12:12;
        }else if(((flags&2)&&rush!=6)||(a==ACT_AIR_KICK&&jump_dx[i])||(a==2&&mk_strike_kind[i]==9)||airborne||(mk_roster[i]==7&&a<=2)){
            Fall(target);
            if(carry){
                CarryStart(i);
                mk_skill_step[target]=10+lethal+(lethal&&mk_fighter[target]==2&&drain_skip);mk_ending_step[target]=0;mk_launch_height[target]=launch_velocity[target]=0;
                mk_throw_owner=i+1;throw_fighter=128|mk_fighter[target];throw_flip=facing;mk_throw_tick=0;
                mk_torpedo_drain[target]=23+drain_skip;
                MkRecovery r;ReadRecovery(mk_fighter[target],mk_skill_step[target]-1,&r);Read(r.address,&throw_frame,5);
            }
            if(airborne&&a!=ACT_UPPER&&!carry){mk_launch_height[target]=airborne;launch_velocity[target]=rush==5?124:125;launch_dx[target]=facing?-12:12;}
            else if(a==ACT_UPPER||a==ACT_AIR_KICK||(a==2&&mk_strike_kind[i]==9)||airborne||(a==1&&mk_roster[i]==7)){mk_launch_height[target]=1;launch_velocity[target]=a==ACT_UPPER?9:6;launch_dx[target]=facing?-2:2;}
            if((a==ACT_UPPER||(a==2&&mk_strike_kind[i]==9)||((a==ACT_SWEEP||(a==ACT_AIR_KICK&&jump_dx[i])||low==2||rush!=255)&&!airborne))&&!(NativeBoss(target))){
                mk_skill_step[target]=rush!=255?rush==5?14:13:a==ACT_UPPER?1:a==2?2:a==ACT_SWEEP?4:low==2?5+QueuedLethal(target):3;launch_velocity[target]=0;
            }
        }
        else{
            /* Native standing reactions: 0 punch, 1 low or crouch kick, 2 the rest. */
            u8 k=mk_strike_kind[i];mk_action[target]=3;mk_action_tick[target]=0;
            mk_skill_step[target]=a==1&&k<2?0:a==ACT_LOW||(a==2&&k==3)?1:2;
        }
        attack_facing[target]=!attack_facing[i];
        if(wave){
            mk_action_tick[i]=MK_WAVE_MISS_FIELDS;
            mk_launch_height[target]=airborne;launch_velocity[target]=126;launch_dx[target]=facing?-24:24;mk_stun[target]=1;
        }
        if(mk_action[target]==ACT_FALL&&mk_skill_step[target]<2&&!wave&&!airborne&&a!=ACT_AIR_KICK)MoveBy(target,facing?-4:4);
        u8 reaction=mk_skill_step[target];
        if(shot&&kind==6)AudioHit(MK_SPEAR_PULL_SFX,i);
        else if(mk_action[target]!=ACT_FALL||(reaction!=2&&reaction!=4))AudioHit(kind==8?MK_SKULL_HIT_SFX:a==1||a==ACT_AIR_PUNCH?7:8,target);
    }
    /* The defeated fighter stays at zero health throughout FINISH. Only a
       new contact may end that window; stale lethal damage must not do so. */
    if(hit[0]||hit[1]||(!mk_round_state&&(mk_damage[0]>=100||mk_damage[1]>=100)))ResolveRound();
}

static void MechanicsClock(void){
    u16 now=ClockField(),elapsed=now-clock_field;clock_field=now;
    #if MK_NET
    if(mk_net_active)elapsed=1;
#endif
    if(mk_round_state||elapsed>120)return;
    u16 ticks=clock_fraction+elapsed;
    while(ticks>=60&&mk_timer){ticks-=60;mk_timer--;}
    clock_fraction=ticks;
    if(mk_timer)return;
    mk_timeout=1;mk_round_state=2;mk_round_tick=0;
    mk_round_winner=mk_damage[0]==mk_damage[1]?255:mk_damage[0]<mk_damage[1]?0:1;
    mk_flawless=0;
    for(u8 i=0;i<2;i++){
        mk_action[i]=mk_stance[i]=mk_jump_height[i]=mk_projectile[i]=0;
        mk_ending_step[i]=mk_ending_tick[i]=mk_ending_done[i]=0;
    }
    if(mk_round_winner!=255){mk_round_wins[mk_round_winner]++;if(mk_roster[mk_round_winner]<7)AudioEffect(MK_WINS_SFX_BASE+mk_fighter[mk_round_winner]);}
}
static void GroundSeparation(u8 left){
    if(mk_endurance_entering)return;
    if(mk_throw_owner||mk_auto)return;
    /* Goro's held victim (step 3) moves with him instead of pushing him. */
    for(u8 i=0;i<2;i++){
        u8 a=mk_action[i];
        if(a==ACT_FALL||a==ACT_RUSH||(a==ACT_SPEARED&&mk_skill_step[i]==3))return;
    }
    /* Bodies still collide in the air; a high jump can clear a lower body. */
    s16 height=(s16)mk_jump_height[0]-mk_jump_height[1];
    if(height>=32||height<=-32)return;
    u8 right=1-left;s16 gap=(s16)mk_x[right]-mk_x[left];
    if(gap>=18)return;
    s16 l=((s16)mk_x[left]+mk_x[right]-18)/2;
    if(l<0)l=0;if(l>94)l=94;l&=~1;mk_x[left]=l;mk_x[right]=l+18;
}
