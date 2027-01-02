#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Game.c"
#include "../Flight.h"
static void begin(void){WL_SelectArena(WL_CLASSIC);WL_Begin((uint8_t[]){1,2,1,2},17,0);}
static void geometry(void){
 begin();uint8_t count[4]={0};uint8_t seen[152]={0};
 for(uint16_t at=0;at<676;at++){
  uint8_t t=WL_MapTile(at),bit=WL_DamageIndex(at);
  if(t>=69 && t<93){uint8_t p=WL_TileOwner(t);assert(p<4 && bit<152 && !seen[bit]++);count[p]++;assert(WL_DamageTile(bit)==at);}
  else assert(bit==255);
 }
 for(uint8_t p=0;p<4;p++){
  assert(count[p]==38);uint8_t tx,ty;WL_LordAt(p,&tx,&ty);
  for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)assert(WL_TileOwner(WL_Background(tx+x,ty+y))==p);
  for(uint8_t s=0;s<=144;s++){
   int16_t x,y,u,v;uint8_t a;WL_ShieldAt(0,s,&u,&v,0);WL_ShieldAt(p,s,&x,&y,&a);
   assert(x==(p&1?208-u:u) && y==(p&2?208-v:v));assert(!solid(WL_Background(x/8,y/8)));assert(WL_Horizontal(p) && !WL_Reverse(p));
  }
 }
 for(uint8_t p=0;p<4;p++)for(int16_t y=-32;y<=240;y+=3)for(int16_t x=-32;x<=240;x+=3){
  uint8_t target=0;uint32_t best=0xffffffffUL;
  for(uint8_t n=0;n<=144;n+=4){int16_t sx,sy;WL_ShieldAt(p,n,&sx,&sy,0);int16_t dx=x-sx,dy=y-sy;uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;if(d<best){best=d;target=n;}}
  assert(cpu_target(p,x,y)==target);
 }
 puts("PASS Classic geometry: four mirrored corner castles, equal 38-brick forts, lord banks, continuous wraparound paths and exact CPU projection");
}
static void contact(void){
 for(uint8_t p=0;p<4;p++)for(uint8_t side=0;side<3;side++){
  begin();wl.phase=WL_PLAY;wl.next_ball=4;memset(wl.balls,0,sizeof wl.balls);wl.players[p].position=side==0?32:side==1?72:112;
  int16_t x,y;uint8_t a;WL_ShieldAt(p,wl.players[p].position,&x,&y,&a);
  int8_t nx=a==1||a==2||a==3?1:a==5||a==6||a==7?-1:0,ny=a==3||a==4||a==5?1:a==7||a==0||a==1?-1:0;
  int16_t d=nx&&ny?4:6;wl.balls[0]=(WLBall){(x+nx*d)*256u,(y+ny*d)*256u,-nx*576,-ny*576,1,255};WL_Step((int8_t[]){0,0,0,0});assert(wl.balls[0].last==p && (wl.events&WL_SHIELD));assert(wl.balls[0].vx*nx+wl.balls[0].vy*ny>0);
 }
 for(uint8_t p=0;p<4;p++){
  begin();wl.phase=WL_PLAY;wl.next_ball=4;memset(wl.balls,0,sizeof wl.balls);for(uint8_t j=0;j<4;j++)wl.players[j].position=0;
  uint16_t at=(p&2?21:4)*26+(p&1?17:8);wl.balls[0]=(WLBall){(p&1?132:76)*256u,(p&2?172:36)*256u,p&1?1024:-1024,0,1,255};
  WL_Step((int8_t[]){0,0,0,0});assert(removed(at));
  WFlight f={104u*256,104u*256,p&1?576:-576,p&2?576:-576};uint16_t ticks;assert(Flight_Arrival(f,15,&ticks)==p && ticks<=10);
 }
 begin();WL_Begin((uint8_t[]){1,0,2,0},17,0);for(uint16_t at=0;at<676;at++){uint8_t p=WL_TileOwner(WL_MapTile(at));if(p==1||p==3)assert(!WL_Background(at%26,at/26));}
 puts("PASS Classic contacts: both straight faces and beveled turns return correctly; all four forts take damage, trajectories target each corner and disabled castles disappear");
}
static void matches(void){
 for(uint32_t seed=1;seed<=12;seed++){
  WL_Begin((uint8_t[]){3,3,3,3},seed,0);
  for(uint32_t t=0;t<36000 && wl.phase!=WL_OVER;t++){
   WL_Step((int8_t[]){0,0,0,0});
   for(uint8_t b=0;b<4;b++)if(wl.balls[b].timer==1){assert(wl.balls[b].x>=1024 && wl.balls[b].x<=204u*256 && wl.balls[b].y>=1024 && wl.balls[b].y<=204u*256);assert(magnitude(wl.balls[b].vx)<=1024 && magnitude(wl.balls[b].vy)<=1024);}
  }
  assert(wl.phase==WL_OVER && WL_CountAlive()==1 && wl.winner<4);printf("CPU seed %lu: %u ticks, %u alive, winner %u\n",(unsigned long)seed,wl.tick,WL_CountAlive(),wl.winner);
 }
 puts("PASS Classic CPU: twelve complete four-bot rounds with bounded ball positions, speed and one winner");
}
int main(void){geometry();contact();matches();return 0;}
