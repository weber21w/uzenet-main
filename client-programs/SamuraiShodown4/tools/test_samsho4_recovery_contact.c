/* Test the real melee/projectile dispatch against every recovery frame. */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
 if(argc!=6)return 2;
 unsigned id=atoi(argv[1]),port=atoi(argv[2]),face=atoi(argv[3]),clip=atoi(argv[4]),state=atoi(argv[5]),attacker=port^1;
 game_player=port?0:id;game_opponent=port?id:0;GameReset();game_prefight=0;
 Fighter *a=game.fighter+attacker,*b=game.fighter+port;Ss4Playback *p=ss4+port;
 a->x=b->x=160;a->face=face^1;b->face=face;game.reaction[port].forced=face;
 Ss4State(port,state,clip);Ss4State(attacker,G_PUNCH,SS4_ATTACK);
 unsigned type=0;
 while(type<sizeof(ss4_box_types)/sizeof(*ss4_box_types)&&!((Ss4Type(type,0)&0x80000000UL)&&(Ss4Type(type,0)&0x18)&&!(Ss4Type(type,0)&512)))type++;
 if(type==sizeof(ss4_box_types)/sizeof(*ss4_box_types))return 3;
 ss4[attacker].frame.count=1;ss4[attacker].frame.box[0]=(Ss4Box){type,-100,100,-100,100};
 printf("{\"attack_mask\":%lu,\"frames\":[",(unsigned long)Ss4Type(type,0));unsigned tick=0;
 do{
  uint8_t ground=0;
  for(unsigned k=0;k<(p->frame.count&7);k++){uint32_t m=Ss4Type(p->frame.box[k].type,1);ground|=!!((m&0x40000000UL)&&(m&512));}
  b->state=(p->frame.count&64)?G_DOWNED:G_RISE;
  unsigned melee=!!Ss4Connect(attacker);Game original=game;Ss4Playback saved=*p;
  game.projectile[attacker]=(Projectile){320,1,face^1,0};game.shot_strength[attacker]=game.shot_fraction[attacker]=0;
  Ss4TornadoTick(attacker,0);unsigned shot=game.fighter[port].hp<original.fighter[port].hp;
  game=original;*p=saved;
  printf("%s[%u,%u,%u,%u]",tick?",":"",p->frame.pose,melee,shot,ground);tick++;
 }while(Ss4Advance(p)&&tick<300);
 puts("]}");return tick>=300?4:0;
}
