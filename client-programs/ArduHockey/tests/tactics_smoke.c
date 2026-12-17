/* Invoke the shipped AVR methods at a safe foreground boundary. Every call
 * executes real AVR instructions; the fixture restores only caller registers.
 */
#define main unused_base_main
#include "emulator_smoke.c"
#undef main
#include <assert.h>
static unsigned test,step,active,return_pc,return_sp,done,visual;
static uint8_t registers[32],flags;
static int outlet_x,outlet_y;
static const int spin_dx[8]={0,16,16,16,0,-16,-16,-16},spin_dy[8]={-16,-16,0,16,16,16,0,-16};
static unsigned spin_checks;
static uint32_t call_cycle;
static int spin_before_x,spin_before_y;
static unsigned pixel(cu_state_cpu_t*c,unsigned x,unsigned y);
static unsigned ball_ink(cu_state_cpu_t*c,unsigned pose,unsigned row){
 return row>=1&&row<=5?c->crom[BALL_SPRITE+c->crom[BALL_POSES+pose]*5+row-1]:0;
}
#define P(i) (ENG_ADDR+PEOPLE+(i)*PERSON_SIZE)
#define T (ENG_ADDR+TEAMS)
#define B (ENG_ADDR+BALL)
#define SCRATCH (BUFFER+100)
static void reg(cu_state_cpu_t*c,unsigned at,unsigned value){c->iors[at]=value;c->iors[at+1]=value>>8;}
static int signedword(cu_state_cpu_t*c,unsigned at){return (int16_t)word(c,at);}
static void ball(cu_state_cpu_t*c,int x,int y,int z,int vx,int vy,int vz,unsigned owner){
 c->sram[B+ROLL_X]=c->sram[B+ROLL_Y]=c->sram[B+BACKSPIN]=0;
 putword(c,B,x);putword(c,B+2,y);putword(c,B+4,z);
 putword(c,B+6,x*16);putword(c,B+8,y*16);putword(c,B+10,z*16);
 putword(c,B+VX,vx);putword(c,B+VY,vy);putword(c,B+VZ,vz);putword(c,B+OWNER,owner);putword(c,B+LAST_OWNER,P(4));
}
static void setup(cu_state_cpu_t*c){
 c->sram[ENG_ADDR+GAMESTATE]=4;putword(c,ENG_ADDR+FRAMECOUNT,0);putword(c,PLATFORM+MODE,0);
 c->sram[ENG_ADDR+SETTINGS]=2;
 memset(c->sram+ENG_ADDR+MATCH+MATCH_TIMER,0,4);memset(c->sram+HUD,39,29);
 c->sram[ENG_ADDR+SESSION_PLAYERS]=1;c->sram[ENG_ADDR+READY]=0;
 c->sram[T+SCORE]=c->sram[T+TEAM_SIZE+SCORE]=0;
 putword(c,ENG_ADDR+MATCH+ELECTED_TEAM,0);putword(c,ENG_ADDR+MATCH+ELECTED_KICKER,0);
 c->sram[ENG_ADDR+SETTINGS+1]=0;c->sram[ENG_ADDR+SETTINGS+2]=3;
 putword(c,ENG_ADDR+MATCH+MATCH_STATE,1);putword(c,ENG_ADDR+MATCH+TIME_STATE,100);
 putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
 c->sram[T+COOPERATIVE]=0;putword(c,T+SELECTED,P(4));putword(c,T+SECOND,0);
 memset(c->sram+PLATFORM+INPUTS-8,0,16);memset(c->sram+ACTION_QUEUE,0,8);
 c->sram[T+RUN_TICKS]=c->sram[T+TEAM_SIZE+RUN_TICKS]=0;
 c->sram[ENG_ADDR+MATCH+MATCH_HALF]=0;
 putword(c,ENG_ADDR+CAMERA,64);putword(c,ENG_ADDR+CAMERA+2,120);
 memset(c->sram+BUFFER,0,BUFFER_SIZE);
 for(unsigned i=0;i<11;i++){
  putword(c,P(i)+PERSON_X,20);putword(c,P(i)+PERSON_Y,20);
  c->sram[P(i)+PERSON_STATE]=0;c->sram[P(i)+DIRECTION]=2;c->sram[P(i)+CHARGE]=0;
  c->sram[P(i)+PERSON_Z]=c->sram[P(i)+ANIMATION_FRAME]=0;
 }
 const int x[]={128,192,128,64,128},y[]={96,160,224,160,160};
 for(unsigned i=0;i<5;i++){putword(c,P(i)+PERSON_X,x[i]);putword(c,P(i)+PERSON_Y,y[i]);}
 ball(c,128,160,0,0,0,0,P(4));
}
static void call(cu_state_cpu_t*c,unsigned pc,unsigned self){
 memcpy(registers,c->iors,32);flags=c->iors[CU_IO_SREG];return_pc=c->pc;
 return_sp=c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8;unsigned sp=return_sp;
 c->sram[(sp--)&4095]=return_pc;c->sram[(sp--)&4095]=return_pc>>8;
 c->iors[CU_IO_SPL]=sp;c->iors[CU_IO_SPH]=sp>>8;reg(c,24,self);c->pc=pc;call_cycle=cu_avr_getcycle();active=1;
}
static void roll_by(cu_state_cpu_t*c,int dx,int dy){
 unsigned oldx=word(c,B+6),oldy=word(c,B+8);
 putword(c,B+6,oldx+dx);putword(c,B+8,oldy+dy);
 call(c,BALL_ROLL_PC,B);reg(c,22,oldx);reg(c,20,oldy);
}
static void velocity(cu_state_cpu_t*c,int x,int y,int z){
 int vx=signedword(c,B+VX),vy=signedword(c,B+VY),vz=signedword(c,B+VZ);
 if(vx!=x||vy!=y||vz!=z||word(c,B+OWNER)){
  fprintf(stderr,"case=%u step=%u velocity=%d,%d,%d expected=%d,%d,%d owner=%u\n",test,step,vx,vy,vz,x,y,z,word(c,B+OWNER));abort();
 }
}
static void buttons(cu_state_cpu_t*c,unsigned pressed,unsigned held){
 memset(c->sram+PLATFORM+INPUTS-8,0,16);
 for(unsigned i=0;i<4;i++){
  if((pressed|held)&(1u<<i))putword(c,PLATFORM+INPUTS+i*2,0x20);
  if(held&(1u<<i))putword(c,PLATFORM+INPUTS-8+i*2,0x20);
 }
}
static void celebration(cu_state_cpu_t*c,unsigned players,unsigned time,unsigned ready){
 c->sram[ENG_ADDR+SESSION_PLAYERS]=players;c->sram[ENG_ADDR+READY]=ready;
 putword(c,ENG_ADDR+MATCH+MATCH_STATE,7);memset(c->sram+ENG_ADDR+MATCH+TIME_STATE,0,4);
 putword(c,ENG_ADDR+MATCH+TIME_STATE,time);putword(c,ENG_ADDR+MATCH+MATCH_TIMER,123);
 putword(c,ENG_ADDR+MATCH+ELECTED_TEAM,T);putword(c,ENG_ADDR+MATCH+ELECTED_KICKER,0);
 putword(c,B+OWNER,0);putword(c,B+LAST_OWNER,P(8));
}
static void skipped(cu_state_cpu_t*c){
 assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==0 && !c->sram[ENG_ADDR+READY]);
 assert(word(c,ENG_ADDR+MATCH+ELECTED_TEAM)==T+TEAM_SIZE);
 assert(word(c,ENG_ADDR+MATCH+MATCH_TIMER)==123);
}
static void dispatch(cu_state_cpu_t*c){
 if(!step)setup(c);
 if(test<6){
  // Standing, moving, through, lofted, and both unassisted variants.
  if(test>=1&&test<=3){c->sram[P(1)+PERSON_STATE]=1;c->sram[P(1)+DIRECTION]=4;}
  if(test>=4)c->sram[ENG_ADDR+SETTINGS+2]=2;
  call(c,test>=4?TRY_PASS_PC:PASS_TO_PC,P(4));
  reg(c,22,test>=4?2:P(1));reg(c,20,test==2||test==4?3:test==3||test==5?4:1);return;
 }
 if(test==6||test==7){
  call(c,CONTROL_PC,P(4));reg(c,22,0x40);putword(c,SCRATCH,test==6?0x80:0x100);reg(c,20,SCRATCH);reg(c,18,8);return;
 }
 if(test>=8&&test<=10){
  if(!step){ball(c,134,160,0,0,0,0,0);call(c,CONTROL_PC,P(4));
   reg(c,22,test==9?0x20:0x10);putword(c,SCRATCH,test==9?0x20:0x10);reg(c,20,SCRATCH);reg(c,18,2);return;}
  if((test==10&&step<=3)||((test==8||test==9)&&step==1)){call(c,TICK_QUEUE_PC,0);return;}
  call(c,TAKE_PC,P(4));return;
 }
 if(test>=11&&test<=13){
  c->sram[T+COOPERATIVE]=test!=11;putword(c,T+SECOND,test!=11?P(2):0);
  /* shouldCycleSelectedPlayer precedes selectedPlayer in the packed class. */
  c->sram[T+SELECTED-1]=1;
  putword(c,P(1)+PERSON_X,128);putword(c,P(1)+PERSON_Y,160);
  putword(c,P(2)+PERSON_X,128);putword(c,P(2)+PERSON_Y,116);
  putword(c,P(3)+PERSON_X,130);putword(c,P(3)+PERSON_Y,120);
  if(test==13)c->sram[P(3)+PERSON_STATE]=3;
  ball(c,128,160,0,0,-128,0,0);call(c,SWITCH_PC,T);return;
 }
 if(test>=14&&test<=16){
  if(!step){
   c->sram[T+COOPERATIVE]=1;putword(c,T+SECOND,P(3));
   putword(c,P(1)+PERSON_X,128);putword(c,P(1)+PERSON_Y,140);
   putword(c,P(2)+PERSON_X,100);putword(c,P(2)+PERSON_Y,240);
   ball(c,test==14?130:128,test==14?135:160,0,0,0,0,test==15?P(4):test==16?P(8):0);
   call(c,TACTICS_PC,T);return;
  }
  call(c,FORMATION_PC,T);reg(c,22,step==1?1:2);reg(c,20,SCRATCH);reg(c,18,SCRATCH+2);return;
 }
 if(test>=17&&test<=22){
  putword(c,P(0)+PERSON_X,128);putword(c,P(0)+PERSON_Y,281);
  ball(c,test==18?200:100,260,test==20?30:2,64,test==19?-80:80,test==20?120:0,0);
  if(test==21||test==22){putword(c,ENG_ADDR+FRAMECOUNT,2);c->sram[ENG_ADDR+SETTINGS+1]=test==22;}
  call(c,DIVE_PC,P(0));return;
 }
 if(test==23){
  putword(c,P(0)+PERSON_X,128);putword(c,P(0)+PERSON_Y,281);ball(c,130,279,0,0,0,0,0);
  call(c,PERSON_UPDATE_PC,P(0));return;
 }
 if(test==24){ball(c,128,160,20,64,0,0,0);call(c,LANDING_PC,B);reg(c,22,SCRATCH);reg(c,20,SCRATCH+2);return;}
 if(test==25){
  putword(c,P(0)+PERSON_X,128);putword(c,P(0)+PERSON_Y,281);
  c->sram[P(0)+PERSON_STATE]=5;c->sram[P(0)+DIRECTION]=0;
  c->sram[P(0)+ANIMATION_FRAME]=5;c->sram[P(0)+PERSON_Z]=8;
  ball(c,126,281,18,0,0,-16,0);call(c,PERSON_UPDATE_PC,P(0));return;
 }
 if(test==26){
  if(!step){
   c->sram[T+COOPERATIVE]=1;putword(c,T+SECOND,P(3));
   c->sram[ENG_ADDR+SESSION_PLAYERS]=4;c->sram[ENG_ADDR+TEAM_MASK]=10;putword(c,PLATFORM+MODE,1);
   putword(c,ACTION_QUEUE,0x1a21);ball(c,70,160,0,0,0,0,0);
   call(c,CONTROL_PC,P(3));reg(c,22,0x100);putword(c,SCRATCH,0x100);reg(c,20,SCRATCH);reg(c,18,2);return;
  }
  call(c,TAKE_PC,P(3));return;
 }
 if(test==27){
  if(!step){
   putword(c,T+SELECTED,0);
   putword(c,P(1)+PERSON_X,20);putword(c,P(1)+PERSON_Y,20);
   putword(c,P(2)+PERSON_X,128);putword(c,P(2)+PERSON_Y,160);
   putword(c,P(3)+PERSON_X,20);putword(c,P(3)+PERSON_Y,20);
   putword(c,P(4)+PERSON_X,128);putword(c,P(4)+PERSON_Y,260);
   ball(c,128,160,0,0,0,0,P(2));call(c,TACTICS_PC,T);return;
  }
  call(c,FORMATION_PC,T);reg(c,22,step==1?1:3);reg(c,20,SCRATCH);reg(c,18,SCRATCH+2);return;
 }
 if(test==28){putword(c,ACTION_QUEUE,0x1a21);ball(c,70,160,0,0,0,0,0);call(c,TAKE_PC,P(3));return;}
 if(test==29){c->sram[T+SELECTED-1]=1;call(c,SWITCH_PC,T);return;}
 if(test==30||test==37||test==38){
  call(c,PASS_TO_PC,test==38?P(0):P(4));reg(c,22,test==37?0:P(1));reg(c,20,1);return;
 }
 if(test==31){
  c->sram[ENG_ADDR+SETTINGS+2]=2;call(c,TRY_PASS_PC,P(4));reg(c,22,2);reg(c,20,3);return;
 }
 if(test==32||test==33){
  unsigned team=T+(test==33?TEAM_SIZE:0),i=test==33?9:4;
  c->sram[team+RUNNER]=i;c->sram[team+RUN_TICKS]=30;
  putword(c,P(i)+PERSON_X,128);putword(c,P(i)+PERSON_Y,160);
  call(c,FORMATION_PC,team);reg(c,22,i);reg(c,20,SCRATCH);reg(c,18,SCRATCH+2);return;
 }
 if(test>=34&&test<=36){
  c->sram[T+RUNNER]=4;c->sram[T+RUN_TICKS]=test==34?1:30;
  if(test==35)putword(c,B+OWNER,P(8));
  if(test==36)putword(c,ENG_ADDR+MATCH+MATCH_STATE,2);
  call(c,TACTICS_PC,T);return;
 }
 if(test==39){
  c->sram[T+RUNNER]=4;c->sram[T+RUN_TICKS]=30;
  putword(c,B+OWNER,P(1));putword(c,PLATFORM+INPUTS,8);
  call(c,PERSON_UPDATE_PC,P(4));return;
 }
 if(test==40||test==41){
  c->sram[ENG_ADDR+MATCH+MATCH_HALF]=test-40;
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test==42||test==43){
  if(test==43)putword(c,B+OWNER,0);
  call(c,DRAW_TARGETS_PC,ENG_ADDR+RENDERER);return;
 }
 if(test==44||test==45||test==55){
  if(test!=45)putword(c,ACTION_QUEUE,test==55?0x1981:0x1a21);
  call(c,DRAW_INDICATORS_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=46&&test<=48){
  c->sram[P(4)+CHARGE]=test==46?29:30;putword(c,ENG_ADDR+FRAMECOUNT,test==47?0:4);
  call(c,DRAW_TARGETS_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=49&&test<=51){
  putword(c,ENG_ADDR+MATCH+MATCH_STATE,test==51?1:2);
  putword(c,ENG_ADDR+MATCH+TIME_STATE,test==50?60:100);
  call(c,DRAW_TARGETS_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=52&&test<=54){
  ball(c,test==53?132:128,160,0,0,0,0,0);
  c->sram[B+ROLL_Y]=test==53?32:0;
  putword(c,ENG_ADDR+FRAMECOUNT,test==54?17:0);
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test==56){
  c->sram[T+RUN_TICKS]=c->sram[T+TEAM_SIZE+RUN_TICKS]=30;
  putword(c,ACTION_QUEUE,0x1a21);call(c,CLEAR_QUEUE_PC,0);return;
 }
 if(test==57){
  c->sram[T+RUNNER]=1;c->sram[T+RUN_TICKS]=30;
  c->sram[T+COOPERATIVE]=1;putword(c,T+SECOND,P(3));
  ball(c,128,160,0,0,0,0,0);call(c,TACTICS_PC,T);return;
 }
 if(test>=58&&test<=61){
  putword(c,ENG_ADDR+MATCH+MATCH_STATE,2);
  putword(c,PLATFORM+INPUTS,test==58?1:test==59?3:test==60?5:0x40);
  call(c,DRAW_TARGETS_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=62&&test<=64){
  unsigned team=T+(test==63?TEAM_SIZE:0),i=test==63?9:4;
  c->sram[ENG_ADDR+MATCH+MATCH_HALF]=test==64;
  c->sram[team+RUNNER]=i;c->sram[team+RUN_TICKS]=30;
  putword(c,team+SELECTED,test==63?P(6):P(1));
  putword(c,team+PRESSING,0);putword(c,team+COVERING,0);
  putword(c,P(i)+PERSON_X,128);putword(c,P(i)+PERSON_Y,160);
  putword(c,B+OWNER,test==63?P(6):P(1));
  call(c,PERSON_UPDATE_PC,P(i));return;
 }
 if(test>=65&&test<129){
  unsigned pose=test-65;ball(c,128,160,0,0,0,0,0);
  c->sram[B+ROLL_X]=(pose/8)*32+15;c->sram[B+ROLL_Y]=(pose%8)*32+31;
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=129&&test<137){
  unsigned dir=test-129;
  if(!step){c->sram[B+ROLL_X]=49;c->sram[B+ROLL_Y]=199;}
  roll_by(c,spin_dx[dir]*(step?-1:1),spin_dy[dir]*(step?-1:1));return;
 }
 if(test==137){c->sram[B+ROLL_X]=49;c->sram[B+ROLL_Y]=199;roll_by(c,0,0);return;}
 if(test==138){roll_by(c,step<64?1:-1,step<64?-1:1);return;}
 if(test==139){
  if(!step)c->sram[B+ROLL_X]=c->sram[B+ROLL_Y]=252;
  roll_by(c,step?-16:16,step?16:-16);return;
 }
 if(test>=140&&test<=145){
  putword(c,P(1)+PERSON_X,176);putword(c,P(1)+PERSON_Y,160);
  putword(c,P(2)+PERSON_X,216);putword(c,P(2)+PERSON_Y,160);
  putword(c,P(6)+PERSON_X,test==141?20:176);putword(c,P(6)+PERSON_Y,test==141?20:162);
  c->sram[P(6)+PERSON_STATE]=test==142?2:test==143?3:0;
  if(test<=143){call(c,PASS_TARGET_PC,P(4));reg(c,22,2);return;}
  if(test==144){c->sram[ENG_ADDR+SETTINGS+2]=2;call(c,TRY_PASS_PC,P(4));reg(c,22,2);reg(c,20,1);return;}
  call(c,CONTROL_PC,P(4));reg(c,22,0x40);putword(c,SCRATCH,0x20);reg(c,20,SCRATCH);reg(c,18,8);return;
 }
 if(test>=146&&test<=148){
  c->sram[B+BACKSPIN]=1;c->sram[B+ROLL_X]=49;c->sram[B+ROLL_Y]=199;
  putword(c,B+10,test==146?320:0);putword(c,B+VZ,test==148?90:0);
  roll_by(c,16,32);return;
 }
 if(test==149||test==150){
  c->sram[B+BACKSPIN]=1;
  call(c,test==149?TAKE_PC:TRY_SHOOT_PC,P(4));if(test==150)reg(c,22,0);return;
 }
 if(test>=151&&test<=159){
  static const unsigned seconds[]={49,50,50,59,59,109,110,110,119};
  c->sram[ENG_ADDR+SETTINGS]=1;c->sram[ENG_ADDR+MATCH+MATCH_HALF]=test>=156;
  putword(c,ENG_ADDR+MATCH+MATCH_TIMER,seconds[test-151]*30);
  putword(c,ENG_ADDR+FRAMECOUNT,test==153||test==158?0:8);
  if(test==155)putword(c,ENG_ADDR+MATCH+MATCH_STATE,8);
  call(c,CLOCK_PC,ENG_ADDR+MATCH);return;
 }
 if(test>=160&&test<=165){
  unsigned state=test<=162?test-158:test<=164?10:1;
  putword(c,ENG_ADDR+MATCH+MATCH_STATE,state);putword(c,ENG_ADDR+MATCH+QUEUED_STATE,test==163?3:4);
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=166&&test<=173){
  ball(c,test==172?62:128,180,test==171?20:0,test==169?0:test==167?60:test==172?-80:test==173?0:80,test==169||test==170?80:0,test==171?64:0,test==168?P(4):0);
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test>=174&&test<=177){
  c->sram[PLATFORM+WAITING_SHOWN]=test==176;putword(c,PLATFORM+LAST_PROGRESS,100);
  memset(c->sram+BUFFER,0xa5,BUFFER_SIZE);
  if(test==177){c->sram[HUD+16]=0;call(c,PLATFORM_UPDATE_PC,PLATFORM);return;}
  call(c,WAITING_PC,PLATFORM);reg(c,22,test==174?111:112);return;
 }
 if(test>=178&&test<=182){
  if(!step){
   c->sram[ENG_ADDR+SESSION_PLAYERS]=4;c->sram[ENG_ADDR+READY]=15;
   c->sram[ENG_ADDR+MATCH+MATCH_HALF]=test==180||test==181;
   putword(c,B+OWNER,0);putword(c,B+LAST_OWNER,test==182?0:test==179||test==181?P(8):P(4));
   call(c,GOAL_PC,ENG_ADDR+MATCH);reg(c,22,test==180||test==181?T+TEAM_SIZE:T);return;
  }
  c->sram[ENG_ADDR+READY]=(1u<<(test-178))-1;
  call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 if(test==183||test==184){
  c->sram[ENG_ADDR+READY]=15;
  ball(c,128,test==183?30:290,0,0,0,0,0);putword(c,B+LAST_OWNER,test==183?P(8):P(4));
  call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==185){
  if(!step)celebration(c,1,10,0);
  if(step==1)putword(c,ENG_ADDR+MATCH+TIME_STATE,29);
  buttons(c,step?0:1,0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==186){
  if(!step)celebration(c,1,30,0);
  buttons(c,step==2?1:0,step==0?1:0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==187){
  if(!step)celebration(c,2,30,0);
  buttons(c,step?2:1,0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==188){
  static const unsigned press[]={5,1,2,8};
  if(!step)celebration(c,4,30,0);
  buttons(c,press[step],0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==189){
  if(!step)celebration(c,4,150,7);
  buttons(c,0,0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==190){
  if(!step)celebration(c,4,0,0);
  if(step==1)putword(c,ENG_ADDR+MATCH+TIME_STATE,29);
  buttons(c,step?0:15,step==1?15:0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;
 }
 if(test==191){c->sram[ENG_ADDR+READY]=15;call(c,MATCH_RESET_PC,ENG_ADDR+MATCH);return;}
 if(test==192){buttons(c,1,0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;}
 if(test==193){
  if(!step){celebration(c,1,30,1);buttons(c,0,0);call(c,MATCH_UPDATE_PC,ENG_ADDR+MATCH);return;}
  memset(c->sram+HUD,39,29);call(c,DRAW_PC,ENG_ADDR+RENDERER);return;
 }
 done=1;
}
static void check(cu_state_cpu_t*c){
 switch(test){
 case 0:velocity(c,64,0,32);break;
 case 1:velocity(c,64,12,33);break;
 case 2:velocity(c,96,30,12);break;
 case 3:velocity(c,64,12,90);assert(c->sram[B+BACKSPIN]);break;
 case 4:velocity(c,80,0,12);break;
 case 5:velocity(c,50,0,90);assert(c->sram[B+BACKSPIN]);break;
 case 6:velocity(c,0,64,32);break;
 case 7:velocity(c,-64,0,32);break;
 case 8:case 9:case 10:
  if(!step){assert(word(c,ACTION_QUEUE));step++;return;}
  if((test==10&&step<=3)||((test==8||test==9)&&step==1)){step++;return;}
  if(test==8)velocity(c,64,0,32);
  else if(test==9)velocity(c,60,0,75);
  else {assert(word(c,B+OWNER)==P(4));assert(!word(c,ACTION_QUEUE));}
  break;
 case 11:assert(word(c,T+SELECTED)==P(2));break;
 case 12:assert(word(c,T+SELECTED)==P(3)&&word(c,T+SECOND)==P(2));break;
 case 13:assert(word(c,T+SELECTED)==P(1)&&word(c,T+SECOND)==P(2));break;
 case 14:case 15:case 16:
  if(!step){
   if(test==14)assert(word(c,T+PRESSING)==P(1));
   assert(word(c,T+COVERING)==P(2));
   assert(word(c,T+COVERING)!=word(c,T+PRESSING));step++;return;
  }
  if(test==15){
   if(step==1){assert(signedword(c,SCRATCH+2)<160);assert(abs(signedword(c,SCRATCH)-128)>=24);step++;return;}
   assert(signedword(c,SCRATCH+2)>160);
  }else if(test==16 && step==1){step++;return;}
  else if(test==16)assert(signedword(c,SCRATCH+2)>160);
  break;
 case 17:case 22:assert(c->sram[P(0)+PERSON_STATE]==5);break;
 case 18:case 19:case 20:case 21:assert(c->sram[P(0)+PERSON_STATE]==0);break;
 case 23:assert(word(c,B+OWNER)==P(0));break;
 case 24:assert(signedword(c,SCRATCH)==160 && signedword(c,SCRATCH+2)==160);break;
 case 25:assert(word(c,B+OWNER)==P(0));break;
 case 26:
  assert(word(c,ACTION_QUEUE)==0x1a21);
  if(!step){assert(word(c,ACTION_QUEUE+4));step++;return;}
  velocity(c,64,0,90);assert(!word(c,ACTION_QUEUE+4));break;
 case 27:
  if(!step){assert(word(c,T+COVERING)==P(4));step++;return;}
  if(step==1){outlet_x=signedword(c,SCRATCH);outlet_y=signedword(c,SCRATCH+2);step++;return;}
  assert(signedword(c,SCRATCH+2)<160 && outlet_y<160);
  assert(abs(signedword(c,SCRATCH)-outlet_x)+abs(signedword(c,SCRATCH+2)-outlet_y)>=20);break;
 case 28:assert(word(c,B+OWNER)==P(3) && word(c,T+SELECTED)==P(3) && !word(c,ACTION_QUEUE));break;
 case 29:assert(word(c,T+SELECTED)==P(4));break;
 case 30:case 31:assert(c->sram[T+RUNNER]==4 && c->sram[T+RUN_TICKS]==30);break;
 case 32:assert(signedword(c,SCRATCH+2)<160);break;
 case 33:assert(signedword(c,SCRATCH+2)>160);break;
 case 34:case 35:case 36:case 37:case 38:assert(!c->sram[T+RUN_TICKS]);break;
 case 39:assert(signedword(c,P(4)+PERSON_X)<128 && signedword(c,P(4)+PERSON_Y)==160);break;
 case 40:case 41:
  {unsigned saved=captured;captured=0;snapshot(test==40?"polish-first-half.ppm":"polish-second-half.ppm");captured=saved;}
  assert(c->sram[HUD+9]==35 && c->sram[HUD+17]==30);
  assert(c->sram[HUD+10]==40+test-40 && c->sram[HUD+18]==41-(test-40));break;
 case 42:assert(pixel(c,62,42)==2 && pixel(c,61,41)==0);break;
 case 43:assert(pixel(c,62,42)==0);break;
 case 44:assert(pixel(c,62,19)==2);break;
 case 45:case 55:assert(pixel(c,62,19)==0);break;
 case 46:case 47:assert(pixel(c,60,43)==2);break;
 case 48:assert(pixel(c,60,43)==0);break;
 case 49:assert(pixel(c,71,40)==2 && pixel(c,74,40)==2 && pixel(c,77,40)==2);break;
 case 50:case 51:assert(pixel(c,71,40)==0 && pixel(c,74,40)==0);break;
 case 52:case 53:case 54:{
  unsigned x0=test==53?64:60;
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
   unsigned m=128>>x,expected=ball_ink(c,test==53?1:0,y)&m?2:0;
   if(c->crom[BALL_MASK+y]&m)assert(pixel(c,x0+x,35+y)==expected);
  }
  assert(c->sram[B+ROLL_X]==0 && c->sram[B+ROLL_Y]==(test==53?32:0));break;
 }
 case 56:assert(!word(c,ACTION_QUEUE) && !c->sram[T+RUN_TICKS] && !c->sram[T+TEAM_SIZE+RUN_TICKS]);break;
 case 57:assert(c->sram[T+RUN_TICKS]==29 && word(c,T+PRESSING)!=P(1) && word(c,T+COVERING)!=P(1));break;
 case 58:assert(pixel(c,64,33)==2 && pixel(c,71,40)==0);break;
 case 59:assert(pixel(c,71,33)==2 && pixel(c,64,33)==0);break;
 case 60:assert(pixel(c,71,40)==2);break;
 case 61:assert(pixel(c,71,40)==0);break;
 case 62:assert(signedword(c,P(4)+PERSON_Y)<160);break;
 case 63:assert(signedword(c,P(9)+PERSON_Y)>160);break;
 case 64:assert(signedword(c,P(4)+PERSON_Y)>160);break;
 default:
  if(test>=65&&test<129){
   unsigned pose=test-65;
   for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)if(c->crom[BALL_MASK+y]&(128>>x))
    assert(pixel(c,60+x,35+y)==((ball_ink(c,pose,y)&(128>>x))?2:0));
   assert(c->sram[B+ROLL_X]==(pose/8)*32+15 && c->sram[B+ROLL_Y]==(pose%8)*32+31);
  }else if(test>=129&&test<137){
   unsigned dir=test-129;
   assert(c->sram[B+ROLL_X]==(uint8_t)(49-(step?0:spin_dy[dir]/2)));
   assert(c->sram[B+ROLL_Y]==(uint8_t)(199+(step?0:spin_dx[dir]/2)));
   if(!step){step++;return;}
  }else if(test==137){assert(c->sram[B+ROLL_X]==49 && c->sram[B+ROLL_Y]==199);}
  else if(test==138){
   unsigned distance=step<64?step+1:127-step;
   assert(c->sram[B+ROLL_X]==(distance+1)/2 && c->sram[B+ROLL_Y]==distance/2);
   if(++step<128)return;
  }else if(test==139){
   assert(c->sram[B+ROLL_X]==(step?252:4) && c->sram[B+ROLL_Y]==(step?252:4));
   if(!step){step++;return;}
  }else if(test>=140&&test<=143){if(regword(c,24)!=(test==140?P(2):P(1))){fprintf(stderr,"Marked receiver case %u selected %u\n",test,regword(c,24));abort();}}
  else if(test==144)velocity(c,50,0,35);
  else if(test==145)velocity(c,48,0,30);
  else if(test==146||test==148){assert(c->sram[B+BACKSPIN] && c->sram[B+ROLL_X]==57 && c->sram[B+ROLL_Y]==195);}
  else if(test==147){assert(!c->sram[B+BACKSPIN] && c->sram[B+ROLL_X]==33 && c->sram[B+ROLL_Y]==207);}
  else if(test==149||test==150){assert(!c->sram[B+BACKSPIN]);}
  else if(test>=151&&test<=159){
   static const char* expected[]={"0:49","","0:50","","0:59","1:49","","1:50",""};
   assert(!strcmp((char*)c->sram+regword(c,24),expected[test-151]));
  }else if(test>=160&&test<=165){
   static const unsigned tags[][2]={{15,23},{32,21},{19,23},{32,21},{19,23},{39,39}};
   assert(c->sram[HUD+20]==tags[test-160][0] && c->sram[HUD+21]==tags[test-160][1]);
  }else if(test>=166&&test<=173){
   unsigned x=test==169?63:test==172?2:58,y=test==169||test==170?53:test==171?42:58;
   unsigned expected=test==167||test==168||test==173?0:2;
   if(pixel(c,x,y)!=expected){fprintf(stderr,"Trail case=%u pixel=%u,%u actual=%u expected=%u\n",test,x,y,pixel(c,x,y),expected);abort();}
  }else if(test>=174&&test<=177){
   assert(cu_avr_getcycle()-call_cycle<6000);
   assert(c->sram[HUD+16]==(test==175?0:39));
   assert(c->sram[PLATFORM+WAITING_SHOWN]==(test==175||test==176));
   for(unsigned i=0;i<BUFFER_SIZE;i++)assert(c->sram[BUFFER+i]==0xa5);
  }else if(test>=178&&test<=182){
   if(!step){
    unsigned red=test==180||test==181;
    assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==7 && !c->sram[ENG_ADDR+READY]);
    assert(word(c,ENG_ADDR+MATCH+ELECTED_TEAM)==T+(red?TEAM_SIZE:0));
    assert(word(c,ENG_ADDR+MATCH+ELECTED_KICKER)==(test==178?P(4):test==181?P(8):0));
    assert(c->sram[T+SCORE]==!red && c->sram[T+TEAM_SIZE+SCORE]==red);step++;return;
   }
   assert(c->sram[HUD+5]==14 && c->sram[HUD+6]==3+test-178 && c->sram[HUD+7]==2 && c->sram[HUD+8]==7);
   assert(c->sram[HUD+20]==(test==179||test==180?27:39) && c->sram[HUD+21]==(test==179||test==180?19:39));
  }else if(test==183||test==184){
   assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==7 && !c->sram[ENG_ADDR+READY]);
   assert(word(c,ENG_ADDR+MATCH+ELECTED_TEAM)==T+(test==184?TEAM_SIZE:0));
   assert(!word(c,ENG_ADDR+MATCH+ELECTED_KICKER));
  }else if(test==185||test==186||test==190){
   if(step<2){
    assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==7);
    assert(c->sram[ENG_ADDR+READY]==(test==185?1:test==190?15:0));step++;return;
   }
   skipped(c);
  }else if(test==187||test==189){
   if(!step){assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==7 && c->sram[ENG_ADDR+READY]==(test==187?1:7));step++;return;}
   skipped(c);
  }else if(test==188){
   static const unsigned masks[]={5,5,7};
   if(step<3){assert(word(c,ENG_ADDR+MATCH+MATCH_STATE)==7 && c->sram[ENG_ADDR+READY]==masks[step]);step++;return;}
   skipped(c);
  }else if(test==191){assert(!c->sram[ENG_ADDR+READY] && word(c,ENG_ADDR+MATCH+MATCH_STATE)==0);}
  else if(test==192){assert(!c->sram[ENG_ADDR+READY] && word(c,ENG_ADDR+MATCH+MATCH_STATE)==1);}
  else if(test==193){
   if(!step){skipped(c);step++;return;}
   for(unsigned i=5;i<=8;i++)assert(c->sram[HUD+i]==39);
   assert(c->sram[HUD+20]==39 && c->sram[HUD+21]==39);
  }
 }

 test++;step=0;
}
static unsigned pixel(cu_state_cpu_t*c,unsigned x,unsigned y){unsigned b=y*(WIDTH/8)+x/8,m=128>>(x&7);return !!(c->sram[BUFFER+b]&m)+2*!!(c->sram[BUFFER+BUFFER_SIZE/2+b]&m);}
static void prepare_spin_world(cu_state_cpu_t*c){
 unsigned which=visual;setup(c);c->sram[ENG_ADDR+GAMESTATE]=which==10?4:1;
 for(unsigned i=0;i<11;i++){putword(c,P(i)+PERSON_X,20);putword(c,P(i)+PERSON_Y,20);}
 ball(c,128,160,which==12||which==14?20:0,which<=8?spin_dx[which-1]*2:which==12||which==14?32:which==13?3:0,which<=8?spin_dy[which-1]*2:which==12||which==14?48:which==13?-5:0,0,0);
 c->sram[B+BACKSPIN]=which==14||which==15;
 if(which==16){
  putword(c,P(4)+PERSON_X,128);putword(c,P(4)+PERSON_Y,160);
  putword(c,P(1)+PERSON_X,192);putword(c,P(1)+PERSON_Y,160);
  putword(c,B+OWNER,P(4));putword(c,PLATFORM+INPUTS,0x100);
  c->sram[BALL_DELTA_X]=c->sram[BALL_DELTA_Y]=0;
 }
 if(which==9){
  putword(c,P(4)+PERSON_X,128);putword(c,P(4)+PERSON_Y,160);
  putword(c,B+OWNER,P(4));putword(c,PLATFORM+INPUTS,2);
  c->sram[BALL_DELTA_X]=c->sram[BALL_DELTA_Y]=0;
 }
 if(which==11){putword(c,ENG_ADDR+CAMERA,0);putword(c,ENG_ADDR+CAMERA+2,0);}
 c->sram[B+ROLL_X]=49;c->sram[B+ROLL_Y]=199;
 spin_before_x=signedword(c,B+6);spin_before_y=signedword(c,B+8);
}
static void check_spin_world(cu_state_cpu_t*c){
 int dx=signedword(c,B+6)-spin_before_x,dy=signedword(c,B+8)-spin_before_y;
 if(visual<=8){assert(dx==spin_dx[visual-1]*2 && dy==spin_dy[visual-1]*2);}
 if(visual==9)assert(word(c,B+OWNER)==P(4) && dx>0);
 if(visual==10)assert(!dx && !dy && c->sram[ENG_ADDR+GAMESTATE]==4);
 if(visual==11)assert(!dx && !dy && (word(c,ENG_ADDR+CAMERA)||word(c,ENG_ADDR+CAMERA+2)));
 if(visual==12)assert(dx==32 && dy==48 && signedword(c,B+4)>0);
 if(visual==13)assert(dx==3 && dy==-5);
 if(visual==14){
  assert(dx==32 && dy==48 && c->sram[B+BACKSPIN]);
  assert(c->sram[B+ROLL_X]==61 && c->sram[B+ROLL_Y]==191);
 }else{
  assert(c->sram[B+ROLL_X]==(uint8_t)(49+(spin_before_y>>1)-(signedword(c,B+8)>>1)) &&
         c->sram[B+ROLL_Y]==(uint8_t)(199+(signedword(c,B+6)>>1)-(spin_before_x>>1)));
 }
 if(visual==15)assert(!c->sram[B+BACKSPIN] && !dx && !dy);
 if(visual==16)assert(c->sram[B+BACKSPIN] && !word(c,B+OWNER) && signedword(c,B+VZ)>=90);
 spin_checks++;visual++;
}
static boole tactics_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 if(active && pc==return_pc){
  assert((c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8)==return_sp);
  check(c);memcpy(c->iors,registers,32);c->iors[CU_IO_SREG]=flags;active=0;
 }
 else if(!active && !done && pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]!=0)dispatch(c);
 if(done && pc==DRAW_PC && !visual){
  for(unsigned i=0;i<11;i++){putword(c,P(i)+PERSON_X,10);putword(c,P(i)+PERSON_Y,10);}
  putword(c,P(1)+PERSON_X,128);putword(c,P(1)+PERSON_Y,141);
  ball(c,128,160,20,64,0,0,0);putword(c,ENG_ADDR+CAMERA,64);putword(c,ENG_ADDR+CAMERA+2,120);
  putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
 }
 if(done && pc==UPDATE_PC){
  if(!visual)c->sram[ENG_ADDR+GAMESTATE]=1;
  else if(visual<17)prepare_spin_world(c);
 }
 if(done && visual && visual<17 && pc==ENGINE_DRAW_PC)check_spin_world(c);
 observe(pc);
 if(done && pc==DISPLAY_PC && !visual){
  assert(pixel(c,96,38)==2 && pixel(c,94,40)==2 && pixel(c,96,37)==0);
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)if(c->crom[BALL_MASK+y]&(128>>x))
   assert(pixel(c,60+x,15+y)==((ball_ink(c,0,y)&(128>>x))?2:0));
  snapshot("landing-marker.ppm");visual=1;
 }
 return FALSE;
}
int main(int argc,char**argv){
 assert(argc==2 && load_hex(argv[1]));memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(tactics_hook);
 for(unsigned f=0;f<1200;f++){
  cu_ctr_setsnes(0,f>=60&&f<66?CU_CTR_SNES_M_B:0);
  unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(f>70)assert(rows==262&&cycles==476840);
  if(visual==17){assert(test==194 && spin_checks==16 && !oracle_errors&&!bad_r1&&!bad_transpose&&!bad_tearing);puts("PASS 194 native tactics/visual scenarios + 16 full-tick spin scenarios: fresh/unanimous/idempotent goal votes, one-second minimum/five-second fallback, own/normal/unknown goals and HUD counts/reset; 64 sphere poses, marking-aware passes/icon priority, half-speed loft backspin/reset, final-seconds blink, CK/TI/GK tags, fast trails/clipping, atomic HUD wait/recovery, 8 roll directions/reversal, subpixel accumulation/wrap, stationary/pause/camera/dribble/airborne behavior; attack arrows/half swap, possession/queue cues, charge blink, set-piece timing, rolling/stationary ball, pass runs/expiry/turnover/keeper exclusion/human control, lead/through/loft, modifier priority, first-touch/expiry/seat isolation/selection change, predictive switching/co-op exclusion, separated support/cover, keeper trajectory/reaction/rebound/airborne save, landing marker, ball visibility and native raster oracle");return 0;}
 }
 return 1;
}
