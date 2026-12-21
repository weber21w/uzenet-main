/* PS1 normal artwork over the inherited MK engine. No PS1 rendering at runtime. */
#include "psx_assets.h"
volatile u8 mk_psx_animation[2],mk_psx_frame[2];
static __attribute__((noinline)) void PsxReadAnimation(u8 i,u8 animation,PsxAnimation *sequence){
    PsxOwnRead(psx_animation_directories,i,(u16)animation*sizeof(*sequence),sequence,sizeof(*sequence));
}
static u16 PsxAnimationFrame(u8 i,u8 animation,u8 frame){
    PsxAnimation sequence;
    PsxReadAnimation(i,animation,&sequence);
    if(frame>=sequence.count)frame=sequence.count-1;
    u16 id;Read(sequence.offset+(u16)frame*2,&id,2);return id;
}

static void PsxVictoryStep(u8 i){
    PsxAnimation sequence;
    PsxReadAnimation(i,13,&sequence);
    u8 delay;PsxOwnRead(psx_victory_ticks,i,mk_ending_step[i],&delay,1);
    if(!mk_ending_done[i]&&mk_ending_tick[i]>=delay){
        mk_ending_tick[i]=0;
        if(mk_ending_step[i]+1<sequence.count)mk_ending_step[i]++;
        else mk_ending_done[i]=1;
    }
    if(!mk_ending_done[i])mk_ending_tick[i]++;
}
static void NativeIdleEnter(u8 i){
    NativeStop(i); /* MOVES reaction_exit -> stop_me. */
    PsxBackToNormal(i);
    PsxPicture p=PsxPictureAt(i,PsxControlled(i)?0:1);u8 face=p.faceid>>15;u16 id=p.faceid&0x7fff;
    u8 waiting=mk_action[i]||mk_reaction[i]||mk_native_jump[i]||mk_stance[i]>=5;
    attack_facing[i]=face;native_walk_saved[i]=id|(face?0x8000:0);
    mk_stance[i]=0;mk_button_mode[i]=65; /* JOY_ENTRY pending, stance vector live. */
    if(waiting)mk_movement_done[i]=3;
    mk_idle_age[i]=0;oldmotion[i]=255;
}
/* Back to stance with no action running. */
static __attribute__((noinline)) void NativeIdleStop(u8 i){NativeIdleEnter(i);mk_action[i]=0;}
/* Ground scripts are immutable. Repeated picture snapshots within a process
 * field share the same native fighter/state/age lookup, including flip bits. */
