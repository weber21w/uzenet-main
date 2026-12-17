#include "Engine.h"
#include "Controls.h"
#include "MathsFunctions.h"
#include <string.h>

// Each seat has an action, facing direction, receiver identity and two-tick
// lifetime. Only confirmed simulation inputs write this state, never VSYNC.
uint16_t queuedActions[4];
void clearQueuedActions(){
    memset(queuedActions,0,sizeof queuedActions);
    engine.teams[0].runTicks=engine.teams[1].runTicks=0;
}
void tickQueuedActions(){
    for(uint8_t i=0;i<4;++i){
        uint16_t q=queuedActions[i];
        queuedActions[i]=(q&0x1800)>0x800?q-0x800:0;
    }
}
void Person::performAction(uint8_t action,uint8_t facing){
    if(facing<NoDirection)direction=facing;
    if(action>=IconPass0)passTo(iconTarget(action-IconPass0));
    else if(action==Shoot)tryShoot();
    else tryPass(direction,action);
}
bool Person::useQueuedAction(){
    if(!isSelectedPlayer() || !hasBall())return false;
    uint8_t slot=getTeam()->inputSlot(this);
    uint16_t q=queuedActions[slot];
    queuedActions[slot]=0;
    if(!q || ((q>>7)&15)!=index)return false;
    performAction(q&15,(q>>4)&7);return true;
}
bool Person::controlActions(uint16_t input,uint16_t& pressed,uint8_t facing){
    uint8_t slot=getTeam()->inputSlot(this);
    if(hasBall() && !(input&Input_Btn_L) && (engine.settings.flags&Engine::ChargedShots)){
        if(input&Input_Btn_B){if(shotCharge<30)++shotCharge;}
        if((Platform.readInputUp(slot)&Input_Btn_B) && shotCharge){
            uint8_t charge=shotCharge;shotCharge=0;queuedActions[slot]=0;tryShoot(charge);return true;
        }
        pressed&=~Input_Btn_B;
    }
    if(input&Input_Btn_L)shotCharge=0;
    uint8_t action=0;
    if(pressed&Input_Btn_A)action=input&Input_Btn_L?IconPass0:Pass;
    else if(pressed&Input_Btn_B)action=input&Input_Btn_L?IconPass0+1:Shoot;
    else if(pressed&Input_Btn_X)action=input&Input_Btn_L?IconPass0+2:ThroughPass;
    else if(pressed&Input_Btn_Y)action=input&Input_Btn_L?IconPass0+3:LoftedPass;
    if(hasBall()){
        pressed&=~(Input_Btn_A|Input_Btn_B|Input_Btn_X|Input_Btn_Y);
        if(!action)return useQueuedAction();
        queuedActions[slot]=0;performAction(action,facing<NoDirection?facing:direction);return true;
    }
    if(action && !engine.ball.owner && estimateDistance(x,y,engine.ball.x,engine.ball.y)<24){
        if(facing==NoDirection)facing=direction;
        queuedActions[slot]=action|(uint16_t(facing)<<4)|(uint16_t(index)<<7)|0x1800;
        pressed&=~(Input_Btn_A|Input_Btn_B|Input_Btn_X|Input_Btn_Y);
    }
    return false;
}
