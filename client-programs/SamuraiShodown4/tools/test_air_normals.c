#include "../fifo_display/game.h"
#include "../fifo_display/sequence_moves.h"
#include <assert.h>
#include <stdio.h>
static unsigned slot,identity,direction;
static void step(unsigned input){GameStep(slot?0:input,slot?input:0);}
static void reset(void){
 game_player=slot?0:identity;game_opponent=slot?(identity<3?(identity+2)%3:identity):0;
 game_menu=game_campaign=0;game_mode=1;GameReset();
 game.fighter[slot].x=180;game.fighter[slot^1].x=direction==1?0:368;
}
int main(void){
 const unsigned buttons[]={G_B,G_Y,G_L,G_A,G_X,G_R};
 unsigned cases=0;
 for(identity=2;identity<FIGHTER_COUNT;identity++)for(slot=0;slot<2;slot++)
 for(direction=0;direction<3;direction++){
  unsigned input=G_UP|(direction==1?G_RIGHT:direction==2?G_LEFT:0);
  unsigned lift[100],pose[100],length=0;int x[100];
  reset();step(input);
  while(game.fighter[slot].state==G_SUPER){
   assert(length<100);pose[length]=GamePose(slot);lift[length]=game.fighter[slot].lift;x[length++]=game.fighter[slot].x;step(0);
  }
  for(unsigned b=0;b<6;b++)for(unsigned timing=0;timing<3;timing++){
   unsigned start=timing==0?6:timing==1?20:length-9,seen=0;
   reset();step(input);
   for(unsigned t=0;t<length;t++){
    Fighter *f=&game.fighter[slot];
    assert(f->state==G_SUPER&&f->lift==lift[t]&&f->x==x[t]);
    if(!f->lift)assert(GamePose(slot)==pose[t]);
    if(t>start&&f->air_attack!=255){
     unsigned move=18+(direction?6:0)+b;
     SuperFrame frame=SequenceFrameAt(slot,move,13+t-start-1);
     if(GamePose(slot)!=selected_fighters[slot].pose_base+frame.pose){
      fprintf(stderr,"pose id=%u slot=%u dir=%u button=%u t=%u start=%u\n",identity,slot,direction,b,t,start);assert(0);
     }
     seen++;
    }
    step(t==start?buttons[b]:0);
   }
   if(!seen||game.fighter[slot].state!=G_IDLE){fprintf(stderr,"end id=%u slot=%u dir=%u b=%u timing=%u seen=%u state=%u len=%u air=%u\n",identity,slot,direction,b,timing,seen,game.fighter[slot].state,length,game.fighter[slot].air_attack);assert(0);}cases++;
  }
 }
 /* The selected records must also reach collision resolution, not only poses. */
 slot=0;direction=0;
 for(identity=2;identity<FIGHTER_COUNT;identity++)for(unsigned b=0;b<6;b++){
  unsigned hit=0;
  for(unsigned target_lift=0;target_lift<=40&&!hit;target_lift+=20)
  for(unsigned timing=6;timing<=54&&!hit;timing+=4)for(unsigned gap=24;gap<=80&&!hit;gap+=8){
   reset();if(timing>=SequenceProfileAt(0,4).count-4u)continue;
   game.fighter[1].x=180+gap;step(G_UP);
   for(unsigned t=0;t<85;t++){
    /* A raised collision target also covers high air-to-air normals. */
    game.fighter[1].lift=target_lift;step(t==timing?buttons[b]:0);
    if(game.fighter[1].hp<G_MAX_HP){assert(game.fighter[0].air_attack&&game.fighter[0].lift);hit=1;break;}
   }
  }
  if(!hit){fprintf(stderr,"no damage id=%u button=%u\n",identity,b);assert(0);}
 }
 printf("PASS: %u air normals, both players, six buttons, three directions and early/mid/late inputs; original jump trajectories preserved\n",cases);
}


