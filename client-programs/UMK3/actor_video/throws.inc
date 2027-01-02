/* MKSLAM paired pictures and independent victim flight through shared physics. */
#include "psx_throw_assets.h"
#include "psx_air_slam_assets.h"
u8 mk_throw_owner,mk_throw_tick;
static u8 throw_flip,throw_edge;
static u16 throw_fraction,throw_saved;
static PsxThrow throw_rule;
static struct __attribute__((packed)){u16 owner,victim;s32 x;s16 y;u16 fraction;u8 flags;} throw_frame;
#define throw_victim_tick (walk_cache[150])
#define throw_saved_face (walk_cache[151])
#define throw_velocity (*(s32 *)(walk_cache+152))
/* edge: air pair1, detached2, transfer pending4, released8, physics pending16,
   bicycle pair32, leg grab64, completed owner128. */
_Static_assert(sizeof throw_frame==13&&sizeof(PsxThrow)==15,"Native throw record layout");
static void ResolveRound(void);
SIZE_TUNED("no-ssa-phiopt") static u8 PairedOwner(u8 i){u8 kind=PsxPairedAction(i);return !(throw_edge&128)&&(mk_action[i]==ACT_THROW||kind==17||((throw_edge&32)&&(kind==13||kind==15))||((throw_edge&64)&&kind==14));}
/* MKSTAT changes ACT_SWEEP to ACT_SWEEP_SD after the contact hold.
   The extra six sleeps apply to both hit and block, not a miss. */
static u8 PsxSweepState(u8 i){
    if(mk_action[i]!=ACT_SWEEP)return 0;
    u8 end=PsxNormalRule(i)->start+(mk_skill_step[i]?6:0);
    return mk_action_tick[i]>end?2:1;
}
static u8 LegRejected(u8 t){
    if(mk_throw_owner&&(throw_edge&72)==72&&mk_action[t]==ACT_THROWN&&throw_victim_tick<=throw_rule.getup)return 1;
    return PsxSweepState(t)==2;
}
static u8 ThrowGetup(u8 i){return mk_action[i]==ACT_THROWN&&mk_throw_owner&&i!=mk_throw_owner-1&&throw_victim_tick>throw_rule.getup;}
static u8 ThrowEligible(u8 i){
    u8 t=1-i;
    if(mk_unthrowable[t]||PsxAirborne(t)||(t&&!mk_game_mode&&mk_native_jump[t]))return 0;
    if(dispatch_face[i]!=!NativeOtherRight(i))return 0;
    if(BackHeld(t,CombatKeys(t)))return 0;
    u16 d=PsxDistance();
    if(d>51)return 0;
    return WallGap(i,!NativeOtherRight(i))>=91;
}
/* robo1_slam: arm out, arm throw after the grab, arm in at the release. */
static void CyraxSlamJump(u8 i,u8 age);
/* Per-field owner extras: Cyrax's slam jump, Sektor's arm sounds. */
static __attribute__((noinline)) void ArmSound(u8 i,u8 age){
    if(throw_rule.owner_flags&PSX_CYRAX_BODY)CyraxSlamJump(i,age);
    if(!FighterHas(i,FT_ARM_SOUNDS))return;
    u8 n=age==0?0:age==12?1:age==36?2:3;
    if(n<3)AudioHit(MK_ARM_SFX+n,i);
}
/* robo2_slam copies actual X/Y velocities, not roots. Vertical physics
 * follows both process visits; the victim has no gravity while held. */
