#include "actor_black_control.h"
#if defined(MM_WORLD_HAZARD40) || defined(MM_ACTOR_SHARED_CONTACT)
#include "actor_player_contact.h"
#endif
#include "actor_black_defeat.h"
#include "terrain.h"
#include "spi_terrain.h"

static void Store(MmSpawnActor *actor,const MmCoordinate position[2],const MmMotion *motion){
    actor->u=position[0]>>8;actor->v=position[1]>>8;
    actor->fraction[0]=position[0];actor->fraction[1]=position[1];
    actor->speed[0]=motion->speed[0];actor->speed[1]=motion->speed[1];
    actor->negative_u=motion->negative&1;actor->negative_v=(motion->negative>>1)&1;
}
uint8_t MmBlackControllerWork(MmBlackState *state,MmBlackControlPlayer players[2],
                              const MmBlackFrame *frame,MmBlackEffects *effects){
    if(!state || !players || !frame || !effects || mm_terrain_status ||
       frame->course>=6 || frame->slot<2 || frame->slot>=8 ||
       state->actor.source_record>=MM_SPAWN_RECORDS)return 0;
    uint8_t behavior=state->actor.behavior;
    if(behavior!=24 && behavior!=43 && behavior!=44)return 0;
    if(behavior==24 && (state->actor.parameter>=4 || state->actor.negative_u>1 || state->actor.negative_v>1))return 0;
    MmSpawnActor *actor=&state->actor;
    *effects=(MmBlackEffects){0};
    if(behavior!=24){
        uint8_t result=MmBlackDefeatStep(actor,frame->clock,&effects->palette);
        if(!result)return 0;
        effects->draw=!!(result&MM_BLACK_DEFEAT_DRAW);
        effects->retirement=result&MM_BLACK_DEFEAT_RETIRE?2:0;
        effects->palette_written=!!(result&MM_BLACK_DEFEAT_PALETTE);
    }else if(!(actor->screen_y_high&128)){
        actor->behavior=0;effects->retirement=2;
    }else if(actor->parameter && actor->screen_y_high!=128){
        actor->behavior=0;effects->retirement=1;
    }else{
        if(state->cooldown)--state->cooldown;
        MmBlackMotionWork work;
        MmCoordinate *previous=work.previous,*position=work.position;
        MmMotion *motion=&work.motion;
        MmBlackPlayer targets[2]={players[0].view,players[1].view};
        if(!MmBlackActorMoveWork(actor,targets,frame->course,frame->clock,frame->disabled,&work))return 0;
        state->negative_depth=0;
        uint8_t type,checkpoint,grip,force;
        int16_t floor=SurfacePlayerContact(position[0]>>8,position[1]>>8,&type,&checkpoint,&grip,&force);
        if(mm_terrain_status)return 0;
        actor->subtype=255;
        uint8_t contact=0,wall=0;
        if(floor!=SURFACE_VOID){
            uint16_t biased=(uint16_t)floor+32768u;
            int16_t difference=(uint16_t)(biased-actor->depth);
            if(difference<0){
                if(difference>=-8)actor->subtype=type;
                uint8_t phase=SurfacePhase(position[0]>>8,position[1]>>8);
                if(mm_terrain_status)return 0;
                if(phase!=255 && (difference<-8 || (!(type&128) && !MmMotionPhaseActive(phase,frame->platform_phase)))){
                    wall=difference<-8 && MmMotionPhaseActive(phase,frame->platform_phase);
                    type=force=3;biased=0x8054;difference=(uint16_t)(biased-actor->depth);actor->subtype=3;
                }else wall=!(type&128) && difference<-8;
                if(!(type&128) && difference<0 && (phase!=255 || difference>=-8)){
                    actor->depth=biased;actor->fraction[2]=0;contact=1;wall=0;
                    uint8_t native_grip=frame->slot==4?grip:frame->slot==7?255:frame->surface_grip;
                    uint8_t result=MmMotionSurface(motion,frame->course,frame->slot,type,force,
                        native_grip,0,frame->terrain_phase,0,frame->goal_eligible);
                    if(!result){mm_terrain_status=MM_TERRAIN_FORMAT;return 0;}
                    if(result==2){effects->goal=1;effects->sound[2]=(frame->slot*2)|8;}
                }
            }
        }
        if(wall){
            MmMotionWall(motion,position,previous);actor->depth-=4;contact=1;effects->sound[1]=6;
        }
        if(!contact){
            if(!state->cooldown){actor->depth-=4;MmMotionWall(motion,position,previous);}
            else{
                actor->depth-=3;actor->speed[2]=128;actor->behavior=43;actor->counter=0;
                effects->sound[0]=2;effects->sound[1]=4;
                for(uint8_t seat=0;seat<2;++seat)if(players[seat].active)effects->defeat_awards|=1u<<seat;
            }
        }
        Store(actor,position,motion);
        /* Native DB4D selects blue on clock&3==1 and red on==3. Pursuit
           permits behavior42, but the contact wrapper requires behavior1. */
#if defined(MM_WORLD_HAZARD40) || defined(MM_ACTOR_SHARED_CONTACT)
        if(!frame->disabled && MmActorPlayerContact(actor,players,frame->clock,frame->slot,0)){
            state->cooldown=16;effects->sound[3]=14;
        }
#else
        if(!frame->disabled && (frame->clock&1)){
            uint8_t seat=(frame->clock>>1)&1;
            if(players[seat].view.behavior==1){
                const MmBlackControlPlayer *p=players+seat;
                MmContactBody bodies[2]={
                    {actor->u,actor->v,actor->depth,*motion,frame->slot,0,0},
                    {p->view.u,p->view.v,p->view.depth,p->motion,seat,p->grip,p->impulse}
                };
                MmActorContact hit;
                if(MmActorContactProbe(bodies,0,&hit)){
                    MmActorContactImpulse(bodies,0,&hit);
                    *motion=bodies[0].motion;
                    /* There is no fallible work after the player mutation. */
                    players[seat].motion=bodies[1].motion;
                    Store(actor,position,motion);state->cooldown=16;effects->sound[3]=14;
                }
            }
        }
#endif
        actor->flags=1;actor->frame=68;effects->draw=1;effects->palette=50;effects->palette_written=1;
    }
    return 1;
}

/* The world owns disposable working state and can call Work directly. Other
   callers retain atomic actor/effect publication. Work changes player motion
   only after its final fallible operation, so no second player copy is needed. */
uint8_t MmBlackControllerStep(MmBlackState *state,MmBlackControlPlayer players[2],
                              const MmBlackFrame *frame,MmBlackEffects *effects){
    if(!state || !effects)return 0;
    MmBlackState next=*state;MmBlackEffects out;
    if(!MmBlackControllerWork(&next,players,frame,&out))return 0;
    *state=next;*effects=out;return 1;
}
