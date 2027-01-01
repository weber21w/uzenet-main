/* Native AI prototype. Unsupported process entries produce an explicit
 * diagnostic; no fallback to the adapted planner or publication claim. */
#define UMK3_NRAND_EXTERNAL
#include "../tools/reference/cpu_random.c"
#include "native_cpu_program.h"
#define UMK3_CPU_PROGRAM_READ(data,offset,dst,bytes) Read(CPU_PROGRAM_ADDRESS+(offset),dst,bytes)
#include "../tools/reference/cpu_program.c"
#include "../tools/reference/cpu_ordinary.c"
#include "../tools/reference/cpu_entry.c"
#include "../tools/reference/cpu_charge.c"
#include "../tools/reference/cpu_wait.c"
enum { CPU_BACKOFF=15, CPU_CAST=16 };
__asm__(".global mk_cpu_retreat_corner_bound\n.set mk_cpu_retreat_corner_bound,1");
static void CpuRapidContact(u8 i){if(CpuRapidCheck(i))umk3_cpu_rapid_contact(&cpu_native_rapid,mk_hit_latched[i]);}
static u8 CpuAttack(Umk3Random *rng,const Umk3CpuAttackInput *in){return umk3_cpu_program(rng,in,0,CPU_PROGRAM_ATTACK,0,0);}
static u8 CpuArrive(Umk3Random *rng,const Umk3CpuAttackInput *in,u8 parent,u16 remaining,u8 short_query){
    u8 entry=parent==UMK3_AI_STALK_CLOSE?CPU_PROGRAM_CLOSE:
        parent==UMK3_AI_RUN_CLOSE||parent==UMK3_AI_RUN_NOW?CPU_PROGRAM_RUN:
        parent==UMK3_AI_STALK_CROSS?CPU_PROGRAM_CROSS:
        parent==UMK3_AI_WALK_COMBOS?(128|UMK3_AI_REACTION_EXIT):128;
    return umk3_cpu_program(rng,in,0,entry,remaining,short_query);
}
#include "../tools/reference/cpu_move.h"
#include "native_cpu_run_assets.h"
static Umk3Random cpu_native_rng;
static Umk3CpuMove cpu_native_move;
static u8 cpu_native_leaf,cpu_native_moving,cpu_native_seeded;
static u8 cpu_native_hangouts,cpu_native_entry;
volatile u8 cpu_native_unbound;
static u8 CpuOwns(u8 i){return i&&!mk_game_mode&&(cpu_native_moving||cpu_native_rapid.phase||cpu_native_entry);}
static u8 CpuGroundOwns(u8 i){return i&&!mk_game_mode&&cpu_native_entry&&cpu_native_entry!=CPU_CAST;}
static void CpuUnbound(u8 entry){
    cpu_native_unbound=entry;cpu_native_moving=0;
    cpu_native_rapid.phase=0;
    cpu_native_entry=0;
    cpu_native_move.event=UMK3_MOVE_DONE;NativeStop(1);mk_running[1]=0;
}
static void CpuTurnRetain(void){
    native_walk_saved[1]=PsxPictureAt(1,1).faceid;
    NativeStop(1);mk_running[1]=cpu_native_moving=cpu_native_leaf=0;
    cpu_native_move.event=UMK3_MOVE_DONE;
    mk_idle_age[1]=0;oldmotion[1]=255;cpu_native_entry=UMK3_ENTRY_TURN;
}
static void CpuSnapshot(Umk3CpuAttackInput *in){
    in->distance=PsxDistance();in->difficulty=CpuNativeDifficulty(mk_difficulty);
    s16 behind=WallGap(1,attack_facing[1]);if(behind<0)behind=-behind;
    in->cornered=behind<=115;in->opponent_airborne=PsxAirborne(0);
    in->towards=NativeOtherRight(1)?command_velocity[0]<0:command_velocity[0]>0;
    in->clock_tens=mk_timer/10;in->kano_charging=0;
    /* Original q_is_kano_charging selects this actor's logical LK pad,
       but get_last_kano_charge reads the opponent's last LK-close stamp. */
    if(mk_fighter[0]==1&&(mk_input_raw[1]&BTN_A))
        in->kano_charging=umk3_cpu_kano_charging(1,1,PsxElapsed(mk_lk_stamp[0]));
}
/* Hardware binding folds all non-yielding continuation events into one wake.
 * Only SLEEP persists between fields; CPU reference retains the full protocol. */
