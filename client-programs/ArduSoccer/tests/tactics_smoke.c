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
#define P(i) (ENG_ADDR+PEOPLE+(i)*PERSON_SIZE)
#define T (ENG_ADDR+TEAMS)
#define B (ENG_ADDR+BALL)
#define SCRATCH (BUFFER+100)
static void reg(cu_state_cpu_t*c,unsigned at,unsigned value){c->iors[at]=value;c->iors[at+1]=value>>8;}
static int signedword(cu_state_cpu_t*c,unsigned at){return (int16_t)word(c,at);}
static void ball(cu_state_cpu_t*c,int x,int y,int z,int vx,int vy,int vz,unsigned owner){
 putword(c,B,x);putword(c,B+2,y);putword(c,B+4,z);
 putword(c,B+6,x*16);putword(c,B+8,y*16);putword(c,B+10,z*16);
 putword(c,B+VX,vx);putword(c,B+VY,vy);putword(c,B+VZ,vz);putword(c,B+OWNER,owner);putword(c,B+LAST_OWNER,P(4));
}
static void setup(cu_state_cpu_t*c){
 c->sram[ENG_ADDR+GAMESTATE]=4;putword(c,ENG_ADDR+FRAMECOUNT,0);putword(c,PLATFORM+MODE,0);
 c->sram[ENG_ADDR+SETTINGS+1]=0;c->sram[ENG_ADDR+SETTINGS+2]=3;
 putword(c,ENG_ADDR+MATCH+MATCH_STATE,1);putword(c,ENG_ADDR+MATCH+TIME_STATE,100);
 putword(c,ENG_ADDR+RENDERER+MESSAGE_COUNT,0);
 c->sram[T+COOPERATIVE]=0;putword(c,T+SELECTED,P(4));putword(c,T+SECOND,0);
 memset(c->sram+PLATFORM+INPUTS-8,0,16);memset(c->sram+ACTION_QUEUE,0,8);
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
 c->iors[CU_IO_SPL]=sp;c->iors[CU_IO_SPH]=sp>>8;reg(c,24,self);c->pc=pc;active=1;
}
static void velocity(cu_state_cpu_t*c,int x,int y,int z){
 int vx=signedword(c,B+VX),vy=signedword(c,B+VY),vz=signedword(c,B+VZ);
 if(vx!=x||vy!=y||vz!=z||word(c,B+OWNER)){
  fprintf(stderr,"case=%u step=%u velocity=%d,%d,%d expected=%d,%d,%d owner=%u\n",test,step,vx,vy,vz,x,y,z,word(c,B+OWNER));abort();
 }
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
 done=1;
}
static void check(cu_state_cpu_t*c){
 switch(test){
 case 0:velocity(c,64,0,32);break;
 case 1:velocity(c,64,12,33);break;
 case 2:velocity(c,96,30,12);break;
 case 3:velocity(c,64,12,90);break;
 case 4:velocity(c,80,0,12);break;
 case 5:velocity(c,50,0,90);break;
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
 }
 test++;step=0;
}
static unsigned pixel(cu_state_cpu_t*c,unsigned x,unsigned y){unsigned b=y*(WIDTH/8)+x/8,m=128>>(x&7);return !!(c->sram[BUFFER+b]&m)+2*!!(c->sram[BUFFER+BUFFER_SIZE/2+b]&m);}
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
 if(done && pc==UPDATE_PC)c->sram[ENG_ADDR+GAMESTATE]=1;
 observe(pc);
 if(done && pc==DISPLAY_PC && !visual){
  assert(pixel(c,96,38)==2 && pixel(c,94,40)==2 && pixel(c,96,37)==0);
  for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)if(c->crom[BALL_MASK+y]&(128>>x))
   assert(pixel(c,60+x,15+y)==((c->crom[BALL_SPRITE+y]&(128>>x))?2:0));
  snapshot("landing-marker.ppm");visual=1;
 }
 return FALSE;
}
int main(int argc,char**argv){
 assert(argc==2 && load_hex(argv[1]));memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(tactics_hook);
 for(unsigned f=0;f<600;f++){
  cu_ctr_setsnes(0,f>=60&&f<66?CU_CTR_SNES_M_B:0);
  unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(f>70)assert(rows==262&&cycles==476840);
  if(visual){assert(test==30 && !oracle_errors&&!bad_r1&&!bad_transpose&&!bad_tearing);puts("PASS tactics: lead/through/loft, modifier priority, first-touch/expiry/seat isolation/selection change, predictive switching/co-op exclusion, separated support/cover, keeper trajectory/reaction/rebound/airborne save, landing marker, ball visibility and native raster oracle");return 0;}
 }
 return 1;
}
