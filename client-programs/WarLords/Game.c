#include <string.h>
#include "WarLords.h"
#include "Assets.h"
#include "Authority.h"
WLGame wl;
uint8_t wl_arena;
void WL_SelectArena(uint8_t arena){wl_arena=arena==WL_CLASSIC?WL_CLASSIC:WL_NEO;}
static inline uint8_t arena_tile(uint16_t at){return WL_BYTE((wl_arena==WL_CLASSIC?wl_classic_map:field_map_new+2)+at);}
uint8_t WL_MapTile(uint16_t at){return at<676?arena_tile(at):68;}
void WL_LordAt(uint8_t p,uint8_t *x,uint8_t *y){
 static const uint8_t xx[4] WL_FLASH={12,1,23,12},yy[4] WL_FLASH={1,12,12,23};
 if(wl_arena==WL_CLASSIC){*x=p&1?22:2;*y=p&2?22:2;}else{*x=WL_BYTE(xx+p);*y=WL_BYTE(yy+p);}
}
static int16_t clamp(int16_t x,int16_t low,int16_t high){return x<low?low:x>high?high:x;}
static int16_t magnitude(int16_t x){return x<0?-x:x;}
static uint16_t random16(void){wl.rng=wl.rng*1664525UL+1013904223UL;return wl.rng>>16;}
uint8_t WL_CountAlive(void){uint8_t n=0;for(uint8_t p=0;p<4;p++)n+=(wl.alive>>p)&1;return n;}
void WL_ShieldAt(uint8_t p,uint8_t s,int16_t *x,int16_t *y,uint8_t *angle){
 s=s>WL_PATH_END?WL_PATH_END:s;
 int16_t u,v;uint8_t a;
 if(wl_arena==WL_CLASSIC){
  if(s<64){u=92;v=12+s;a=2;}else if(s<80){u=92-(s-64);v=76+(s-64);a=3;}else{u=76-(s-80);v=92;a=4;}
  if(p&1){u=208-u;a=(8-a)&7;}if(p&2){v=208-v;a=(4-a)&7;}
  *x=u;*y=v;if(angle)*angle=a;return;
 }
 if(s<28){u=60;v=16+s;a=6;}
 else if(s<56){u=60+s-28;v=44+s-28;a=5;}
 else if(s<88){u=88+s-56;v=72;a=4;}
 else if(s<116){u=120+s-88;v=72-(s-88);a=3;}
 else{u=148;v=44-(s-116);a=2;}
 if(p==0){*x=u;*y=v;}
 else if(p==1){*x=v;*y=208-u;a=(a+6)&7;}
 else if(p==2){*x=208-v;*y=u;a=(a+2)&7;}
 else{*x=208-u;*y=208-v;a=(a+4)&7;}
 if(angle)*angle=a;
}
uint8_t WL_DamageIndex(uint16_t at){return at<676?WL_BYTE((wl_arena==WL_CLASSIC?wl_classic_index:wl_fort_index)+at):255;}
uint16_t WL_DamageTile(uint8_t bit){return bit<WL_BRICKS?WL_WORD((wl_arena==WL_CLASSIC?wl_classic_cells:wl_fort_cells)+bit):65535;}
static uint8_t removed(uint16_t at){uint8_t bit=WL_DamageIndex(at);return bit<WL_BRICKS && ((wl.damage[bit>>3]>>(bit&7))&1);}
static uint8_t lord_owner(uint8_t tile);
uint8_t WL_Background(uint8_t x,uint8_t y){
 if(x>=26 || y>=26)return 68;
 uint16_t at=(uint16_t)y*26+x;
 uint8_t tile=arena_tile(at);
 if(tile>=69 && tile<93 && removed(at))return 0;
 if(tile>=93 && tile<117){uint8_t owner=lord_owner(tile);if(owner<4 && !wl.players[owner].type)return 0;}
 return tile;
}
static uint8_t lord_owner(uint8_t tile){
 uint8_t color=((tile-93)%12)/2;return color==0?0:color==1?1:color==2?3:color==3?2:255;
}
uint8_t WL_TileOwner(uint8_t tile){
 if(tile>=69 && tile<93){uint8_t color=(tile-69)/4;return color==0?0:color==1?1:color==2?3:color==3?2:255;}
 return tile>=93 && tile<117?lord_owner(tile):255;
}
uint8_t WL_VisualTile(uint8_t x,uint8_t y){
 uint16_t at=(uint16_t)y*26+x;
 for(uint8_t i=0;i<4;i++)if(wl.bursts[i].life && wl.bursts[i].tile==at)return 64+(16-wl.bursts[i].life)/4;
 uint8_t tile=WL_Background(x,y);
 /* Replace the four original lord tiles with the original skull bank. */
 if(tile>=93 && tile<117){
  uint8_t owner=lord_owner(tile);
  if(owner<4 && !(wl.alive&(1u<<owner)))return 117+((tile-93)&1)+((tile-93)>=12?2:0);
 }
 return tile;
}
static void burst(uint16_t at){WLBurst *b=&wl.bursts[wl.next_burst++&3];b->life=0;b->tile=at;b->life=16;}
static void schedule_next(uint8_t b){
 if(b!=wl.next_ball)return;
 if(++wl.next_ball<4){
  WLBall *next=&wl.balls[wl.next_ball];
  next->x=next->y=104u*256u;
  next->timer=(wl.next_ball==3?60u:45u)*60u+2u;
 }
}
uint8_t WL_BreakTile(uint16_t at,uint8_t animate){
 uint8_t bit=WL_DamageIndex(at);if(bit>=WL_BRICKS || removed(at))return 0;
 wl.damage[bit>>3]|=1u<<(bit&7);
#ifdef WL_WITH_NETWORK
 if(wn_online)WN_DamageChanged();
#endif
 if(animate)burst(at);return 1;
}
void WL_Finalize(uint8_t winner){
 if(wl.phase==WL_OVER)return;wl.phase=WL_OVER;wl.winner=winner;
 if(winner<4 && wl.wins[winner]<99)wl.wins[winner]++;wl.events|=WL_WIN;
}
void WL_Revenge(uint8_t p,const WLBall *impact){
 for(uint8_t i=1;i<4;i++)if(wl.balls[i].timer!=1){
#ifdef WL_WITH_NETWORK
  if(wn_online && !WN_Owns(i))continue;
#endif
  WLBall source=*impact;source.vx=-source.vx;source.vy=-source.vy;source.last=p;source.timer=1;
  wl.balls[i]=source;schedule_next(i);
#ifdef WL_WITH_NETWORK
  if(wn_online)WN_NewSpawn(i);
#endif
  break;
 }
}
static void defeat(uint8_t p,uint8_t b){
 if(!(wl.alive&(1u<<p)))return;
 wl.alive&=~(1u<<p);wl.events|=WL_DEFEAT;
#ifdef WL_WITH_NETWORK
 if(wn_online){WN_RecordDeath(p,b);return;}
#endif
 if(WL_CountAlive()<=1){uint8_t winner=255;for(uint8_t p=0;p<4;p++)if(wl.alive&(1u<<p))winner=p;WL_Finalize(winner);return;}
 WL_Revenge(p,&wl.balls[b]);
}
static uint8_t solid(uint8_t tile){
 if(tile==68 || (tile>=69 && tile<93))return 1;
 if(tile>=93 && tile<117){
  uint8_t p=lord_owner(tile);
  return p<4 && ((wl.alive>>p)&1);
 }
 return 0;
}
/* A radius-four circle against tile rectangles. Per-axis steps never exceed
 * one pixel, including at maximum speed; no tunnelling or unsigned wrapping. */
