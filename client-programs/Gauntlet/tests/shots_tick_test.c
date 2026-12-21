#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef struct {u16 x,y;u8 direction,life;} Shot;
typedef struct {u8 padding[28],character,upgrades,reserved[3],effects[4];} Context;
Context other;
Shot shots[2];
u8 player_count,player_class,player_upgrades,player_effects[4],interaction_work,exit_next;
u16 shot_hits;
#define reveal_pending exit_next
#define LEVEL_BLOCKED 88384UL
#define LEVEL_INTERACTION 11840UL
#define LEVEL_OBJECT_KIND 15808UL
const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
const u8 hero_shot[4] PROGMEM={3,1,2,1};
#if GAUNTLET_DIAGNOSTICS
#define GAME_METRIC(x) do{x;}while(0)
#else
#define GAME_METRIC(x) do{}while(0)
#endif
static u8 trace[256],wall,object,kind,contact,action,change_work,bounce_kill;
static u16 used;
static void event(u8 tag,u8 a,u8 b,u8 c,u8 d){
 trace[used++]=tag;trace[used++]=a;trace[used++]=b;trace[used++]=c;trace[used++]=d;
 memcpy(trace+used,shots,12);used+=12;
}
static u8 read_byte(u32 a){
 /* All read addresses must match; record the entire 24-bit SPI address. */
 trace[used++]=0;trace[used++]=a;trace[used++]=a>>8;trace[used++]=a>>16;
 if(a>=LEVEL_BLOCKED&&a<LEVEL_BLOCKED+3840)return wall;
 if(a>=LEVEL_INTERACTION&&a<LEVEL_INTERACTION+3840)return object;
 if(a>=LEVEL_OBJECT_KIND&&a<LEVEL_OBJECT_KIND+128)return kind;
 return 0xa5;
}
void Read(u32 a,void *p,u16 n){*(u8*)p=read_byte(a);}
u8 SpiReadByte0(u16 a){return read_byte(a);}
u8 SpiReadByte1(u16 a){return read_byte(65536UL+a);}
u8 ContactAt(u8 x,u8 y,u8 skip){event(1,x,y,skip,0);return contact;}
u8 ProjectileInView(u8 x,u8 y){return player_count!=1||((u8)(x-2)<126&&(u8)(y-2)<110);}
u8 ProjectileImpact(u8 owner,u8 amount,u8 flags,u8 who){
 event(2,owner,amount,flags,who);interaction_work|=change_work;
 player_upgrades^=2;player_effects[0]^=4;
 return action;
}
u8 ObjectX(u8 s){event(3,s,0,0,0);return s*3;}
u8 NesReadSlow(u16 a){event(4,a,a>>8,0,0);return (u8)a*7;}
#define NesRead NesReadSlow
void Ricochet(Shot *s,u8 i,u8 x,u8 y){
 event(5,i,x,y,s==shots+i);s->direction=(s->direction+2)&7;if(bounce_kill)s->life=0;
}
#define ShotsTick ShotsTickReference
#include "../shots-tick.inc"
#undef ShotsTick
extern u8 ShotsTick(void);
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 rng=71;
static u16 random16(void){rng=rng*25173+13849;return rng;}
int main(void){
 const u16 coords[]={0,1,2,13,14,15,16,17,29,30,31,32,475,476,477,478,507,508,509,510,65535};
 for(uint32_t n=0;n<32768;++n){
  u16 v=random16();
  for(u8 i=0;i<2;++i){
   shots[i].direction=(n+i*3)&7;shots[i].life=(v>>(i*3))&3; if(shots[i].life==3)shots[i].life=255;
   shots[i].x=n&1?(random16()&511):coords[random16()%21];
   shots[i].y=n&1?(random16()%480):coords[random16()%21];
  }
  if((n&31)==0)shots[0].life=shots[1].life=0;
  if((n&31)==1){shots[0].life=2;shots[1].life=2;shots[0].x=shots[1].x=30;shots[0].y=shots[1].y=30;}
  player_count=1+((n>>3)&1);player_class=(n>>4)&3;other.character=(player_class+1)&3;
  player_upgrades=v;other.upgrades=v>>8;player_effects[0]=v>>3;other.effects[0]=v>>5;
  wall=(n&8)?(n&16?255:1):0;object=(n&32)?(n&64?128:1):0;kind=n&128?1:5;
  contact=(n&256)?(n&512?128:13):0;action=(n>>10)&3;
  change_work=(n>>12)&1;bounce_kill=(n>>13)&1;
  interaction_work=(n>>14)&1;exit_next=(n>>9)&1;shot_hits=65535;
  Shot initial[2],expected[2];memcpy(initial,shots,12);
  u8 initial_work=interaction_work,initial_upgrade=player_upgrades,initial_flags=player_effects[0];
  used=0;u8 result=ShotsTickReference();
  u16 count=used,hits=shot_hits;u8 expected_trace[256];memcpy(expected_trace,trace,count);memcpy(expected,shots,12);
  u8 work=interaction_work,upgrade=player_upgrades,flags=player_effects[0];
  memcpy(shots,initial,12);interaction_work=initial_work;player_upgrades=initial_upgrade;player_effects[0]=initial_flags;shot_hits=65535;used=0;
  CHECK(ShotsTick()==result);CHECK(!memcmp(shots,expected,12));CHECK(used==count);CHECK(!memcmp(trace,expected_trace,count));
  CHECK(shot_hits==hits);CHECK(interaction_work==work);CHECK(player_upgrades==upgrade);CHECK(player_effects[0]==flags);
  ++cases;
 }
 passed=1;test_done();for(;;);
}
