/* Native two-round Mole Mania VS simulation. No rendering, UART or wall clock.
 * Only returned, synchronized UzeNet input advances this state. */
#include <string.h>
#include <stddef.h>
#include "vs_game.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "data/vs_rules.inc"
#define A 256u
#define B 1u
#define START 8u
#define SELECT 4u
#define UP 16u
#define DOWN 32u
#define LEFT 64u
#define RIGHT 128u
static const int8_t dx[4]={0,0,-1,1},dy[4]={-1,1,0,0};
static uint8_t opposite(uint8_t d){return d^1;}
static uint8_t get(const uint8_t *p,uint8_t c){return c<63 && (p[c>>3]&(1<<(c&7)));}
static void put(uint8_t *p,uint8_t c,uint8_t value){if(c<63){if(value)p[c>>3]|=1<<(c&7);else p[c>>3]&=~(1<<(c&7));}}
uint8_t MoleVsFlags(const MoleVs *v,uint8_t c){
 if(c>=63)return 3;
 uint16_t at=(uint16_t)v->stage*63+c;
 uint8_t flags=pgm_read_byte(vs_arena_flags_packed+(at>>1));
 return (at&1?flags>>4:flags)&15;
}
uint8_t MoleVsHole(const MoleVs *v,uint8_t c){return get(v->holes,c)!=0;}
uint8_t MoleVsTunnel(const MoleVs *v,uint8_t c){return get(v->tunnels,c)!=0;}
static uint8_t cell(uint8_t x,uint8_t y){return x<144 && y<112?(y/16)*9+x/16:255;}
static uint8_t aligned(const VsActor *a){return !(a->x&15) && !(a->y&15);}
static uint8_t neighbor(uint8_t c,uint8_t d){
 if(c>=63)return 255;
 int8_t x=c%9+dx[d],y=c/9+dy[d];return x<0||x>8||y<0||y>6?255:y*9+x;
}
static uint8_t direction(uint16_t p){return p&UP?VS_UP:p&DOWN?VS_DOWN:p&LEFT?VS_LEFT:p&RIGHT?VS_RIGHT:255;}
static uint8_t cab_at(const MoleVs *v,uint8_t c){
 for(uint8_t i=0;i<8;i++)if(v->cabbage[i].state==VS_GROUND && cell(v->cabbage[i].x,v->cabbage[i].y)==c)return i;
 return 255;
}
static uint8_t random_cell(MoleVs *v){
 v->rng^=v->rng<<13;v->rng^=v->rng>>17;v->rng^=v->rng<<5;return v->rng%63;
}
static uint8_t blocked(const MoleVs *v,uint8_t c,uint8_t under){return c>=63 || (MoleVsFlags(v,c)&(under?2:1));}
static void begin_round(MoleVs *v){
 memset(v->holes,0,8);memset(v->tunnels,0,8);
 for(uint8_t c=0;c<63;c++) {uint8_t f=MoleVsFlags(v,c);put(v->holes,c,f&4);put(v->tunnels,c,f&8);}
 memset(&v->muddy,0,sizeof(v->muddy));memset(&v->jinbe,0,sizeof(v->jinbe));
 v->muddy.y=v->jinbe.y=48;v->jinbe.x=128;v->muddy.dir=VS_RIGHT;v->jinbe.dir=VS_LEFT;
 for(uint8_t i=0;i<8;i++){
  VsCabbage *c=&v->cabbage[i];memset(c,0,sizeof(*c));
  c->home=pgm_read_byte(vs_arena_cabbages+v->stage*8+i);c->x=c->home%9*16;c->y=c->home/9*16;
 }
 for(uint8_t i=0;i<2;i++)v->boots[i]=pgm_read_byte(vs_arena_boots+v->stage*2+i);
 v->round_ticks=0;v->hoe_state=VS_HOE_HELD;
 v->held=255;v->charge=v->hurt=v->hoe_tick=v->subsecond=v->maggie_tick=0;
 v->maggie=255;v->under=1;v->seconds=90-v->skill[v->round]*10;
 v->confirmed=0;v->phase=VS_READY;
}
void MoleVsInit(MoleVs *v,uint32_t seed){memset(v,0,sizeof(*v));v->rng=seed?seed:1;v->skill[0]=v->skill[1]=3;v->phase=VS_STAGE;v->held=255;v->maggie=255;}
static void finish_round(MoleVs *v){
 v->left[v->round]=v->seconds;v->confirmed=0;v->phase=v->round?VS_RESULT:VS_TURN;
 if(v->round){int8_t winner=MoleVsWinner(v);if(winner>=0 && v->wins[(uint8_t)winner]<99)++v->wins[(uint8_t)winner];}
}
static void score(MoleVs *v,VsCabbage *c){c->state=VS_SCORED;++v->score[v->round];v->events|=VS_EV_SCORE;}
static void hit(MoleVs *v){
 if(v->hurt)return;
 v->seconds=v->seconds>5?v->seconds-5:0;v->hurt=90;v->muddy.stun=36;v->events|=VS_EV_HURT;
 if(v->held!=255){v->cabbage[v->held].state=VS_GONE;v->held=255;v->charge=0;}
}
static void hoe_hit(MoleVs *v,uint8_t x,uint8_t y,uint8_t digs){
 int16_t mx=(int16_t)x-v->muddy.x,my=(int16_t)y-v->muddy.y;
 if((digs || !v->under) && mx>-12 && mx<12 && my>-12 && my<12)hit(v);
 for(uint8_t i=0;i<8;i++){
  VsCabbage *c=&v->cabbage[i];int16_t cx=(int16_t)x-c->x,cy=(int16_t)y-c->y;
  if(cx>-12 && cx<12 && cy>-12 && cy<12){
   if(c->state==VS_HELD){c->state=VS_GONE;v->held=255;v->charge=0;v->events|=VS_EV_CABBAGE_HIT;}
   else if(c->state<=VS_AIR){c->state=VS_AWAY;c->tick=c->dir=255;c->x&=240;c->y&=240;v->events|=VS_EV_CABBAGE_HIT;}
  }
 }
}
static void swing_impact(MoleVs *v){
 VsActor *a=&v->jinbe;uint8_t c=neighbor(cell(a->x,a->y),a->dir);
 if(blocked(v,c,0))return;
 /* A cabbage takes the strike; the hoe does not dig through it. */
 if(cab_at(v,c)==255){
  put(v->holes,c,!MoleVsHole(v,c));put(v->tunnels,c,1);
  if(v->boots[0]==c)v->boots[0]=255;
 }
 hoe_hit(v,c%9*16,c/9*16,1);
}
static void farmer_action(MoleVs *v,uint16_t pressed){
 VsActor *a=&v->jinbe;
 if(v->hoe_state==VS_HOE_SWING){
  if(a->stun){v->hoe_state=VS_HOE_HELD;a->cooldown=0;return;}
  if(a->cooldown==42)v->events|=VS_EV_HOE_SWING;
  if(a->cooldown==8)swing_impact(v);
  if(!a->cooldown)v->hoe_state=VS_HOE_HELD;
  return;
 }
 if(v->hoe_state==VS_HOE_WINDUP && a->stun){v->hoe_state=VS_HOE_HELD;v->hoe_tick=a->cooldown=0;}
 if(a->stun || a->cooldown || !aligned(a) || v->hoe_state!=VS_HOE_HELD)return;
 if(pressed&A){v->hoe_state=VS_HOE_SWING;a->cooldown=52;}
 else if(pressed&B){
  v->hoe_x=a->x;v->hoe_y=a->y;v->hoe_dir=a->dir;
  v->hoe_state=VS_HOE_WINDUP;v->hoe_tick=12;a->cooldown=36;
 }
}
static void update_hoe(MoleVs *v){
 if(v->hoe_state==VS_HOE_WINDUP){
  if(v->hoe_tick && !--v->hoe_tick){v->hoe_state=VS_HOE_FLYING;v->events|=VS_EV_HOE_THROW;}
 }else if(v->hoe_state==VS_HOE_FLYING){
  int16_t x=(int16_t)v->hoe_x+dx[v->hoe_dir],y=(int16_t)v->hoe_y+dy[v->hoe_dir];
  if(x<0 || x>128 || y<0 || y>96){
   v->hoe_state=VS_HOE_BOUNCE;v->hoe_tick=16;v->events|=VS_EV_HOE_LAND;
  }else{v->hoe_x=x;v->hoe_y=y;hoe_hit(v,x,y,0);}
 }else if(v->hoe_state==VS_HOE_BOUNCE){
  if(v->hoe_tick && !--v->hoe_tick)v->hoe_state=VS_HOE_DROPPED;
 }else if(v->hoe_state==VS_HOE_DROPPED){
  int16_t x=(int16_t)v->hoe_x-v->jinbe.x,y=(int16_t)v->hoe_y-v->jinbe.y;
  if(!v->jinbe.stun && x>=-8 && x<=8 && y>=-8 && y<=8){
   v->hoe_state=VS_HOE_HELD;v->events|=VS_EV_GRAB;
  }
 }
}
static void launch(MoleVs *v,uint8_t d,uint8_t air){
 VsCabbage *c=&v->cabbage[v->held];c->state=air?VS_AIR:VS_ROLL;c->dir=d;c->tick=air?16:0;
 if(air){c->x=v->muddy.x;c->y=v->muddy.y;}v->held=255;v->charge=0;v->muddy.cooldown=16;v->events|=VS_EV_THROW;
}
static void muddy_action(MoleVs *v,uint16_t pad,uint16_t pressed){
 VsActor *a=&v->muddy;if(a->stun || a->cooldown || !aligned(a))return;
 uint8_t c=cell(a->x,a->y),d=direction(pad);
 if(v->held!=255){
  if(!(pad&B)){v->cabbage[v->held].state=VS_GROUND;v->held=255;v->charge=0;return;}
  if(v->charge>=96 && d!=255){launch(v,d,1);return;}
  return;
 }
 if(pressed&A){
  if(v->under && cab_at(v,c)!=255)return;
  if(!blocked(v,c,!v->under) && (v->under || !blocked(v,c,1))){
   v->under^=1;v->events|=v->under?VS_EV_DIG:VS_EV_EMERGE;put(v->holes,c,1);put(v->tunnels,c,1);a->cooldown=24;
   if(!v->under && v->boots[0]==c)v->boots[0]=255;
  }
 }else if((pressed&B) && !v->under){
  uint8_t i=cab_at(v,neighbor(c,a->dir));
  if(i!=255){v->held=i;v->cabbage[i].state=VS_HELD;v->charge=0;v->events|=VS_EV_GRAB;}
 }
}
static void move(MoleVs *v,VsActor *a,uint16_t pad,uint8_t muddy,uint8_t preview){
 if(a->stun || a->cooldown)return;
 uint8_t d=direction(pad);
 if(aligned(a)){
  if(d==255)return;
  if(muddy && v->held!=255){if(d!=opposite(a->dir) && d!=a->dir)return;}
  else a->dir=d;
  uint8_t next=neighbor(cell(a->x,a->y),d);
  if(blocked(v,next,muddy && v->under) || (!muddy && MoleVsHole(v,next)))return;
  if(!(muddy && v->under)){
   uint8_t i=cab_at(v,next);
   if(i!=255){
    if(muddy && !preview){v->cabbage[i].state=VS_ROLL;v->cabbage[i].dir=d;a->cooldown=16;v->events|=VS_EV_PUSH;}
    return;
   }
  }
  if(muddy && v->held!=255 && d==a->dir){
   uint8_t beyond=neighbor(next,d);
   if(blocked(v,beyond,0) || cab_at(v,beyond)!=255)return;
  }
  /* Original movement uses quarter pixels: 1.25 on the surface/in tunnels,
   * 0.75 when excavating new soil, with another 0.5 from a boot. */
  a->step_dir=d|((muddy && v->under && !MoleVsTunnel(v,next))?4:0);
 }else d=a->step_dir&3;
 uint8_t quarter=(a->step_dir&4)?3:5;
 if(a->boost)quarter+=2;
 a->fraction+=quarter;
 uint8_t speed=a->fraction>>2;a->fraction&=3;
 while(speed--){
  int16_t x=(int16_t)a->x+dx[d],y=(int16_t)a->y+dy[d];
  if(x<0||x>128||y<0||y>96)break;
  /* Layer changes and pickups are confirmed gameplay, never a preview. */
  if(preview && !(x&15) && !(y&15) &&
     ((!v->under && muddy && MoleVsHole(v,cell(x,y))) ||
      ((!muddy || v->under) && v->boots[muddy]==cell(x,y))))break;
  a->x=x;a->y=y;
  if(aligned(a)){a->fraction=0;break;}
 }
 if(muddy && !preview){
  if(v->held!=255)v->charge=0;
  uint8_t c=cell(a->x+8,a->y+8);
  if(v->under)put(v->tunnels,c,1);
  if(aligned(a) && !v->under && MoleVsHole(v,cell(a->x,a->y))) {
   v->under=1;a->cooldown=16;
   if(v->held!=255){
    VsCabbage *c=&v->cabbage[v->held];c->x=a->x+dx[a->dir]*16;c->y=a->y+dy[a->dir]*16;
    c->state=VS_GROUND;v->held=255;v->charge=0;
   }
  }
 }
}
void MoleVsPreviewStep(const MoleVs *v,VsActor *a,uint8_t muddy,uint16_t pad){
 if(v->phase!=VS_PLAY || (pad&(A|B|START|SELECT)) || a->stun || a->cooldown ||
    (muddy && (v->held!=255 || v->hurt)))return;
 /* move's preview path writes only the supplied actor copy. */
 move((MoleVs*)v,a,pad,muddy,1);
}
static void cabbages(MoleVs *v){
 for(uint8_t i=0;i<8;i++){
  VsCabbage *c=&v->cabbage[i];
  if(c->state==VS_AWAY){
   if(!++c->tick && ++c->dir==3)c->state=VS_GROUND;
   continue;
  }
  if(c->state==VS_GROUND && MoleVsHole(v,cell(c->x,c->y))){score(v,c);continue;}
  if(c->state==VS_HELD){
   int16_t x=v->muddy.x+dx[v->muddy.dir]*16,y=v->muddy.y+dy[v->muddy.dir]*16;
   c->x=x<0?0:x>128?128:x;c->y=y<0?0:y>96?96:y;
   if(!(c->x&15) && !(c->y&15) && MoleVsHole(v,cell(c->x,c->y))){score(v,c);v->held=255;v->charge=0;}
   else if(v->charge<96 && ++v->charge==96)v->events|=VS_EV_CHARGE;
   continue;
  }
  if(c->state!=VS_ROLL && c->state!=VS_AIR)continue;
  uint8_t air=c->state==VS_AIR;
  if(!(c->x&15) && !(c->y&15)){
   uint8_t at=cell(c->x,c->y);
   if(!air && MoleVsHole(v,at)){score(v,c);continue;}
   uint8_t next=neighbor(at,c->dir);
   if(((!air || c->tick<=8) && blocked(v,next,0)) || (!air && cab_at(v,next)!=255)){c->state=VS_GROUND;continue;}
  }
  int16_t x=(int16_t)c->x+dx[c->dir]*2,y=(int16_t)c->y+dy[c->dir]*2;
  if(x<0||x>128||y<0||y>96){c->state=VS_GROUND;continue;}c->x=x;c->y=y;
  if(air && c->tick && !--c->tick)c->state=VS_ROLL;
  if(!(c->x&15) && !(c->y&15) && c->state==VS_ROLL && MoleVsHole(v,cell(c->x,c->y))){score(v,c);continue;}
  int16_t jx=(int16_t)c->x-v->jinbe.x,jy=(int16_t)c->y-v->jinbe.y;
  if(!air && jx>-12 && jx<12 && jy>-12 && jy<12){v->jinbe.stun=90;v->events|=VS_EV_STUN;c->x&=240;c->y&=240;c->state=VS_GROUND;}
 }
}
static void tick_actor(VsActor *a){if(a->cooldown)--a->cooldown;if(a->stun)--a->stun;if(a->boost)--a->boost;}
static void play(MoleVs *v,const uint16_t pads[2],const uint16_t pressed[2]){
 uint16_t m=pads[v->round],j=pads[v->round^1];
 tick_actor(&v->muddy);tick_actor(&v->jinbe);if(v->hurt)--v->hurt;
 muddy_action(v,m,pressed[v->round]);farmer_action(v,pressed[v->round^1]);
 move(v,&v->muddy,m,1,0);move(v,&v->jinbe,j,0,0);
 update_hoe(v);cabbages(v);
 for(uint8_t i=0;i<2;i++){
  VsActor *a=i==0?&v->jinbe:&v->muddy;
  if((i==0 || v->under) && v->boots[i]==cell(a->x,a->y) && aligned(a)){a->boost=600;v->boots[i]=255;v->events|=VS_EV_BOOT;}
 }
 ++v->round_ticks;
 if(v->maggie_tick && !--v->maggie_tick){
  put(v->holes,v->maggie,1);put(v->tunnels,v->maggie,1);
  if(v->boots[0]==v->maggie)v->boots[0]=255;
  v->events|=VS_EV_MAGGIE;
 }
 /* Original first entrance is at 900; later visits follow a 325-frame
  * appearance and 600-frame wait. The hole arrives 90 frames after exit. */
 if(v->round_ticks>=900 && (v->round_ticks-900)%925==0){
  for(uint8_t tries=0;tries<63;++tries){uint8_t c=random_cell(v);
   if(!blocked(v,c,0) && !blocked(v,c,1) && !MoleVsHole(v,c) && cab_at(v,c)==255){v->maggie=c;v->maggie_tick=415;break;}
  }
 }
 if(++v->subsecond==60){v->subsecond=0;if(v->seconds)--v->seconds;}
 uint8_t remain=0;for(uint8_t i=0;i<8;i++)if(v->cabbage[i].state!=VS_SCORED && v->cabbage[i].state!=VS_GONE)++remain;
 if(!v->seconds || !remain)finish_round(v);
}
void MoleVsStep(MoleVs *v,const uint16_t pads[2]){
 v->events=0;
 uint16_t pressed[2]={pads[0]&~v->old_pad[0],pads[1]&~v->old_pad[1]};
 if(v->phase!=VS_PLAY && ((pressed[0]|pressed[1])&(A|START|UP|DOWN|LEFT|RIGHT)))v->events|=VS_EV_MENU;
 if(v->phase==VS_STAGE){
  uint8_t d=direction(pressed[0]);
  if(d==VS_LEFT)v->stage=(v->stage&12)|((v->stage-1)&3);
  if(d==VS_RIGHT)v->stage=(v->stage&12)|((v->stage+1)&3);
  if(d==VS_UP)v->stage=(v->stage-4)&15;
  if(d==VS_DOWN)v->stage=(v->stage+4)&15;
  if(pressed[0]&(A|START))v->phase=VS_SKILL;
 }else if(v->phase==VS_SKILL){
  for(uint8_t i=0;i<2;i++){
   if(!(v->confirmed&(1<<i))){
    if((pressed[i]&LEFT) && v->skill[i])--v->skill[i];
    if((pressed[i]&RIGHT) && v->skill[i]<6)++v->skill[i];
    if(pressed[i]&(A|START))v->confirmed|=1<<i;
   }
  }
  if(v->confirmed==3)begin_round(v);
 }else if(v->phase==VS_PLAY)play(v,pads,pressed);
 else if(v->phase==VS_READY || v->phase==VS_TURN || v->phase==VS_RESULT){
  for(uint8_t i=0;i<2;i++)if(pressed[i]&(A|START))v->confirmed|=1<<i;
  if(v->confirmed==3){
   if(v->phase==VS_READY){v->phase=VS_PLAY;v->confirmed=0;}
   else if(v->phase==VS_TURN){v->round=1;begin_round(v);}
   else {v->phase=VS_STAGE;v->round=v->score[0]=v->score[1]=v->confirmed=0;v->left[0]=v->left[1]=0;}
  }
 }
 if((pads[0]&(SELECT|START))==(SELECT|START) || (pads[1]&(SELECT|START))==(SELECT|START))v->phase=VS_QUIT;
 memcpy(v->old_pad,pads,4);++v->frame;
}
int8_t MoleVsWinner(const MoleVs *v){if(v->score[0]!=v->score[1])return v->score[0]>v->score[1]?0:1;if(v->left[0]!=v->left[1])return v->left[0]>v->left[1]?0:1;return -1;}
uint32_t MoleVsHash(const MoleVs *v){
 const uint8_t *p=(const uint8_t *)v;uint16_t a=1,b=0;
 /* KittyBros-style order-sensitive sums modulo 65536. This is a desync
  * check, not authentication; avoid a 32-bit multiply for every AVR byte. */
 for(uint16_t i=0;i<offsetof(MoleVs,maggie_tick)+sizeof(v->maggie_tick);i++){a+=p[i];b+=a;}
 return ((uint32_t)b<<16)|a;
}

