/* Actual controller recognizer, loaded animation directories and placement. */
#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv){
    assert(argc==6);
    unsigned strength=atoi(argv[1]),slot=atoi(argv[2]),face=atoi(argv[3]);
    unsigned moving=atoi(argv[4]),edge=atoi(argv[5]),victim=slot^1;
    game_player=game_opponent=4;GameReset();
    game.fighter[slot].x=face?240:80;
    game.fighter[victim].x=edge?(face?ARENA_RIGHT-16:16):160;
    if(edge)game.fighter[slot].x=face?ARENA_RIGHT-6:6;
    uint16_t away=face?G_RIGHT:G_LEFT;
    unsigned buttons[]={G_B,G_Y,G_X};
    #define STEP(mask) GameStep(slot?0:(mask),slot?(mask):0)
    for(unsigned n=0;n<4;n++)STEP(0);
    for(unsigned n=0;n<4;n++)STEP(G_DOWN);
    for(unsigned n=0;n<4;n++)STEP(G_DOWN|away);
    STEP(away|buttons[strength]);
    assert(game.fighter[slot].state==G_UPPERCUT);
    unsigned cast=game_sfx[slot];assert(cast);
    unsigned hidden=0,turn=999,warp=999,expected_face=face;int destination=-1;
    for(unsigned tick=1;tick<100;tick++){
        if(moving&&tick==25)game.fighter[victim].x+=moving==2?(face?120:-120):(face?-40:40);
        if(tick==31)expected_face=(game.fighter[slot].x>game.fighter[victim].x)^(strength==2);
        STEP(0);
        Fighter *f=game.fighter+slot;
        if(f->face!=face&&turn==999)turn=tick;
        if(f->state==G_UPPERCUT&&!(ss4[slot].frame.count&7))hidden++;
        if(warp==999&&f->state==G_UPPERCUT&&(ss4[slot].frame.count&128)){
            warp=tick;
            int distance=strength?32:255;
            int fixed=game.fighter[victim].x*2+ss4[victim].fraction+(expected_face?distance:-distance);
            int expected=Clamp(fixed>>1);
            assert(f->face==expected_face&&f->x==expected);
            assert(ss4[slot].fraction==(fixed>=0&&fixed<=ARENA_RIGHT*2?(fixed&1):0));
            destination=f->x;
        }
    }
    assert(warp==33&&hidden>0);
    assert(expected_face!=face?turn==31:turn==999);
    assert(game.fighter[slot].state==G_IDLE&&game.fighter[slot].hp==252&&game.fighter[victim].hp==252);
    printf("{\"strength\":%u,\"slot\":%u,\"face\":%u,\"moving\":%u,\"edge\":%u,\"warp\":%u,\"turn\":%u,\"hidden_ticks\":%u,\"destination\":%d}\n",
           strength,slot,face,moving,edge,warp,turn,hidden,destination);
    return 0;
}
