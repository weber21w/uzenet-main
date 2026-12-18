/* Source throw poses and paired root trajectories. */
#include "throw_assets.h"
#include "sonya_moves_assets.h"
/* throw_fighter: 0..6 ordinary throw, 7+victim Sonya leg grab, 128+ torpedo. */
MK_STATE u8 mk_throw_owner,mk_throw_tick;
MK_STATE static u8 throw_fighter,throw_flip,throw_damage;
MK_STATE static s16 throw_origin;
MK_STATE static struct __attribute__((packed)){u16 pose;s8 gap;u8 height,damage;} throw_frame;
static void ThrowStart(u8 i){
    StartAction(i,ACT_THROW);mk_throw_owner=i+1;mk_throw_tick=throw_damage=0;
    throw_fighter=mk_fighter[i];throw_flip=attack_facing[i];throw_origin=mk_x[i]+mk_camera;
    u8 t=1-i;StartAction(t,ACT_THROWN);attack_facing[t]=!throw_flip;
    mk_launch_height[t]=launch_velocity[t]=0;
}
/* The paired throw state is also rollback storage for a landed torpedo. */
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) TorpedoCarryStep(u8 i,u8 t){
    u8 owner=mk_action[i]==ACT_RUSH&&mk_fighter[i]==4;
    if(mk_skill_step[i]>=128)owner=0;
    u8 victim=mk_action[t]==ACT_FALL&&(u8)(mk_skill_step[t]-10)<3&&mk_fighter[t]==(throw_fighter&127);
    if(owner&&victim){
        s8 d=throw_flip?-6:6;
        if(throw_flip?mk_x[t]<6:mk_x[t]>106){
            if((s16)mk_camera+d<0)d=-mk_camera;if(mk_camera+d>96)d=96-mk_camera;
            ShiftCamera(d);
        }
        struct __attribute__((packed)){u8 dx;s8 correction;} pair;
        SpiRamReadInto(MK_TORPEDO_CARRY_MOTION>>16,(u16)MK_TORPEDO_CARRY_MOTION+throw_frame.pose+(u16)mk_throw_tick*2,&pair,2);
        s16 room=throw_flip?(s16)mk_x[t]*16+position_fraction[t]:(112-(s16)mk_x[t])*16-position_fraction[t];
        if(room<0)room=0;
        u8 move=room<pair.dx?room:pair.dx;MoveFraction(i,throw_flip?-move:move);MoveFraction(t,throw_flip?-move:move);
        MoveFraction(t,throw_flip?-pair.correction:pair.correction);
        if(++mk_throw_tick<throw_frame.height&&move==pair.dx&&(throw_flip?mk_x[t]>0:mk_x[t]<112))return;
    }
    if(victim){mk_skill_tick[t]=throw_frame.height;mk_ending_step[t]=throw_frame.damage;mk_ending_tick[t]=0;}
    if(owner){mk_action_tick[i]=32;mk_skill_step[i]=throw_frame.gap;mk_skill_tick[i]=0;}
    mk_throw_owner=0;
}
/* One independent native HP drain after both fighter/contact processes.
   Torpedo's selected calendar retains its two canonical pause positions. */
