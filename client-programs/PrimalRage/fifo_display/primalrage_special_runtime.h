/* Native callback predicates and defender-specific ROM scripts. All work is
 * foreground simulation; video/audio ISR timing and ring ownership stay intact. */
typedef struct __attribute__((packed)){
    uint16_t positive,negative,bounds;uint8_t contact,victim,branch,kind;
    uint16_t flags,inner;uint8_t hold,release,buttons,minimum;
    uint16_t loop_start,loop_end,reserved;
} PrimalSpecialInfo;
typedef char PrimalSpecialInfoSize[sizeof(PrimalSpecialInfo)==24?1:-1];
#define primal_info ((PrimalSpecialInfo *)(walk_cache+COMBAT_GRAB_OFFSET))
static void PrimalInfoRead(uint8_t i,uint8_t native){
    SequenceRead(i,GAME_SLOT(selected_fighters,i).attributes+98*6+(uint16_t)(native-32)*24,primal_info,24);
}
static uint8_t PrimalLinked(uint8_t i){return GAME_SLOT(game.fighter,i).state==G_PRIMAL_REACTION&&(primal_replay[i]&4);}
static void PrimalCenter(uint8_t i,int16_t *x,int16_t *y){
    uint16_t offsets=PrimalCurrentCenter(i);int8_t ox=offsets,oy=offsets>>8;
    *x=5*GAME_SLOT(game.fighter,i).x+(int16_t)(GAME_SLOT(game.air,i).fraction>>5)+2*(GAME_SLOT(game.fighter,i).face?ox:-ox);
    *y=PrimalRootY(i)/32+2*oy;
}
#ifndef __AVR__
static uint8_t PrimalGuard(uint8_t i,uint16_t input,uint8_t flags){
    Fighter *b=&GAME_SLOT(game.fighter,i^1);uint16_t away=GAME_SLOT(game.fighter,i).face?G_LEFT:G_RIGHT;
    uint8_t state=b->state;
    return !b->lift&&(state<=G_WALK||state==G_CROUCH||state==G_BLOCK||state==G_CROUCH_BLOCK)&&
        (input&away)&&!(input&(away==G_LEFT?G_RIGHT:G_LEFT))&&
        !(flags&((input&G_DOWN)?2:1));
}
#endif
static uint8_t PrimalPredicate(uint8_t i,uint16_t input){
    uint8_t target=i^1;Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,target);
    int16_t ax,ay,bx,by;PrimalCenter(i,&ax,&ay);PrimalCenter(target,&bx,&by);
    int16_t dx=bx-ax,dy=by-ay;
    uint8_t front=a->face?dx<0:dx>0,air=PrimalAirborne(target);
    uint8_t radii[2],range=1;uint8_t id=FighterIdentity(target);
    /* Callback tables use the arcade roster order. */
    static const uint8_t native_ids[7] FLASH={0,2,3,1,6,4,5};id=BYTE(native_ids[id]);
    for(uint8_t inner=0;inner<2;inner++){
        uint16_t offset=inner?primal_info->inner:primal_info->bounds;if(!offset)continue;
        SequenceRead(i,offset+id,radii,1);SequenceRead(i,offset+7+id,radii+1,1);
        uint8_t inside=(dx>=-(int16_t)radii[0]*2&&dx<=(int16_t)radii[0]*2)&&
            (dy>=-(int16_t)radii[1]*2&&dy<=(int16_t)radii[1]*2);
        if(inner?inside:!inside)range=0;
    }
    uint8_t linked=PrimalLinked(target);
    uint16_t truth=(!b->hp?1:0)|(Invulnerable(b)?2:0)|(!air&&!Crouched(b)?4:0)|(Crouched(b)?8:0)|
        (air?16:0)|(range?32:0)|(linked?(64|128|256):0)|(front?512:0)|
        (front&&a->face!=b->face?1024:0)|(Displaced(target)?4096:0)|((b->state==G_RISE||(b->state==G_PRIMAL_REACTION&&(GAME_SLOT(super_frame,target).flags&1)))?8192:0)|
        (PrimalGuard(i,input,primal_info->flags)?16384:0);
    /* The source-side animation event is already encoded in this frame's
     * callback flag. It must not be replaced by an opponent state test. */
    truth|=primal_info->positive&2048;
    return (truth&primal_info->positive)==primal_info->positive&&!(truth&primal_info->negative);
}
static void PrimalReplayDamage(uint8_t i){
    const NormalImpact *event=&GAME_SLOT(super_combat,i).impact.impact;
    uint8_t base=event->base;
    if(base){
        uint8_t damage=event->meter?PrimalScale(i,base):base;
        PrimalLife(i,damage,!event->meter);
        game_sfx[i]=base>=13?SFX_HIT_HARD:SFX_HIT_MED;
        Voice(i,GAME_SLOT(game.fighter,i).hp?VOICE_HIT1:VOICE_DEFEAT);
    }
    if(event->contact){
        uint8_t count=game.combo_hits[i]+event->contact;
        game.combo_hits[i]=count>31?31:count;
        if(count>=13)GAME_SLOT(primal_combo,i).damage|=128;
    }
}
static SuperFrame PrimalFrozenFrame(uint8_t i){
    uint8_t *saved=GAME_SLOT(command_motion,i).horn,state=saved[0]&127;
    uint8_t move=(state==G_FALL||state==G_KO)?GAME_SLOT(game.reaction,i).script:saved[2];
    SuperFrame frame=SequenceFrameAt(i,move,saved[1]);
    if(state==G_SUPER&&PrimalJumpMove(move)&&saved[3]&&saved[3]!=255){
        SuperFrame attack=SequenceFrameAt(i,game.normal_move[i],saved[3]-1);
        attack.lift=frame.lift;attack.dx=frame.dx;frame=attack;
    }
    return frame;
}
PRIMAL_PHASE_OPT static void PrimalReplayFrame(uint8_t i,uint8_t first){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    SuperFrame frame=SequenceFrameAt(i,sequence_move[i],SequenceAge(i));
    if((primal_replay[i]&32)&&(frame.flags&4)){
        frame=PrimalFrozenFrame(i);uint8_t state=GAME_SLOT(command_motion,i).horn[0]&127;
        uint8_t move=(state==G_FALL||state==G_KO)?GAME_SLOT(game.reaction,i).script:GAME_SLOT(command_motion,i).horn[2];
        SequenceCombatRead(i,PrimalCombatIndex(frame,move),&GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));
        frame.flags=(frame.flags&(16|32|64))|4;GAME_SLOT(super_frame,i)=frame;
        f->face=GAME_SLOT(command_motion,i).horn[0]>>7;int16_t lift=GamePrimalRootLift(i);
        f->lift=PrimalClampLift(lift,255);return;
    }
    uint8_t entering_down=frame.flags&(first|~GAME_SLOT(super_frame,i).flags)&1;
    SequenceCombatRead(i,frame.combat+((uint16_t)(frame.flags&32)<<3),&GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));GAME_SLOT(super_frame,i)=frame;
    uint8_t face=(primal_replay[i]>>1)&1;
    if(!first||!(primal_replay[i]&4))f->x=Clamp(f->x+(face?-frame.dx:frame.dx));
    int16_t lift=(frame.lift||(frame.flags&4))?(int16_t)frame.lift+sequence_air_bias[i]:0;f->lift=PrimalClampLift(lift,127);
    f->face=face^!!(frame.flags&8);
    /* Ordinary body/shot collisions own every damage event themselves.
     * Their captured motion must not apply the recorded life debits again. */
    if(!(primal_replay[i]&16)&&(!first||!(primal_replay[i]&8)))PrimalReplayDamage(i);
    if(entering_down)PrimalDamageStatusBegin(i);
}
static uint8_t PrimalBagOwner(uint8_t i){return FighterIdentity(i)==3&&GAME_SLOT(game.fighter,i).state==G_SUPER&&sequence_move[i]==84;}
static uint8_t PrimalBag(uint8_t i,uint16_t edge){
    if(!PrimalBagOwner(i))return 0;
    /* ROM $3b582..$3b634, captured phase 2/4/6 boundaries. The basic
     * punch can repeat; the other buttons select their native follow-ups. */
    uint8_t target=i^1;PrimalInfoRead(i,34);
    uint8_t wait=primal_info->loop_start,returned=primal_info->loop_end,finish=primal_info->reserved;
    if(!wait)return 0;
    if(SequenceAge(i)==returned){GAME_SLOT(game.fighter,i).age=wait;GAME_SLOT(game.fighter,target).age=wait-primal_info->contact+1;}
    if(SequenceAge(i)!=wait)return 0;
    if(edge&(G_A|G_X)){
        uint8_t variant=!!(edge&G_X);sequence_move[i]=150+variant;sequence_move[target]=152+variant;
        GAME_SLOT(game.fighter,i).age=GAME_SLOT(game.fighter,target).age=sequence_age_high[i]=sequence_age_high[target]=0;return 0;
    }
    if(edge&G_Y){GAME_SLOT(game.fighter,i).age=finish;GAME_SLOT(game.fighter,target).age=finish-primal_info->contact+1;return 0;}
    return !(edge&G_B);
}
/* $3b952 restores the frozen actor/object snapshot and preserves current X.
 * The six dormant SFA2 command bytes hold the paused animation state. Physics
 * remains in its existing rollback-covered AirMotion/ReactionMotion record. */
