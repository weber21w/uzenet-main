#include "primalrage_launch_assets.h"
typedef struct __attribute__((packed)){SuperFrame frame;int16_t dx,dy;} PrimalTimeoutFrame;
typedef char PrimalTimeoutFrameFits[sizeof(PrimalTimeoutFrame)==9&&112+sizeof(PrimalTimeoutFrame)<COMBAT_TICK_OFFSET?1:-1];
#define primal_timeout_frame ((PrimalTimeoutFrame *)(walk_cache+112))
static __attribute__((noinline)) void PrimalTimeoutFrameRead(uint8_t i,uint8_t age){
    AudioRead(PRIMAL_TIMEOUT_FLIGHT_BASE+((uint16_t)FighterIdentity(i)*17+age)*9,primal_timeout_frame,9);
}
/* Native Q6 motion and body separation. Foreground only. The dormant PR
 * AirMotion fields retain fractions/flight state and already roll back. */
#include "primalrage_motion_assets.h"
typedef struct __attribute__((packed)){int16_t dx;uint8_t flags,loop;int16_t dy,vy;} PrimalMotionRecord;
#define primal_motion ((PrimalMotionRecord *)(walk_cache+88))
typedef char PrimalMotionReuseLayout[sizeof(PrimalMotionRecord)==8&&offsetof(PrimalMotionRecord,dy)==4&&offsetof(PrimalMotionRecord,vy)==6?1:-1];
static const uint16_t primal_radii[7] FLASH=PRIMAL_PUSH_RADII;
static const int16_t primal_air_floors[7] FLASH=PRIMAL_AIR_FLOORS;
static const int16_t primal_land_floors[7] FLASH=PRIMAL_LAND_FLOORS;
typedef char PrimalCenterByteOffsetFits[PRIMAL_POSE_CAPACITY*2UL<65536UL?1:-1];
typedef char PrimalLoadedCentersFitBank[((PRIMAL_CENTER_DIRECTORY&65535UL)+3936UL*2)<=65536UL?1:-1];
static uint16_t PrimalFrameCenter(uint8_t i,SuperFrame frame){
    /* Foreground-only result at154..155, after the21-byte normal field
     * and before RootY provenance157 and normal-start center158. */
    uint16_t pose=PrimalPoseIndex(i,frame.pose,frame.flags);
    AudioRead(((PRIMAL_CENTER_DIRECTORY&0xffff0000UL)|(uint16_t)((uint16_t)PRIMAL_CENTER_DIRECTORY+(uint16_t)(pose*2))),walk_cache+154,2);return *(uint16_t *)(walk_cache+154);
}
static uint16_t PrimalCurrentCenter(uint8_t i){return PrimalFrameCenter(i,SequenceCurrent(i));}
static void PrimalMotionRead(uint8_t i,SuperFrame frame,uint8_t move){
    SequenceRead(i,GAME_SLOT(selected_fighters,i).combat+PrimalCombatIndex(frame,move)*31+4,primal_motion,sizeof *primal_motion);
}
static int16_t PrimalFrameDX(uint8_t i,SuperFrame frame,uint8_t move){
    PrimalMotionRead(i,frame,move);return primal_motion->dx;
}
static __attribute__((noinline,noclone,section(".primal_pre_lut_code"))) int16_t PrimalDelta(uint8_t i,int16_t dx){
    int16_t value=GAME_SLOT(game.air,i).fraction+dx,whole=value/160,remainder=value%160;
    if(remainder<0){remainder+=160;whole--;}
    GAME_SLOT(game.air,i).fraction=remainder;return whole;
}
PRIMAL_PHASE_OPT static __attribute__((noinline,noclone,section(".primal_pre_lut_code"))) int16_t PrimalRounded(int32_t n){
    uint8_t negative=n<0;uint32_t magnitude=n;
    if(negative)magnitude=0UL-magnitude;
    uint16_t q=magnitude/160,r=magnitude%160;if(r>80||(r==80&&(q&1)))q++;
    return negative?-(int16_t)q:q;
}
static uint8_t PrimalNativeFlight(uint8_t i){
    uint8_t state=GAME_SLOT(game.fighter,i).state,script=GAME_SLOT(game.reaction,i).script;
    return ((state==G_FALL||state==G_KO)&&script>=154&&script<=156)||(state==G_RISE&&script==75);
}
/* Foreground-only scratch: provenance of the immediately preceding RootY.
 * 0=native ground height, 1=legacy projection, 4=zero-lift fallback.
 * Sprite decoding uses this range only outside game simulation. */