static void __attribute__((always_inline)) DamageStep(void){
    for(u8 t=0;t<2;t++){
        u8 state=mk_torpedo_drain[t],remaining=state&31;
        if(remaining){
            if((state&32)&&remaining!=23){mk_torpedo_drain[t]=remaining+((state&64)<<1);continue;}
            if(((state&64)&&remaining==21)||((state&128)&&remaining==18)){
                mk_torpedo_drain[t]=remaining;continue;
            }
            mk_torpedo_drain[t]=state-1;
        }
        if(mk_pending_damage[t]){
            mk_pending_damage[t]--;
            if(mk_damage[t]<100)mk_damage[t]+=ScaledDamage(t,100);
        }
    }
}
static void ThrowStep(void){
    if(!mk_throw_owner)return;
    u8 i=mk_throw_owner-1,t=1-i,age=mk_throw_tick;
    if(throw_fighter&128){TorpedoCarryStep(i,t);return;}
    u8 recovery=pgm_read_byte(&mk_throw_recovery[throw_fighter][0]);
    u8 free=pgm_read_byte(&mk_throw_recovery[throw_fighter][1]);
    if(throw_fighter>=7){
        /* A lethal grab finishes its flight, then stays in the final fall pose. */
        if(mk_damage[t]>=100){
            free=MK_GRAB_RISE;mk_ending_step[t]=pgm_read_byte(&mk_ending_lengths[mk_fighter[t]][0])-1;mk_ending_done[t]=age>=MK_GRAB_RISE-1;
        }
    }else if(mk_round_state&&mk_round_state!=5)free=0;
    if(mk_action[t]!=ACT_THROWN||(age<recovery&&mk_action[i]!=ACT_THROW)||age>=free){
        if(mk_action[t]==ACT_THROWN)mk_action[t]=0;
        mk_launch_height[t]=0;mk_throw_owner=0;return;
    }
    if(throw_fighter>=7)TableRead(MK_GRAB_SEQUENCE,7*128*5UL,((u16)(u8)(throw_fighter-7)*128+age)*5,&throw_frame,5);
    else TableRead(MK_THROW_SEQUENCE,7*104*5UL,((u16)throw_fighter*104+age)*5,&throw_frame,5);
    s16 p=throw_origin-mk_camera+(throw_flip?-throw_frame.gap:throw_frame.gap);
    mk_x[t]=p<0?0:p>112?112:p;mk_launch_height[t]=throw_frame.height;
    if(throw_frame.damage>throw_damage){
        QueueDamage(t,throw_frame.damage-throw_damage);
        if(!throw_damage){mk_hits[i]++;AudioHit(8,t);if(throw_fighter<7)BloodHit(t,throw_flip,0,0);}
        throw_damage=throw_frame.damage;
    }
    if(age+1>=recovery&&mk_action[i]==ACT_THROW)mk_action[i]=0;
    mk_throw_tick++;
}
static u8 ThrowPose(u8 i){
    if(!mk_throw_owner||(throw_fighter&128))return 0;
    u8 owner=mk_throw_owner-1;
    if(i==owner){if(mk_throw_tick>pgm_read_byte(&mk_throw_recovery[throw_fighter][0]))return 0;pose[i]=throw_frame.pose;flip[i]=throw_flip;}
    else{
        /* Reuse each victim's own fall art with the measured paired trajectory. */
        u8 f=mk_fighter[i],first=pgm_read_byte(&mk_fall_first[f]);
        MkEndingStep s;
        u8 n=pgm_read_byte(&mk_ending_lengths[f][0]);
        u8 phase=mk_throw_tick;if(throw_fighter>=7)phase=phase<56?0:phase-56;phase/=6;if(phase+first>=n)phase=n-first-1;
        ReadEnding(f,0,first+phase,&s);pose[i]=s.pose;flip[i]=!throw_flip;
    }
    mk_motion[i]=26;return 1;
}
static u8 ThrowVictimPose(u8 i,MkCombatPose *p){
    if((throw_fighter&128)||victim_art_loaded==255||victim_art_loaded!=mk_fighter[0]*7+mk_fighter[1]||!mk_throw_owner||i==mk_throw_owner-1)return 0;
    u32 base=MK_THROW_VICTIM_SLOT+(u32)(i+(EnduranceMatch()?mk_endurance_leg*2:0))*MK_THROW_VICTIM_RECORD_BYTES;
    u16 id,at=(u16)(mk_throw_tick?mk_throw_tick-1:0)*2;Read(base+at+(throw_fighter>=7?MK_GRAB_VICTIM_SEQUENCE:0),&id,2);
    Read(base+208+(u16)id*8,p,8);p->offset+=base;return 1;
}