static void PrimalFreezeRestore(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);uint8_t *saved=GAME_SLOT(command_motion,i).horn;
    f->state=saved[0]&127;f->face=saved[0]>>7;f->age=saved[1];sequence_move[i]=saved[2];
    f->air_attack=saved[3];sequence_air_bias[i]=saved[4];f->hit_done=saved[5];sequence_age_high[i]=0;
    primal_replay[i]=0;
    SuperFrame frame=PrimalFrozenFrame(i);
    uint8_t move=PrimalNativeFlight(i)?GAME_SLOT(game.reaction,i).script:sequence_move[i];
    GAME_SLOT(super_frame,i)=frame;SequenceCombatRead(i,PrimalCombatIndex(frame,move),&GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));
    int16_t lift=PrimalNativeFlight(i)?PrimalRounded(GAME_SLOT(game.reaction,i).height):
        PrimalJumpMove(move)?PrimalRounded(GAME_SLOT(game.air,i).height):(int16_t)frame.lift+sequence_air_bias[i];
    f->lift=PrimalClampLift(lift,255);
}
static __attribute__((noinline)) void PrimalReplayAdvance(uint8_t i,uint16_t edge){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    uint8_t owner=primal_replay[i]&1;
    if((primal_replay[i]&4)&&PrimalBagOwner(owner)){
        static const uint8_t minimum[7] FLASH={100,110,120,100,120,110,110};
        if(game.dizzy_timer[i]<255)game.dizzy_timer[i]++;
        if(edge&(G_LEFT|G_RIGHT|G_UP|G_DOWN))game.dizzy[i]=game.dizzy[i]>4?game.dizzy[i]-4:0;
        if(!game.dizzy[i]){
            if(game.dizzy_timer[i]<BYTE(minimum[FighterIdentity(i)]))game.dizzy[i]=1;
            else{
                State(&GAME_SLOT(game.fighter,owner),G_IDLE);f->lift=0;State(f,G_IDLE);
                GAME_SLOT(game.reaction,i).script=0;GAME_SLOT(game.reaction,i).height=0;return;
            }
        }
        PrimalInfoRead(owner,34);if(SequenceAge(owner)==primal_info->loop_start)return;
    }
    if((primal_replay[i]&32)&&(!(GAME_SLOT(super_frame,i).flags&4)||SequenceAge(i)>=SequenceProfileAt(i,sequence_move[i]).count||!(SequenceFrameAt(i,sequence_move[i],SequenceAge(i)+1).flags&4))){PrimalFreezeRestore(i);return;}
    if(GAME_SLOT(super_frame,i).flags&2){
        /* $31798/$316d0: hypnosis recovery uses left/right edges. Buttons
         * alone do not reduce the native 68-point counter. */
        if(!game.dizzy[i]){State(f,G_IDLE);return;}
        if(SequenceAge(i)>=SequenceProfileAt(i,sequence_move[i]).count){
            f->age=GAME_SLOT(super_combat,i).shape.boxes[1].half_height;sequence_age_high[i]=0;
        }
    }
    if(!f->hp&&(GAME_SLOT(super_frame,i).flags&1)){
        State(f,G_KO);GAME_SLOT(game.reaction,i).script=74;GAME_SLOT(game.reaction,i).phase=5;
        f->age=SequenceProfileAt(i,74).count;f->lift=0;return;
    }
    if(SequenceAge(i)>=SequenceProfileAt(i,sequence_move[i]).count){
        if(!f->hp){State(f,G_KO);GAME_SLOT(game.reaction,i).script=74;GAME_SLOT(game.reaction,i).phase=5;f->age=SequenceProfileAt(i,74).count;f->lift=0;return;}
        if(f->lift){
            int16_t lift=f->lift;uint8_t face=primal_replay[i]&2;State(f,G_FALL);GAME_SLOT(game.reaction,i).script=79;GAME_SLOT(game.reaction,i).phase=0;GAME_SLOT(game.reaction,i).vx=face?-1:1;
            sequence_air_bias[i]=lift-SequenceFrameAt(i,79,1).lift;
        }else State(f,G_IDLE);
        return;
    }
    if((GAME_SLOT(super_frame,i).flags&4)&&sequence_air_bias[i]>0&&!(SequenceFrameAt(i,sequence_move[i],SequenceAge(i)+1).flags&4)){
        int16_t lift=f->lift;State(f,G_FALL);GAME_SLOT(game.reaction,i).script=79;GAME_SLOT(game.reaction,i).phase=0;GAME_SLOT(game.reaction,i).vx=f->face?1:-1;
        sequence_air_bias[i]=lift-SequenceFrameAt(i,79,1).lift;return;
    }
    uint8_t airborne=f->lift;if(!++f->age)sequence_age_high[i]++;
    PrimalReplayFrame(i,0);if(airborne&&!f->lift)game_sfx[i]=SFX_LAND;
}
static void PrimalDizzy(uint8_t i){
    Fighter *f=&GAME_SLOT(game.fighter,i);
    State(f,G_PRIMAL_REACTION);sequence_move[i]=PRIMAL_DIZZY_PROFILE;
    primal_replay[i]=f->face<<1;game.dizzy[i]=68;
    PrimalReplayFrame(i,1);
}
static __attribute__((noinline)) void PrimalHitReplay(uint8_t i,uint8_t face,uint8_t native,int16_t origin){
    if(native<32||native>44)return;
    PrimalInfoRead(i,native);if(!(primal_info->kind&8)||!primal_info->contact)return;
    Fighter *b=&GAME_SLOT(game.fighter,i^1);uint8_t profile=primal_info->victim;
    State(b,G_PRIMAL_REACTION);sequence_move[i^1]=profile;b->age=1;b->x=origin;
    primal_replay[i^1]=i|(face<<1)|16;sequence_air_bias[i^1]=0;
    primal_contact_pause[i^1]=0;game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
    PrimalReplayFrame(i^1,1);
}
PRIMAL_PHASE_OPT static __attribute__((noinline)) void PrimalSourceContact(uint8_t i,uint8_t callback,uint8_t already_counted,uint8_t native){
    if(native<32||native>44)return;
    PrimalInfoRead(i,native);if(!primal_info->contact)return;
    Fighter *a=&GAME_SLOT(game.fighter,i),*b=&GAME_SLOT(game.fighter,i^1);
    uint8_t kind=primal_info->kind,face=callback&&!(kind&1)?GAME_SLOT(game.projectile,i).face:game.special_strength[i]&1,profile=primal_info->victim;
    if(callback){
        SuperFrame victim=SequenceFrameAt(i^1,profile,1);
        if(kind&2)a->x=Clamp(b->x-(face?-victim.dx:victim.dx));
        uint8_t frozen=kind==4&&PrimalAirborne(i^1)&&(b->state==G_SUPER||PrimalNativeFlight(i^1));
        if(frozen){
            uint8_t *saved=GAME_SLOT(command_motion,i^1).horn;
            saved[0]=b->state|(b->face<<7);saved[1]=b->age;saved[2]=sequence_move[i^1];
            saved[3]=b->air_attack;saved[4]=sequence_air_bias[i^1];saved[5]=b->hit_done;
        }
        State(b,G_PRIMAL_REACTION);sequence_move[i^1]=profile;b->age=1;
        primal_replay[i^1]=i|(face<<1)|((kind&2)?4:0)|(already_counted?8:0)|(frozen?32:0);
        primal_contact_pause[i^1]=0;game.special_push[i^1]=game.special_hurt[i^1]=game.air_guard[i^1]=0;
        sequence_air_bias[i^1]=kind==4?(int16_t)b->lift-victim.lift:sequence_air_bias[i];
        PrimalReplayFrame(i^1,1);
        if(GAME_SLOT(super_frame,i^1).flags&2||FighterIdentity(i)==3&&native==34){game.dizzy[i^1]=68;game.dizzy_timer[i^1]=0;}
    }
    if(a->state!=G_SUPER||!(kind&1)&&callback)return;
    uint8_t prior_dx=GAME_SLOT(super_frame,i).dx;
    sequence_move[i]=primal_info->branch;a->age=primal_info->contact;sequence_age_high[i]=0;
    SuperFrame frame=SequenceFrameAt(i,sequence_move[i],a->age);
    if(!(kind&2))a->x=Clamp(a->x+(face?-(frame.dx-(int8_t)prior_dx):frame.dx-(int8_t)prior_dx));
    int16_t lift=(int16_t)frame.lift+sequence_air_bias[i];a->lift=PrimalClampLift(lift,127);a->face=face^!!(frame.flags&8);a->hit_done=129;
    GAME_SLOT(super_frame,i)=frame;SequenceCombatRead(i,PrimalCombatIndex(frame,sequence_move[i]),&GAME_SLOT(super_combat,i),sizeof GAME_SLOT(super_combat,i));
    primal_contact_pause[i]=0;game.normal_move[i]=a->age+2;
}
static void PrimalHeld(uint8_t i,uint16_t input){
    uint8_t native=PrimalNativeMove(i);if(native<32||native>44||sequence_move[i]>=82)return;
    if(FighterIdentity(i)==1&&(native==36||native==37)){
        if(!SequenceAge(i))return;
        uint16_t direction=GAME_SLOT(game.fighter,i).face?(native==36?G_LEFT:G_RIGHT):(native==36?G_RIGHT:G_LEFT);
        if((input&(G_B|G_A|direction))!=(G_B|G_A|direction)){
            memset(primal_commands[i]+6,0,2*sizeof(PrimalCommandState));
            GAME_SLOT(game.motion,i).qcf.step=0;State(&GAME_SLOT(game.fighter,i),G_IDLE);return;
        }
        if(SequenceAge(i)>=SequenceProfileAt(i,sequence_move[i]).count){PrimalInfoRead(i,native);GAME_SLOT(game.fighter,i).age=primal_info->loop_start;sequence_age_high[i]=0;}
        return;
    }
    PrimalInfoRead(i,native);if(!primal_info->release||SequenceAge(i)<primal_info->minimum)return;
    uint16_t buttons=(primal_info->buttons&1?G_B:0)|(primal_info->buttons&2?G_Y:0)|
        (primal_info->buttons&4?G_A:0)|(primal_info->buttons&8?G_X:0);
    if((input&buttons)==buttons)return;
    sequence_move[i]=primal_info->release;GAME_SLOT(game.fighter,i).age=sequence_age_high[i]=0;
}
static void PrimalCallbacks(const uint16_t *input){
    for(uint8_t i=0;i<2;i++){
        Fighter *f=&GAME_SLOT(game.fighter,i);if(f->state!=G_SUPER||f->hit_done||!(GAME_SLOT(super_frame,i).flags&128))continue;
        uint8_t native=PrimalNativeMove(i);if(native<32||native>44)continue;
        PrimalInfoRead(i,native);if(!(primal_info->kind&1)||!primal_info->contact||!PrimalPredicate(i,input[i^1]))continue;
        if(!PrimalRepeat(i,native,1|((primal_info->flags&16)?16:0))){f->hit_done=129;continue;}
        PrimalSourceContact(i,1,0,native);
    }
}
#undef primal_info
