/* Source-derived normal timelines in the reused MK combat state machine.
 * PS1 processes become offline data; no scheduler or PS1 renderer is needed.
 */
#include "psx_normal_assets.h"
u8 mk_psx_fraction[2]={83,83}; /* Foreground FULL_STRENGTH166 -> inherited100-point HUD. */
static inline __attribute__((always_inline)) u8 PsxAboveUppercut(u8);
/* Table slots follow the roster: Kano, Sub-Zero, Sonya, Liu, Sektor, Cyrax (4). */
static __attribute__((noinline)) u8 PsxOwnSlot(u8 i){return FighterByte(i,FIGHTER(slot));}
/* A fighter's SPI table address: column k of his PSX_OWN_TABLE row. */
static __attribute__((noinline)) u32 PsxOwnAddress(u8 slot,u8 k){
    return SpiLong(PSX_OWN_TABLE,slot*16+k);
}
/* Read from this player's own table k. */
static __attribute__((noinline)) void PsxOwnRead(u8 k,u8 i,u16 offset,void *out,u8 n){
    Read(PsxOwnAddress(PsxOwnSlot(i),k)+offset,out,n);
}
static u8 PsxNormalAction(u8 a){return a==1||a==2||a==ACT_UPPER||a==ACT_LOW||a==ACT_ROUNDHOUSE||a==ACT_SWEEP||a==ACT_EXTRA;}
static u8 PsxNormalKind(u8 i){
    return PsxNormalAction(mk_action[i])?mk_strike_kind[i]:255;
}
static u8 PsxNormalStrikeKind(u8 i){return !CpuRapidOwns(i)&&mk_strike_kind[i]==1&&(mk_punch_variant[i]&2)?0:mk_strike_kind[i];}
#define mk_normal_rule ((PsxNormal *)(row+60))
_Static_assert(sizeof(PsxNormal)==20,"Native normal rule ABI");
static __attribute__((noinline)) const PsxNormal *PsxNormalRule(u8 i){
    Read(mk_action[i]==ACT_EXTRA?PSX_KANO_SWIPE_RULE:PSX_NORMAL_TABLE+((u16)PsxOwnSlot(i)*12+PsxNormalStrikeKind(i))*20,mk_normal_rule,20);
    __asm__ __volatile__(".global mk_normal_loaded\nmk_normal_loaded:" ::: "memory");
    return mk_normal_rule;
}
static u8 PsxPunchLength(u8 i){return mk_punch_variant[i]&2?16:18;}
static void PsxPunchFinish(u8 i){
    if(mk_action[i]==1&&mk_strike_kind[i]<2&&mk_action_tick[i]>=PsxPunchLength(i)){
        NativeIdleEnter(i);mk_action[i]=mk_punch_pending[i]=0;sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
    }
}
static u8 PsxNormalOutcome(u8 i){return mk_strike_kind[i]<2?0:mk_skill_step[i];}
/* Every caller has just loaded this same immutable rule into the row tail. */
static u8 PsxNormalAge(u8 i,u8 age){
    if(PsxNormalOutcome(i)&&age>=mk_skill_tick[i])age=age-mk_skill_tick[i]+mk_normal_rule->start;
    /* JOY_DUCK_KICKL holds ten fields against a drone, six against a human. */
    if(!i&&!mk_game_mode&&mk_strike_kind[i]==7){
        u8 retract=mk_normal_rule->end+7;
        if(age>=retract)age=age<retract+4?retract-1:age-4;
    }
    return age;
}
static u16 PsxNormalFrame(u8 i,u8 age,s8 *dx){
    if(mk_strike_kind[i]<2){
        if(CpuRapidOwns(i))age=CpuRapidFrame();
        u16 pose;u8 length=PsxPunchLength(i);if(age>=length)age=length-1;
        PsxOwnRead(psx_punch_directories,i,(u16)mk_punch_variant[i]*36+(u16)age*2,&pose,2);
        if(dx)*dx=0;return pose;
    }
    const PsxNormal *rule=PsxNormalRule(i);u8 mode=PsxNormalOutcome(i);
    age=PsxNormalAge(i,age);
    u8 length=rule->length[mode];if(age>=length)age=length-1;
    struct __attribute__((packed)){u16 pose;s8 move;} step;
    Read(rule->offset[mode]+(u16)age*3,&step,3);
    if(dx)*dx=step.move;
    return step.pose;
}
static void PsxNormalMove(u8 i){
    if(PsxNormalKind(i)>=13||mk_strike_kind[i]<2)return;
    if(mk_strike_kind[i]==4){
        /* MKSTAT upcut_wait: the preceding row is its mandatory sleep.
           Revisit that picture while waiting; retract on the exact wake
           that observes native distance<=SCY(0x50), not one field later. */
        u8 retract=PsxNormalRule(i)->length[PsxNormalOutcome(i)]-4;
        u8 age=PsxNormalAge(i,mk_action_tick[i]),other=1-i;
        if(mk_round_state&&age+1==retract)mk_action_tick[i]++;
        else if(age==retract&&mk_action[other]!=ACT_FROZEN&&
            PsxAboveUppercut(other))
            mk_action_tick[i]--;
    }
    if(mk_action[i]==ACT_EXTRA&&mk_action_tick[i]==22)native_power[i]=0;
    s8 dx;PsxNormalFrame(i,mk_action_tick[i],&dx);
    if(dx)MoveForward(i,dx);
}
static u16 PsxNormalAdvance(u8 i){
    if(CpuRapidOwns(i))return 0; /* drone_rfp owns sleeps; no JOY voice/repeat. */
    const PsxNormal *rule=PsxNormalRule(i);u8 age=mk_action_tick[i]+1;
    if(mk_strike_kind[i]<2){
        if(mk_action_tick[i]>=10&&mk_action_tick[i]<=14&&mk_punch_pending[i]){
            u8 button=mk_punch_pending[i];mk_punch_pending[i]=0;
            u8 other=1-i;
            s16 gap=((s16)mk_x[i]-mk_x[other])*16+position_fraction[i]-position_fraction[other];
            u8 facing=gap?gap>0:mk_motion_remainder[i]>=mk_motion_remainder[other];
            if(button<=2&&attack_facing[i]==facing){
                NativeStop(i);mk_front_player=i; /* JOY_HI/LO_PUNCH me_in_front/stop_me. */
                u8 low=button-1,second=mk_punch_variant[i]&2;
                mk_punch_variant[i]=low|(low==mk_strike_kind[i]?(second?4:2):(8|(second?0:2)));
                punch_low[i]=mk_strike_kind[i]=low;
                mk_hit_latched[i]=mk_skill_step[i]=mk_skill_tick[i]=0;age=1;
            }else age=15; /* This field's final strike precedes retraction. */
        }
        goto normal_advance_done;
    }
    if(!mk_no_combos&&mk_combo_phase[i]!=4&&((mk_strike_kind[i]==8&&mk_skill_step[i]&&mk_action_tick[i]==mk_skill_tick[i])||
        (mk_strike_kind[i]==9&&mk_action_tick[i]>=rule->start))){
        PsxComboBegin(i,mk_strike_kind[i]==9);return 0;
    }
normal_advance_done:
    if(age==1&&rule->voice!=255)audio_sfx_request=rule->voice+(mk_game_ticks&1);
    mk_action_tick[i]=age;
    return 0;
}
static void PsxNormalContact(u8 i,u8 blocked){
    /* Record the outcome for the attack performing this process visit. */
    if(PsxNormalKind(i)>=13)return;
    mk_skill_step[i]=blocked?2:1;mk_skill_tick[i]=mk_action_tick[i];
}
static u8 PsxDamagePoints(u8 target,u8 points){
    /* Store the protection shift: 0 normal, 1 half, 2 quarter. The
       incomplete C checkout accidentally shifts both object flags by two;
       the supplied retail reducer's half flag shifts by one. */
    points>>=mk_damage_scale[target];
    return points?points:1; /* MKJOY bar_reducer also clamps raw zero to one. */
}
static u8 PsxApplyDamage(u8 target,u8 points,u8 combo){
    points=PsxDamagePoints(target,points);
    if(combo)mk_combo_damage[target]+=points; /* MKUTIL add_combo_damage, after bar_reducer. */
    u16 scaled=(u16)points*100+mk_psx_fraction[target];
    mk_psx_fraction[target]=scaled%166;return scaled/166;
}
#define PsxPointDamage(target,points) PsxApplyDamage(target,points,1)
static u8 PsxChipSurvives(u8 target,u8 points){
    /* strike_check tests raw chip before bar_reducer applies protection. */
    u16 chip=(u16)points*100;
    return mk_damage[target]<100&&chip<(100-mk_damage[target])*166+83-mk_psx_fraction[target];
}
