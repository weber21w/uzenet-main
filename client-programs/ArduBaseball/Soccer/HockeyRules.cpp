#include "Engine.h"
#include "Controls.h"

bool Match::benched(uint8_t player){
    for(uint8_t n=0;n<4;++n)if(box[n]==player+1)return true;
    return false;
}
uint8_t Match::strength(uint8_t team){
    uint8_t active=4;
    for(uint8_t n=0;n<4;++n)if(box[n] && engine.people[box[n]-1].team==team)--active;
    return active;
}
void Match::release(uint8_t slot){
    Person& p=engine.people[box[slot]-1];box[slot]=0;penaltyTicks[slot]=0;
    p.x=PITCH_LEFT+12;p.y=p.getTeam()->isTopHalf()?70:250;
    p.state=Person::Standing;p.skateX=p.skateY=p.shotCharge=0;
}
void Match::faceoff(int16_t x,int16_t y,uint8_t reason){
    setState(KickOff);rule=reason;clearQueuedActions();
    engine.ball.setPosition(x,y);engine.ball.lastOwner=nullptr;
    engine.ball.velocityX=engine.ball.velocityY=engine.ball.velocityZ=0;
    engine.ball.fixedZ=engine.ball.z=0;lastPuckY=y;
    teleportPlayersToFormationPositions();
    for(uint8_t t=0;t<2;++t){
        Person* centre=nullptr;
        for(uint8_t i=1;i<5;++i){
            Person& p=engine.teams[t].players[i];
            if(p.isBenched())continue;
            p.y=max(PITCH_TOP+8,min(PITCH_BOTTOM-8,p.y+y-CENTER_MARK_Y));
            p.state=Person::Standing;p.skateX=p.skateY=p.shotCharge=0;centre=&p;
        }
        if(centre){centre->x=x;centre->y=y+(t? -10:10);}
    }
    if(reason){
        Platform.playSound(Sounds::whistle);
        engine.renderer.showLargeMessage(reason==Icing?PSTR("ICING"):reason==Offside?PSTR("OFFSIDE"):PSTR("FOUL"));
        engine.setCameraFocus(x,y);
    }
}
void Match::penalize(Person* player){
    if(state!=Playing || player->team>1 || player->isGoalie() || player->isBenched())return;
    if(strength(player->team)>2){
        for(uint8_t n=0;n<4;++n)if(!box[n]){
            box[n]=player->index+1;penaltyTicks[n]=120u*TARGET_FRAMERATE;
            player->state=Person::Fallen;
            Team* team=player->getTeam();team->shouldCycleSelectedPlayer=team->cycleSecond=true;
            break;
        }
    }
    faceoff(engine.ball.x<128?65:190,player->getTeam()->isTopHalf()?78:242,Minor);
}
void Match::recordClear(){
    icing=0;
    if(state!=Playing || !engine.ball.lastOwner)return;
    Team* t=engine.ball.lastOwner->getTeam();if(!t)return;
    uint8_t team=engine.ball.lastOwner->team;
    if(strength(team)<strength(team^1))return;
    bool down=t->isTopHalf();
    if(down ? engine.ball.y<160 && engine.ball.velocityY>0 : engine.ball.y>160 && engine.ball.velocityY<0)icing=team+1;
}
bool Match::rules(){
    Ball& puck=engine.ball;
    if(icing){
        uint8_t team=icing-1;bool down=engine.teams[team].isTopHalf();
        if(down ? puck.y>=PITCH_BOTTOM : puck.y<=PITCH_TOP){
            if(puck.x<GOAL_NET_X1 || puck.x>GOAL_NET_X2 || puck.z>GOAL_BAR_Z1){
                faceoff(puck.x<128?65:190,down?78:242,Icing);return true;
            }
            icing=0; // A puck entering the goal is not icing.
        }
    }
    for(uint8_t t=0;t<2;++t){
        bool down=engine.teams[t].isTopHalf();uint16_t line=down?216:104;
        bool entry=down?lastPuckY<=line && puck.y>line:lastPuckY>=line && puck.y<line;
        if(entry && puck.lastOwner && puck.lastOwner->team==t){
            for(uint8_t i=1;i<5;++i){
                Person& p=engine.teams[t].players[i];
                if(p.index+1!=entryOwner && !p.isBenched() && (down?p.y>line:p.y<line)){offside=t+1;break;}
            }
        }
        if(offside==t+1){
            bool ahead=false;
            for(uint8_t i=1;i<5;++i){Person& p=engine.teams[t].players[i];if(!p.isBenched() && (down?p.y>line:p.y<line))ahead=true;}
            if(!ahead || (down?puck.y<=line:puck.y>=line))offside=0;
            else if((puck.owner && puck.owner->team==t) || touch==t+1 || puck.isInsideTopNet() || puck.isInsideBottomNet()){
                faceoff(puck.x<128?65:190,down?208:112,Offside);return true;
            }
        }
    }
    lastPuckY=puck.y;return false;
}

void Match::drawRulesHud(){
    if(rule || offside){
        static const uint8_t tags[] PROGMEM={0,0,21,15,27,31,25,26}; // IC, OS, MN
        uint8_t tag=rule?rule:Match::Offside;
        hudTiles[20]=pgm_read_byte(tags+tag*2);hudTiles[21]=pgm_read_byte(tags+tag*2+1);
    }
    for(uint8_t t=0;t<2;++t)if(strength(t)<4){
        uint8_t at=t?18:10;hudTiles[at]=3+strength(t); // active skaters beside W/R
    }
    uint8_t soon=255;
    for(uint8_t n=0;n<4;++n)if(box[n] && (soon==255 || penaltyTicks[n]<penaltyTicks[soon]))soon=n;
    if(soon!=255){
        uint8_t seconds=(penaltyTicks[soon]+29)/30;
        hudTiles[5]=engine.people[box[soon]-1].team?30:35;
        hudTiles[6]=3+seconds/100;hudTiles[7]=3+(seconds/10)%10;hudTiles[8]=3+seconds%10;
    }
}
