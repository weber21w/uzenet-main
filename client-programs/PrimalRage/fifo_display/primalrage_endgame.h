#include "primalrage_finisher_assets.h"
uint8_t GamePrimalFinishPhase(void){return primal_finish[0];}
uint8_t GamePrimalFinishOwner(void){return primal_finish[1]&1;}
uint8_t GamePrimalFinishing(void){return primal_finish[0]>=PRIMAL_FINISH_PLAY&&primal_finish[2]<2;}
uint32_t GamePrimalFinishBundle(void){
    uint8_t owner=GamePrimalFinishOwner();uint32_t offset;
    uint8_t index=(FighterIdentity(owner)*7+FighterIdentity(owner^1))*2+primal_finish[2];
    AudioRead(PRIMAL_FINISHER_DIRECTORY+(uint16_t)index*4,&offset,4);return offset;
}
static uint8_t PrimalFinishBegin(uint8_t i,uint8_t native){
    if(primal_finish[0]!=PRIMAL_FINISH_WINDOW||i!=GamePrimalFinishOwner()||native<50||native>51)return 0;
    primal_finish[2]=native-50;
    if(GamePrimalFinishBundle()==0xffffffffUL)return 0;
    primal_finish[1]=i|(GAME_SLOT(game.fighter,i).face<<1);
    GAME_SLOT(game.reaction,i).vx=GAME_SLOT(game.fighter,i).x;
    for(uint8_t p=0;p<2;p++){State(&GAME_SLOT(game.fighter,p),G_PRIMAL_FINISHER);GAME_SLOT(game.projectile,p).active=0;}
    primal_finish[0]=PRIMAL_FINISH_LOAD;presentation_mode=presentation_mask=0;return 1;
}
static void PrimalFinishAdvance(void){
    uint8_t owner=GamePrimalFinishOwner(),flip=primal_finish[1]>>1;
    uint16_t age=GAME_SLOT(game.reaction,owner).vy;
    if(age>=GAME_SLOT(game.reaction,owner).fraction){primal_finish[0]=PRIMAL_FINISH_DONE;game.round_delay=0;presentation_mode=2;presentation_mask=0;return;}
    uint8_t *record=walk_cache;
    AudioRead(PRIMAL_FINISHER_SLOT+GAME_SLOT(game.reaction,owner^1).fraction+(uint32_t)age*28,record,16);
    int16_t camera=*(int16_t *)record,anchor=GAME_SLOT(game.reaction,owner).vx;
    int32_t native=(int32_t)(anchor-184+(flip?-camera:camera))*160+GAME_SLOT(game.air,owner).fraction;
    if(native< -23808)native=-23808;if(native>23808)native=23808;
    PrimalAnchorSet(&super_motion[0][0],native);
    for(uint8_t role=0;role<2;role++){
        uint8_t i=owner^role;uint8_t *p=record+2+role*7;
        GAME_SLOT(game.air,i).height=*(uint16_t *)p;
        int16_t x=*(int16_t *)(p+2),lift=*(int16_t *)(p+4);
        GAME_SLOT(game.fighter,i).x=anchor+(flip?-x:x);GAME_SLOT(game.fighter,i).face=flip^p[6];
        GAME_SLOT(game.reaction,i).height=(int32_t)lift*160;
        GAME_SLOT(game.fighter,i).lift=PrimalClampLift(lift,255);
    }
    GAME_SLOT(game.reaction,owner).vy++;game.tick++;game.projectile[0].x++;
}
void GamePrimalFinishLoaded(uint16_t frames,uint16_t offset){
    uint8_t owner=GamePrimalFinishOwner();GAME_SLOT(game.reaction,owner).fraction=frames;
    GAME_SLOT(game.reaction,owner^1).fraction=offset;GAME_SLOT(game.reaction,owner).vy=0;
    game.projectile[0].x=0;
    primal_finish[0]=PRIMAL_FINISH_PLAY;PrimalFinishAdvance();
}
static uint8_t PrimalEndStep(uint16_t p0,uint16_t p1){
    if(primal_finish[0]==PRIMAL_FINISH_LOAD)return 1;
    if(primal_finish[0]==PRIMAL_FINISH_PLAY){PrimalFinishAdvance();return 1;}
    if(primal_finish[0]==PRIMAL_FINISH_DONE)return GamePrimalFinishing();
    if(!game.match_over||round_timeout||game_menu)return 0;
    uint8_t owner=game.match_over-1;
    if(GAME_SLOT(game.reaction,owner^1).phase!=5||!Ready(&GAME_SLOT(game.fighter,owner)))return 0;
    if(!primal_finish[0]){
        primal_finish[0]=PRIMAL_FINISH_WINDOW;primal_finish[1]=owner;primal_finish[2]=255;
        game.round_delay=240;presentation_mode=presentation_mask=0;
        game_display_wins[owner]=GAME_SLOT(game.fighter,owner).wins;
        memset(primal_commands,0,sizeof primal_commands);
        memset(game.pending_normal,0,sizeof game.pending_normal);memset(game.pending_special,0,sizeof game.pending_special);
        memset(primal_powers(0),0,6);
    }
    PrimalTurn(owner);
    uint16_t input=owner?p1:p0,edge=input&~game.previous[owner];game.previous[owner]=input;
    tick_scratch.events[owner]=PrimalCommandsUpdate(owner,input,edge);
    if(input&G_CPU_COMMAND){if(PrimalFinishBegin(owner,(input>>8)&63))return 1;}
    else{
        uint8_t move=PrimalSpecialSelect(owner,1,0,0);
        if(move>=50&&move<=51&&PrimalFinishBegin(owner,move))return 1;
    }
    uint16_t walking=PrimalSpecialChord(input)?0:input&(G_DOWN|G_LEFT|G_RIGHT);
    PrimalControl(owner,walking,0);
    if(GAME_SLOT(game.fighter,owner).state==G_WALK)GAME_SLOT(game.fighter,owner).x=Clamp(GAME_SLOT(game.fighter,owner).x+PrimalWalk(owner));
    Fighter *winner=&GAME_SLOT(game.fighter,owner);
    if(winner->state==G_IDLE)PrimalIdleAdvance(owner);
    else if(winner->state==G_CROUCH){
        uint8_t count=SequenceProfileAt(owner,winner->state==G_IDLE?0:3).count;
        if(++winner->age>=count)winner->age=winner->state==G_IDLE?0:count;
    }
    PrimalPushBodies();game.tick++;
    if(!--game.round_delay){primal_finish[0]=PRIMAL_FINISH_DONE;primal_finish[2]=255;}
    return 1;
}
static uint8_t PrimalFinishEffect(uint8_t i,PrimalEffect *out){
    uint8_t owner=GamePrimalFinishOwner();uint8_t record[6];
    AudioRead(PRIMAL_FINISHER_SLOT+GAME_SLOT(game.reaction,owner^1).fraction+(uint32_t)(GAME_SLOT(game.reaction,owner).vy-1)*28+16+(i==owner?0:6),record,6);
    out->descriptor=*(uint16_t *)record;if(out->descriptor==65535)return 0;
    int16_t x=*(int16_t *)(record+2);uint8_t flip=primal_finish[1]>>1;out->face=flip^record[5];
    out->x=GAME_SLOT(game.reaction,owner).vx+16+(flip?-x:x);out->lift=(int8_t)record[4];return 1;
}