/* Level 1's bonus layout is the decoded arena 16. The farmer policy is
 * provisional; shared object/hoe rules remain identical to native VS. */
void MoleVsBeginBonus(MoleVs *v){
 MoleVsInit(v,1);v->stage=15;begin_round(v);v->phase=VS_PLAY;
 v->muddy.x=128;v->muddy.dir=VS_LEFT;v->jinbe.x=0;v->jinbe.dir=VS_RIGHT;
 v->old_pad[0]=A;
}
void MoleVsStepBonus(MoleVs *v,uint16_t pad){
 if(v->phase!=VS_PLAY)return;
 uint8_t x=v->hoe_state==VS_HOE_DROPPED?v->hoe_x:v->muddy.x;
 uint8_t y=v->hoe_state==VS_HOE_DROPPED?v->hoe_y:v->muddy.y;
 int16_t rx=(int16_t)x-v->jinbe.x,ry=(int16_t)y-v->jinbe.y;
 uint8_t ax=rx<0?-rx:rx,ay=ry<0?-ry:ry;
 uint8_t horizontal=rx<0?VS_LEFT:VS_RIGHT,vertical=ry<0?VS_UP:VS_DOWN;
 uint8_t d=ax>ay?horizontal:vertical;
 if(blocked(v,neighbor(cell(v->jinbe.x,v->jinbe.y),d),0))d=ax>ay?vertical:horizontal;
 uint16_t ai=(ax||ay)?(UP<<d):0;
 if(!(v->frame&31) && v->jinbe.dir==d && v->hoe_state==VS_HOE_HELD){
  if(ax<24 && ay<24)ai|=A;
  else if(!v->under && (!ax||!ay))ai|=B;
 }
 uint16_t pads[2]={pad,ai};MoleVsStep(v,pads);
}
