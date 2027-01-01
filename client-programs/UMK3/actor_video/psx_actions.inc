/* Native process sleeps flattened into SPI data; movement, contact, camera,
 * native hurt boxes and the compositor stay shared with MortalKombat. */
#include "psx_action_assets.h"
#include "psx_bike_assets.h"
#include "psx_liu_bike_assets.h"
#include "psx_clone_assets.h"
#include "psx_air_slam_assets.h"
#define psx_pair_rules ((const u32 *)(runtime_rules+MK_RULE_PAIR_RULES))
typedef struct __attribute__((packed)){u32 offset;u8 length,landing,flags,animation;} PsxPropRule;
typedef struct __attribute__((packed)){u16 pose;s32 velocity;s16 y;u16 fraction;s16 post_y;u16 post_fraction,collision;} PsxPropFrame;
_Static_assert(sizeof(PsxPropFrame)==16,"Native action record layout");
static PsxPropRule prop_rule[2];
static PsxPropFrame prop_frame[2];
static s16 prop_origin[2];
#define prop_fraction ((u16 *)(walk_cache+252))
static u16 prop_saved[2],air_saved[2];
s16 mk_prop_y[2];
u8 mk_prop_ready[2];
static u8 PsxAirborne(u8 i);
static __attribute__((noinline)) void UnitVector(s32 *d);
SIZE_TUNED("no-ssa-phiopt") static u8 PsxAirKind(u8 i){return (mk_action[i]==ACT_AIR_KICK)+!!jump_dx[i]*2;}
static u8 PsxControlled(u8 i){return PsxAirCast(i)||mk_action[i]==ACT_RUSH||(AirAttack(i)&&mk_skill_step[i]==1);}
static u8 PsxAirEnd(u8 i){u8 k=PsxAirKind(i);return 15+((k^(k>>1))&1);}
static u8 PsxAirAnimation(u8 i){u8 k=PsxAirKind(i);return k&1?23+(k&2):24;}
static void PsxPropLoad(u8 i,u8 kind){
    u8 sonya=PsxPairedAction(i);
    if(sonya==17)kind=PsxOwnSlot(i);
    Read((PsxAirCast(i)?PSX_AIR_CAST_RULES:sonya>=18?PSX_AIR_SLAM_FLIGHT_RULES+(u16)PsxOwnSlot(i)*512:sonya>=13&&sonya!=14?psx_pair_rules[sonya-13]:PsxOwnAddress(PsxOwnSlot(i),sonya==14?PSX_OWN_PAIRED:PSX_OWN_PROPS))+(u16)kind*8,&prop_rule[i],8);
    mk_prop_ready[i]=1;
}
static void PsxFlightOrigin(u8 i){
    prop_origin[i]=PsxLift(i);
    mk_jump_fraction[i]+=JumpCarry(i);
    prop_fraction[i]=mk_jump_fraction[i];
}
/* MKPROP prop_do_robo_tele: programs 0 fall, 1 rise, 2 blocked rise. */
static __attribute__((noinline)) u8 PsxTeleport(u8 i){return FighterHas(i,FT_TELEPORT_PUNCH)&&mk_action[i]==ACT_RUSH&&mk_strike_kind[i]<12;}
/* Smoke's stat_do_inviso: rush kind 12 runs his PSX_INVISO_PROGRAM. */
static __attribute__((noinline)) u8 PsxInviso(u8 i){return mk_action[i]==ACT_RUSH&&mk_strike_kind[i]==12;}
SIZE_TUNED("no-gcse") static void PsxPropStart(u8 i){
    if(PsxRoboGrab(i)){
        mk_prop_y[i]=prop_origin[i];mk_jump_fraction[i]=prop_fraction[i];
        prop_frame[i].velocity=0;mk_skill_step[i]=6;mk_prop_ready[i]=1;
        prop_rule[i].flags=66;prop_rule[i].landing=255;
        return;
    }
    u8 kind=0;
    if(PsxAirCast(i))kind=!prop_origin[i];
    else if(FighterHas(i,FT_RANGED_FLIGHT)&&PsxPairedAction(i)<13){
        u16 d=PsxDistance();
        d=d<16?0:(d-16)/8;kind=d>30?30:d;
    }
    /* Bit 1 marks an invisibility program; its finish toggles bit 0. */
    u8 inviso=PsxInviso(i);
    mk_invisible[i]=(mk_invisible[i]&1)|inviso<<1;
    if(inviso)kind=PSX_INVISO_PROGRAM;
    if(!PsxAirCast(i)&&PsxPairedAction(i)<16&&!FighterHas(i,FT_TELEPORT_PUNCH)){prop_origin[i]=0;prop_fraction[i]=mk_jump_fraction[i];}
    PsxPropLoad(i,kind);
}
SIZE_TUNED("no-tree-forwprop") static void PsxPropY(u8 i,s16 y,u16 low){
    u32 fraction=(u32)prop_fraction[i]+low;
    mk_jump_fraction[i]=fraction;
    mk_prop_y[i]=y+prop_origin[i]+(fraction>>16);
    if(mk_prop_ready[i]&128)mk_prop_y[i]=0;
    mk_jump_height[i]=PsxDrawHeight(mk_prop_y[i]);mk_launch_height[i]=0;
}
SIZE_TUNED("no-code-hoisting") static void PsxPropRead(u8 i){
    /* FighterPose advances the next wake tick before global physics. Retain
       this record's ground_player state, not that next tick's state. */
    mk_prop_ready[i]=1|((prop_rule[i].landing&&mk_action_tick[i]>=prop_rule[i].landing)?128:0);
    Read(prop_rule[i].offset+(u16)mk_action_tick[i]*16,&prop_frame[i],16);
    if((prop_frame[i].collision&0xc000)&&prop_origin[i]>0)prop_origin[i]=0;
    PsxPropY(i,prop_frame[i].y,prop_frame[i].fraction);
    /* Collision IDs occupy bits0..11. Bicycle records also carry native
       sans_repell3 (12), M_NOCOL (13) and an instantaneous root/face event
       (14). Bit15 retains the shared live vertical-velocity test. */
    u8 sonya=PsxPairedAction(i);
    u16 event=prop_frame[i].collision;
    if(sonya==13)native_power[i]=(event>>13)&1;
    if(event&0x1000)mk_no_repell=3;
    if(sonya==13||sonya==14){
        if(event&0x4000){
            if(event&0x2000)FaceOther(i);
            else{u8 dx=sonya==14?72:32;MoveForward(i,dx);}
        }
        if(sonya==13&&mk_action_tick[i]==6&&!mk_skill_step[i])mk_skill_step[i]=NativeOtherRight(i)?1:3;
    }
}
static u8 PsxNoCol(u8 i){return native_power[i]&1;}
static void PsxCopiedReactionY(u8 i){
    /* Capture position before updating the actual vertical speed. Body-slam
       copies retain recipient gravity; bicycle copies explicitly set it zero. */
    s32 y=PsxFullY(i),velocity=prop_frame[i].velocity;
    if(react_edge[i]&32){velocity+=prop_frame[i].post_fraction;prop_frame[i].velocity=velocity;}
    PsxReactionY(i,y+velocity);
}
SIZE_TUNED("tree-tail-merge") static void PsxPropVelocity(u8 i){
    u8 face=attack_facing[i];
    if((prop_rule[i].flags&32)&&mk_skill_step[i])face=mk_skill_step[i]>>1;
    s32 velocity=mk_skill_step[i]==2&&(prop_rule[i].flags&16)?0:prop_frame[i].velocity;
    NativeMove(i,face?-velocity:velocity);
}
static void PsxPropPhysics(void){
    for(u8 i=0;i<2;i++)if(PsxControlled(i)&&!(react_edge[i]&16)){
        if(PsxRoboGrab(i)){
            if(mk_strike_kind[i]==21)prop_frame[i].velocity+=0x6ccc;
            prop_frame[i].collision=(prop_frame[i].collision&0x7fff)|(prop_frame[i].velocity?0x8000:0);
            PsxCopiedReactionY(i);
        }else PsxPropY(i,prop_frame[i].post_y,prop_frame[i].post_fraction);
    }
}
/* MKPROP prop_do_robo_air_grab. Input sees PC_ROBO_AIR only after
   the initial three sleeps. Six close pursuit wakes precede the cancel;
   integer-root steering divides before multiplying, as in the PS1 code. */
