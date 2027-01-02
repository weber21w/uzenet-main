/* MKREACT pose/flight streams exported offline; live setters retain the
 * source's requested/actual velocity distinction. Reuse the movement,
 * action/guard locks, launcher height, round handling and compositor. */
/* Stream addresses fit24bits. The former zero high byte carries immutable
 * classification flags; record size and cached-state allocation stay8bytes. */
typedef struct __attribute__((packed)){u8 offset[3],policy,length,landing,getup,descent;} PsxReaction;
enum { RP_BLOCK=1,RP_BLOCK_COUNT=2,RP_HIT_COUNT=4,RP_PROTECTION=8,RP_NO_BLOCK=16,RP_RESET_POWER=32,RP_SKIP_CORNER=64,RP_FALL=128 };
typedef struct __attribute__((packed)){u16 pose;s32 velocity,y;} PsxReactionFrame;
extern s16 mk_prop_y[2];
/* The FIFO ends at 228; these 24 bytes and prop_fraction use its spare tail. */
_Static_assert(sizeof(PsxReaction)==8&&sizeof(PsxReactionFrame)==10,"Native reaction record layout");
#define react_rule ((PsxReaction *)(walk_cache+228))
static u16 react_pose[2];
#define react_origin ((s32 *)(walk_cache+244))
/* edge:1 combo stop,2 dog sleep,4 Ken gate,8 special lock,16 takeover stop,
   32 copied Y velocity with recipient gravity (zero for bicycle),
   64 ACT_CAUGHT_NET, including its airborne release. */
static u8 react_direction[2];
static inline u32 PsxReactionOffset(u8 i){return (u32)react_rule[i].offset[0]|((u32)react_rule[i].offset[1]<<8)|((u32)react_rule[i].offset[2]<<16);}
static void PsxCopiedReactionY(u8 i);
static u16 frozen_pose[2];
static u8 corner_transfer;
static u8 PsxCornerCheck(u8 i,u8 kind);
static void PsxBlockExit(u8 i);
static void PsxReactionCancel(u8 i){react_edge[i]=react_pending[i]=mk_reaction[i]=mk_no_block[i]=mk_unthrowable[i]=mk_air_chain[i]=0;}
static u8 PsxCaughtNet(u8 i){return react_edge[i]&64;}
static __attribute__((noinline)) s32 PsxFullY(u8 i){return (s32)mk_prop_y[i]*65536L+mk_jump_fraction[i];}
static __attribute__((noinline)) u8 PsxDrawHeight(s16 y){
    if(y>=0)return 0;
    if(y<=-383)return 255;
    return -ProjectY(y);
}
static void PsxReactionY(u8 i,s32 y){
    mk_prop_y[i]=y>>16;mk_jump_fraction[i]=y;
    mk_launch_height[i]=PsxDrawHeight(mk_prop_y[i]);
}
/* PsxReactionY at his current fraction: he stays at his own height. */
static __attribute__((noinline)) void PsxReactionHere(u8 i){PsxReactionY(i,mk_jump_fraction[i]);}
/* MKREACT shake_a11 argument by reaction kind, two kinds per byte. These
 * routines always pass the same number of pixels and cycles. */