#define PRIMAL_Y_MODE (walk_cache[157])
static int32_t PrimalRootY(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t mode=1;
    if(round_timeout==5&&i){goto reaction_height;}
    if(PrimalNormalOwned(i)){mode=0;goto reaction_height;}
    if(f->state==G_PRIMAL_FINISHER){goto reaction_height;}
    if(f->state==G_PRIMAL_REACTION&&(primal_replay[i]&32)){
        uint8_t state=GAME_SLOT(command_motion,i).horn[0]&127;
        if(state==G_FALL||state==G_KO){goto reaction_height;}
        if(PrimalJumpMove(GAME_SLOT(command_motion,i).horn[2])){goto air_height;}
    }
    if(PrimalNativeFlight(i)){goto reaction_height;}
    if(f->state==G_SUPER&&PrimalJumpMove(sequence_move[i])&&GAME_SLOT(game.air,i).landing){goto air_height;}
    PRIMAL_Y_MODE=f->lift?1:4;return (int32_t)f->lift*160;
reaction_height:PRIMAL_Y_MODE=mode;return GAME_SLOT(game.reaction,i).height;
air_height:PRIMAL_Y_MODE=mode;return GAME_SLOT(game.air,i).height;
}
int16_t GamePrimalRootLift(uint8_t i){return PrimalRounded(PrimalRootY(i));}
static uint8_t PrimalBodyFlags(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t move=sequence_move[i];
    if(f->state==G_FALL||f->state==G_KO||f->state==G_DOWNED||f->state==G_RISE)move=GAME_SLOT(game.reaction,i).script;
    PrimalMotionRead(i,SequenceCurrent(i),move);
    uint8_t flags=primal_motion->flags;
    if(f->state==G_PRIMAL_REACTION&&(primal_replay[i]&32))flags&=~2;
    return flags|(f->state==G_WALK&&sequence_move[i]==1?2:0);
}
/* Use the immediately preceding RootY provenance with the supplied pivot.
 * Flags are caller-owned, avoiding another SPI read in the push loop. */
static __attribute__((noinline,noclone)) int32_t PrimalBodyY(uint8_t i,uint16_t center,uint8_t flags){
    int32_t height=PrimalRootY(i);
    return height+(int16_t)(int8_t)(PRIMAL_Y_MODE&(flags|1)?center>>8:0)*64;
}
static uint8_t PrimalAirborne(uint8_t i){
    if(PrimalNormalOwned(i))return 0;
    Fighter *f=&GAME_SLOT(game.fighter,i);
    if((f->state==G_FALL||f->state==G_KO)&&GAME_SLOT(game.reaction,i).script>=154)return GAME_SLOT(game.reaction,i).script!=156;
    if(f->state==G_RISE||f->state==G_DOWNED)return 0;
    if(f->state==G_SUPER||f->state==G_PRIMAL_REACTION)return !!(GAME_SLOT(super_combat,i).shape.boxes[1].half_width&4)||f->lift>0;
    return f->lift>0;
}
static void PrimalRecenter(uint8_t i,uint16_t before);
/* SPI owns the next-field links; physical motion remains in the native
 * record. Release paths retain every braking/return picture and no body DX. */
static int8_t PrimalWalk(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t move=sequence_move[i];
    if(f->age){
        SuperFrame current=SequenceFrameAt(i,move,f->age);
        if(move<28&&!(current.flags&1)&&!(round_subsecond&1))return 0;
        f->age=(uint8_t)current.dx;
    }else f->age=1;
    if(!f->age)State(f,G_IDLE);
    int16_t dx=0;
    if(move<28){
        SuperFrame frame=SequenceFrameAt(i,move,f->age);
        dx=PrimalFrameDX(i,frame,move);
    }
    PrimalRecenter(i,walk_cache[158]);return PrimalDelta(i,f->face?-dx:dx);
}

static int32_t PrimalBodyX(uint8_t i,uint16_t center){
    int8_t x=center;return (int32_t)(GAME_SLOT(game.fighter,i).x-184)*160+GAME_SLOT(game.air,i).fraction+(int16_t)(GAME_SLOT(game.fighter,i).face?x:-x)*64;
}
static void PrimalShift(uint8_t i,int16_t dx){GAME_SLOT(game.fighter,i).x+=PrimalDelta(i,dx);}
/* Exact signed32 chunk selection from the verified foreground C routine.
 * Explicit relative calls break the linker's conservative alignment cycle:
 * all three Shift edges must fit R_AVR_13_PCREL or linking fails. The final
 * sibling jump restores every callee-saved register before entering Shift.
 * IRQs remain enabled; no I/O or stack-pointer register is written. */