static void CpuRunDrain(void){mk_run_delay[1]=PSX_STAMINA_DELAY;if(mk_stamina[1])mk_stamina[1]--;}
/* Phase is independent of movement duration and stamina. */
static void CpuRunAdvance(void){
    u8 slot=PsxOwnSlot(1),period=pgm_read_byte(cpu_run_periods+slot);
    u8 phase=mk_run_tick[1]+1;
    if(phase>period+(slot==2?6:0))phase-=period;
    mk_run_tick[1]=phase;
    if(phase<PSX_RUN_FIELDS){RunFrame(1);return;}
    /* Only Smoke exceeds the existing50-field human table. */
    if(phase<55){mk_run_tick[1]=49;RunFrame(1);mk_run_tick[1]=phase;return;}
    memcpy(native_walk_saved+1,runtime_rules+MK_RULE_CPU_RUN_TAIL+((u8)(phase-55)/6)*2,2);
    if(phase==55){native_walk_saved[1]|=0x8000;AudioFootstep(MK_FOOTSTEP_BASE+(mk_game_ticks&3));}
}
static void CpuMoveBegin(u8 leaf){
    cpu_native_leaf=leaf;cpu_native_moving=1;
    cpu_native_move.remaining=leaf==UMK3_AI_STALK_CLOSE?6400:leaf==UMK3_AI_WALK_COMBOS?48:64;
    cpu_native_move.threshold=leaf==UMK3_AI_WALK_COMBOS?59:51;
    cpu_native_move.running=leaf==UMK3_AI_RUN_CLOSE||leaf==UMK3_AI_RUN_NOW;
    if(!cpu_native_move.running)FaceOther(1);
    native_walk_saved[1]=PsxPictureAt(1,1).faceid;
    if(!cpu_native_move.running)native_walk_saved[1]=(native_walk_saved[1]&0x7fff)|((u16)attack_facing[1]<<15);
    if(cpu_native_move.running){
        NativeMove(1,NativeOtherRight(1)?PSX_RUN_VELOCITY:-PSX_RUN_VELOCITY);
        mk_running[1]=1;mk_run_tick[1]=0;AudioHit(FighterByte(1,FIGHTER(run_sfx)),1);
    }else{
        mk_walk_tick[1]=0;s32 velocity=(s32)psx_walk_q12[PsxOwnSlot(1)]<<4;
        NativeMove(1,attack_facing[1]?-velocity:velocity);
    }
    if(attack_facing[1]!=GroundFacing(1)){CpuTurnRetain();return;}
    cpu_native_move.event=UMK3_MOVE_SLEEP;
}
static u8 CpuMoveWake(Umk3CpuAttackInput *input){
    if(cpu_native_move.running)CpuRunDrain();
    if(!CanControl(1)){CpuUnbound(0x92);return 0;}
    if(cpu_native_move.running)CpuRunAdvance();
    else WalkAdvance(1);
    if(mk_action[0]||mk_native_jump[0]||mk_projectile[0]){CpuUnbound(0x94);return 0;}
    if(PsxDistance()<cpu_native_move.threshold||!--cpu_native_move.remaining){
        /* Keep the just-advanced object image before stopping locomotion. */
        PsxObjectPicture(1,1);CpuSnapshot(input);
        /* MKUTIL is_he_short saves/restores the current actor, including
           in supplied MK3. Sample the image just advanced by d_next_anirate,
           before changing Run/motion state; never infer it from stance. */
        u8 short_query=0;
        if(cpu_native_move.running&&input->difficulty<5){
            short_query=PsxHeight(1)<87;
        }
        NativeStop(1);mk_running[1]=cpu_native_moving=0;
        cpu_native_move.event=UMK3_MOVE_DONE;
        u8 leaf=CpuArrive(&cpu_native_rng,input,cpu_native_leaf,cpu_native_move.remaining,short_query);
        cpu_native_leaf=0;return leaf;
    }
    if(attack_facing[1]!=GroundFacing(1))CpuTurnRetain();
    return 0;
}
/* Ordered entry continuation. Unsupported yielding/defensive processes stay
 * explicit. No action-table or reacting query is guessed from an animation. */