typedef struct __attribute__((packed)){PsxGroundRule rule;u16 pose;u8 key,age;} PsxGroundCache;
static PsxGroundCache ground_cache[2];
static const PsxGroundRule *NativeGroundRule(u8 i,u8 state){
    PsxGroundCache *c=ground_cache+i;
    u8 key=(mk_fighter[i]<<4)|state;
    if(c->key!=key){
        PsxOwnRead(psx_ground_directories,i,(u16)state*5,&c->rule,5);
        c->key=key;c->age=255;
    }
    return &c->rule;
}
static u16 NativeGroundFrame(u8 i,u8 state,u8 age){
    const PsxGroundRule *r=NativeGroundRule(i,state);PsxGroundCache *c=ground_cache+i;
    if(age>=r->length)age=r->length-1;
    if(c->age!=age){Read(r->offset+(u16)age*2,&c->pose,2);c->age=age;}
    return c->pose;
}
static u16 NativeIdleFrame(u8 i,u8 *picture,u8 *facing){
    u8 age=mk_idle_age[i];u16 id;
    if(!age)id=native_walk_saved[i];
    else{
        id=NativeGroundFrame(i,0,age-1);
    }
    *facing=age?attack_facing[i]:!!(id&0x8000);
    *picture=id;return id&0x7fff;
}
static inline __attribute__((always_inline)) u16 PsxFrameParts(u8 i,u8 current,u8 *anim,u8 *picture,u8 *facing){
    if(i==mk_round_winner&&(mk_round_state==2||mk_round_state==6||mk_round_state==7)){
        PsxAnimation seq;PsxReadAnimation(i,13,&seq);
        u8 frame=mk_ending_step[i];if(frame>=seq.count)frame=seq.count-1;
        u16 id;Read(seq.offset+(u16)frame*2,&id,2);
        *anim=13;*picture=frame;*facing=attack_facing[i];return id;
    }
    if(mk_action[i]==ACT_FROZEN){*anim=28;*picture=frozen_pose[i];*facing=attack_facing[i];return frozen_pose[i];}
    if(mk_reaction[i]){*anim=PsxReactionAnimation(i);*picture=react_pose[i];*facing=attack_facing[i]^(mk_reaction[i]==61); /* r_robo_bomb flip_multi */return react_pose[i];}
    if(mk_throw_owner&&((i==mk_throw_owner-1&&mk_action[i]==ACT_THROW)||(i!=mk_throw_owner-1&&mk_action[i]==ACT_THROWN))){
        u16 id=i==mk_throw_owner-1?throw_frame.owner:throw_frame.victim;
        *facing=(throw_edge&32)?throw_saved_face:((throw_edge&64)?throw_saved_face:throw_flip)^!!(id&0x8000);id&=0x7fff;if(id==0x7fff){id=throw_saved;*facing=throw_saved_face;}
        *anim=i==mk_throw_owner-1?35:38;*picture=mk_throw_tick?mk_throw_tick-1:0;return id;
    }
    if(mk_action[i]==ACT_COMBO){
        u16 id=mk_combo_pose[i];*facing=attack_facing[i]^!!(id&0x8000);
        *anim=PsxComboAt(i,mk_combo_node[i])->animation;*picture=mk_action_tick[i];return id&0x7fff;
    }
    if(PsxControlled(i)){
        u16 id=current?prop_frame[i].collision&0xfff:prop_frame[i].pose&0xfff;
        if(id==0xfff)id=prop_saved[i];
        else if(id&0x800)Read(PSX_KANO_ROLL_TABLE+(u16)((u8)(id+mk_skill_tick[i])%PSX_KANO_ROLL_COUNT)*2,&id,2);
        *anim=prop_rule[i].animation;*picture=id;*facing=attack_facing[i];return id;
    }
    if(AirAttack(i)){
        u8 age=current?mk_action_tick[i]:mk_action_tick[i]?mk_action_tick[i]-1:0;
        u16 id=PsxAirFrame(i,age);*anim=PsxAirAnimation(i);*picture=id;*facing=attack_facing[i];return id;
    }
    if(mk_action[i]==ACT_SHOT){
        u16 id=PsxCastFrame(i,current?mk_action_tick[i]:mk_action_tick[i]?mk_action_tick[i]-1:0);
        *anim=PsxSkyCast(i)||PsxLowCast(i)?65:36;*picture=id;*facing=attack_facing[i];return id;
    }
    if(PsxNormalKind(i)<13){
        u16 id=PsxNormalFrame(i,current?mk_action_tick[i]:mk_action_tick[i]?mk_action_tick[i]-1:0,0);
        if(mk_action[i]==ACT_EXTRA&&current&&mk_action_tick[i]==6)id=PSX_KANO_SWIPE_COLLISION_POSE;
        *facing=attack_facing[i]^!!(id&0x8000);id&=0x7fff;
        *anim=mk_strike_kind[i]<2?14+mk_strike_kind[i]:PsxNormalRule(i)->animation;*picture=id;return id;
    }
    if(mk_native_jump[i]){
        u8 age=mk_movement_step[i];if(!current&&age)age--;
        u8 animation=22,frame,end=mk_jump_fields[i];
        if(!age){*anim=22;*picture=0;*facing=attack_facing[i];return native_jump_saved[i];}
        if(jump_dx[i]){
            animation=((jump_dx[i]<0)==attack_facing[i])?26:27;
            frame=age>=end?0:age<=3?0:1+((age-4)/3)%7;
            if(age>=end)animation=26;
        }else frame=age>=end+3?0:age>=end?1:age>=5?2:1;
        u16 id=PsxAnimationFrame(i,animation,frame);
        *anim=animation;*picture=frame;*facing=attack_facing[i];return id;
    }
    if(mk_running[i]&&!mk_run_tick[i]){
        u16 id=native_walk_saved[i];*anim=39;*picture=0;*facing=!!(id&0x8000);return id&0x7fff;
    }
    if(mk_stance[i]&&mk_stance[i]!=4){
        u8 age=mk_movement_step[i];if(!current&&age)age--;
        u16 id=mk_movement_step[i]==255?native_walk_saved[i]:NativeGroundFrame(i,mk_stance[i],age);
        *anim=pgm_read_byte(psx_ground_animation+mk_stance[i]);*picture=id;
        *facing=(mk_stance[i]>=8?(mk_movement_tick[i]&1):attack_facing[i])^!!(id&0x8000);
        return id&0x7fff;
    }
    if(!mk_action[i]&&!mk_stance[i]&&!mk_running[i]&&mk_motion[i]!=1&&mk_motion[i]!=2&&
       (!mk_round_state||mk_round_state==3||mk_round_state==4||(mk_round_state==5&&i==mk_round_winner))){
        *anim=0;return NativeIdleFrame(i,picture,facing);
    }
    u8 animation=0,tick=mk_action_tick[i],loop=0;
    u8 action=mk_action[i],motion=mk_motion[i];
    if((mk_round_state==5||mk_timeout)&&mk_round_state&&i!=mk_round_winner){animation=37;tick=mk_round_tick/5;loop=1;}
    else if(motion==7){animation=13;tick=mk_round_tick/5;}
    /* Reachable native attacks, reactions and controlled flights returned above. */
    else if(mk_running[i]){
        animation=39;tick=(mk_run_tick[i]-1)/FighterByte(i,FIGHTER(run_rate));loop=1;
        /* Sonya has two lead-in pictures before the native ANI_JUMP loop. */
        if(FighterHas(i,FT_RUN_LEAD_IN))while(tick>=PSX_SONYA_RUN_FIRST_PASS)tick-=PSX_SONYA_RUN_LOOP_FRAMES;
    }
    else if(motion<=2){
        animation=motion==1?2:motion==2?1:0;loop=1;
        tick=motion?(mk_walk_tick[i]?((mk_walk_tick[i]-1)/5):0):mk_game_ticks/5;
        if(motion&&!mk_walk_tick[i]){*anim=animation;*picture=0;*facing=!!(native_walk_saved[i]&0x8000);return native_walk_saved[i]&0x7fff;}
    }
    PsxAnimation sequence;PsxReadAnimation(i,animation,&sequence);
    u8 frame=loop?tick%sequence.count:tick/3;
    if(frame>=sequence.count)frame=sequence.count-1;
    u16 id;Read(sequence.offset+(u16)frame*2,&id,2);
    *facing=attack_facing[i];
    *anim=animation;*picture=frame;return id;
}
SIZE_TUNED("no-tree-sra") static PsxPicture PsxPictureAt(u8 i,u8 current){
    PsxPicture p;u8 face;
    u16 id=PsxFrameParts(i,current,&p.animation,&p.picture,&face);
    p.faceid=id|((u16)face<<15);return p;
}
static u16 PsxPose(u8 i,MkCombatPose *p){
    PsxPicture picture=PsxPictureAt(i,0);u8 face=picture.faceid>>15;u16 id=picture.faceid&0x7fff;
    u8 slot=PsxOwnSlot(i);flip[i]=face;
    Read(PsxOwnAddress(slot,psx_directories)+(u16)id*sizeof(*p),p,sizeof(*p));
    mk_psx_animation[i]=picture.animation;mk_psx_frame[i]=picture.picture;
    return id|((u16)face<<9)|((u16)slot<<10);
}