#define reaction_shakes (runtime_rules+MK_RULE_REACTION_SHAKES)
SIZE_TUNED("no-ssa-phiopt,no-tree-ter") static void PsxReactionMove(u8 i){
    PsxReactionFrame p;Read(PsxReactionOffset(i)+(u16)mk_react_age[i]*10,&p,6);
    /* An animation sleep/ANI_END retains the actual object picture, even
       when another process wrote it after our preceding visit. */
    if(p.pose!=0x7fff)react_pose[i]=p.pose;
    u8 kind=mk_reaction[i]-1,age=mk_react_age[i];
    if(kind==55){
        /* The last collapse record is multi_adjust_xy, once, then
           wait_forever. Keep integer offsets and both source fractions. */
        if(age+1==react_rule[i].length){
            NativeSetX(i,NativeX(i)+(attack_facing[i]?-p.velocity:p.velocity));
            s32 dy;Read(PsxReactionOffset(i)+(u16)age*10+6,&dy,4);
            PsxReactionY(i,(s32)mk_prop_y[i]*65536L+mk_jump_fraction[i]+dy);
            GroundImpact(i);mk_ending_done[i]=1;
        }
    }else if(kind==61&&age>=PSX_SPEAR_TUG&&age<PSX_SPEAR_DIZZY&&PsxDistance()<0x34){
        /* tugged_in_by_spear stops him within 0x34, then he is dizzy. */
        NativeStop(i);mk_react_age[i]=PSX_SPEAR_DIZZY;
    }else if(kind==49||kind==0){
        u8 halve=kind==49&&age>=11;
        if(halve||(kind==0&&age>=9&&age<18)){
            s32 velocity=object_velocity[i];
            if(halve)velocity>>=1;
            if(velocity<0)velocity=-velocity;
            if(!halve)velocity-=velocity>>6;
            NativeMove(i,NativeOtherRight(i)?-velocity:velocity);
            react_edge[i]&=44; /* X setter retains copied Y velocity/gravity. */
            if(halve&&velocity<=0x1000){react_edge[i]|=2;mk_react_age[i]=react_rule[i].length-1;}
        }else if(!age)NativeMove(i,NativeOtherRight(i)?-p.velocity:p.velocity);
        else if(kind==0&&age==18)NativeStop(i);
    }else{
        if(kind==59){
            react_direction[i]=NativeOtherRight(i);
            if(age>=42&&!(react_edge[i]&1)&&(age==80||PsxDistance()<=52)){
                NativeStop(i);react_edge[i]=(react_edge[i]&~32)|1;react_rule[i].length=age+32;
            }
        }
        if(react_rule[i].landing&&age==react_rule[i].landing){NativeStop(i);react_edge[i]&=~160;}
        /* b_sweep's only setter is cc_block_sweep -> repell_one_of_us.
           block_shake has no setter; its sampled zero must not erase it. */
        if(kind==53&&age==8){react_direction[i]=NativeOtherRight(i);react_edge[i]&=~1;}
        if(kind!=17)NativeMove(i,(react_edge[i]&1)?0:react_direction[i]?-p.velocity:p.velocity);
    }
    /* Object position still belongs to the preceding physics step. Landing
       explicitly grounds before its first sleep, preserving the Y fraction. */
    if(react_rule[i].landing&&mk_react_age[i]>=react_rule[i].landing)PsxReactionHere(i);
    /* reaction_land/land_on_my_back, and sweep3 after its five falling images. */
    if(age==(kind==4?25:react_rule[i].landing?react_rule[i].landing:255))GroundImpact(i);
}
static void PsxReactionPhysics(void){
    for(u8 i=0;i<2;i++)if(!(react_edge[i]&16)){
        if(react_edge[i]&32)PsxCopiedReactionY(i);
        else if(mk_reaction[i]&&react_rule[i].landing&&mk_react_age[i]<react_rule[i].landing){
            s32 y;Read(PsxReactionOffset(i)+(u16)mk_react_age[i]*10+6,&y,4);
            PsxReactionY(i,react_origin[i]+y);
        }
    }
}
SIZE_TUNED("tree-dominator-opts") static void PsxReactionStart(u8 target,u8 kind){
    u8 preserve=kind&128;kind&=127;
restart:;
    s16 height=PsxHeight(target);
    u8 short_=(height<87); /* MKUTIL am_i_short, SCY(0x67). */
    if(kind==5)short_=(height<108);
    if(kind==6||kind==7)short_=(height<=108);
    react_pose[target]=dispatch_pose[target];
    PsxOwnRead(psx_reaction_directories,target,((u16)kind*2+short_)*8,&react_rule[target],8);
    __asm__ __volatile__(".global mk_height_recipe_chosen\nmk_height_recipe_chosen:" ::: "memory");
    if(!react_rule[target].length)return;
    u8 policy=react_rule[target].policy;
    mk_button_mode[target]=0;
    if(preserve||kind==39)NativeMove(target,0);else NativeStop(target);
    s16 y=PsxLift(target);
    u16 fraction=mk_jump_fraction[target]+JumpCarry(target);
    react_origin[target]=(s32)(y>0?0:y)*65536L+fraction;
    PsxReactionY(target,react_origin[target]);
    react_direction[target]=NativeOtherRight(target);react_edge[target]=preserve?(react_edge[target]&12):kind==59?64:0;
    mk_reaction[target]=kind+1;mk_react_age[target]=mk_react_elapsed[target]=mk_air_chain[target]=0;
    if(!preserve&&(policy&RP_RESET_POWER)){native_power[target]=0;mk_no_block[target]=kind==59;mk_unthrowable[target]=kind!=59;}
    mk_action_tick[target]=mk_skill_step[target]=mk_skill_tick[target]=mk_stun[target]=0;
    mk_running[target]=0;
    if(!preserve){
    if(policy&RP_BLOCK){mk_combo_hits[target]=0;mk_react_blocks[target]++;}
    else if(policy&RP_BLOCK_COUNT)mk_react_blocks[target]++;
    else if(policy&RP_HIT_COUNT)mk_combo_hits[target]++;
    }
    if(policy&RP_PROTECTION){
        u8 shift=kind==45&&mk_fighter[target]!=5?2:1;
        if(shift>mk_damage_scale[target])mk_damage_scale[target]=shift;
    }
    if(policy&RP_NO_BLOCK)mk_no_block[target]=1;
    mk_native_jump[target]=0;mk_jump_height[target]=0;
    if(policy&RP_BLOCK){mk_action[target]=0;mk_stance[target]=(CombatKeys(target)&BTN_DOWN)?3:2;mk_guard_stun[target]=react_rule[target].length;}
    else{mk_action[target]=(policy&RP_FALL)||react_rule[target].landing?ACT_FALL:3;mk_stance[target]=mk_guard_stun[target]=0;}
    if(!(policy&RP_SKIP_CORNER)){
        u8 next=PsxCornerCheck(target,kind);
        if(next==254){PsxBlockExit(target);return;}
        if(next!=kind){kind=next;goto restart;}
    }
    if(kind==58){
        /* r_robo_tele also empties the attacker's Run bar. */
        ShakeStart(6,6);mk_stamina[1-target]=0;mk_run_delay[1-target]=40;
    }else if(kind<50){
        u8 n=reaction_shakes[kind>>1];
        n=kind&1?n>>4:n&15;if(n)ShakeStart(n,n);
    }
    PsxReactionMove(target);
}
static void PsxBackToNormal(u8 i){
    ComboReset(i);react_edge[i]=native_power[i]=mk_unthrowable[i]=0;
}
static void PsxReactionClear(u8 i){
    react_edge[i]=mk_reaction[i]=0;mk_action[i]=mk_guard_stun[i]=mk_launch_height[i]=0;
    PsxBackToNormal(i);
    mk_ending_done[i]=1;sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
}
static void PsxReactionFinish(u8 i){NativeIdleEnter(i);PsxReactionClear(i);}
static void PsxBlockExit(u8 i){
    native_walk_saved[i]=react_pose[i];
    u8 state=PsxHeight(i)<87?3:2;
    PsxReactionClear(i);
    mk_stance[i]=state;mk_button_mode[i]=0;mk_movement_step[i]=255;mk_movement_done[i]=1;
}
SIZE_TUNED("no-tree-ter") static void PsxReactionStep(u8 i,u16 keys){
    if(!mk_reaction[i])return;
    u8 kind=mk_reaction[i]-1;
    mk_react_elapsed[i]++;
    if(kind==49&&(react_edge[i]&2)){
        if(PsxAboveUppercut(1-i))return;
        if(mk_damage[i]>=100)PsxReactionStart(i,4);else PsxReactionFinish(i);
        return;
    }
    u8 next=mk_react_age[i]+1;
    if(kind==49&&next>=react_rule[i].length-1)next=react_rule[i].length-2;
    extern s16 mk_prop_y[2];
    if(react_rule[i].landing&&next<react_rule[i].landing&&mk_prop_y[i]>=0){
        if(react_edge[i]&64){
            mk_react_age[i]=next;PsxReactionMove(i);PsxReactionHere(i);PsxReactionFinish(i);return;
        }
        next=react_rule[i].landing;
    }
    if(mk_damage[i]>=100&&react_rule[i].getup&&next>=react_rule[i].getup){mk_ending_done[i]=1;return;}
    if(next==react_rule[i].getup){react_edge[i]&=3;native_power[i]=mk_unthrowable[i]=0;ComboReset(i);}
    if(next>=react_rule[i].length){
        if(kind==59&&mk_prop_y[i]<0){PsxReactionStart(i,128|56);react_edge[i]|=64;return;}
        if(mk_damage[i]>=100&&(kind<14||kind>=32)){PsxReactionStart(i,4);return;}
        if(mk_guard_stun[i]){NativeStop(i);PsxBlockExit(i);}else PsxReactionFinish(i);return;
    }
    mk_react_age[i]=next;
    /* gup2 displays next_anirate before direct JOY_UP/JOY_DOWN. Its last
       image sleeps two fields without direction checks. */
    if(CanControl(i)&&react_rule[i].getup&&next>=react_rule[i].getup&&next<react_rule[i].length-2&&
       (next==react_rule[i].getup||kind!=4)&&((keys&BTN_DOWN)||(kind!=4&&(keys&BTN_UP)))){
        PsxReactionMove(i);PsxGetupExit(i,keys,2|(next==react_rule[i].getup));return;
    }
    if(react_rule[i].policy&RP_BLOCK)mk_guard_stun[i]=react_rule[i].length-next;
    PsxReactionMove(i);
}
/* MKREACT cc_hi/lo_punch, avoid_corner_trap(_b), ken_masters_xfer.
 * The existing stage viewport remains the coordinate conversion boundary. */