static uint8_t tile_contact(int16_t x,int16_t y,uint16_t *hit){
 int8_t left=(x-WL_RADIUS)>>3,right=(x+WL_RADIUS-1)>>3;
 int8_t top=(y-WL_RADIUS)>>3,bottom=(y+WL_RADIUS-1)>>3;
 for(int8_t ty=top;ty<=bottom;ty++)for(int8_t tx=left;tx<=right;tx++){
  if((uint8_t)tx>=26 || (uint8_t)ty>=26){*hit=65535;return 1;}
  /* These cells are already bounded. Avoid repeating the public map
   * lookup's coordinate checks for every one-pixel motion substep. */
  uint16_t at=(uint16_t)(uint8_t)ty*26+(uint8_t)tx;uint8_t tile=arena_tile(at);
  if(!solid(tile) || (tile>=69 && tile<93 && removed(at)))continue;
  int16_t dx=x-clamp(x,tx*8,tx*8+7),dy=y-clamp(y,ty*8,ty*8+7);
  if(dx*dx+dy*dy<WL_RADIUS*WL_RADIUS){*hit=at;return 1;}
 }
 return 0;
}
static void hit_tile(uint16_t hit,uint8_t b){
 if(hit==65535){wl.events|=WL_WALL;return;}
 uint8_t tile=WL_Background(hit%26,hit/26);
 if(tile>=69 && tile<93){WL_BreakTile(hit,1);wl.events|=WL_BRICK;}
 else if(tile>=93 && tile<117){uint8_t owner=lord_owner(tile);if(owner<4)defeat(owner,b);}
 else wl.events|=WL_WALL;
}
typedef struct {int16_t x,y;uint8_t angle;} WLPose;
static void shield_poses(WLPose poses[4]){for(uint8_t p=0;p<4;p++)WL_ShieldAt(p,wl.players[p].position,&poses[p].x,&poses[p].y,&poses[p].angle);}
/* Shield-local coordinates use an outward normal and a clockwise tangent.
 * The 8x6 shield is a rounded rectangle, tested against the radius-four ball.
 * The broad phase stays cheap; fixed-point projections run only nearby. */