static u8 CpuReactingQuery(void){
    if(mk_reaction[0])return umk3_cpu_reaction_class(mk_reaction[0]-1);
    return !mk_action[0]||PsxNormalAction(mk_action[0])||AirAttack(0)?0:UMK3_CPU_REACTION_UNKNOWN;
}
static u8 CpuBeware(void){
    if(mk_round_state)return 0;
    if(!mk_action[0]&&!mk_native_jump[0]&&!mk_reaction[0]&&mk_stance[0]<=9&&mk_stance[0]!=4)return 0;
    /* These admitted human ground-hit actions have null counters. Unknown
     * flight, getup, block and special classes remain explicit handoffs. */
    if(mk_reaction[0]&&CpuReactingQuery()!=UMK3_CPU_REACTION_UNKNOWN)return 0;
    CpuUnbound(0xa0+UMK3_ENTRY_BEWARE);return 1;
}
/* The supplied eight stance heaps are linear picture lists plus ANI_JUMP.
 * The original d_stance_setup retains an eligible next-picture cursor,
 * displays it immediately, and resets the rate count to one. The first
 * d_next_anirate therefore displays that same picture before sleeping.
 * The inactive movement threshold stores this cursor as a field offset. */
static u8 CpuStanceCursor(void){
    if(mk_action[1]||mk_reaction[1]||mk_native_jump[1]||mk_stance[1]||oldmotion[1]||!mk_idle_age[1])return 0;
    u8 slot=PsxOwnSlot(1),rate=slot==3?4:slot==5?8:6;
    u8 next=((mk_idle_age[1]-1)/rate+1)*rate;
    return next<psx_idle_fields[slot]?next:0;
}
static u8 CpuHangoutLoop(void){
    if(++mk_idle_age[1]>psx_idle_fields[PsxOwnSlot(1)])mk_idle_age[1]=1;
    if(CpuBeware())return 0;
    if(cpu_native_entry==UMK3_ENTRY_WAIT){
        u8 reacting=CpuReactingQuery();
        if(reacting==UMK3_CPU_REACTION_UNKNOWN){CpuUnbound(0xa0+UMK3_ENTRY_REACTING);return 0;}
        /* stance_wait_no has no per-loop winner or facing query. */
        return !reacting;
    }
    if(mk_round_state){CpuUnbound(0xa0+UMK3_ENTRY_WINNER);return 0;}
    if(attack_facing[1]!=GroundFacing(1)){
        /* d_turnaround retains the image just produced by next_anirate. */
        native_walk_saved[1]=NativeGroundFrame(1,0,mk_idle_age[1]-1)|((u16)attack_facing[1]<<15);
        mk_idle_age[1]=0;oldmotion[1]=255;cpu_native_entry=UMK3_ENTRY_TURN;
    }
    return 0;
}
static void CpuBackoffBegin(void){
    FaceOther(1);
    native_walk_saved[1]=(PsxPictureAt(1,1).faceid&0x7fff)|((u16)attack_facing[1]<<15);
    mk_walk_tick[1]=0;
    NativeMove(1,attack_facing[1]?((s32)PSX_BACK_Q12<<4):-((s32)PSX_BACK_Q12<<4));
    cpu_native_move.remaining=64;cpu_native_entry=CPU_BACKOFF;
}
static u8 CpuEntryAttack(Umk3CpuAttackInput *input,u8 event){
    do{
        u8 result=0;
        switch(event){
        case UMK3_ENTRY_NORMAL:
            cpu_native_move.threshold=CpuStanceCursor();
            NativeIdleStop(1);cpu_native_entry=0;mk_button_mode[1]=mk_movement_done[1]=0;break;
        case UMK3_ENTRY_WINNER:
            if(mk_round_state){CpuUnbound(0xa0+event);return 0;}break;
        case UMK3_ENTRY_BEWARE:
            /* Neutral states and admitted ground hit reactions have null
               counters. Unverified action classes keep their diagnostic. */
            if(CpuBeware())return 0;break;
        case UMK3_ENTRY_STANCE:
            /* stance_setup initializes its cursor/rate, without displaying
               its first frame. Preserve the just-finished object picture. */
            mk_idle_age[1]=0;break;
        case UMK3_ENTRY_FACING:result=attack_facing[1]==GroundFacing(1);break;
        case UMK3_ENTRY_BOSS:break; /* No bosses in the supported roster. */
        case UMK3_ENTRY_SHORT:result=PsxHeight(1)<87;break;
        case UMK3_ENTRY_TURN:
            /* d_turnaround_jsrp sleeps before displaying its first picture.
               NORMAL/STANCE already retained the caller's object image. */
            cpu_native_entry=event;return 0;
        case UMK3_ENTRY_BACKUP:
            cpu_native_move.threshold=0; /* The raw duck cursor is outside stance. */
            /* d_backup_jsrp: three reverse duck pictures, two fields each.
               Existing state5 is the same raw sequence at the same rate. */
            NativeGroundBegin(1,5);cpu_native_entry=event;
            /* The process clock keeps waking even when winner status stops
               ordinary FighterPose advancement. step points past this row. */
            mk_movement_step[1]=1;mk_movement_done[1]=2;return 0;
        case UMK3_ENTRY_WAIT:
            /* SYSTEM.H SCF_X80: SCX(0x60)=76, SCX(0x80)=102. */
            if(PsxDistance()<76){CpuBackoffBegin();return 0;}
        case UMK3_ENTRY_HANGOUT:
            if(event==UMK3_ENTRY_HANGOUT){
                cpu_native_hangouts--;
                cpu_native_move.remaining=umk3_cpu_hangout_duration(&cpu_native_rng);
            }else cpu_native_move.remaining=96;
            mk_idle_age[1]=cpu_native_move.threshold;
            oldmotion[1]=0;oldfighter[1]=mk_fighter[1];
            cpu_native_entry=event;
            if(!CpuHangoutLoop())return 0;
            event=UMK3_ENTRY_NORMAL;continue;
        case UMK3_ENTRY_HANGOUT_CHECK:
            result=umk3_cpu_hangout_check(&cpu_native_rng,CpuNativeDifficulty(mk_difficulty),cpu_native_hangouts);break;
        case UMK3_ENTRY_REACTING:
            result=CpuReactingQuery();
            if(result==UMK3_CPU_REACTION_UNKNOWN){CpuUnbound(0xa0+event);return 0;}break;
        case UMK3_ENTRY_ATTACK:
            PsxObjectPicture(1,1);CpuSnapshot(input);
            return CpuAttack(&cpu_native_rng,input);
        default:CpuUnbound(0xa0+event);return 0;
        }
        event=umk3_cpu_entry_next(event,result);
    }while(event);
    return 0;
}
static __attribute__((noinline)) SIZE_TUNED("no-thread-jumps,tree-dominator-opts") void CpuStep(void){
    mk_cpu_keys=0;
    Umk3CpuAttackInput input;u8 leaf;
    if(cpu_native_entry==CPU_CAST){
        cpu_native_entry=0;
        if(!mk_game_mode&&!mk_reaction[1]&&!mk_guard_stun[1]&&!react_pending[1]){
            /* do_zap runs its primitive to reaction_exit, without per-field
             * beware/winner queries. The shared cast clock owns every sleep. */
            if(mk_action[1]==ACT_SHOT){cpu_native_entry=CPU_CAST;return;}
            if(!mk_action[1]){
                leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
            }
        }
    }
    if(cpu_native_entry==CPU_BACKOFF){
        if(mk_game_mode||mk_reaction[1]||mk_guard_stun[1]||react_pending[1]||mk_action[1]||mk_stance[1])cpu_native_entry=0;
        else{
            WalkAdvance(1);
            if(CpuBeware())return;
            /* get_my_dfe uses absolute integer distances to both edges. */
            for(u8 side=0;side<2;side++){
                s16 gap=WallGap(1,side);if(gap<0)gap=-gap;
                if(gap<64){
                    /* MKDRONE.H: d_cornered aliases cornered_attack. Force
                     * that existing graph entry even at the facing edge. */
                    PsxObjectPicture(1,1);CpuSnapshot(&input);input.cornered=1;
                    cpu_native_entry=0;
                    leaf=CpuAttack(&cpu_native_rng,&input);goto choose;
                }
            }
            if(PsxDistance()>102||!--cpu_native_move.remaining){
                cpu_native_entry=0;
                leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
            }
            if(attack_facing[1]!=GroundFacing(1)){
                native_walk_saved[1]=PsxPictureAt(1,1).faceid;
                NativeStop(1);mk_idle_age[1]=0;oldmotion[1]=255;cpu_native_entry=UMK3_ENTRY_TURN;
            }
            return;
        }
    }
    if(cpu_native_entry==UMK3_ENTRY_HANGOUT||cpu_native_entry==UMK3_ENTRY_WAIT){
        if(mk_game_mode||mk_reaction[1]||mk_guard_stun[1]||react_pending[1]||mk_action[1]||mk_stance[1])cpu_native_entry=0;
        else{
            if(--cpu_native_move.remaining&&!CpuHangoutLoop())return;
            /* Final sleep returns without another beware/winner/facing
             * query; d_reaction_exit enters NORMAL on this same wake. */
            cpu_native_entry=0;
            leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
        }
    }
    if(cpu_native_entry){
        u8 turning=cpu_native_entry==UMK3_ENTRY_TURN;
        if(mk_game_mode||mk_reaction[1]||mk_guard_stun[1]||react_pending[1]||mk_action[1]||
           (turning?(mk_stance[1]&&mk_stance[1]!=8):mk_stance[1]!=5))cpu_native_entry=0;
        else if(turning){
            /* Beware precedes every animation wake, including the final
               flip. CPU clock ownership avoids a final two-field hold. */
            if(CpuBeware())return;
            if(!mk_stance[1]){NativeGroundBegin(1,8);mk_movement_done[1]=2;}
            if(++mk_movement_step[1]<5)return;
            u16 pose=NativeGroundFrame(1,8,4);
            attack_facing[1]=(mk_movement_tick[1]&1)^!!(pose&0x8000);
            /* drone_entry queries the newly produced A picture's height,
               rather than the previous B snapshot from Simulation entry. */
            PsxObjectPicture(1,1);
            leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
        }else{
            u8 age=mk_movement_step[1];
            if((age==2||age==4)&&CpuBeware())return;
            if(age<6){mk_movement_step[1]=age+1;return;}
            native_walk_saved[1]=PsxPictureAt(1,1).faceid;
            mk_stance[1]=mk_movement_done[1]=cpu_native_entry=0;
            leaf=CpuEntryAttack(&input,UMK3_ENTRY_HANGOUT_CHECK);if(!leaf)return;goto choose;
        }
    }
    if(CpuRapidOwns(1)){
        if(mk_reaction[1]||mk_guard_stun[1]||react_pending[1]||mk_action[1]!=1||mk_strike_kind[1]>=2)cpu_native_rapid.phase=0;
        else{
            if(umk3_cpu_rapid_wake(&cpu_native_rapid)){
                /* Capture the final picture while the rapid frame reader
                   still owns it, then run drone_entry in this same wake. */
                NativeIdleStop(1);cpu_native_rapid.phase=0;
                leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
            }
            if(cpu_native_rapid.phase==UMK3_RAPID_START&&!cpu_native_rapid.age){
                mk_hit_latched[1]=mk_skill_step[1]=mk_skill_tick[1]=0;
                mk_punch_variant[1]=cpu_native_rapid.variant;
            }
            return;
        }
    }
    if(mk_game_mode||!CanControl(1)){
        cpu_native_hangouts=2; /* d_init, for the next CPU round/process. */
        cpu_native_rapid.phase=0;
        cpu_native_entry=0;
        if(!mk_game_mode&&cpu_native_moving&&cpu_native_move.event==UMK3_MOVE_SLEEP&&!(mk_action[1]|mk_reaction[1]|mk_guard_stun[1]|react_pending[1])){
            if(cpu_native_move.running)CpuRunDrain();
            CpuUnbound(0x92);
        }else cpu_native_move.event=cpu_native_leaf=cpu_native_moving=cpu_native_unbound=0;
        return;
    }
    if(cpu_native_unbound)return;
    if(mk_reaction[1]||mk_action[1]||mk_guard_stun[1]||react_pending[1]){
        cpu_native_move.event=cpu_native_leaf=cpu_native_moving=0;return;
    }
    if(!cpu_native_seeded){
        /* Entropy adaptation, not original PS1 counter or game RNG ordering. */
        u16 first=TCNT1,second=TCNT1;
        umk3_random_seed(&cpu_native_rng,first,second);cpu_native_seeded=1;
        cpu_native_hangouts=2;
    }
    if(cpu_native_move.event){
        if(cpu_native_move.event!=UMK3_MOVE_SLEEP){CpuUnbound(0x96);return;}
        leaf=CpuMoveWake(&input);if(!leaf)return;
    }else{
        PsxObjectPicture(1,1);CpuSnapshot(&input);
        leaf=cpu_native_leaf?cpu_native_leaf:CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);
        cpu_native_leaf=0;
        if(!leaf)return;
    }
    choose:
        switch(leaf){
        case UMK3_AI_REACTION_EXIT:
            leaf=CpuEntryAttack(&input,UMK3_ENTRY_NORMAL);if(!leaf)return;goto choose;
        case UMK3_AI_RUN_CLOSE:
            if(input.difficulty<2){CpuUnbound(UMK3_AI_PERHAPS_FLIP_KICK);return;}
        case UMK3_AI_RUN_NOW:case UMK3_AI_STALK_CLOSE:case UMK3_AI_STALK_CROSS:case UMK3_AI_WALK_COMBOS:
            CpuMoveBegin(leaf);return;
        case UMK3_AI_ELBOW:case UMK3_AI_KNEE:case UMK3_AI_SLAM:
            leaf=umk3_cpu_ordinary(leaf,input.opponent_airborne,leaf==UMK3_AI_ELBOW&&!input.opponent_airborne&&PsxHeight(1)<87,0);
            if(leaf==UMK3_AI_RAPID_LOW||leaf==UMK3_AI_RAPID_HIGH)goto rapid;
            if(leaf==UMK3_AI_SLAM){ThrowStart(1);return;}
            if(leaf==UMK3_AI_ELBOW){mk_strike_kind[1]=8;punch_low[1]=0;StartAction(1,1);}
            else{mk_strike_kind[1]=9;StartAction(1,2);}
            return;
        case UMK3_AI_ZAP:
            /* MKDRONE ochar_zaps chooses Liu's LOW fireball and Stryker's
             * LOW grenade. Other roster entries select their ordinary cast.
             * Normal currently uses native column4; mapped2/4/7 all permit throwing.
             * Multiple own projectiles/clone overlap and airborne entry are
             * not yet bound; keep their explicit diagnostic, not a substitute. */
            if(mk_projectile[1]||sky_break[1]||PsxAirborne(1)||(FighterHas(1,FT_CLONE)&&mk_clone[1].age)){
                CpuUnbound(leaf);return;
            }
            mk_strike_kind[1]=mk_fighter[1]==5?12:0;
            StartAction(1,ACT_SHOT);cpu_native_entry=CPU_CAST;return;
        case UMK3_AI_LOW_KICK:mk_strike_kind[1]=3;StartAction(1,2);return;
        case UMK3_AI_SWEEP:mk_strike_kind[1]=10;StartAction(1,ACT_SWEEP);return;
        case UMK3_AI_RAPID_LOW:case UMK3_AI_RAPID_HIGH:
        rapid:{
            u8 low=leaf==UMK3_AI_RAPID_LOW,noflip=mk_unthrowable[1];
            mk_strike_kind[1]=punch_low[1]=low;StartAction(1,1);
            /* MOVES init_special: preserve fractional Y and no-flip flag. */
            mk_unthrowable[1]=noflip;PsxReactionHere(1);FaceOther(1);
            mk_no_block[1]=1;mk_running[1]=0;
            umk3_cpu_rapid_begin(&cpu_native_rapid,low);return;
        }
        default:CpuUnbound(leaf);return;
        }
}