static u8 PsxCornerCheck(u8 i,u8 kind){
    u8 other=1-i;
    u8 edge=WallGap(i,attack_facing[i])<83;
    u8 threshold=255,transfer=0;
    if(kind==17){
        u8 moving=edge?other:i;
        NativeMove(moving,((moving==i?attack_facing[i]:!attack_facing[i])?1L:-1L)*0x30000L);return kind;
    }
    if(kind==2||kind==3){
        u8 away=BackHeld(i,CombatKeys(i));
        threshold=(kind==2?6:5)-(away||(!mk_game_mode&&i)?2:0);
        if(mk_react_blocks[i]<threshold)return kind;
        if(!edge)return 50;
        PsxTakeoverStop(other);
        react_edge[other]|=8; /* ccp3 uses takeover_him: PM_REACTING. */
        corner_transfer|=1<<other;return 254; /* block_exit never returns. */
    }else{
        /* Same MKREACT trap thresholds; indexed data avoids repeated kind tests. */
        const u8 *corner_threshold=runtime_rules+MK_RULE_CORNER_THRESHOLD;
        if(kind<58){u8 packed=corner_threshold[kind>>1];threshold=(kind&1)?packed>>4:packed&15;if(threshold==15)threshold=255;}
        if(threshold!=255&&edge&&(react_rule[i].policy&RP_BLOCK?mk_react_blocks[i]:mk_combo_hits[i])>=threshold)transfer=1;
    }
    if(!transfer)return kind;
    corner_transfer|=1<<other;return kind;
}
SIZE_TUNED("no-gcse") static void PsxCornerTransfer(void){
    for(u8 i=0;i<2;i++)if(corner_transfer&(1<<i)){
        special_choice[i]=64; /* Later fastxfer supersedes the switch choice. */
        /* avoid_corner_trap uses bare fastxfer. ccp3 takeover additionally
           sets PM_REACTING, so its special gate must remain locked. */
        /* Keep this a branch: avr-gcc 15.1 compiled the equivalent
           ((mode&128)>>4) here as "bit 4 sets bit 0", losing PM_SPECIAL. */
        u8 edge=4|(react_edge[i]&24);if(NativeInputMode(i)&128)edge|=8;
        react_edge[i]=edge;
        u8 airborne=PsxLift(i);
        react_pending[i]=128+(airborne?13:49)+1;
    }
    corner_transfer=0;
}
static void PsxFreezeStart(u8 i){
    u16 pose=dispatch_pose[i];
    s16 y=PsxLift(i);
    mk_jump_fraction[i]+=JumpCarry(i);
    PsxReactionCancel(i);native_power[i]=0;frozen_pose[i]=pose;
    mk_button_mode[i]=0;NativeStop(i);
    mk_prop_y[i]=y;
    if(mk_jump_height[i])mk_launch_height[i]=mk_jump_height[i];
    mk_native_jump[i]=0;mk_jump_height[i]=mk_guard_stun[i]=mk_running[i]=0;
    mk_stance[i]=mk_skill_step[i]=mk_skill_tick[i]=mk_action_tick[i]=0;
    mk_action[i]=ACT_FROZEN;mk_stun[i]=PSX_FREEZE_FIELDS;
    mk_no_block[i]=1;
    NativeBeside(i,i,3); /* shake2 changes integer X, not facing-relative velocity. */
}
static void PsxFreezeWake(u8 i){
    if(PsxLift(i)){
        PsxReactionStart(i,39);
        /* freeze_wakeup enters flight directly, without reaction_start_chores. */
        mk_combo_hits[i]--;mk_no_block[i]=1;
    }else{
        NativeIdleStop(i);sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
        ComboReset(i);
    }
}
static void PsxFreezeStep(u8 i){
    if(!mk_stun[i])return;
    u8 left=--mk_stun[i];
    if(!left){PsxFreezeWake(i);return;}
    u8 age=PSX_FREEZE_FIELDS-left;
    if(age<60&&age&&age%3==0)NativeBeside(i,i,(age/3)&1?-3:3);
}

/* MKUTIL fastxfer only installs a wakeup. Reaction chores and stop_me run
 * when MKOS next reaches the victim, possibly on the next field. */
static u8 PsxReactionDispatch(u8 i){
    u8 next=react_pending[i];if(!next)return 0;
    react_pending[i]=0;if(next>=254||!(next&128))FaceOther(i);
    if((u8)(next-252)<2){
        u8 noBlock=mk_no_block[i],noFlip=mk_unthrowable[i],face=dispatch_face[i];
        mk_strike_kind[i]=18;StartAction(i,next==253?ACT_RUSH:ACT_THROWN);
        mk_no_block[i]=noBlock;mk_unthrowable[i]=noFlip;attack_facing[i]=face;
    }else if(next>=254){
        u8 blast=next==254;
        if(blast)AudioHit(MK_CLONE_FREEZE_SFX,1-i);
        if(mk_action[i]==ACT_FROZEN){react_pending[1-i]=255;PsxFreezeWake(i);}
        else PsxFreezeStart(i);
        if(blast)freeze_pending=1;
    }else PsxReactionStart(i,((next&127)-1)|(next&128));
    return 1;
}