static uint16_t root32(uint32_t n){
 uint32_t r=0,bit=1UL<<30;while(bit>n)bit>>=2;
 while(bit){if(n>=r+bit){n-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return r;
}
static __attribute__((noinline)) void shield_return(WLBall *ball,int8_t nx,int8_t ny,int16_t n,int16_t t){
 static const uint8_t cosine[5] WL_FLASH={255,251,237,213,181};
 static const uint8_t sine[5] WL_FLASH={0,50,98,142,181};
 uint16_t speed=root32((int32_t)ball->vx*ball->vx+(int32_t)ball->vy*ball->vy);
 speed=clamp((speed+8)&~15,WL_BALL_SPEED,WL_MAX_SPEED);
 int8_t aim=clamp(t/256,-4,4);uint8_t index=aim<0?-aim:aim;
 int16_t vn=index?(int32_t)speed*WL_BYTE(cosine+index)/256:speed;
 int16_t vt=(int32_t)speed*WL_BYTE(sine+index)/256;if(aim<0)vt=-vt;
 int16_t vx=nx*vn-ny*vt,vy=ny*vn+nx*vt;
 if(nx && ny){vx=(int32_t)vx*181/256;vy=(int32_t)vy*181/256;}
 ball->vx=vx;ball->vy=vy;
 /* Separate toward the arena so a moving shield cannot leave the ball
  * buried in its face. The outgoing normal is always strictly positive. */
 int16_t push=7*256+1-n,px=nx*push,py=ny*push;
 if(nx && ny){px=(int32_t)px*181/256;py=(int32_t)py*181/256;}
 ball->x+=px;ball->y+=py;
}
static void shield_contact(uint8_t b,const WLPose poses[4]){
 WLBall *ball=&wl.balls[b];int16_t x=ball->x>>8,y=ball->y>>8;
 for(uint8_t p=0;p<4;p++)if(wl.players[p].type){
  if(magnitude(x-poses[p].x)>10 || magnitude(y-poses[p].y)>10)continue;
  int16_t dx=(int32_t)ball->x-(int32_t)poses[p].x*256,dy=(int32_t)ball->y-(int32_t)poses[p].y*256;
  uint8_t angle=poses[p].angle;
  int8_t nx=angle==1 || angle==2 || angle==3?1:angle==5 || angle==6 || angle==7?-1:0;
  int8_t ny=angle==3 || angle==4 || angle==5?1:angle==7 || angle==0 || angle==1?-1:0;
  if(ball->vx*nx+ball->vy*ny>=0)continue;
  int16_t n=dx*nx+dy*ny,t=-dx*ny+dy*nx;
  if(nx && ny){n=(int32_t)n*181/256;t=(int32_t)t*181/256;}
  if(n<0 || n>=7*256 || magnitude(t)>=8*256)continue;
  int16_t dn=n>3*256?n-3*256:0,dt=magnitude(t)>4*256?magnitude(t)-4*256:0;
  if((int32_t)dn*dn+(int32_t)dt*dt>=16L*256*256)continue;
#ifdef WL_WITH_NETWORK
  if(wn_online && !WN_Contact(b,p))continue;
#endif
  shield_return(ball,nx,ny,n,t);ball->last=p;wl.events|=WL_SHIELD;return;
 }
}
static void advance(uint8_t b,const WLPose poses[4],uint8_t authoritative){
 WLBall *ball=&wl.balls[b];
 /* Carry fractional remainders through four steps: 8:8 motion does not lose
  * low velocity bits by repeatedly truncating velocity/4. */
 int16_t rx=0,ry=0;
 for(uint8_t step=0;step<4 && wl.phase==WL_PLAY;step++){
  if(authoritative)shield_contact(b,poses);
  rx+=ball->vx;int16_t dx=rx/4;rx-=dx*4;
  ry+=ball->vy;int16_t dy=ry/4;ry-=dy*4;
  int32_t x=(int32_t)ball->x+dx,y=(int32_t)ball->y+dy;uint16_t hit;
  if(tile_contact(x>>8,ball->y>>8,&hit)){
#ifdef WL_WITH_NETWORK
   if(wn_online){
    uint8_t owner=hit<676?WL_TileOwner(WL_Background(hit%26,hit/26)):255;
    if(owner<4 && (!authoritative || !WN_TileAllowed(b,owner)))break;
   }
#endif
   ball->vx=-ball->vx;rx=-rx;if(authoritative)hit_tile(hit,b);
  }else ball->x=x;
  if(wl.phase!=WL_PLAY)break;
  if(tile_contact(ball->x>>8,y>>8,&hit)){
#ifdef WL_WITH_NETWORK
   if(wn_online){
    uint8_t owner=hit<676?WL_TileOwner(WL_Background(hit%26,hit/26)):255;
    if(owner<4 && (!authoritative || !WN_TileAllowed(b,owner)))break;
   }
#endif
   ball->vy=-ball->vy;ry=-ry;if(authoritative)hit_tile(hit,b);
  }else ball->y=y;
 }
}
void WL_AdvanceBall(uint8_t b,uint8_t authoritative){
 WLPose poses[4];if(authoritative)shield_poses(poses);
#ifdef WL_WITH_NETWORK
 if(wn_online && (authoritative?WN_Guard(b):WN_VisualGuard(b)))return;
#endif
 if(wl.balls[b].timer==1)advance(b,poses,authoritative);
}
static void serve(uint8_t b){
 WLBall *ball=&wl.balls[b];
 for(uint8_t i=0;i<4;i++)if(i!=b && wl.balls[i].timer==1 && magnitude((wl.balls[i].x>>8)-104)<9 && magnitude((wl.balls[i].y>>8)-104)<9){ball->timer=2;return;}
 uint8_t p=random16()&3;while(!(wl.alive&(1u<<p)))p=(p+1)&3;
 int16_t tangent=(int16_t)(random16()%385)-192;
 ball->x=ball->y=104u*256u;ball->last=WL_NO_PLAYER;
 if(wl_arena==WL_CLASSIC){ball->vx=(p&1?407:-407)+tangent/2;ball->vy=(p&2?407:-407)-tangent/2;}
 else if(p==0 || p==3){ball->vx=tangent;ball->vy=p==0?-WL_BALL_SPEED:WL_BALL_SPEED;}
 else{ball->vy=tangent;ball->vx=p==1?-WL_BALL_SPEED:WL_BALL_SPEED;}
 wl.events|=WL_SERVE;schedule_next(b);
}
/* Minimize distance to the same four-step samples as the exhaustive path
 * search. Each straight segment needs only its two adjacent projections. */
static uint8_t cpu_classic_target(uint8_t p,int16_t x,int16_t y){
 if(p&1)x=208-x;if(p&2)y=208-y;uint32_t best=0xffffffffUL;uint8_t target=0;
 for(uint8_t side=0;side<3;side++){
  int16_t n=side==0?y-12:side==1?(y-x+16)/2:76-x;
  uint8_t end=side==0?60:side==1?12:64;n=clamp(n,0,end)&~3;
  for(uint8_t k=0;k<2 && n<=end;k++,n+=4){
   int16_t sx=side==0?92:side==1?92-n:76-n,sy=side==0?12+n:side==1?76+n:92;
   int16_t dx=x-sx,dy=y-sy;uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;
   if(d<best){best=d;target=(side==0?0:side==1?64:80)+n;}
  }
 }
 return target;
}
static uint8_t cpu_target(uint8_t p,int16_t x,int16_t y){
 if(wl_arena==WL_CLASSIC)return cpu_classic_target(p,x,y);
 int16_t u=x,v=y;
 if(p==1){u=208-y;v=x;}else if(p==2){u=y;v=208-x;}else if(p==3){u=208-x;v=208-y;}
 uint32_t best=0xffffffffUL;uint8_t target=0;
 for(uint8_t side=0;side<5;side++){
  int16_t n=side==0?v-16:side==1?(u+v-104)/2:side==2?u-88:side==3?(u-v-48)/2:44-v;
  uint8_t end=side==2 || side==4?28:24;
  n=clamp(n,0,end)&~3;
  for(uint8_t k=0;k<2 && n<=end;k++,n+=4){
   int16_t sx=side==0?60:side==1?60+n:side==2?88+n:side==3?120+n:148;
   int16_t sy=side==0?16+n:side==1?44+n:side==2?72:side==3?72-n:44-n;
   int16_t dx=u-sx,dy=v-sy;uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;
   if(d<best){best=d;target=(side==0?0:side==1?28:side==2?56:side==3?88:116)+n;}
  }
 }
 return target;
}
static int8_t cpu(uint8_t p,uint8_t *budget){
 WLPlayer *player=&wl.players[p];
 if(player->hold){player->hold--;if(player->react)player->react--;return 0;}
 if(player->react)player->react--;
 else if(*budget){
  (*budget)--;player->react=15+random16()%12;
  uint8_t threat=255;uint32_t best=0xffffffffUL;int16_t x0,y0;WL_ShieldAt(p,72,&x0,&y0,0);
  for(uint8_t b=0;b<4;b++)if(wl.balls[b].timer==1){
   WLBall *ball=&wl.balls[b];int16_t dx=(ball->x>>8)-x0,dy=(ball->y>>8)-y0;
   if((int32_t)dx*ball->vx+(int32_t)dy*ball->vy>=0)continue;
   uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;if(d<best){best=d;threat=b;}
  }
  if(threat==255){player->ball=0;player->target=player->position;}
  else{
   if(player->ball!=threat+1){player->aim=(int8_t)(random16()%17)-8;player->ball=threat+1;}
   WLBall *ball=&wl.balls[threat];
   int16_t x=(ball->x>>8)+ball->vx/32,y=(ball->y>>8)+ball->vy/32;
   uint8_t target=cpu_target(p,x,y);
   target=clamp((int16_t)target+player->aim,0,WL_PATH_END);
   if(magnitude((int16_t)target-player->target)>=8)player->target=target;
  }
 }
 int16_t diff=(int16_t)player->target-player->position;
 int8_t direction=diff>3?1:diff< -3?-1:0;
 if(!direction){if(player->direction){player->direction=0;player->hold=24;}return 0;}
 if(player->direction && direction!=player->direction){player->direction=0;player->hold=24;return 0;}
 player->direction=direction;return direction*WL_SPEED;
}
void WL_Begin(const uint8_t types[4],uint32_t seed,uint8_t keep_wins){
 uint8_t wins[4];memcpy(wins,wl.wins,4);memset(&wl,0,sizeof wl);
 if(keep_wins)memcpy(wl.wins,wins,4);
 wl.rng=seed;wl.winner=255;wl.ready=60;
 for(uint8_t p=0;p<4;p++){
  wl.players[p].type=types[p];wl.players[p].position=wl.players[p].target=72;wl.players[p].react=p*5;
  if(types[p])wl.alive|=1u<<p;
 }
 /* Disabled forts are open terrain, rather than invulnerable obstacles. */
 for(uint8_t y=0;y<26;y++)for(uint8_t x=0;x<26;x++){
  uint16_t at=(uint16_t)y*26+x;uint8_t t=arena_tile(at),p=255;
  if(t>=69 && t<85){uint8_t color=(t-69)/4;p=color==2?3:color==3?2:color;}
  else if(t>=93 && t<117)p=lord_owner(t);
  if(p<4 && !types[p])WL_BreakTile(at,0);
 }
 wl.balls[0].x=wl.balls[0].y=104u*256u;wl.balls[0].timer=61;
 if(WL_CountAlive()<2){wl.phase=WL_OVER;wl.ready=0;for(uint8_t p=0;p<4;p++)if(wl.alive&(1u<<p))wl.winner=p;}
}
void WL_Step(const int8_t movement[4]){
 wl.events=0;if(wl.phase==WL_OVER)return;
 for(uint8_t i=0;i<4;i++)if(wl.bursts[i].life)wl.bursts[i].life--;
 uint8_t budget=1;
 for(uint8_t i=0;i<4;i++){uint8_t p=(wl.tick+i)&3;if(!wl.players[p].type)continue;
  int8_t delta=wl.players[p].type==WL_CPU?cpu(p,&budget):clamp(movement[p],-WL_SPEED,WL_SPEED);
  wl.players[p].position=clamp((int16_t)wl.players[p].position+delta,0,WL_PATH_END);
 }
 if(wl.phase==WL_READY && --wl.ready==0)wl.phase=WL_PLAY;
 if(wl.phase!=WL_PLAY)goto finished;
 WLPose poses[4];shield_poses(poses);
 for(uint8_t b=0;b<4 && wl.phase==WL_PLAY;b++){
  WLBall *ball=&wl.balls[b];
#ifdef WL_WITH_NETWORK
  if(wn_online){
   if(!WN_Ready(b)){WL_AdvanceBall(b,0);WN_VisualTick(b);continue;}
   if(!WN_Owns(b)){if(ball->timer==1)WL_AdvanceBall(b,0);continue;}
   if(ball->timer==1 && WN_Guard(b))continue;
  }
#endif
  if(ball->timer>=2){
   /* Opening countdown was already consumed by the ready phase. */
   if(b==0 && wl.next_ball==0)ball->timer=1;
   else if(--ball->timer!=1)continue;
   serve(b);
  }
  if(ball->timer==1)advance(b,poses,1);
 }
finished:
#ifdef WL_WITH_NETWORK
 if(wn_online)WN_AfterPhysics();
#endif
 wl.tick++;
}