static __attribute__((noinline)) void CyraxGrabStep(u8 i){
    u8 age=mk_action_tick[i],kind=mk_strike_kind[i],frame=3;
    if(kind==20){
        if(age>=3)mk_prop_ready[i]|=64;
        if(age>=4){
            s32 d[2]={(s32)(PsxRootX(1-i)-PsxRootX(i))*65536L,(s32)(PsxRootY(1-i)-PsxRootY(i))*65536L};
            UnitVector(d);
            NativeMove(i,d[0]*12);prop_frame[i].velocity=d[1]*12;
            if(!PsxAirborne(1-i)||(PsxDistance()<=55&&!--mk_skill_step[i])){
                mk_strike_kind[i]=21;mk_action_tick[i]=age=0;mk_prop_ready[i]=1;
                if(mk_prop_y[i]>0)mk_prop_y[i]=0;
            }
        }
        if(mk_strike_kind[i]==20){frame=age/4;if(frame>2)frame=2;}
    }
    Read(PSX_ROBO_GRAB_FRAMES+frame*2,&prop_frame[i].pose,2);
    prop_frame[i].collision=prop_frame[i].pose|(prop_frame[i].velocity?0x8000:0);
    if(frame==3&&age)prop_frame[i].pose|=0x2000;
}
SIZE_TUNED("no-tree-forwprop") static __attribute__((noinline)) void PsxTeleportRise(u8 i){
    /* match_me_with_him takes his facing too, so the 51 pixels (less one
       sixteenth of his speed) are behind his back. */
    u8 t=1-i;s16 dx=((s16)(object_velocity[t]>>8)>>4)-51;
    if(dispatch_face[t])dx=-dx;
    NativeBeside(i,t,dx);
    FaceOther(i);
    mk_skill_step[i]=1;mk_action_tick[i]=0;
    prop_origin[i]=0;prop_fraction[i]=mk_jump_fraction[t];
    PsxPropLoad(i,1);PsxPropRead(i);
}
/* MKPROP teleport_next_to, once Cyrax's explode pictures are gone: 67
   pixels behind the opponent, or in front of him near a screen edge. */