static void CyraxSlamJump(u8 i,u8 age){
    u8 t=1-i;
    if(age<13)MoveForward(i,throw_frame.y);
    if(age==13){prop_frame[i].velocity=-0x146666L;mk_skill_step[i]=NativeOtherRight(i)?1:3;}
    if(age>=13&&age<throw_rule.release){
        throw_edge|=16;
        prop_frame[t].post_fraction=0;
        if(mk_reaction[t])Read(PSX_REACTION_GRAVITY+(u16)(mk_reaction[t]-1)*2,&prop_frame[t].post_fraction,2);
        prop_frame[t].velocity=prop_frame[i].velocity;react_edge[t]|=32;
        NativeMove(t,object_velocity[t]=object_velocity[i]);
        NativeMove(i,(mk_skill_step[i]&2)?0x19999L:-0x19999L);
    }else if(age==throw_rule.release){NativeStop(i);mk_no_repell=64;GroundImpact(i);WastedVoice(t,t);}
    if(age==throw_rule.release+14){FaceOther(i);PsxReactionHere(i);}
}
static void ThrowStart(u8 i){
    u8 t=1-i;throw_saved=dispatch_pose[t];
    Read(PSX_THROW_TABLE+((u16)PsxOwnSlot(i)*MK_FIGHTERS+PsxOwnSlot(t))*15,&throw_rule,15);
    StartAction(i,ACT_THROW);throw_flip=FaceOther(i);
    StartAction(t,ACT_THROWN);native_power[t]=mk_no_block[t]=0;throw_saved_face=FaceOther(t);
    mk_throw_owner=i+1;mk_throw_tick=throw_victim_tick=throw_edge=0;
    /* body_slam_init's 0x30 is replaced by TH_SR -> sans_repell (0x40). */
    mk_no_repell=64;
    mk_launch_height[t]=0;mk_prop_y[t]=0;
    ComboReset(t); /* body_slam_init calls victim back_to_normal. */
}
static void ThrowCleanup(void){
    if(mk_throw_owner){u8 i=mk_throw_owner-1;if(!PairedOwner(i)&&mk_action[1-i]!=ACT_THROWN)mk_throw_owner=0;}
}
static void ThrowFinish(void){
    u8 i=mk_throw_owner-1,t=1-i;
    if(mk_action[i]==ACT_THROW){NativeIdleStop(i);}
    if(mk_action[t]==ACT_THROWN){NativeIdleStop(t);mk_launch_height[t]=0;PsxReactionHere(t);}
    mk_throw_owner=0;
}
static __attribute__((noinline)) void PairedPlace(u8 i,u8 t,u8 away){
    NativeSetX(t,NativeX(i)+(away?-throw_frame.x:throw_frame.x));
    mk_prop_y[t]=mk_prop_y[i]+((throw_edge&1)?throw_frame.y:(s8)throw_rule.damage);
    mk_jump_fraction[t]=mk_jump_fraction[i];
}
static __attribute__((noinline)) s32 ThrowY(void){
    union {s32 full;struct {u16 low;s16 high;} halves;} y;
    y.halves.low=throw_frame.fraction;y.halves.high=throw_frame.y;
    return y.full+throw_fraction;
}
static __attribute__((noinline)) void PairedForce(u8 i,u8 t){
    s32 moved=react_origin[t]-PsxFullY(t);
    if(throw_edge&1){
        /* ANI_OFFSET_XY changes integer halves only. The target's reaction
           has advanced its fractions since the initial match_ani_points. */
        s16 dx=throw_frame.x>>16;
        s32 x=(NativeX(i)>>16)+(attack_facing[t]?dx:-dx);
        NativeSetX(t,x*65536L+(u16)NativeX(t));
        mk_prop_y[t]=mk_prop_y[i]+throw_frame.y;
    }else{
        /* bicycle bike_hit_call uses match_ani_points each wake instead:
           this deliberately copies the owner's full fractional roots. */
        PairedPlace(i,t,!attack_facing[t]);
    }
    react_origin[t]=moved+PsxFullY(t); /* Continue its independent flight. */
    if(PsxBike(i)){
        /* bike_hit_call copies object vy/ograv as well as matching roots.
           The native paired row already includes that wake's copied speed,
           including the change from rising to descending. p*_xvel stays
           owned by the victim reaction and the shared repell pass. */
        prop_frame[t].velocity=ThrowY()-PsxFullY(t);prop_frame[t].post_fraction=0;react_edge[t]|=32;
    }
}
/* zoom_hit: Stryker slides on until 39 pixels apart or 77 from an edge,
   then grounds and runs both scripts (the rows after PSX_ZOOM_CARRY). */
