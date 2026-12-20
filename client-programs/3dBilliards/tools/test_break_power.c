/* Shared-core power and high-speed regression, using the real shot/rack code. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define main PoolGameMain
#include "../billiards_game.c"
#undef main
#include "../uze_billiards.c"

static fix legacy_speed(u8 power){
 fix v=(fix)((int64_t)220*((int64_t)power*65536/255));
 return (fix)(((int64_t)v*65534)>>16);
}
static void make_ball(Ball* b,int x,int y,fix vx,fix vy,u8 id){
 Billiards_InitBall(b,x,y,0,0,0,0,0);b->vx=vx;b->vy=vy;b->active=1;b->kind=BALL_SOLID;b->id=id;
}
static double energy(Ball* b,int count){
 double total=0;
 for(int i=0;i<count;i++)if(!b[i].pocketed){
  double vx=b[i].vx/65536.,vy=b[i].vy/65536.,vz=b[i].vz_q8/256.;
  double wx=b[i].wx/65536.,wy=b[i].wy/65536.,wz=b[i].wz/65536.;
  total+=(vx*vx+vy*vy+vz*vz)/2+(BALL_RADIUS*BALL_RADIUS)*(wx*wx+wy*wy+wz*wz)/5;
 }
 return total;
}
static void check_power(void){
 Ball b;fix previous=-1,old_max=0;
 gFineQuarter=0;
 for(int power=0;power<=250;power++){
  Billiards_InitBall(&b,32,40,0,0,0,0,0);ApplyShot(&b,0,power,0,0,0);
  fix old=(fix)(((int64_t)legacy_speed(power)*65534)>>16);
  if(power<=208)assert(b.vx==old);
  assert(b.vx>=previous && b.vy==0);previous=b.vx;
  if(power==250)old_max=old;
 }
 assert((double)previous/old_max>2.6 && (double)previous/old_max<2.7);
 printf("Full-meter cue speed: %.3f -> %.3f units/s (%.3fx); powers 0..208 bit-identical\n",old_max/65536.,previous/65536.,(double)previous/old_max);
}
static void check_fast_contacts(void){
 BilliardsParams p=gP;p.mu_slide=p.mu_roll=0;p.e_ball=FX_ONE;
 for(int speed=568;speed<=662;speed+=94)for(int phase=0;phase<=48;phase++){
  Ball b[2];make_ball(b,64,40,FX_FROM_INT(speed),0,0);make_ball(b+1,72,40,-FX_FROM_INT(speed),0,1);
  b[1].x+=(fix)((int64_t)phase*FX_ONE/4);
  double initial=energy(b,2);Billiards_Step(b,2,&p);
  assert(b[0].x<b[1].x && b[0].vx<0 && b[1].vx>0);
  assert(FX_ABS(b[0].vx+b[1].vx)<FX_ONE/100);
  assert(energy(b,2)<=initial*1.001);
 }
 for(int side=0;side<4;side++){
  Ball b;make_ball(&b,side==0?5:side==1?TABLE_W-5:TABLE_W/2,side==2?5:side==3?TABLE_H-5:40,
   side==0?-FX_FROM_INT(662):side==1?FX_FROM_INT(662):0,side==2?-FX_FROM_INT(662):side==3?FX_FROM_INT(662):0,0);
  Billiards_Step(&b,1,&p);
  assert(_uze_last_physics_substeps>=4);
  assert(side==0?b.vx>0:side==1?b.vx<0:side==2?b.vy>0:b.vy<0);
 }
 /* Large velocity squares used to overflow the masse normalizer. */
 for(int angle=0;angle<360;angle+=45){
  Ball b;double a=angle*3.141592653589793/180;
  fix vx=(fix)llround(cos(a)*600*65536),vy=(fix)llround(sin(a)*600*65536);
  make_ball(&b,TABLE_W/2,40,vx,vy,0);b.wz=FX_FROM_INT(10);b.masse_strength=127;b.masse_t=30;
  double expected_x=vx/65536.-sin(a)*20*p.dt/65536.,expected_y=vy/65536.+cos(a)*20*p.dt/65536.;
  Billiards_Step(&b,1,&p);
  assert(fabs(b.vx/65536.-expected_x)<0.01 && fabs(b.vy/65536.-expected_y)<0.01);
 }
 puts("98 phased high-speed head-on contacts, four rails and eight high-speed masse directions: PASS");
}
/* The inlined broad phase must preserve the solver's complete effects. */
static u32 random_state=1847;
static u32 next_random(void){random_state=random_state*1664525UL+1013904223UL;return random_state;}
static void check_broad_phase(void){
 for(int n=0;n<20000;n++){
  Ball direct[2],filtered[2];
  for(int i=0;i<2;i++){
   make_ball(direct+i,64,40,0,0,i);
   direct[i].x+=((s32)(next_random()%4000000))-2000000;
   direct[i].y+=((s32)(next_random()%4000000))-2000000;
   direct[i].z_q8=next_random()%4096;
   direct[i].vx=((s32)(next_random()%80000000))-40000000;
   direct[i].vy=((s32)(next_random()%80000000))-40000000;
   direct[i].active=(next_random()>>16)&1;
   direct[i].pocketed=((next_random()>>16)%10)==0;
  }
  direct[0].kind=BALL_CUE;memcpy(filtered,direct,sizeof(direct));
  Billiards_ResetTurnPhysicsFlags();collide_ball_ball(direct,direct+1,&gP);
  u8 hit=_uze_turn_hit_any,kind=_uze_turn_first_hit_kind,contact=_uze_contact_started;
  Billiards_ResetTurnPhysicsFlags();
  if(ball_pair_may_touch(filtered,filtered+1))collide_ball_ball(filtered,filtered+1,&gP);
  assert(!memcmp(direct,filtered,sizeof(direct)));
  assert(hit==_uze_turn_hit_any && kind==_uze_turn_first_hit_kind && contact==_uze_contact_started);
 }
 puts("20,000 collision broad-phase equivalence cases: PASS");
}
static double run_break(int x,int y,int angle,int legacy,int* rails,int* pots){
 RackStandard();gFineQuarter=0;gP.dt=65536/22;
 Billiards_InitBall(gBall,x,y,0,0,0,0,0);gBall[0].kind=BALL_CUE;gBall[0].id=gBall[0].number=0;
 ApplyShot(gBall,angle,250,0,0,0);
 if(legacy){
  fix v=legacy_speed(250);gBall[0].vx=FX_MUL(v,((fix)Pool_CosQuarter(angle,0))<<1);
  gBall[0].vy=FX_MUL(v,((fix)Pool_CosQuarter((angle+90)%360,0))<<1);
 }
 double initial=energy(gBall,16),start[16][2],peak[16]={0};
 for(int i=0;i<16;i++){start[i][0]=gBall[i].x/65536.;start[i][1]=gBall[i].y/65536.;}
 int tick;
 for(tick=0;tick<22*60;tick++){
  Billiards_StepWithPockets(gBall,16,&gP,0,6);
  assert(energy(gBall,16)<=initial*1.015);
  for(int i=0;i<16;i++){
   if(gBall[i].drop_t)gBall[i].drop_t--;
   if(tick<44){double d=hypot(gBall[i].x/65536.-start[i][0],gBall[i].y/65536.-start[i][1]);if(d>peak[i])peak[i]=d;}
  }
  if(!Billiards_IsActiveAny(gBall,16)&&!any_drop_anim())break;
 }
 assert(tick<22*60);
 *rails=*pots=0;double spread=0;
 for(int i=1;i<16;i++){spread+=peak[i];*rails+=(_uze_ball_touched_rail_bits>>i)&1;*pots+=gBall[i].pocketed==BALL_POCKETED;}
 return spread/15;
}
int main(void){
 check_power();check_fast_contacts();check_broad_phase();
 double old_total=0,new_total=0;int old_rails=0,new_rails=0;
 for(int x=32;x<=50;x+=18)for(int y=32;y<=48;y+=8){
  int angle=((int)lround(-atan2(40-y,136-x)*180/3.141592653589793)+360)%360;
  int r0,p0,r1,p1;double old=run_break(x,y,angle,1,&r0,&p0),now=run_break(x,y,angle,0,&r1,&p1);
  printf("Break (%d,%d), %d deg: 2s mean peak displacement %.2f -> %.2f; rail balls %d -> %d; pots %d -> %d\n",x,y,angle,old,now,r0,r1,p0,p1);
  old_total+=old;new_total+=now;old_rails+=r0;new_rails+=r1;
 }
 assert(new_total>old_total*1.5 && new_rails>=old_rails);
 printf("Six-rack aggregate spread gain %.3fx; object-ball rail contacts %d -> %d: PASS\n",new_total/old_total,old_rails,new_rails);
}