static __attribute__((naked,noinline,noclone,section(".primal_pre_lut_code"))) void PrimalLongShift(uint8_t i,int32_t dx){
    __asm__(
        "push r12\n\tpush r13\n\tpush r14\n\tpush r15\n\tpush r28\n\tmov r28,r24\n\tmovw r12,r20\n\tmovw r14,r22\n\t"
        "ldi r25,1\n\tcp r12,r25\n\tldi r25,125\n\tcpc r13,r25\n\tcpc r14,__zero_reg__\n\tcpc r15,__zero_reg__\n\tbrlt 1f\n\t"
        "ldi r22,0\n\tldi r23,125\n\trcall PrimalShift\n\tldi r25,125\n\tsub r13,r25\n\tsbc r14,__zero_reg__\n\tsbc r15,__zero_reg__\n\trjmp 2f\n"
        "1: cp r12,__zero_reg__\n\tldi r25,131\n\tcpc r13,r25\n\tldi r25,255\n\tcpc r14,r25\n\tcpc r15,r25\n\tbrge 2f\n\t"
        "ldi r22,0\n\tldi r23,131\n\trcall PrimalShift\n\tldi r25,125\n\tadd r13,r25\n\tadc r14,__zero_reg__\n\tadc r15,__zero_reg__\n"
        "2: movw r22,r12\n\tmov r24,r28\n\tpop r28\n\tpop r15\n\tpop r14\n\tpop r13\n\tpop r12\n\trjmp PrimalShift");
}


/* Both callers use internal actor slots and complete32-bit body roots.
 * Even the entire signed16 draw-X domain stays well within signed32 here. */
static __attribute__((noinline,noclone)) int32_t PrimalBodyGap(uint8_t i,uint16_t center){
    register int32_t distance __asm__("r12")=PrimalBodyX(i,center);
    int32_t other=PrimalBodyX(i^1,PrimalCurrentCenter(i^1));
    /* Update the saved left operand directly, avoiding two redundant word
     * copies. Body-root bounds keep the exact difference in signed32. */
    __asm__("sub %A0,%A1\n\tsbc %B0,%B1\n\tsbc %C0,%C1\n\tsbc %D0,%D1"
            : "+&r"(distance) : "r"(other) : "cc");
    return distance;
}
/* $25f4a turns around body centers, then rebases the sprite root so the
 * reflected pose leaves its physical center at exactly the same position. */
static __attribute__((noinline)) void PrimalTurn(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint16_t center=PrimalCurrentCenter(i);
    uint8_t face=PrimalBodyGap(i,center)>=0;
    if(face!=f->face){
        int16_t shift=(int16_t)(int8_t)center*128;
        PrimalShift(i,f->face?shift:-shift);f->face=face;
    }
    walk_cache[158]=(uint8_t)center; /* Foreground actor step owns this byte. */
}

/* The PR command parser does not use SFA2's DP/QCB/super motion slots.
 * Keep native movement anchors and camera there so rollback stays complete. */
