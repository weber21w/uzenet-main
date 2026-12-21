/* Compare complete packed simulation traces against a preserved source build. */
#ifndef GAME_SOURCE
#define GAME_SOURCE "../fifo_display/game.c"
#endif
#include GAME_SOURCE
#include <stdio.h>
static uint32_t hash;
static void digest(const void *ptr,unsigned size){const unsigned char *p=ptr;while(size--)hash=(hash^*p++)*16777619UL;}
#define H(x) digest(&(x),sizeof(x))
static void snapshot(void){
 H(game);H(cpu_due);H(game_prefight);H(game_seconds);H(game_display_wins);H(round_subsecond);H(round_timeout);H(game_fight_voice);
 H(sequence_action);H(sequence_move);H(sequence_age_high);H(sequence_air_bias);H(command_throw_profile);H(command_victim_pose);
 H(game_voice);H(game_sfx);H(game_meter_flash);H(game_super_ko);H(shot_super);H(hurt_voice_next);H(ko_slow);H(ko_divider);
 H(super_motion);H(command_motion);H(super_frame);H(super_combat);H(shot_wait);H(shot_released);H(shot_y);H(teleport_step);
 H(game_meter_event);H(roll_motion);H(roll_buffer);H(presentation_mode);H(presentation_mask);H(presentation_cursor);H(presentation_wait);H(presentation_pose);
 for(uint8_t i=0;i<2;i++){uint16_t pose=GamePose(i);H(pose);uint8_t y=GameShotHeight(i);H(y);}
}
int main(void){
 for(unsigned a=0;a<FIGHTER_COUNT;a++)for(unsigned b=0;b<FIGHTER_COUNT;b++){
  game_player=a;game_opponent=b;game_campaign=1;game_mode=1;game_menu=0;GameReset();
  hash=2166136261UL;uint32_t rng=1+a*31+b*127;uint16_t input[2]={0,0};
  for(unsigned tick=0;tick<1800;tick++){
   if(!(tick%120)){game.super[0]=game.super[1]=144;game.fighter[0].hp=game.fighter[1].hp=144;}
   for(unsigned i=0;i<2;i++)if(!(tick%3)){
    rng=rng*1664525UL+1013904223UL;input[i]=(rng>>16)&(G_UP|G_DOWN|G_LEFT|G_RIGHT|G_B|G_Y|G_A|G_X|G_L|G_R);
    if((tick%120)<18)input[i]=G_CPU_COMMAND|((tick/120+i)%3==0?G_L:(tick/120+i)%3==1?G_R:G_Y);
   }
#ifdef COMBAT_SCRATCH_POISON
   /* The compositor owns these bytes between ticks; no combat value may leak. */
   memset(walk_cache,(tick*109+a*7+b)&255,200);
#endif
   GameStep(input[0],input[1]);snapshot();
  }
  printf("%u %u %08lx\n",a,b,(unsigned long)hash);
 }
 return 0;
}