static __attribute__((noinline)) void ZoomSlide(u8 i){
    u8 age=mk_throw_tick;
    if(!age||!(prop_rule[i].flags&1)||!PsxLeg(i))return;
    /* Sound 4 as he catches: tick 0 ran inside the contact, before its hit sound. */
    if(age==1)AudioHit(MK_ZOOM_THROW_SFX,i);
    if(PsxDistance()<PSX_ZOOM_PAST&&!NearWall(i,PSX_ZOOM_EDGE))return;
    /* Passed, he faces Stryker's way whether or not he had turned yet. */
    throw_saved_face=attack_facing[i];mk_throw_tick=PSX_ZOOM_CARRY;mk_action_tick[i]=0;PsxPropLoad(i,2);AudioHit(MK_SONYA_LEG_SFX,i);
}
static void ThrowVisit(u8 player){
    if(!mk_throw_owner)return;
    u8 i=mk_throw_owner-1,t=1-i;
    if(mk_round_state&&mk_round_state!=1&&mk_round_state!=5){ThrowFinish();return;}
    if(mk_action[t]!=ACT_THROWN&&!(throw_edge&4))throw_edge|=2;
    if(player==i){
        ZoomSlide(i);
        u8 age=mk_throw_tick;
        if(age==throw_rule.release&&throw_rule.owner_flags)throw_edge&=~32;
        if((throw_edge&32)&&age>throw_rule.release)return;
        if(PairedOwner(i)){
            if(age>=throw_rule.owner_end){NativeIdleStop(i);throw_edge|=128;}
            else{
                /* A projectile may fastxfer an air-held victim. MKANI
                   double_next_a9 still writes that object's picture and
                   offset on each owner wake; only its own process changed. */
                u8 held=!(throw_edge&2);
                if(age<throw_rule.release||(throw_edge&32&&age==throw_rule.release)){
                    Read(throw_rule.offset+(u16)age*13,&throw_frame,13);
                    if(throw_frame.flags&128)attack_facing[t]^=1;
                    /* Both caches describe the same object. Only its
                       current process reads one; future transfers capture
                       dispatch_pose afresh. Keep external writes in both. */
                    if(throw_frame.flags&16)frozen_pose[t]=react_pose[t]=throw_frame.victim&0x7fff;
                    if(throw_frame.flags&4)mk_front_player=t; /* MKSLAM sz_slam me_in_back. */
                    if(throw_frame.flags&8){
                        if(throw_edge&32){
                            if(held&&(!(throw_edge&1)||(!age&&!FighterSmoke(i))))PairedPlace(i,t,throw_flip);
                            else PairedForce(i,t);
                        }else{
                            /* These integer stores retain the Y fraction;
                               the flight origin changes by whole pixels. */
                            s16 y=mk_prop_y[i]+throw_frame.y;
                            react_origin[t]+=(s32)(y-mk_prop_y[t])*65536L;
                            if(!(throw_frame.flags&64)){
                                u8 face=(throw_edge&64)?throw_saved_face:attack_facing[t]^!!(throw_frame.victim&0x8000);
                                s32 p=(NativeX(i)>>16)+(face?-(throw_frame.x>>16):(throw_frame.x>>16));
                                NativeSetX(t,p*65536L+(u16)NativeX(t));
                            }
                            PsxReactionY(t,(s32)y*65536L+mk_jump_fraction[t]);
                        }
                    }
                    if(throw_edge&32){
                        if(age)throw_fraction=prop_fraction[i];
                        if(throw_frame.flags&8){if(held)attack_facing[t]=throw_saved_face=throw_flip^1;if(!(throw_edge&1))mk_no_repell=3;}
                        if(throw_frame.flags&64)mk_skill_step[i]=NativeOtherRight(i)?1:3;
                        if(throw_frame.flags&1)AudioHit(FighterByte(i,FIGHTER(throw_sfx)),i);
                        if(PsxBike(i))throw_edge|=16;
                    }
                    PsxObjectPicture(t,0);
                }else Read(throw_rule.offset+(u16)age*13,&throw_frame.owner,2);
                if((throw_edge&32)&&age==throw_rule.release){PsxTakeoverStop(t);react_pending[t]=(throw_edge&1)?253:throw_rule.getup==255?(PsxAirborne(t)?185:179):183;throw_edge|=2;}
                if(age==throw_rule.release&&!(throw_edge&32)){
                    /* xfer_to_thrown replaces the victim's current process,
                       including a projectile reaction or r_freeze. */
                    PsxTakeoverStop(t);react_pending[t]=252;
                    throw_edge=(throw_edge&~2)|4;throw_victim_tick=age;
                }
                ArmSound(i,age);
                if(PsxLiuBike(i)&&age>0&&age<49&&!object_velocity[t]){
                    u16 d=PsxDistance();
                    if(d<=38)mk_skill_step[i]=2;
                }
                mk_throw_tick++;
            }
        }
    }else if((throw_edge&32)&&FighterHas(i,FT_BIKE_CARRY)&&!(throw_edge&2)){
        if(!throw_victim_tick)mk_combo_hits[t]++;
        if(throw_victim_tick&&!(throw_victim_tick&1)&&!PsxLiuBike(i)){
            if(PsxAirborne(t))PsxReactionStart(t,128|56);
            else{NativeIdleStop(t);}
            throw_edge|=2;
        }
        throw_victim_tick++;
    }else if(!(throw_edge&34)||(!(throw_edge&10)&&!PairedOwner(i))){
        if(!(throw_edge&12)){
            /* flipped_pause wakes independently after an interrupted owner. */
            if(!PairedOwner(i)){PsxReactionHere(t);NativeIdleStop(t);throw_edge|=2;}
        }else{
            u8 age=throw_victim_tick;
            if(mk_damage[t]>=100&&age>=throw_rule.getup){
                /* MKREACT gup2 -> check_stay_down never displays a getup
                   image for the losing fighter. Reuse its native floor
                   reaction so WinnerBegin cannot orphan a thrown corpse. */
                attack_facing[t]=dispatch_face[t];
                PsxReactionStart(t,128+54);
                mk_react_age[t]=react_rule[t].getup-1;
                PsxReactionMove(t);mk_ending_done[t]=1;
                ThrowCleanup();return;
            }
            if(throw_edge&4){
                throw_edge=(throw_edge&~4)|8;throw_fraction=mk_jump_fraction[t];
                if(throw_rule.owner_flags&PSX_WASTED_RELEASE)WastedVoice(t,1-t);
                if(throw_rule.owner_flags&6){
                    mk_combo_hits[t]++;mk_combo_damage[t]+=throw_rule.damage;
                }
                if(throw_rule.owner_flags&PSX_CYRAX_BODY){mk_damage_scale[t]=1;mk_combo_damage[t]=26;}
                throw_velocity=NativeOtherRight(t)?-(s32)throw_rule.velocity:(s32)throw_rule.velocity;
                if((throw_rule.owner_flags&PSX_CYRAX_BODY)||(throw_edge&65)||mk_prop_y[t]>0)PsxReactionHere(t);
            }
            if(age>throw_rule.release&&age<throw_rule.land&&mk_prop_y[t]>=0)age=throw_rule.land;
            if(age>=throw_rule.victim_end){
                NativeIdleStop(t);mk_launch_height[t]=0;throw_edge|=2;
            }else{
                Read(throw_rule.offset+(u16)age*13+2,&throw_frame.victim,11);
                if(age==throw_rule.getup){mk_unthrowable[t]=0;ComboReset(t);}
                u16 keys=CombatKeys(t);
                if(CanControl(t)&&age>=throw_rule.getup&&age<throw_rule.victim_end-2&&(keys&(BTN_UP|BTN_DOWN))){
                    PsxGetupExit(t,keys,age==throw_rule.getup);throw_edge|=2;
                }else{
                if(throw_frame.flags&1){NativeMove(t,throw_velocity);throw_edge|=16;}
                else{
                    if(age==throw_rule.land){NativeStop(t);GroundImpact(t);}
                    PsxReactionHere(t);
                }
                if(throw_frame.flags&2){
                    /* bar_reducer stops changing either bar after a KO. */
                    if(mk_damage[0]<100&&mk_damage[1]<100){
                        u8 amount=throw_rule.damage;
                        if((throw_edge&64)&&mk_combo_hits[t]>3)amount>>=2;
                        /* common_slam calls damage_to_me/bar_reducer without
                           add_combo_damage. Cyrax's explicit counters were
                           updated above; Smoke adds neither counter. */
                        mk_damage[t]+=PsxApplyDamage(t,amount,!(throw_rule.owner_flags&5));
                    }
                    if(!(throw_edge&64)){mk_hits[i]++;BloodHit(t,throw_flip,0,0);}
                    if(!(throw_frame.flags&PSX_ZOOM_NO_IMPACT))GroundImpact(t); /* A toss lands later. */
                    if(throw_rule.owner_flags&PSX_CYRAX_BODY)ShakeStart(8,8);
                    if(!mk_round_state||mk_round_state==5)ResolveRound();
                }
                }
                throw_victim_tick=age+1;
            }
        }
    }
    ThrowCleanup();
}
static void ThrowPhysics(void){
    if(!mk_throw_owner)return;
    u8 t=2-mk_throw_owner;
    u8 i=1-t;
    if(throw_edge&16){
      if((throw_rule.owner_flags&PSX_CYRAX_BODY)&&!(throw_edge&8)){
        prop_frame[i].velocity+=0x16199L;PsxCopiedReactionY(i);

      }else if(mk_action[t]==ACT_THROWN){
        /* Assemble the two native halves directly. GCC15 AVR can select an
           invalid r30 register pair for a sign-extended32-bit shift here. */
        PsxReactionY(t,ThrowY());
      }
    }
    throw_edge&=~16;
}
SIZE_TUNED("no-cse-follow-jumps") static void PairedContact(u8 i,u8 blocked){
    /* All callers already selected a paired RUSH process. */
    u8 subtype=mk_strike_kind[i];
    u8 air=subtype==17,liu=subtype==15,bike=subtype==13,age=mk_action_tick[i],kind=bike?age-6:1,t=1-i;
    if(blocked){
        /* zoom_blocked: match_me_with_him, six pixels back, then flip from
           his floor. No throw is running, so its frame is free to place him. */
        if(ZoomOwner(i)){throw_frame.x=PSX_ZOOM_BACK*65536L;throw_frame.y=0;throw_edge=1;PairedPlace(t,i,!attack_facing[i]);}
        prop_origin[i]=mk_prop_y[i]>0?0:mk_prop_y[i];
        prop_fraction[i]=mk_jump_fraction[i];
    }else{
        u32 address;
        u8 airborne=PsxAirborne(t);
        if(air){kind=0;address=PSX_AIR_SLAM_RULES+((u16)PsxOwnSlot(i)*MK_FIGHTERS+PsxOwnSlot(t))*15;}
        else if(liu){kind=2;address=PSX_LIU_BIKE_TARGETS+(u16)PsxOwnSlot(t)*15;}
        else if(bike){
            struct __attribute__((packed)){u16 cut;u8 low,high;} choice;
            Read(PSX_BIKE_CHOICES+(u16)(age-7)*4,&choice,4);
            kind=prop_fraction[i]<choice.cut?choice.low:choice.high;
            address=PSX_BIKE_TARGETS+((u16)(kind-13)*MK_FIGHTERS+PsxOwnSlot(t))*15;
        }else{
            /* Rule 3+age: Sonya's hit, or the slide a toss starts with. */
            kind=3+age;address=PsxOwnAddress(PsxOwnSlot(i),PSX_OWN_PAIRED)+PSX_PAIRED_TARGETS+(u16)PsxOwnSlot(t)*15;
        }
        Read(address,&throw_rule,15);
        s16 y=PsxLift(t);
        mk_jump_fraction[t]+=JumpCarry(t);
        u16 fraction=mk_jump_fraction[t];u8 noblock=mk_no_block[t],noflip=mk_unthrowable[t];
        throw_saved=dispatch_pose[t];throw_saved_face=dispatch_face[t];
        /* TH_SR takeover does not run reaction_start_chores. Preserve the
           target's existing object block/throw flags through the capture. */
        StartAction(t,ACT_THROWN);mk_no_block[t]=noblock;mk_unthrowable[t]=noflip;if(!liu&&!air)mk_combo_hits[t]++;
        mk_native_jump[t]=mk_launch_height[t]=mk_ending_done[t]=0;
        mk_prop_y[t]=y;mk_jump_fraction[t]=fraction;
        mk_throw_owner=i+1;mk_throw_tick=throw_victim_tick=0;throw_edge=air?33:(bike||liu)?32:64;
        if(!bike)throw_saved_face=attack_facing[t];
        throw_flip=attack_facing[i];throw_fraction=prop_fraction[i];if(!liu)mk_no_repell=air?48:64;
        if(liu){
            u16 d=PsxDistance();
            FaceOther(t);
            if(!airborne||d<=38){
                NativeBeside(t,i,attack_facing[i]?-25:25);
                attack_facing[t]=attack_facing[i]^1;
                if(!airborne){mk_prop_y[t]=0;mk_jump_fraction[t]=mk_jump_fraction[i];}
            }
            throw_saved_face=attack_facing[t];
            NativeMove(t,NativeOtherRight(t)?-0x40000L:0x40000L);
        }
        if(bike||liu)mk_skill_step[i]=NativeOtherRight(i)?1:3;
        /* bike_hit: shake_a11(3,48). The flying kicks restart a three-pixel
           shake with every image; keep one running for those 48 fields. */
        if(bike)ShakeStart(3,48);else if(liu)ShakeStart(3,16);
        if(!air)ThrowVisit(i); /* Air grab starts before this field's ordinary owner visit. */
        if(bike){
            /* The first bicycle sleep has not matched roots yet. */
            throw_frame.y=y-3;throw_frame.fraction=0x7334;throw_fraction=fraction;
        }
    }
    if(liu){prop_origin[i]=mk_prop_y[i];prop_fraction[i]=mk_jump_fraction[i];}
    mk_action_tick[i]=0;PsxPropLoad(i,kind);PsxPropRead(i);PsxPropVelocity(i);
}
static void AirSlamLand(u8 i){
    u16 pose=prop_frame[i].pose&0xfff;u8 first=mk_strike_kind[i]==18;
    if(first)WastedVoice(i,1-i);
    NativeStop(i);PsxReactionHere(i);GroundImpact(i);
    if(first){
        u8 wake=mk_action_tick[i];
        if(mk_damage[0]<100&&mk_damage[1]<100){mk_damage[i]+=PsxPointDamage(i,16);mk_hits[1-i]++;}
        prop_saved[i]=pose==0xfff?prop_saved[i]:pose;
        mk_strike_kind[i]=19;mk_action_tick[i]=0;prop_origin[i]=0;prop_fraction[i]=mk_jump_fraction[i];
        mk_skill_step[i]=NativeOtherRight(i)?1:3;
        PsxPropLoad(i,wake);PsxPropRead(i);PsxPropVelocity(i);
        if(!mk_round_state||mk_round_state==5)ResolveRound();
    }else{
        PsxReactionStart(i,128|13);mk_react_age[i]=react_rule[i].landing;PsxReactionMove(i);
    }
}
static u8 ThrowPose(u8 i){
    if(!mk_throw_owner)return 0;
    if((i==mk_throw_owner-1&&mk_action[i]!=ACT_THROW)||(i!=mk_throw_owner-1&&mk_action[i]!=ACT_THROWN))return 0;
    mk_motion[i]=26;return 1;
}
static u8 ThrowVictimPose(u8 i,MkCombatPose *p){return 0;}
