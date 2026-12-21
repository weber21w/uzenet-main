#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "../fifo_display/game.h"
#include "../fifo_display/interactions.h"

static unsigned opponent(unsigned id){return id<3?(id+2)%3:id;}
static void setup(unsigned id,unsigned slot){
    game_player=slot?0:id;game_opponent=opponent(slot?id:0);GameReset();
    game.fighter[0].x=100;game.fighter[1].x=120;
}
int main(void){
    unsigned cases=0;
    for(unsigned id=0;id<FIGHTER_COUNT;id++)for(unsigned slot=0;slot<2;slot++)for(unsigned tech=0;tech<2;tech++){
        setup(id,slot);unsigned cmd=(slot?G_LEFT:G_RIGHT)|G_Y;
        GameStep(slot?0:cmd,slot?cmd:0);
        if(game.fighter[slot].state!=G_THROW){fprintf(stderr,"throw start failed: fighter %u slot %u tech %u state %u\n",id,slot,tech,game.fighter[slot].state);return 1;}
        assert(game.fighter[slot^1].state==G_THROWN);
        unsigned poses=0,pose=GamePose(slot),damage=0;
        unsigned flags=game.throw_flags;if(tech)game.throw_flags|=2;
        InteractionProfile p=InteractionAt(slot);
        for(unsigned t=0;t<p.count;t++){
            ThrowFrame f=ThrowAt(slot,t);damage+=tech&&id!=2?f.damage/2:f.damage;
        }
        game.throw_flags=flags;
        if(id==2)assert(damage==(tech?12:15));
        for(unsigned t=0;t<p.count;t++){
            unsigned escape=tech&&t==0?((slot?G_RIGHT:G_LEFT)|G_Y):0;
            GameStep(slot?escape:0,slot?0:escape);
            poses|=GamePose(slot)!=pose;
        }
        assert(poses&&game.fighter[slot].state==G_IDLE);
        assert(game.fighter[slot^1].hp==G_MAX_HP-damage);
        if(tech)assert(!game.reaction[slot^1].forced);
        cases++;
    }
    setup(0,0);game.fighter[1].state=G_BLOCK;game.fighter[1].age=20;
    GameStep(G_RIGHT|G_Y,0);assert(game.fighter[0].state!=G_THROW);
    setup(0,0);game.fighter[1].lift=10;GameStep(G_RIGHT|G_Y,0);assert(game.fighter[0].state!=G_THROW);
    setup(0,0);GameStep(G_RIGHT|G_Y,0);
    for(unsigned t=0;t<4;t++)GameStep(0,0);
    GameStep(0,G_LEFT|G_Y);assert(!(game.throw_flags&2));
    setup(0,0);game.dizzy[1]=15;game.dizzy_timer[1]=2;
    GameStep(0,0);assert(game.dizzy[1]==15);GameStep(0,0);assert(!game.dizzy[1]);
    setup(0,0);game.dizzy_pending=2;game.damage_random=15;
    GameStep(0,0);assert(game.fighter[1].state==G_DIZZY&&game.dizzy_threshold[1]==45);
    unsigned before=game.dizzy[1];GameStep(0,G_RIGHT|G_B);assert(game.dizzy[1]==before-3);
    for(unsigned t=0;t<180;t++)GameStep(0,0);
    assert(game.fighter[1].state==G_IDLE);
    setup(0,0);game.fighter[1].x=132;game.dizzy[1]=39;
    for(unsigned t=0;t<30&&!game.dizzy_pending;t++)GameStep(t?0:G_B,0);
    assert(game.dizzy_pending&2);assert(game.fighter[1].state==G_FALL);
    for(unsigned t=0;t<250&&game.fighter[1].state!=G_DIZZY;t++)GameStep(0,0);
    assert(game.fighter[1].state==G_DIZZY);
    assert(!game.juggle_hits[1]&&!game.special_contacts[1]&&!game.combo_hits[1]);
    game.fighter[0].x=100;game.fighter[1].x=132;
    unsigned dizzy_hp=game.fighter[1].hp;
    for(unsigned t=0;t<30&&game.fighter[1].hp==dizzy_hp;t++)GameStep(t?0:G_B,0);
    assert(game.fighter[1].hp<dizzy_hp&&game.fighter[1].state!=G_DIZZY);
    setup(0,0);game.fighter[1].x=132;
    for(unsigned t=0;t<30;t++)GameStep(t?0:G_B,G_RIGHT);
    assert(!game.dizzy[1]&&!game.dizzy_pending);
    printf("PASS: %u mirrored roster throws/defensive falls, damage, animation completion, throw eligibility, dizzy decay and input recovery\n",cases);
}
