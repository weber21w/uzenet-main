#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Game.c"
static const uint8_t humans[4]={1,2,1,2};
static void begin(void){WL_Begin(humans,0x12345678UL,0);}
static void step(void){WL_Step((int8_t[4]){0});}
static void flight(uint16_t x,uint16_t y,int16_t vx,int16_t vy){
 memset(wl.balls,0,sizeof wl.balls);wl.phase=WL_PLAY;wl.next_ball=4;
 wl.balls[0]=(WLBall){x*256u,y*256u,vx,vy,1,255};
}
static void geometry_and_controls(void){
 begin();assert(WL_CountAlive()==4);
 for(uint8_t s=0;s<=144;s++){
  int16_t x[4],y[4];uint8_t a[4];
  for(uint8_t p=0;p<4;p++){WL_ShieldAt(p,s,&x[p],&y[p],&a[p]);assert(x[p]>=4 && x[p]<=204 && y[p]>=4 && y[p]<=204);assert(!solid(WL_Background(x[p]/8,y[p]/8)));}
  assert(x[1]==y[0] && y[1]==208-x[0]);assert(x[2]==208-y[0] && y[2]==x[0]);assert(x[3]==208-x[0] && y[3]==208-y[0]);
  assert(a[1]==((a[0]+6)&7) && a[2]==((a[0]+2)&7) && a[3]==((a[0]+4)&7));
 }
 for(unsigned i=0;i<100;i++)WL_Step((int8_t[4]){127,-127,127,-127});
 assert(wl.players[0].position==144 && wl.players[1].position==0 && wl.players[2].position==144 && wl.players[3].position==0);
 puts("PASS geometry/controls: complete mirrored shield paths, solid-free centers, all four movement clamps and equal four-pixel limits");
}
static void collisions(void){
 for(uint8_t p=0;p<4;p++){
  begin();int16_t x,y;WL_ShieldAt(p,72,&x,&y,0);
  flight(x+(p==1?6:p==2?-6:0),y+(p==0?6:p==3?-6:0),p==1?-576:p==2?576:0,p==0?-576:p==3?576:0);
  step();assert(wl.balls[0].last==p && (wl.events&WL_SHIELD));
  assert(p==0?wl.balls[0].vy>0:p==3?wl.balls[0].vy<0:p==1?wl.balls[0].vx>0:wl.balls[0].vx<0);
 }
 begin();wl.players[0].position=42;int16_t x,y;WL_ShieldAt(0,42,&x,&y,0);flight(x-4,y+4,448,-640);WLPose poses[4];shield_poses(poses);shield_contact(0,poses);assert(wl.balls[0].vx<0 && wl.balls[0].vy>0);
 const uint8_t tx[4]={12,6,19,12},ty[4]={6,12,12,19};
 for(uint8_t p=0;p<4;p++){
  begin();for(uint8_t i=0;i<4;i++)wl.players[i].position=0;
  uint8_t tile=WL_Background(tx[p],ty[p]);assert(tile>=69 && tile<85);
  x=tx[p]*8+4;y=ty[p]*8+4;
  flight(x+(p==1?9:p==2?-9:0),y+(p==0?9:p==3?-9:0),p==1?-1024:p==2?1024:0,p==0?-1024:p==3?1024:0);
  step();assert(removed((uint16_t)ty[p]*26+tx[p]));assert(wl.events&WL_BRICK);
  assert(p==0?wl.balls[0].vy>0:p==3?wl.balls[0].vy<0:p==1?wl.balls[0].vx>0:wl.balls[0].vx<0);
  assert(WL_VisualTile(tx[p],ty[p])>=64 && WL_VisualTile(tx[p],ty[p])<=67);
  for(uint8_t i=0;i<17;i++)step();assert(WL_Background(tx[p],ty[p])==0 && WL_VisualTile(tx[p],ty[p])==0);
 }
 begin();flight(12,100,-1024,0);step();assert(wl.balls[0].vx>0 && wl.balls[0].x>=12*256u);
 begin();flight(104,104,129,0);for(uint8_t i=0;i<4;i++)step();assert(wl.balls[0].x==104*256u+516);
 puts("PASS collisions: four oriented shield returns, diagonal reflection, four fort approaches, immediate physical holes, animated damage, wall bounds and fractional velocity");
}
static void shield_feel(void){
 for(uint8_t angle=0;angle<8;angle++){
  int8_t nx=angle==1 || angle==2 || angle==3?1:angle==5 || angle==6 || angle==7?-1:0;
  int8_t ny=angle==3 || angle==4 || angle==5?1:angle==7 || angle==0 || angle==1?-1:0;
  for(uint16_t incoming=192;incoming<=1024;incoming+=(incoming==192?384:incoming==576?192:256))for(int8_t offset=-6;offset<=6;offset+=3){
   begin();for(uint8_t p=1;p<4;p++)wl.players[p].type=0;
   WLPose poses[4]={{104,104,angle}};int16_t dx=(nx*5-ny*offset)*256,dy=(ny*5+nx*offset)*256;
   int16_t vx=-nx*incoming,vy=-ny*incoming;if(nx && ny){dx=(int32_t)dx*181/256;dy=(int32_t)dy*181/256;vx=(int32_t)vx*181/256;vy=(int32_t)vy*181/256;}
   wl.balls[0]=(WLBall){104u*256+dx,104u*256+dy,vx,vy,1,255};wl.events=0;
   shield_contact(0,poses);WLBall saved=wl.balls[0];assert(saved.last==0 && (wl.events&WL_SHIELD));
   assert(saved.vx*nx+saved.vy*ny>0);int16_t tangent=-saved.vx*ny+saved.vy*nx;
   assert(offset<0?tangent<0:offset>0?tangent>0:magnitude(tangent)<=2);
   int16_t speed=root32((int32_t)saved.vx*saved.vx+(int32_t)saved.vy*saved.vy);assert(magnitude(speed-(incoming<WL_BALL_SPEED?WL_BALL_SPEED:incoming))<=4);
   wl.events=0;shield_contact(0,poses);assert(!memcmp(&saved,&wl.balls[0],sizeof saved) && !(wl.events&WL_SHIELD));
  }
  /* The old square accepted this empty outer corner. Rotating the shield
   * must rotate the rejected region and reject backside catches too. */
  for(uint8_t back=0;back<2;back++){
   begin();for(uint8_t p=1;p<4;p++)wl.players[p].type=0;WLPose poses[4]={{104,104,angle}};
   int16_t n=back?-256:1664,t=back?0:1920,dx=nx*n-ny*t,dy=ny*n+nx*t;
   if(nx && ny){dx=(int32_t)dx*181/256;dy=(int32_t)dy*181/256;}
   wl.balls[0]=(WLBall){104u*256+dx,104u*256+dy,-nx*576,-ny*576,1,255};wl.events=0;
   shield_contact(0,poses);assert(wl.balls[0].last==255 && !(wl.events&WL_SHIELD));
  }
 }
 puts("PASS shield feel: all eight orientations aim by contact offset at matched speed; rounded corners/backside reject; clean separation prevents repeat contacts");
}
static void lord_art_banks(void){
 const uint8_t hx[4]={12,1,23,12},hy[4]={1,12,12,23};
 for(uint8_t p=0;p<4;p++){
  begin();
  for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++){
   uint8_t tile=WL_Background(hx[p]+x,hy[p]+y);assert(lord_owner(tile)==p && solid(tile));
  }
  wl.alive&=~(1u<<p);
  for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)assert(WL_VisualTile(hx[p]+x,hy[p]+y)==117+x+2*y && !solid(WL_Background(hx[p]+x,hy[p]+y)));
 }
 puts("PASS lord graphics: all 16 source quadrants bind to the correct fort and become matching non-solid skull quadrants");
}
static void defeat_and_round(void){
 begin();memset(wl.damage,255,sizeof wl.damage);
 const uint8_t hx[4]={12,1,23,12},hy[4]={1,12,12,23};
 for(uint8_t p=0;p<3;p++){
  int16_t x=hx[p]*8+4,y=hy[p]*8+4;
  flight(x+(p==1?9:p==2?-9:0),y+(p==0?9:0),p==1?-1024:p==2?1024:0,p==0?-1024:0);
  step();assert(!(wl.alive&(1u<<p)));assert(wl.events&WL_DEFEAT);
  assert(WL_VisualTile(hx[p],hy[p])==117);
  assert(p==2?wl.phase==WL_OVER:wl.phase==WL_PLAY);
  if(p<2)assert(wl.balls[1].timer==1);
 }
 assert(wl.winner==3 && wl.wins[3]==1 && (wl.events&WL_WIN));WLGame ended=wl;
 for(unsigned i=0;i<100;i++)step();assert(wl.tick==ended.tick && wl.wins[3]==1);
 WL_Begin(humans,42,1);assert(wl.wins[3]==1 && wl.alive==15 && !removed(1));
 WL_Begin((uint8_t[4]){1,0,2,0},42,0);assert(wl.alive==5 && !WL_Background(6,12) && !WL_Background(12,19));assert(WL_Background(12,6)>=69);
 puts("PASS round lifecycle: lord hits eliminate once, skulls/revenge balls, last survivor wins once, rematch reset and disabled forts removed");
}
static void park_and_step(void){for(uint8_t b=0;b<4;b++)if(wl.balls[b].timer==1){wl.balls[b].x=wl.balls[b].y=40*256u;wl.balls[b].vx=wl.balls[b].vy=0;}step();}
static void pacing_and_determinism(void){
 begin();const uint16_t at[4]={60,2760,5460,9060};
 for(uint16_t tick=1;tick<9300;tick++){park_and_step();for(uint8_t b=0;b<4;b++)assert((wl.balls[b].timer==1)==(tick>=at[b]));}
 begin();wl.tick=65000;for(uint16_t i=0;i<2756;i++)park_and_step();WLGame before=wl;
 for(uint8_t i=0;i<8;i++)park_and_step();WLGame after=wl;wl=before;for(uint8_t i=0;i<8;i++)park_and_step();assert(!memcmp(&after,&wl,sizeof wl));
 puts("PASS pacing/replay: one-second opening; 45/90/150-second extra balls; deterministic stage transition through tick wrap");
}
static void cpu_projection(void){
 for(uint8_t p=0;p<4;p++)for(int16_t y=-32;y<=240;y+=3)for(int16_t x=-32;x<=240;x+=3){
  uint8_t target=0;uint32_t best=0xffffffffUL;
  for(uint8_t n=0;n<=WL_PATH_END;n+=4){int16_t sx,sy;WL_ShieldAt(p,n,&sx,&sy,0);int16_t dx=x-sx,dy=y-sy;uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;if(d<best){best=d;target=n;}}
  assert(cpu_target(p,x,y)==target);
 }
 puts("PASS CPU projection: bounded segment projection matches exhaustive nearest-path choices in every orientation");
}
static void cpu_matches(void){
 uint32_t total=0;unsigned won=0;
 for(uint32_t seed=1;seed<=12;seed++){
  WL_Begin((uint8_t[4]){3,3,3,3},seed,0);
  for(uint32_t t=0;t<36000 && wl.phase!=WL_OVER;t++){
   step();total++;
   for(uint8_t p=0;p<4;p++)assert(wl.players[p].position<=144);
   for(uint8_t b=0;b<4;b++)if(wl.balls[b].timer==1){assert(wl.balls[b].x>=4u*256u && wl.balls[b].x<=204u*256u && wl.balls[b].y>=4u*256u && wl.balls[b].y<=204u*256u);assert(magnitude(wl.balls[b].vx)<=1024 && magnitude(wl.balls[b].vy)<=1024);}
  }
  won+=wl.phase==WL_OVER;
  printf("CPU seed %lu: %u ticks, %u alive, winner %u\n",(unsigned long)seed,wl.tick,WL_CountAlive(),wl.winner);
 }
 assert(won==12);printf("PASS CPU matches: %u complete four-bot rounds, %lu total steps; bounded shield speed and ball positions\n",won,(unsigned long)total);
}
int main(void){shield_feel();cpu_projection();geometry_and_controls();collisions();lord_art_banks();defeat_and_round();pacing_and_determinism();cpu_matches();return 0;}
