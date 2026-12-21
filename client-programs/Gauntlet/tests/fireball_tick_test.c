#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef struct {u16 x,y;u8 direction,life;} Shot;
#define FIREBALL_COUNT 6
#define ENEMY_SHOT_COUNT 10
#define SFX_HIT 0x1b
#include "../nes-cache.h"
#if GAUNTLET_DIAGNOSTICS
#define GAME_METRIC(x) do{x;}while(0)
#else
#define GAME_METRIC(x) do{}while(0)
#endif
u16 player_hits;
u8 render_enemy_shots,player_count,player_invulnerable,player_effects[4],player_upgrades,player_class,player_dirty;
u16 player_px,player_py,player_health,monster_tick;
struct {u16 px,py,health;u8 inv,effects,upgrades,hero;} other;
const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
u8 s240_cache[630],lob[128],kind[128],terrain_mode;
Shot shots[10];
static u16 trace;
static void event(u8 a,u8 b){trace=trace*37+a;trace=trace*37+b;}
u8 NesReadSlow(u16 a){return a>=0x400?kind[a&127]:a==0x5f?s240_cache[NES_CACHE_ZERO+56]:s240_cache[NES_CACHE_ZERO+9];}
#define NesRead NesReadSlow
u8 LobRead(u8 a){return lob[a];}
void LobWrite(u8 a,u8 b){lob[a]=b;}
void FireballGet(u8 i,Shot *s){*s=shots[i];}
void FireballPut(u8 i,Shot *s){shots[i]=*s;event(i,s->life);}
void LobberAdvance(u8 i){event(100,i);}
u8 ProjectileTerrain(u8 x,u8 y){return terrain_mode==1?1:terrain_mode==2?(x^y)&1:0;}
u8 ContactAt(u8 x,u8 y,u8 skip){return terrain_mode==3?((x+y+skip)&7):0;}
u8 FireballContact(u8 o,u8 k){return (o^k)&1;}
void GameHurtVoice(u16 h){event(101,h);event(103,player_hits);}
void GameSound(u8 s){event(102,s);}
void PlayerSwap(void){
#define SWAP(a,b,t) do{t c=a;a=b;b=c;}while(0)
 SWAP(player_px,other.px,u16);SWAP(player_py,other.py,u16);SWAP(player_health,other.health,u16);
 SWAP(player_invulnerable,other.inv,u8);SWAP(player_effects[0],other.effects,u8);
 SWAP(player_upgrades,other.upgrades,u8);SWAP(player_class,other.hero,u8);
}
#include "../build/missing-gameplay/fireballs-reference.inc"
extern void FireballsTick(u8);
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 rng=7;
static u8 random8(void){rng=rng*25173+13849;return rng>>8;}
int main(void){
 Shot initial[10],expected[10];u8 start_lob[128],expected_lob[128];
 for(u16 n=0;n<2048;++n){
  for(u8 i=0;i<128;++i){lob[i]=random8();kind[i]=18+(random8()%10);}
  for(u8 i=0;i<10;++i){shots[i].x=(u16)(random8()+random8());shots[i].y=(u16)(random8()+random8());shots[i].direction=n&1?128+i%3:i&7;shots[i].life=i%3?i+1:0;}
  shots[1].x=100+(n&15);shots[1].y=100+((n>>4)&15);shots[2]=shots[1];
  memcpy(initial,shots,sizeof(shots));memcpy(start_lob,lob,128);
  terrain_mode=(n>>3)&3;player_count=1+((n>>2)&1);monster_tick=n;
  s240_cache[NES_CACHE_ZERO+56]=s240_cache[NES_CACHE_ZERO+9]=n&128?0:100;
  player_px=100;player_py=100;player_health=50;player_invulnerable=(n>>7)&1;
  player_effects[0]=n&256?32:0;player_class=n&3;player_upgrades=n&64?32:0;
  other.px=110;other.py=110;other.health=100;other.inv=0;other.effects=0;other.upgrades=32;other.hero=(n+1)&3;
  trace=0;player_dirty=0;player_hits=0;render_enemy_shots=9;
  FireballsTickReference(n>>10);
  memcpy(expected,shots,sizeof(shots));memcpy(expected_lob,lob,128);
  u16 hp=player_health,hp2=other.health,hash=trace,hits=player_hits;u8 dirty=player_dirty,hint=render_enemy_shots;
  memcpy(shots,initial,sizeof(shots));memcpy(lob,start_lob,128);
  player_health=50;other.health=100;trace=0;player_dirty=0;player_hits=0;render_enemy_shots=9;
  FireballsTick(n>>10);
  CHECK(!memcmp(expected,shots,sizeof(shots)));CHECK(!memcmp(expected_lob,lob,128));
  CHECK(player_health==hp&&other.health==hp2);CHECK(trace==hash);CHECK(player_hits==hits);CHECK(player_dirty==dirty&&render_enemy_shots==hint);
  ++cases;
 }
 passed=1;test_done();for(;;);
}