static int16_t PrimalAnchor(const OriginalMotion *p){return (uint16_t)p->step|((uint16_t)p->timer<<8);}
static void PrimalAnchorSet(OriginalMotion *p,int16_t x){p->step=x;p->timer=(uint16_t)x>>8;}
static void PrimalResetMotion(void){
    game.fighter[0].x=145;game.fighter[1].x=222;
    game.air[0].fraction=96;game.air[1].fraction=64;
    for(uint8_t i=0;i<2;i++){
        int16_t x=i?6144:-6144;
        PrimalAnchorSet(&GAME_SLOT(game.motion,i).dp,x);PrimalAnchorSet(&GAME_SLOT(game.qcb,i),x);
    }
    memset(super_motion,0,sizeof super_motion);
}
static void PrimalMotionBegin(void){for(uint8_t i=0;i<2;i++)GAME_SLOT(game.qcb,i)=GAME_SLOT(game.motion,i).dp;}
static __attribute__((noinline,noclone,const)) int32_t PrimalCameraDelta(int16_t anchor,int16_t camera){
    int32_t x=(int32_t)anchor-camera;
    return x< -6144?x+6144:x>6144?x-6144:0;
}
static void PrimalSceneEnd(uint8_t flags0,uint8_t flags1){
    for(uint8_t i=0;i<2;i++)if((i?flags1:flags0)&16)
        PrimalAnchorSet(&GAME_SLOT(game.motion,i).dp,PrimalBodyX(i,PrimalCurrentCenter(i)));
    int16_t a=PrimalAnchor(&game.motion[0].dp),b=PrimalAnchor(&game.motion[1].dp);
    uint8_t left=a>b;int16_t lo=left?b:a,hi=left?a:b;
    if((uint16_t)((uint16_t)hi-(uint16_t)lo)>20480){
        for(uint8_t i=0;i<2;i++){
            int16_t x=PrimalAnchor(&GAME_SLOT(game.motion,i).dp),previous=PrimalAnchor(&GAME_SLOT(game.qcb,i));
            if(i==left?x<previous:x>previous){PrimalLongShift(i,(int32_t)previous-x);PrimalAnchorSet(&GAME_SLOT(game.motion,i).dp,previous);}
        }
        a=PrimalAnchor(&game.motion[0].dp);b=PrimalAnchor(&game.motion[1].dp);
        lo=a<b?a:b;hi=a>b?a:b;
    }
    int16_t camera=PrimalAnchor(&super_motion[0][0]);
    int32_t first_shift=PrimalCameraDelta(a,camera),second_shift=PrimalCameraDelta(b,camera);
    camera+=(uint16_t)((uint16_t)hi-(uint16_t)lo)>12288?(first_shift+second_shift)/2:first_shift?first_shift:second_shift;
    if(camera< -23808)camera=-23808;if(camera>23808)camera=23808;
    PrimalAnchorSet(&super_motion[0][0],camera);
}
int16_t GamePrimalCamera(void){
    int16_t camera=PrimalRounded((int32_t)PrimalAnchor(&super_motion[0][0])+19200);
    return camera;
}
typedef struct __attribute__((packed)){uint16_t centers[2];uint8_t flags[2];int16_t x[2];int32_t y[2];uint16_t radius;int16_t step[2];} PrimalPushScratch;
#define primal_push ((PrimalPushScratch *)(walk_cache+96))
PRIMAL_PHASE_OPT static __attribute__((noinline)) void PrimalPushBodies(void){
    PrimalPushScratch *p=primal_push;p->radius=0;
    for(uint8_t i=0;i<2;i++){
        if(game.special_push[i]){
        uint8_t state=GAME_SLOT(game.fighter,i).state;
        if(state==G_HIT||state==G_BLOCK||state==G_CROUCH_BLOCK){int8_t push=game.special_push[i];game.special_push[i]=push+(push<0?1:-1);PrimalShift(i,(int16_t)push*10);}
        else game.special_push[i]=0;
        }
        p->centers[i]=PrimalCurrentCenter(i);p->flags[i]=PrimalBodyFlags(i);
        p->step[i]=GAME_SLOT(game.fighter,i).face?-primal_motion->vy:primal_motion->vy;
        int32_t x=PrimalBodyX(i,p->centers[i]);p->y[i]=PrimalBodyY(i,p->centers[i],p->flags[i]);
        if(x<-31744){PrimalShift(i,-31744-x);x=-31744;p->flags[i]|=16;}
        if(x>31744){PrimalShift(i,31744-x);x=31744;p->flags[i]|=16;}
        p->x[i]=x;
        uint16_t r=WORD(primal_radii[FighterIdentity(i)]);if(p->flags[i]&4)r>>=1;p->radius+=r;
    }
    if(PrimalLinked(0)||PrimalLinked(1)||(p->flags[0]|p->flags[1])&1)goto finish;
    uint16_t dx=p->x[1]>=p->x[0]?(uint16_t)p->x[1]-(uint16_t)p->x[0]:(uint16_t)p->x[0]-(uint16_t)p->x[1];
    int32_t dy=p->y[1]-p->y[0];if(dy<0)dy=-dy;
    if(dx>p->radius||dy>p->radius)goto finish;
    uint16_t small=dx<dy?dx:dy,large=dx>dy?dx:dy;
    uint16_t distance=large+(small>>2)+(small>>3);
    if(!distance||distance>=p->radius)goto finish;
    uint16_t penetration=p->radius-distance;
    uint8_t first=(p->flags[0]&2)&&!(p->flags[1]&2);
    for(uint8_t j=0;j<2;j++){
        uint8_t i=j^first,other=i^1;if(p->flags[i]&8)continue;
        p->flags[i]|=16;p->flags[other]|=16;
        if(p->flags[other]&2){PrimalShift(i,p->step[other]);p->x[i]+=p->step[other];continue;}
        int16_t amount=penetration/2;
        if(p->x[i]<p->x[other])amount=-amount;
        if(!(p->flags[other]&2)&&((int32_t)p->x[i]+amount<=-31744||(int32_t)p->x[i]+amount>=31744)){
            PrimalShift(other,-amount);p->x[other]-=amount;p->flags[other]|=16;
        }else{PrimalShift(i,amount);p->x[i]+=amount;p->flags[i]|=16;}
        if((p->flags[i]&4)&&!(GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION&&(primal_replay[i]&32))){
            int16_t *vx=PrimalNativeFlight(i)?&GAME_SLOT(game.reaction,i).vx:&GAME_SLOT(game.air,i).vx;
            if((p->x[i]<p->x[other]&&*vx<=0)||(p->x[i]>=p->x[other]&&*vx>=0))*vx=0;
        }
    }
finish:
    PrimalSceneEnd(p->flags[0],p->flags[1]);
}
#undef primal_push
/* Rebase a displayed pose around its supplied physical body point. */
static __attribute__((noinline)) uint16_t PrimalFlightRebase(uint8_t i,uint16_t before,SuperFrame frame){
    uint16_t center=PrimalFrameCenter(i,frame);
    int16_t shift=((int16_t)(int8_t)before-(int8_t)center)*64;
    PrimalShift(i,GAME_SLOT(game.fighter,i).face?shift:-shift);
    GAME_SLOT(game.reaction,i).height+=((int16_t)(int8_t)(before>>8)-(int8_t)(center>>8))*64;
    return center;
}
static void PrimalAirPose(uint8_t i,SuperFrame frame){
    GAME_SLOT(super_frame,i)=frame;
    int16_t lift=PrimalRounded(GAME_SLOT(game.reaction,i).height);GAME_SLOT(game.fighter,i).lift=PrimalClampLift(lift,255);
}
static uint16_t PrimalFlightRebase(uint8_t i,uint16_t before,SuperFrame frame);
static void PrimalRiseAdvance(uint8_t i,uint16_t before){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    SuperFrame frame=SequenceFrameAt(i,75,++f->age);PrimalMotionRead(i,frame,75);
    if(round_timeout==2){
        PrimalFlightRebase(i,before,frame);
        int16_t dy=0;
        if(FighterIdentity(i)==1)AudioRead(PRIMAL_TIMEOUT_TALON_GETUP_DY+(uint16_t)(f->age-1)*2,&dy,2);
        r->height+=dy;
    }else r->height=primal_motion->dy;
    PrimalShift(i,f->face?primal_motion->dx:-primal_motion->dx);
    int16_t lift=PrimalRounded(r->height);f->lift=PrimalClampLift(lift,255);
}
static __attribute__((noinline)) void PrimalAirAdvance(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    uint16_t old_center=PrimalCurrentCenter(i);
    int16_t floor=WORD(primal_air_floors[FighterIdentity(i)]);
    if(r->script==154&&r->vy<0){
        /* Native14BD0 narrows before division. Magnitude is unsigned
         * so the -32768 boundary is retained; abs(trunc(x/64))=abs(x)/64.
         * At most512 pixels: h*128/400 equals h*8/25 without a 32-bit divide. */
        uint16_t height=(uint16_t)(r->height+(int16_t)(int8_t)(old_center>>8)*64-floor);
        if(height&0x8000)height=0-height;
        height>>=6;r->fraction=((uint32_t)height*20972)>>16; /* Exact for native narrowed magnitude0..512. */r->script=155;f->age=0;
    }else if(r->script==155&&r->height+(int16_t)(int8_t)(old_center>>8)*64<=floor){
        r->script=156;f->age=0;r->vy=r->fraction=0;
        SuperFrame next=SequenceFrameAt(i,156,1);uint16_t center=PrimalFlightRebase(i,old_center,next);
        r->height=(int16_t)WORD(primal_land_floors[FighterIdentity(i)])-(int16_t)(int8_t)(center>>8)*64;
        game_sfx[i]=SFX_LAND;
        old_center=center;
    }
    if(r->script==156&&f->age>=SequenceProfileAt(i,156).count){
        if(!f->hp||(round_timeout==2&&f->hp<=GAME_SLOT(game.fighter,i^1).hp)){r->phase=5;return;}
        State(f,G_RISE);r->script=75;r->phase=0;PrimalDamageStatusBegin(i);
        PrimalRiseAdvance(i,old_center);
        return;
    }
    uint8_t forced_rising=round_timeout==2&&r->script==154;
    SuperFrame frame;
    if(forced_rising){PrimalTimeoutFrameRead(i,++f->age);frame=primal_timeout_frame->frame;}
    else{
        uint16_t count=SequenceProfileAt(i,r->script).count;
        if(f->age<count)f->age++;
        frame=SequenceFrameAt(i,r->script,f->age);
    }
    PrimalMotionRead(i,frame,r->script);
    if(forced_rising){primal_motion->dx=primal_timeout_frame->dx;primal_motion->dy=primal_timeout_frame->dy;}
    if(round_timeout==2){
        /* Native physics owns the body point. Rebase the sprite root using
         * only the supplied old/new centers when the displayed pose changes. */
        PrimalFlightRebase(i,old_center,frame);
    }
    int16_t warp=primal_motion->dx;if(!f->face)warp=-warp;
    PrimalShift(i,r->vx+warp);r->height+=r->vy+primal_motion->dy;r->vy-=r->fraction;
    if(r->script==156){if(r->vx>0)r->vx=r->vx<20?0:r->vx-20;else r->vx=r->vx> -20?0:r->vx+20;}
    PrimalAirPose(i,frame);
}
static __attribute__((noinline)) void PrimalAirInit(uint8_t i,uint8_t face,uint16_t old_center){
    Fighter *f=&GAME_SLOT(game.fighter,i);ReactionMotion *r=&GAME_SLOT(game.reaction,i);
    int32_t y=r->height;
    y+=(int16_t)(int8_t)(old_center>>8)*64;
    int16_t floor=WORD(primal_air_floors[FighterIdentity(i)]);if(y<floor)y=floor;
    r->forced+=2;if(r->forced>=6)GAME_SLOT(primal_combo,i).damage|=128;
    r->script=154;r->phase=0;f->age=0;
    SuperFrame frame;
    if(round_timeout==2){PrimalTimeoutFrameRead(i,0);frame=primal_timeout_frame->frame;}
    else frame=SequenceFrameAt(i,154,1);
    uint16_t center=PrimalFrameCenter(i,frame);
    int16_t before=(int16_t)(int8_t)old_center*(f->face?1:-1);
    f->face=face^1;
    int16_t after=(int16_t)(int8_t)center*(f->face?1:-1);
    PrimalShift(i,(before-after)*64);
    r->height=y-(int16_t)(int8_t)(center>>8)*64;
    GAME_SLOT(super_frame,i)=frame;
    if(round_timeout==2){r->vy=840;r->fraction=56;PrimalAirPose(i,frame);}
    else{r->vy=744;r->vx=face?-150:150;r->fraction=62;PrimalAirAdvance(i);}
}
#undef primal_motion

/* Foreground body-root rebase. Internal slots and face bytes are 0/1.
 * Signed centers are multiplied separately by the signed facing factor;
 * their exact difference fits signed16. No IRQ masks or I/O registers.
 * r1 is restored after MULS, and every callee-saved register is preserved. */
typedef char PrimalRecenterAsmLayout[(sizeof(Fighter)==10&&offsetof(Fighter,face)==4)?1:-1];
static __attribute__((naked,noinline,noclone)) void PrimalRecenter(uint8_t i,uint16_t before){
    __asm__(
        "push r24\n\tpush r22\n\tcall PrimalCurrentCenter\n\tmov r18,r24\n\tpop r21\n\tpop r24\n\t"
        "ldi r30,lo8(game+4)\n\tldi r31,hi8(game+4)\n\tsbrc r24,0\n\tadiw r30,10\n\tld r20,Z\n\t"
        "ldi r19,64\n\tsbrs r20,0\n\tneg r19\n\t"
        "muls r21,r19\n\tmovw r22,r0\n\tmuls r18,r19\n\tsub r22,r0\n\tsbc r23,r1\n\tclr __zero_reg__\n\t"
        "jmp PrimalShift");
}

