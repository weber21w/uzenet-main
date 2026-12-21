#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
#define BTN_RIGHT 128
#define BTN_LEFT 64
#define BTN_DOWN 32
#define SFX_HIT 0x1b
#define GAUNTLET_C_REFERENCE 0
#if GAUNTLET_DIAGNOSTICS
#define GAME_METRIC(x) do{x;}while(0)
#else
#define GAME_METRIC(x) do{}while(0)
#endif
u16 previous,player2_buttons,game_frame,player_health,player_hits,monster_moves;
u8 player_class,player_invulnerable,player_effects[4],player_dirty,s240_cache[630];
const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
static u16 target;
static u8 mask,trace[128],used;
static Monster *active;
/* Compare full ordered arguments and the actor visible to each side effect. */
static void event(u8 id,u8 a,u8 b,u8 c){
 trace[used++]=id;trace[used++]=a;trace[used++]=b;trace[used++]=c;
 memcpy(trace+used,active,8);used+=8;
}
u16 __attribute__((noinline)) Pursuit(u8 s,Monster *m,u8 wrap){event(0,s,wrap,m->kind);return target;}
u8 __attribute__((noinline)) MoveMask(u8 x,u8 y,u8 s){event(1,x,y,s);return mask;}
u8 MoveMaskForDirection(u8 x,u8 y,u8 s,u8 direction){
 return MoveMask(x,y,s)&(((const u8[]){1,7,4,28,16,112,64,193})[direction]);
}
u8 __attribute__((noinline)) ClearDirection(u8 free,u8 dir){
 const u8 masks[8]={1,7,4,28,16,112,64,193};event(2,free&(masks[dir]),dir,0);
 free&=masks[dir];if(free==masks[dir])return dir;
 free&=0x55;if(!free)return 8;
 u8 d=0;while(free>>=1)++d;return d;
}
void __attribute__((noinline)) Remove(u8 s,Monster *m){event(3,s,0,0);m->kind=0;}
void __attribute__((noinline)) GameSound(u8 cue){event(4,cue,0,0);}
void __attribute__((noinline)) ObjectUnlink(u8 s,u8 x){event(5,s,x,0);}
void __attribute__((noinline)) Occupy(u8 x,u8 y,u8 o){event(6,x,y,o);}
void __attribute__((noinline)) LevelRestore(u8 x,u8 y){event(7,x,y,0);}
void __attribute__((noinline)) ObjectInsert(u8 s,u8 x){event(8,s,x,0);}
void __attribute__((noinline)) PutMotion(u8 s,Monster *m){event(9,s,m->kind,0);}
#define NesRead(a) s240_cache[NES_CACHE_ZERO+13]
#define Slime SlimeReference
#include "../slime.inc"
#undef Slime
extern void Slime(u8,Monster *);
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
 for(u16 state=0;state<256;++state)for(u8 scenario=0;scenario<64;++scenario){
  u8 slot=(state+scenario)&127;
  Monster m={(scenario&1)?63:0,(scenario&2)?59:0,25,0xaa,state,0x5a,0xabcd},start=m;
  active=&m;player_class=scenario&3;
  const u8 distances[4]={0,8,9,255};target=((u16)distances[(scenario>>2)&3]<<8)|(scenario&7);
  const u8 masks[4]={0,255,0x55,0xaa};mask=masks[(scenario>>4)&3];
  previous=scenario*197;player2_buttons=state*223;game_frame=state*263+scenario;
  s240_cache[NES_CACHE_ZERO+13]=state^scenario;
  player_invulnerable=(scenario>>4)&1;player_effects[0]=(scenario&32)?32:0;
  const u16 health[4]={0,1,256,9999};u16 initial_health=health[state&3];
  player_health=initial_health;player_hits=monster_moves=65535;player_dirty=0;used=0;
  SlimeReference(slot,&m);
  Monster expected=m;u8 expected_trace[128];memcpy(expected_trace,trace,used);
  u16 hp=player_health,hits=player_hits,moves=monster_moves;u8 dirty=player_dirty,n=used;
  m=start;player_health=initial_health;player_hits=monster_moves=65535;player_dirty=0;used=0;
  Slime(slot,&m);
  CHECK(!memcmp(&m,&expected,8));CHECK(used==n);CHECK(!memcmp(trace,expected_trace,n));
  CHECK(player_health==hp);CHECK(player_hits==hits);CHECK(monster_moves==moves);CHECK(player_dirty==dirty);
  ++cases;
 }
 passed=1;test_done();for(;;);
}
