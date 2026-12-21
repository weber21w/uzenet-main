#include "../fifo_display/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *trace;
static unsigned baseline;
static void snapshot(void){
    if(trace){uint16_t poses[2]={GamePose(0),GamePose(1)};fwrite(&game,sizeof game,1,trace);fwrite(poses,sizeof poses,1,trace);}
}
static void step(unsigned slot,unsigned pad,unsigned other){GameStep(slot?other:pad,slot?pad:other);snapshot();}
int main(int argc,char **argv){
    if(argc>1){trace=fopen(argv[1],"wb");assert(trace);}
    baseline=argc>2&&!strcmp(argv[2],"baseline");
    unsigned cases=0,hits=0,blocks=0,misses=0;
    const unsigned ages[3]={92,89,88},punches[3]={G_B,G_B|G_Y,G_B|G_Y|G_L};
    for(unsigned slot=0;slot<2;slot++)for(unsigned face=0;face<2;face++)
    for(unsigned family=0;family<2;family++)
    for(unsigned level=0;level<3;level++)for(unsigned mode=0;mode<3;mode++){
        game_player=slot?0:5;game_opponent=slot?5:2;game_mode=1;GameReset();game.super[slot]=144;
        game.fighter[slot].x=mode==2?(face?368:0):(face?240:128);
        game.fighter[slot^1].x=mode==2?(face?0:368):(face?220:148);
        unsigned forward=face?G_LEFT:G_RIGHT,guard=mode==1?(forward|G_DOWN):0;
        unsigned motion=family?(face?G_RIGHT:G_LEFT):forward;
        for(unsigned q=0;q<2;q++){
            step(slot,G_DOWN,guard);step(slot,G_DOWN|motion,guard);step(slot,motion|(q?punches[level]:0),guard);
        }
        assert(game.fighter[slot].state==G_SUPER&&game.super[slot]==144-48*(level+1));
        if(!baseline)assert(game_voice[slot]==VOICE_NONE);
        unsigned startup=0,followup=0,blocked=0;
        for(unsigned t=0;t<400;t++){
            if(game_sfx[slot^1]>=SFX_SPARK+SFX_BLOCK_LIGHT&&game_sfx[slot^1]<=SFX_SPARK+SFX_BLOCK_HARD)blocked++;
            if(!baseline&&game_voice[slot]!=VOICE_NONE){
                if(family){assert(game_voice[slot]==VOICE_THROW);assert(game.fighter[slot].age==(level?19:15));startup++;}
                else if(game_voice[slot]==VOICE_SUPER){assert(game.fighter[slot].age==19);startup++;}
                else{assert(game_voice[slot]==VOICE_THROW&&game.fighter[slot].age==ages[level]);followup++;}
            }
            step(slot,0,guard);
        }
        if(!baseline)assert(startup==1&&followup==!family);
        assert(game.fighter[slot].state==G_IDLE);
        if(mode==0){if(!family)assert(game.fighter[slot^1].hp<144);hits++;}
        if(mode==1){if(!family)assert(blocked&&game.fighter[slot^1].hp>120);blocks++;}
        if(mode==2){assert(game.fighter[slot^1].hp==144);misses++;}
        cases++;
    }
    for(unsigned slot=0;slot<2;slot++)for(unsigned face=0;face<2;face++)
    for(unsigned strength=0;strength<3;strength++){
        game_player=slot?0:6;game_opponent=slot?6:2;game_mode=1;GameReset();
        game.fighter[slot].x=face?240:128;game.fighter[slot^1].x=face?128:240;
        unsigned back=face?G_RIGHT:G_LEFT,button=(unsigned[]){G_B,G_Y,G_L}[strength];
        step(slot,G_DOWN,0);step(slot,G_DOWN|back,0);step(slot,back|button,0);
        assert(game.fighter[slot].state==G_SUPER);
        unsigned cues=0;
        for(unsigned t=0;t<120;t++){
            if(!baseline&&game_voice[slot]!=VOICE_NONE){
                assert(game_voice[slot]==VOICE_UPPERCUT&&game.fighter[slot].age==18);cues++;
            }
            step(slot,0,0);
        }
        if(!baseline)assert(cues==1);
        assert(game.fighter[slot].state==G_IDLE);
    }
    /* Gen's metadata bit must not leak into a later legacy fighter. Ken's
     * super has no secondary fireball/throw cue, even after a Gen round. */
    game_player=0;game_opponent=0;GameReset();game.super[1]=144;
    for(unsigned q=0;q<2;q++){
        step(1,G_DOWN,0);step(1,G_DOWN|G_LEFT,0);step(1,G_LEFT|(q?G_B:0),0);
    }
    assert(game.fighter[1].state==G_SUPER&&game_voice[1]==VOICE_SUPER);
    for(unsigned t=0;t<250;t++){step(1,0,0);assert(game_voice[1]==VOICE_NONE);}
    if(trace)fclose(trace);
    printf("PASS: %u Gen cases: %u hit / %u block / %u miss, both slots/facings, all levels%s\n",cases,hits,blocks,misses,
           baseline?" (prior gameplay reference)":"; both super families, 12 Guy elbows and clean Gen-to-Ken reset");
}
