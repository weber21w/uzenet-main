#define RULES_TEST
#include "stats_smoke.c"
static unsigned keeper_x,keeper_y;
static void bench(cu_state_cpu_t*c,unsigned slot,unsigned player,unsigned ticks){
 c->sram[M+BOX+slot]=player+1;putword(c,M+PENALTY_TICKS+slot*2,ticks);c->sram[P(player)+PERSON_STATE]=3;
}
static void rule_setup(cu_state_cpu_t*c){
 setup_stats(c);
 for(unsigned i=0;i<10;i++)putword(c,P(i)+PERSON_Y,i<5?180:140);
}
static void dispatch_rule(cu_state_cpu_t*c){
 if(!stage)rule_setup(c);
 if(which<12){
  unsigned team=which&1,down=team;
  putword(c,B+OWNER,0);putword(c,B+LAST_OWNER,P(team?9:4));putword(c,B+2,down?100:220);putword(c,B+VY,down?100:-100);
  if(which==2||which==3)putword(c,B+2,160);
  if(which==4||which==5)putword(c,B+VY,down?-100:100);
  if(which==6||which==7)bench(c,0,team?8:3,90);
  if(which==8||which==9){bench(c,0,3,90);bench(c,1,8,90);}
  if(which==10||which==11){c->sram[M+MATCH_HALF]=1;putword(c,B+2,down?220:100);putword(c,B+VY,down?-100:100);}
  invoke(c,CLEAR_ICE_PC,M);return;
 }
 if(which>=12&&which<=17){
  unsigned team=(which-12)&1;putword(c,B+OWNER,0);putword(c,B+LAST_OWNER,P(team?9:4));
  c->sram[M+ICING]=team+1;putword(c,B,which>=16?128:65);putword(c,B+2,team?290:30);putword(c,M+LAST_PUCK_Y,team?280:40);
  if(which==14||which==15){c->sram[M+ICING]=0;}
  invoke(c,RULES_PC,M);return;
 }
 if(which>=18&&which<=21){
  c->sram[M+ICING]=1;invoke(c,BALL_SET_OWNER_PC,B);reg(c,22,P(which==18?1:which==19?8:which==20?5:4));return;
 }
 if(which>=22&&which<=35){
  unsigned team=(which-22)&1,down=team;unsigned carrier=team?9:4,other=team?8:3;
  putword(c,B+LAST_OWNER,P(carrier));putword(c,B+OWNER,which>=26?0:P(carrier));
  putword(c,B+2,down?220:100);putword(c,M+LAST_PUCK_Y,down?212:108);
  putword(c,P(carrier)+PERSON_Y,down?218:102);c->sram[M+ENTRY_OWNER]=carrier+1;
  putword(c,P(other)+PERSON_Y,which==24||which==25?(down?210:110):(down?224:96));
  if(which==28||which==29)c->sram[M+TOUCH]=team+1;
  if(which==30||which==31){c->sram[M+ENTRY_OWNER]=0;putword(c,B+OWNER,P(carrier));}
  if(which==32||which==33){c->sram[M+OFFSIDE]=team+1;putword(c,M+LAST_PUCK_Y,down?221:99);putword(c,P(carrier)+PERSON_Y,down?200:120);putword(c,P(other)+PERSON_Y,down?200:120);}
  if(which==34||which==35){bench(c,0,other,100);putword(c,B+OWNER,P(carrier));}
  invoke(c,RULES_PC,M);return;
 }
 if(which>=36&&which<=39){
  c->sram[M+OFFSIDE]=1;putword(c,B+LAST_OWNER,P(4));putword(c,B+OWNER,which==36?P(4):0);putword(c,P(3)+PERSON_Y,90);
  putword(c,B+2,which==38?110:which==39?30:90);putword(c,M+LAST_PUCK_Y,90);
  if(which==37)c->sram[M+TOUCH]=1;
  if(which==39){putword(c,B,128);putword(c,B+6,128*16);putword(c,B+8,30*16);}
  invoke(c,RULES_PC,M);return;
 }
 if(which>=40&&which<=43){invoke(c,PENALIZE_PC,M);reg(c,22,P(which==40?3:which==41?8:which==42?0:10));return;}
 if(which==44){bench(c,0,3,900);invoke(c,PENALIZE_PC,M);reg(c,22,P(2));return;}
 if(which==45){bench(c,0,3,900);invoke(c,PENALIZE_PC,M);reg(c,22,P(3));return;}
 if(which==46){bench(c,0,3,900);putword(c,M+MATCH_STATE,0);invoke(c,MATCH_UPDATE_PC,M);return;}
 if(which==47||which==48){bench(c,0,3,which==47?2:1);invoke(c,MATCH_UPDATE_PC,M);return;}
 if(which>=49&&which<=52){
  bench(c,0,8,100);if(which==50)bench(c,1,3,100);if(which==51)bench(c,1,7,200);
  invoke(c,GOAL_PC,M);reg(c,22,T(which==52?1:0));return;
 }
 if(which==53){bench(c,0,3,100);invoke(c,PERSON_UPDATE_PC,P(3));return;}
 if(which==54){bench(c,0,3,100);invoke(c,PASS_TO_PC,P(4));reg(c,22,P(3));reg(c,20,1);return;}
 if(which==55){bench(c,0,3,100);c->sram[T(0)+SELECTED-1]=1;putword(c,T(0)+SELECTED,P(3));invoke(c,SWITCH_PC,T(0));return;}
 if(which==56){bench(c,0,3,3600);invoke(c,RULE_HUD_PC,M);return;}
 if(which==57){c->sram[M+OFFSIDE]=1;invoke(c,RULE_HUD_PC,M);return;}
 if(which==58){bench(c,0,3,10);invoke(c,MATCH_RESET_PC,M);return;}
 if(which>=59&&which<=61){
  unsigned victim=which==61?5:8;int y=which==61?50:180;
  putword(c,P(3)+PERSON_X,106);putword(c,P(3)+PERSON_Y,y);c->sram[P(3)+PERSON_STATE]=4;c->sram[P(3)+ANIMATION_FRAME]=0;
  putword(c,P(victim)+PERSON_X,109);putword(c,P(victim)+PERSON_Y,y);
  putword(c,B+OWNER,which==59?0:P(victim));
  putword(c,B,which==59?180:109);putword(c,B+2,y);putword(c,B+6,word(c,B)*16);putword(c,B+8,y*16);
  invoke(c,PERSON_UPDATE_PC,P(3));return;
 }
 if(which==62){bench(c,0,1,100);bench(c,1,2,100);invoke(c,PENALIZE_PC,M);reg(c,22,P(3));return;}
 if(which>=63&&which<=66){
  unsigned team=which%2==0;putword(c,B+2,which<65?160:team?230:90);c->sram[M+OFFSIDE]=which>=65?team+1:0;
  invoke(c,FORMATION_PC,T(team));reg(c,22,1);reg(c,20,BUFFER+100);reg(c,18,BUFFER+102);return;
 }
 if(which==67){
  if(!stage){bench(c,0,3,90);putword(c,T(0)+SELECTED,P(3));c->sram[T(0)+SELECTED-1]=1;for(unsigned i=1;i<5;i++)if(i!=3)c->sram[P(i)+PERSON_STATE]=2;}
  else c->sram[P(2)+PERSON_STATE]=0;
  invoke(c,SWITCH_PC,T(0));return;
 }
 if(which==68){bench(c,0,8,200);bench(c,1,7,100);invoke(c,GOAL_PC,M);reg(c,22,T(0));return;}
 if(which==69){bench(c,0,4,300);invoke(c,FACEOFF_PC,M);reg(c,22,65);reg(c,20,112);reg(c,18,2);return;}
 if(which==70||which==71){
  unsigned team=which%2;c->sram[M+ICING]=team+1;putword(c,B+OWNER,0);putword(c,B+LAST_OWNER,P(team?9:4));
  putword(c,B,128);putword(c,B+2,team?290:30);putword(c,B+4,30);putword(c,B+10,30*16);invoke(c,RULES_PC,M);return;
 }
 if(which>=72&&which<=75){
  unsigned team=which%2,player=team?5:0;
  if(!stage){putword(c,P(player)+PERSON_X,128);invoke(c,FORMATION_PC,T(team));reg(c,22,0);reg(c,20,BUFFER+100);reg(c,18,BUFFER+102);return;}
  putword(c,P(player)+PERSON_X,keeper_x);putword(c,P(player)+PERSON_Y,keeper_y);invoke(c,MOVE_PC,P(player));reg(c,22,1);reg(c,20,0);return;
 }
 complete=1;
}
static void check_rule(cu_state_cpu_t*c){
 unsigned icing=c->sram[M+ICING],off=c->sram[M+OFFSIDE],rule=c->sram[M+RULE];
 if(which<12)assert(icing==((which<2||which>=8)?(which%2+1):0));
 else if(which<=17){assert(rule==(which<14?1:0));if(which<14){assert(word(c,B+2)==(which%2?78:242));assert(!icing && !word(c,B+OWNER));}}
 else if(which<=21)assert(!icing);
 else if(which<=35){
  unsigned called=which==22||which==23||which==28||which==29||which==30||which==31;
  assert(rule==(called?2:0));
  if(which==26||which==27)assert(off==which%2+1);
  if(which==32||which==33||which==34||which==35)assert(!off);
 }else if(which<=39)assert(rule==(which==38?0:2));
 else if(which<=43){assert(c->sram[M+BOX]==(which==40?4:which==41?9:0));assert(rule==(which<42?3:0));}
 else if(which==44)assert(c->sram[M+BOX]==4 && c->sram[M+BOX+1]==3 && word(c,M+PENALTY_TICKS+2)==3600);
 else if(which==45)assert(word(c,M+PENALTY_TICKS)==900);
 else if(which==46)assert(word(c,M+PENALTY_TICKS)==900);
 else if(which==47)assert(word(c,M+PENALTY_TICKS)==1 && c->sram[M+BOX]);
 else if(which==48)assert(!c->sram[M+BOX] && c->sram[P(3)+PERSON_STATE]==0);
 else if(which>=49&&which<=52){assert(!!c->sram[M+BOX]==(which==50||which==52));if(which==51)assert(c->sram[M+BOX+1]==8);}
 else if(which==53)assert(c->sram[P(3)+PERSON_STATE]==3 && word(c,P(3)+PERSON_Y)==180);
 else if(which==54)assert(!c->sram[T(0)+STATS+2]);
 else if(which==55)assert(word(c,T(0)+SELECTED)!=P(3));
 else if(which==56)assert(c->sram[HUD+5]==35 && c->sram[HUD+6]==4 && c->sram[HUD+7]==5 && c->sram[HUD+8]==3 && c->sram[HUD+10]==6);
 else if(which==57)assert(c->sram[HUD+20]==27 && c->sram[HUD+21]==31);
 else if(which==58)assert(!c->sram[M+BOX] && !icing && !off);
 if(which>=59&&which<=61){assert(rule==(which==60?0:3));assert(c->sram[M+BOX]==(which==60?0:4));if(which==60)assert(word(c,B+OWNER)==P(3));}
 if(which==62)assert(!c->sram[M+BOX+2] && rule==3);
 if(which>=63&&which<=66){int y=(int16_t)word(c,BUFFER+102);assert(which%2==0?y<=212:y>=108);}
 if(which==67){if(!stage){assert(c->sram[T(0)+SELECTED-1]);stage++;return;}assert(word(c,T(0)+SELECTED)==P(2));}
 if(which==68)assert(c->sram[M+BOX]==9 && !c->sram[M+BOX+1]);
 if(which==69)assert(c->sram[M+BOX]==5 && word(c,P(3)+PERSON_X)==65 && word(c,P(3)+PERSON_Y)==122 && !word(c,B+OWNER));
 if(which==70||which==71)assert(rule==1);
 if(which>=72&&which<=75){
  if(!stage){
   assert(word(c,BUFFER+102)==(which%2?38:282));keeper_x=word(c,BUFFER+100);keeper_y=word(c,BUFFER+102);
   if(which>=74){stage++;return;}
  }else assert(word(c,P(which%2?5:0)+PERSON_X)==keeper_x+1);

 }
 which++;stage=0;
}
static boole rule_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 if(active && pc==return_pc){

  assert((c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8)==return_sp);
  check_rule(c);memcpy(c->iors,registers,32);c->iors[CU_IO_SREG]=flags;active=0;
 }else if(!active&&!complete&&pc==UPDATE_PC&&c->sram[ENG_ADDR+GAMESTATE]!=0)dispatch_rule(c);
 observe(pc);return FALSE;
}
int main(int argc,char**argv){
 assert(argc==2&&load_hex(argv[1]));memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(rule_hook);
 for(unsigned f=0;f<600;f++){
  cu_ctr_setsnes(0,f>=60&&f<66?CU_CTR_SNES_M_B:0);unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(complete){assert(which==76&&!bad_r1&&!bad_transpose&&!oracle_errors);puts("PASS 76 native rules scenarios: icing/direction/halves/strength/touches/goals; offside/entries/carrier/delayed touch/first-touch/tag-up/goal/box exclusions; minors/two skaters/expiry/stoppage clock/power-play goal/even strength; benched movement/passing/selection; HUD and reset");return 0;}
 }return 1;
}
