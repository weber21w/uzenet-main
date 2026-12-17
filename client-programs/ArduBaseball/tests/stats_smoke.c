/* Match statistics through real AVR methods and confirmed input records. */
#define main unused_base_main
#include "emulator_smoke.c"
#undef main
#include <assert.h>
#define P(i) (ENG_ADDR+PEOPLE+(i)*PERSON_SIZE)
#define T(i) (ENG_ADDR+TEAMS+(i)*TEAM_SIZE)
#define B (ENG_ADDR+BALL)
#define M (ENG_ADDR+MATCH)
static unsigned which,stage,active,return_pc,return_sp,complete;
static uint8_t registers[32],flags;
static void reg(cu_state_cpu_t*c,unsigned r,unsigned v){c->iors[r]=v;c->iors[r+1]=v>>8;}
static void invoke(cu_state_cpu_t*c,unsigned pc,unsigned self){
 memcpy(registers,c->iors,32);flags=c->iors[CU_IO_SREG];return_pc=c->pc;
 return_sp=c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8;unsigned sp=return_sp;
 c->sram[(sp--)&4095]=return_pc;c->sram[(sp--)&4095]=return_pc>>8;
 c->iors[CU_IO_SPL]=sp;c->iors[CU_IO_SPH]=sp>>8;reg(c,24,self);c->pc=pc;active=1;
}
static void setup_stats(cu_state_cpu_t*c){
 memset(c->sram+M+BOX,0,4);memset(c->sram+M+PENALTY_TICKS,0,8);c->sram[M+ICING]=c->sram[M+OFFSIDE]=c->sram[M+RULE]=c->sram[M+ENTRY_OWNER]=c->sram[M+TOUCH]=0;putword(c,M+LAST_PUCK_Y,160);
 c->sram[ENG_ADDR+GAMESTATE]=4;c->sram[ENG_ADDR+SESSION_PLAYERS]=4;
 c->sram[ENG_ADDR+READY]=0;c->sram[ENG_ADDR+LOBBY_SELECTION]=0;c->sram[ENG_ADDR+TEAM_MASK]=10;
 c->sram[ENG_ADDR+SETTINGS+2]=3;c->sram[M+MATCH_HALF]=0;
 putword(c,PLATFORM+MODE,0);putword(c,M+MATCH_STATE,1);
 memset(c->sram+M+TIME_STATE,0,4);memset(c->sram+M+MATCH_TIMER,0,4);
 putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
 memset(c->sram+PLATFORM+INPUTS-8,0,16);memset(c->sram+ACTION_QUEUE,0,8);
 for(unsigned t=0;t<2;t++){
  c->sram[T(t)+SCORE]=0;memset(c->sram+T(t)+STATS,0,4);putword(c,T(t)+POSSESSION,0);
  putword(c,T(t)+SELECTED,P(t*5+4));putword(c,T(t)+SECOND,0);c->sram[T(t)+COOPERATIVE]=0;
 }
 for(unsigned i=0;i<11;i++){
  putword(c,P(i)+PERSON_X,100+i*2);putword(c,P(i)+PERSON_Y,160);
  c->sram[P(i)+PERSON_STATE]=0;c->sram[P(i)+DIRECTION]=2;c->sram[P(i)+CHARGE]=0;c->sram[P(i)+CHARGE+1]=c->sram[P(i)+CHARGE+2]=0;
 }
 c->sram[B+FLIGHT]=0;putword(c,B+OWNER,P(4));putword(c,B+LAST_OWNER,P(4));
 putword(c,B,128);putword(c,B+2,160);putword(c,B+4,0);
 putword(c,B+6,128*16);putword(c,B+8,160*16);putword(c,B+10,0);
 putword(c,B+VX,0);putword(c,B+VY,0);putword(c,B+VZ,0);
}
static void catch_ball(cu_state_cpu_t*c,unsigned player){
 invoke(c,BALL_SET_OWNER_PC,B);reg(c,22,P(player));
}
static void dispatch_stats(cu_state_cpu_t*c){
 if(!stage)setup_stats(c);
 if(which<6){
  if(which>=4)c->sram[ENG_ADDR+SETTINGS+2]=2;
  invoke(c,which>=4?TRY_PASS_PC:PASS_TO_PC,P(4));
  reg(c,22,which>=4?2:P(1));reg(c,20,which==2||which==4?3:which==3||which==5?4:1);return;
 }
 if(which==6||which==7){invoke(c,PASS_TO_PC,P(4));reg(c,22,which==6?0:P(4));reg(c,20,1);return;}
 if(which>=8&&which<=15){
  if(!stage){c->sram[B+FLIGHT]=1;c->sram[T(0)+STATS+2]=1;putword(c,B+OWNER,0);}
  if(which==13&&!stage){invoke(c,MATCH_SET_STATE_PC,M);reg(c,22,10);return;}
  if(which==15){putword(c,ACTION_QUEUE,0x19a1);invoke(c,TAKE_PC,P(3));return;}
  catch_ball(c,which==8?4:which==10||(!stage&&which==12)?8:which==11?10:1);return;
 }
 if(which>=16&&which<=18){invoke(c,TRY_SHOOT_PC,P(4));reg(c,22,(which-16)*15);return;}
 if(which>=19&&which<=22){
  c->sram[T(0)+STATS]=1;c->sram[B+FLIGHT]=which==21?1:which==22?0:3;
  putword(c,B+OWNER,0);invoke(c,GOAL_PC,M);reg(c,22,T(which==20));return;
 }
 if(which>=23&&which<=27){
  c->sram[B+FLIGHT]=3;putword(c,B+OWNER,0);c->sram[T(0)+STATS]=1;
  c->sram[M+MATCH_HALF]=which==24;
  putword(c,P(5)+PERSON_X,128);putword(c,P(5)+PERSON_Y,which==24?260:which==25?160:50);
  catch_ball(c,which==26?6:which==27?0:5);return;
 }
 if(which==28){c->sram[T(0)+STATS]=255;invoke(c,TRY_SHOOT_PC,P(4));reg(c,22,0);return;}
 if(which==29){c->sram[T(0)+STATS+3]=255;c->sram[B+FLIGHT]=1;putword(c,B+OWNER,0);catch_ball(c,1);return;}
 if(which==30){c->sram[T(0)+STATS+1]=255;c->sram[B+FLIGHT]=3;invoke(c,GOAL_PC,M);reg(c,22,T(0));return;}
 if(which>=31&&which<=35){
  if(which==32)putword(c,B+OWNER,P(8));
  if(which==33)putword(c,B+OWNER,0);
  if(which==34)putword(c,B+OWNER,P(10));
  if(which==35)putword(c,M+MATCH_STATE,0);
  invoke(c,MATCH_UPDATE_PC,M);return;
 }
 if(which==36){
  memset(c->sram+T(0)+STATS,255,4);memset(c->sram+T(1)+STATS,255,4);
  putword(c,T(0)+POSSESSION,18000);putword(c,T(1)+POSSESSION,12345);c->sram[B+FLIGHT]=4;
  invoke(c,MATCH_RESET_PC,M);return;
 }
 if(which>=37&&which<=43){
  c->sram[ENG_ADDR+GAMESTATE]=3;c->sram[ENG_ADDR+READY]=5;
  unsigned seat=which<41?which-37:0;
  putword(c,PLATFORM+INPUTS+seat*2,which==42?0x40:which==43?0x240:0x200);
  if(which==41)putword(c,PLATFORM+INPUTS-8,0x200);
  invoke(c,SESSION_UPDATE_PC,ENG_ADDR);return;
 }
 if(which==44){
  putword(c,M+MATCH_STATE,9);putword(c,M+TIME_STATE,151);c->sram[ENG_ADDR+LOBBY_SELECTION]=2;
  c->sram[T(0)+STATS]=4;putword(c,T(1)+POSSESSION,123);
  invoke(c,MATCH_UPDATE_PC,M);return;
 }
 if(which==45){
  c->sram[ENG_ADDR+GAMESTATE]=2;c->sram[ENG_ADDR+CONFIGURED]=1;putword(c,PLATFORM+INPUTS,0x200);
  invoke(c,SESSION_UPDATE_PC,ENG_ADDR);return;
 }
 if(which==46){
  if(!stage){c->sram[B+FLIGHT]=3;putword(c,B+OWNER,0);putword(c,P(5)+PERSON_X,128);putword(c,P(5)+PERSON_Y,50);catch_ball(c,5);return;}
  invoke(c,GOAL_PC,M);reg(c,22,T(0));return;
 }
 if(which>=47&&which<=51){
  putword(c,B+OWNER,P(9));putword(c,B+LAST_OWNER,P(9));
  if(which==47){invoke(c,PASS_TO_PC,P(9));reg(c,22,P(6));reg(c,20,1);return;}
  if(which==48){c->sram[B+FLIGHT]=2;putword(c,B+OWNER,0);catch_ball(c,6);return;}
  if(which==49){invoke(c,TRY_SHOOT_PC,P(9));reg(c,22,0);return;}
  c->sram[B+FLIGHT]=4;putword(c,B+OWNER,0);
  if(which==50){invoke(c,GOAL_PC,M);reg(c,22,T(1));return;}
  putword(c,P(0)+PERSON_X,128);putword(c,P(0)+PERSON_Y,260);catch_ball(c,0);return;
 }
 if(which==52){putword(c,T(0)+POSSESSION,18000);invoke(c,MATCH_UPDATE_PC,M);return;}
 if(which==53){
  c->sram[T(0)+STATS]=5;putword(c,T(1)+POSSESSION,123);c->sram[B+FLIGHT]=3;
  invoke(c,MATCH_SET_STATE_PC,M);reg(c,22,8);return;
 }
 if(which==54){c->sram[T(0)+STATS+2]=255;invoke(c,PASS_TO_PC,P(4));reg(c,22,P(1));reg(c,20,1);return;}
 if(which==55){
  if(!stage){c->sram[B+FLIGHT]=1;putword(c,B+OWNER,0);invoke(c,BALL_SET_OWNER_PC,B);reg(c,22,0);return;}
  catch_ball(c,1);return;
 }
 if(which==56){
  c->sram[ENG_ADDR+GAMESTATE]=3;c->sram[ENG_ADDR+READY]=15;
  c->sram[T(0)+STATS]=5;putword(c,T(1)+POSSESSION,123);
  invoke(c,SESSION_UPDATE_PC,ENG_ADDR);return;
 }
 if(which>=57&&which<=60){
  if(which==60&&stage){invoke(c,MATCH_UPDATE_PC,M);return;}
  int x=which==57?20:which==58?235:which==59?80:128,y=which>=59?40:160;
  putword(c,B,x);putword(c,B+2,y);putword(c,B+6,x*16);putword(c,B+8,y*16);putword(c,B+OWNER,0);
  putword(c,B+VX,which==57?-160:which==58?160:0);putword(c,B+VY,which>=59?-160:0);
  invoke(c,BALL_UPDATE_PC,B);return;
 }
 if(which==61){invoke(c,FACE_OFF_PC,M);reg(c,22,T(0));return;}
 if(which==62){putword(c,M+MATCH_STATE,0);putword(c,M+TIME_STATE,60);invoke(c,MATCH_UPDATE_PC,M);return;}
 if(which>=63&&which<=65){
  c->sram[ENG_ADDR+SETTINGS]=1;c->sram[M+MATCH_HALF]=which-63;putword(c,M+MATCH_TIMER,1801*(which-62));
  invoke(c,MATCH_UPDATE_PC,M);return;
 }
 if(which>=66&&which<=69){
  if(!stage)putword(c,B+OWNER,0);
  putword(c,PLATFORM+INPUTS,(unsigned[]){2,8,1,4}[which-66]);
  invoke(c,PERSON_UPDATE_PC,P(4));return;
 }
 if(which==70){putword(c,P(4)+PERSON_X,20);invoke(c,MOVE_PC,P(4));reg(c,22,-20);reg(c,20,0);return;}
 if(which>=71&&which<=73){invoke(c,CAMERA_FOCUS_PC,ENG_ADDR);reg(c,22,which==71?0:which==72?255:128);reg(c,20,which==71?0:which==72?319:160);return;}
 if(which==74){invoke(c,TRY_SHOOT_PC,P(4));reg(c,22,0);return;}
 if(which==75||which==76){invoke(c,PASS_TO_PC,P(4));reg(c,22,P(1));reg(c,20,which==75?4:1);return;}
 complete=1;
}
static void check_stats(cu_state_cpu_t*c){
 unsigned shots=c->sram[T(0)+STATS],on=c->sram[T(0)+STATS+1],passes=c->sram[T(0)+STATS+2],received=c->sram[T(0)+STATS+3];
 if(which<6)assert(!shots && passes==1 && !received && c->sram[B+FLIGHT]==1);
 else if(which<8)assert(!shots && !passes && !c->sram[B+FLIGHT]);
 else if(which<=15){
  unsigned expected=which==9||which==14||which==15;
  if(which==12||which==13||which==14){
   if(!stage){assert(received==(which==14));stage++;return;}
  }
  if(received!=expected||passes!=(which==15?2:1))fprintf(stderr,"case=%u stage=%u received=%u expected=%u passes=%u\n",which,stage,received,expected,passes);
  assert(received==expected && passes==(which==15?2:1));
  assert(c->sram[B+FLIGHT]==(which==15?1:0));
 }else if(which<=18)assert(shots==1 && !passes && c->sram[B+FLIGHT]==3);
 else if(which<=22)assert(on==(which==19) && !c->sram[B+FLIGHT]);
 else if(which<=27)assert(on==(which==23||which==24) && !c->sram[B+FLIGHT]);
 else if(which==28)assert(shots==255);
 else if(which==29)assert(received==255);
 else if(which==30)assert(on==255);
 else if(which<=35){assert(word(c,T(0)+POSSESSION)==(which==31));assert(word(c,T(1)+POSSESSION)==(which==32));}
 else if(which==36){for(unsigned t=0;t<2;t++){for(unsigned n=0;n<4;n++)assert(!c->sram[T(t)+STATS+n]);assert(!word(c,T(t)+POSSESSION));}assert(!c->sram[B+FLIGHT]);}
 else if(which<=43){assert(c->sram[ENG_ADDR+LOBBY_SELECTION]==(which!=41));assert(c->sram[ENG_ADDR+READY]==5 && c->sram[ENG_ADDR+TEAM_MASK]==10);}
 else if(which==44)assert(c->sram[ENG_ADDR+GAMESTATE]==3 && !c->sram[ENG_ADDR+LOBBY_SELECTION] && c->sram[T(0)+STATS]==4 && word(c,T(1)+POSSESSION)==123);
 else if(which==45)assert(!c->sram[ENG_ADDR+LOBBY_SELECTION]);
 else if(which==46){assert(on==1);if(!stage){stage++;return;}}
 if(which>=47&&which<=51){
  const unsigned stat[]={2,3,0,1,1};
  assert(c->sram[T(1)+STATS+stat[which-47]]==1);
  for(unsigned n=0;n<4;n++)assert(!c->sram[T(0)+STATS+n]);
  assert(c->sram[B+FLIGHT]==(which==47?2:which==49?4:0));
 }
 if(which==52)assert(word(c,T(0)+POSSESSION)==18001);
 if(which==53)assert(c->sram[T(0)+STATS]==5 && word(c,T(1)+POSSESSION)==123 && !c->sram[B+FLIGHT]);
 if(which==54)assert(passes==255);
 if(which==55){if(!stage){assert(c->sram[B+FLIGHT]==1);stage++;return;}assert(received==1 && !c->sram[B+FLIGHT]);}
 if(which==56)assert(c->sram[ENG_ADDR+GAMESTATE]==2 && c->sram[T(0)+STATS]==5 && word(c,T(1)+POSSESSION)==123);
 if(which==57)assert((int16_t)word(c,B+VX)>0 && word(c,B)==20);
 if(which==58)assert((int16_t)word(c,B+VX)<0 && word(c,B)==235);
 if(which==59)assert((int16_t)word(c,B+VY)>0 && word(c,B+2)==40);
 if(which==60){if(!stage){assert(word(c,B+2)==30);stage++;return;}assert(c->sram[T(0)+SCORE]==1 && word(c,M+MATCH_STATE)==7);}
 if(which==61)assert(!word(c,B+OWNER) && word(c,B)==128 && word(c,B+2)==160 && word(c,P(4)+PERSON_Y)==170 && word(c,P(9)+PERSON_Y)==150);
 if(which==62)assert(word(c,M+MATCH_STATE)==1);
 if(which==63||which==64)assert(word(c,M+MATCH_STATE)==8 && c->sram[M+MATCH_HALF]==which-62);
 if(which==65)assert(word(c,M+MATCH_STATE)==9 && c->sram[M+MATCH_HALF]==2);
 if(which>=66&&which<=69){
  if(stage<3){stage++;return;}
  int x=(int16_t)word(c,P(4)+PERSON_X),y=(int16_t)word(c,P(4)+PERSON_Y);
  assert(which==66?y>160:which==67?y<160:which==68?x<108:x>108);
 }
 if(which==70)assert(word(c,P(4)+PERSON_X)==20);
 if(which>=71&&which<=73){assert(word(c,ENG_ADDR+CAMERA)==(which==71?0:which==72?96:48));assert(word(c,ENG_ADDR+CAMERA+2)==(which==71?0:which==72?184:92));}
 if(which==74)assert(word(c,B+VZ)==8);
 if(which==75)assert(word(c,B+VZ)==42);
 if(which==76)assert(word(c,B+VZ)==4);
 which++;stage=0;
}
static boole stats_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 if(active&&pc==return_pc){
  assert((c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8)==return_sp);
  check_stats(c);memcpy(c->iors,registers,32);c->iors[CU_IO_SREG]=flags;active=0;
 }else if(!active&&!complete&&pc==UPDATE_PC&&c->sram[ENG_ADDR+GAMESTATE]!=0)dispatch_stats(c);
 observe(pc);return FALSE;
}
#ifndef RULES_TEST
int main(int argc,char**argv){
 assert(argc==2&&load_hex(argv[1]));memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(stats_hook);
 for(unsigned f=0;f<600;f++){
  cu_ctr_setsnes(0,f>=60&&f<66?CU_CTR_SNES_M_B:0);
  unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(complete){assert(which==77&&!bad_r1&&!bad_transpose&&!oracle_errors);puts("PASS 77 native hockey/statistics scenarios: boards, goal openings, neutral faceoff, automatic puck drop, three periods, screen-space skating controls, rink containment, camera projection, shot/saucer arcs; shots/charge, all pass kinds, completion/self-recovery/interception/first-touch, goals/own-goals/keeper saves/rebounds, saturation, controlled possession/live clock, stoppage cancellation, reset/result preservation and four-seat fresh L/R toggles");return 0;}
 }
 fprintf(stderr,"Statistics stalled at %u stage %u\n",which,stage);return 1;
}

#endif
