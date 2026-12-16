#include "actor_black.h"
#include "motion.h"

uint8_t MmBlackActorMoveWork(MmSpawnActor *actor,const MmBlackPlayer players[2],
                         uint8_t course,uint8_t clock,uint8_t gameplay_disabled,
                         MmBlackMotionWork *work){
    if(!work || !actor || !players || course>=6 || actor->behavior!=24 ||
       actor->parameter>=4 || actor->negative_u>1 || actor->negative_v>1)return 0;
    uint8_t command=actor->counter;
    if(!(clock&7))command=MmBlackActorAxes(actor,players,gameplay_disabled);
    work->motion=(MmMotion){{actor->speed[0],actor->speed[1]},actor->negative_u|(actor->negative_v<<1)};
    work->position[0]=(uint32_t)actor->u*256+actor->fraction[0];
    work->position[1]=(uint32_t)actor->v*256+actor->fraction[1];
    work->previous[0]=work->position[0];work->previous[1]=work->position[1];
    MmMotionControl(&work->motion,command,12+course,2,0,0);
    MmMotionIntegrate(&work->motion,work->position);
    if(!(clock&3))MmMotionIntegrate(&work->motion,work->position);
    /* C249 includes the fraction borrow before its byte-wrapped U-V test. */
    uint8_t border=(uint8_t)(((work->position[0]-work->position[1])&0xffffffUL)>>8)-128;
    if(border<8 || border>=249){
        work->position[0]=work->previous[0];work->position[1]=work->previous[1];MmMotionReflect(&work->motion);
    }
    actor->counter=command;
    actor->depth+=4;actor->speed[2]=0x400;
    return 1;
}

/* Standalone pre-contact API retains its complete actor publication. The
   full controller calls MoveWork and publishes once after terrain response. */
uint8_t MmBlackActorMove(MmSpawnActor *actor,const MmBlackPlayer players[2],
                         uint8_t course,uint8_t clock,uint8_t disabled){
    MmBlackMotionWork work;
    if(!MmBlackActorMoveWork(actor,players,course,clock,disabled,&work))return 0;
    actor->u=work.position[0]>>8;actor->v=work.position[1]>>8;
    actor->fraction[0]=work.position[0];actor->fraction[1]=work.position[1];
    actor->speed[0]=work.motion.speed[0];actor->speed[1]=work.motion.speed[1];
    actor->negative_u=work.motion.negative&1;actor->negative_v=(work.motion.negative>>1)&1;
    return 1;
}
