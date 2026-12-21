#include "../fifo_display/game.c"
#include <assert.h>
#include <stdio.h>
static void reset(void){game_menu=game_campaign=game_player=game_opponent=0;GameReset();}
int main(void){
 const uint16_t pad[]={2,512,1024,1,256,2048};
 for(unsigned n=0;n<6;n++){
  reset();GameStep(GameController(pad[n]),0);
  assert(game.normal_move[0]==n);
  assert(game.fighter[0].state==(n<3?G_PUNCH:G_KICK));
 }
 assert(GameController(4095)==4095);
 reset();for(unsigned n=0;n<59;n++)GameStep(0,0);assert(game_seconds==99);
 GameStep(0,0);assert(game_seconds==98);
 game.hitstop=60;for(unsigned n=0;n<60;n++)GameStep(0,0);assert(game_seconds==98);
 game_prefight=60;for(unsigned n=0;n<60;n++)GameStep(0,0);assert(game_seconds==98);
 for(unsigned winner=0;winner<3;winner++){
  reset();game_seconds=1;round_subsecond=1;
  game.fighter[0].hp=winner==1?50:100;game.fighter[1].hp=winner==0?50:100;
  game.fighter[0].wins=game.fighter[1].wins=1;
  game.projectile[0].active=1;game.projectile[1].active=1;
  GameStep(0,0);assert(!game_seconds&&round_timeout);
  assert(!game.projectile[0].active&&!game.projectile[1].active);
  assert(game.match_over==(winner<2?winner+1:0));
  assert(game.fighter[0].hp==(winner==1?50:100));
  for(unsigned t=0;t<180;t++)GameStep(G_UP|G_B,G_UP|G_B);
  if(winner==2){assert(game_seconds==99&&!round_timeout&&game.fighter[0].wins==1&&game.fighter[1].wins==1);}
  else{assert(!game.round_delay&&game.match_over==winner+1&&presentation_mode==2);}
 }
 /* Every roster pair retains the victim's actual entry pose while the
    source throw has not yet selected its victim script. */
 for(unsigned a=0;a<FIGHTER_COUNT;a++)for(unsigned b=0;b<FIGHTER_COUNT;b++){
  reset();game_player=a;game_opponent=b<3?(b+2)%3:b;GameReset();
  game.fighter[0].x=100;game.fighter[1].x=120;
  uint16_t entry=GamePose(1);GameStep(G_RIGHT|G_Y,0);
  assert(game.fighter[0].state==G_THROW);
  if(game.fighter[1].age==255)assert(GamePose(1)==entry);
  InteractionProfile profile=InteractionAt(0);
  for(unsigned t=1;t<profile.count;t++){
   GameStep(0,0);if(game.fighter[1].state!=G_THROWN)break;
   ThrowFrame f=ThrowAt(0,t);assert(game.fighter[1].age==f.victim_pose);
   assert(GamePose(1)==(f.victim_pose==255?entry:selected_fighters[1].pose_base+ThrownPose(1,f.victim_pose)));
  }
 }
 puts("PASS: six physical buttons, active timer/pause, both timeout winners, draw replay, 144 throw victim combinations");
}