static __attribute__((noinline)) void CyraxNextTo(u8 i){
    u8 t=1-i;s16 dx=NearWall(t,103)?67:-67;
    if(dispatch_face[t])dx=-dx;
    NativeBeside(i,t,dx);
    FaceOther(i);
}
static void PsxPropFinish(u8 i){
    u8 v=mk_invisible[i];mk_invisible[i]=(v^v>>1)&1;
    if(prop_rule[i].flags&8){mk_stamina[i]=0;mk_run_delay[i]=40;}
    NativeIdleEnter(i);
    mk_action[i]=mk_prop_ready[i]=mk_jump_height[i]=0;
    mk_prop_y[i]=0;sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
}
static void PsxPropStep(u8 i){
    if(!PsxControlled(i))return;
    if(!mk_prop_ready[i])PsxPropStart(i);
    if(PsxRoboGrab(i)){CyraxGrabStep(i);goto landing;}
    u8 waiting=!!(prop_frame[i].pose&0x4000);
    if(prop_rule[i].landing&&mk_action_tick[i]==prop_rule[i].landing){prop_origin[i]=0;prop_fraction[i]=mk_jump_fraction[i];}
    PsxPropRead(i);
    if(PsxTeleport(i)&&!mk_skill_step[i]&&mk_prop_y[i]>=PSX_TELEPORT_DEPTH)PsxTeleportRise(i);
    if(FighterHas(i,FT_TELEPORT_BEHIND)&&mk_action[i]==ACT_RUSH&&!mk_strike_kind[i]&&mk_action_tick[i]==7)CyraxNextTo(i); /* Not as a paired victim. */
    if(prop_frame[i].pose&0x4000){
        NativeMove(i,0);
        if(!waiting||((mk_launch_height[1-i]||mk_jump_height[1-i])&&mk_action[1-i]!=ACT_FROZEN))return;
        mk_action_tick[i]++;PsxPropRead(i);
    }
    PsxPropVelocity(i);
    if((prop_frame[i].pose&0x9000)==0x8000){PsxPropFinish(i);return;}
landing:
    if((prop_frame[i].pose&0x2000)&&mk_prop_y[i]>=0&&((prop_rule[i].flags&64)||mk_action_tick[i]<prop_rule[i].landing)){
        if(prop_rule[i].flags&128){AirSlamLand(i);return;}
        /* Dynamic landing controllers enter now; fixed programs retain their native tail. */
        if((prop_rule[i].flags&70)>64)prop_rule[i].landing=mk_action_tick[i];
        else if(prop_rule[i].flags&64)prop_frame[i].pose|=0x8000;
        else{mk_action_tick[i]=prop_rule[i].landing;prop_origin[i]=0;prop_fraction[i]=mk_jump_fraction[i];PsxPropRead(i);PsxPropVelocity(i);}
    }
    if((prop_rule[i].flags&6)&&mk_action_tick[i]>=prop_rule[i].landing){
        /* MKSTAT allow_moves: reuse the existing six/three-field landing
           controller instead of locking inputs through the SPI tail. */
        AudioEffect(MK_FOOTSTEP_BASE+2);
        u8 angle=prop_rule[i].flags&4;
        PsxPropFinish(i);mk_native_jump[i]=1;mk_native_y[i]=mk_stance[i]=0;
        mk_jump_fields[i]=mk_movement_step[i]=40;jump_dx[i]=!!angle;
        if(angle)FaceOther(i);
    }
}
static u8 PsxActionActive(u8 i){
    if(PsxBike(i)&&!mk_action[1-i]&&(mk_stance[1-i]==1||mk_stance[1-i]==3))return 0;
    if(PsxControlled(i))return !!(prop_frame[i].pose&0x1000);
    u8 age=mk_action_tick[i];return age>=PSX_AIR_START&&age<=PsxAirEnd(i);
}
static void PsxActionContact(u8 i,u8 action,u8 blocked){
    if(mk_action[i]!=action)return; /* Only this active action owns the contact branch. */
    if(action==ACT_AIR_KICK&&jump_dx[i])mk_front_player=i; /* MKSTAT do_flip_kick, on contact. */
    if(PsxTeleport(i)){
        /* The punch flies on through a hit; a block only hangs longer. */
        if(blocked&&mk_action_tick[i]<=PSX_TELEPORT_ABOVE){PsxPropLoad(i,2);PsxPropRead(i);}
        return;
    }
    prop_saved[i]=PsxPictureAt(i,1).faceid&0x7fff;
    if(PsxPairedAction(i)>=13){PairedContact(i,blocked);return;}
    u8 slot=PsxOwnSlot(i);
    u8 kind;
    if(action==ACT_RUSH){
        if(FighterHas(i,FT_ROLL_RUSH)){
            mk_skill_tick[i]=(mk_action_tick[i]+1)/3;
            /* flight_call's away_x_vel uses the opponent's current full
               position, independently of the rolling object's facing. */
            mk_skill_step[i]=NativeOtherRight(i)?1:3;
        }
        prop_origin[i]=mk_prop_y[i];
        if(prop_origin[i]>0)prop_origin[i]=0; /* flight_call clamps underground starts. */
        kind=PsxOwnAddress(slot,blocked?PSX_OWN_PROPS+2:PSX_OWN_PROPS+1);
    }else{
        PsxFlightOrigin(i);
        mk_native_jump[i]=0;
        kind=PsxOwnAddress(slot,PSX_OWN_PROPS+3+PsxAirKind(i));
        mk_skill_step[i]=1;
        mk_skill_tick[i]=blocked;mk_combo_buttons[i]=0;
    }
    prop_fraction[i]=mk_jump_fraction[i];
    mk_action_tick[i]=0;PsxPropLoad(i,kind);PsxPropRead(i);PsxPropVelocity(i);
}
static u16 PsxActionAdvance(u8 i){
    if(PsxControlled(i)){
        if(prop_frame[i].pose&0x8000){PsxPropFinish(i);return 0;}
        /* The native pursuit loop has no time limit. Keep its final lunge
           picture and PC sleep when the shared byte clock reaches255. */
        if(!(prop_frame[i].pose&0x4000)&&!(mk_strike_kind[i]==20&&mk_action_tick[i]==255))mk_action_tick[i]++;
    }else mk_action_tick[i]++;
    return 0;
}
static u16 PsxAirFrame(u8 i,u8 age){
    if(!age)return air_saved[i];
    u8 count=PSX_AIR_COUNT,end=PsxAirEnd(i),frame;
    if(age<=end){frame=(age-1)/3;if(frame>=count)frame=count-1;}
    else{
        u8 first=1+3*((end-1)/3+1);
        if(age<first)frame=count-1;
        else{frame=count+(age-first)/3;if(frame>count+1)frame=count+1;}
    }
    u16 pose;PsxOwnRead(psx_air_frames,i,(u16)PsxAirKind(i)*(PSX_AIR_COUNT+2)*2+(u16)frame*2,&pose,2);return pose;
}
