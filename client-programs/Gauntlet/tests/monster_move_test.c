#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef uint32_t u32;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
u8 s240_cache[640],player_enabled,player_invulnerable,player_effects[4],player_upgrades,player_class,monster_animation_phase,player_dirty;
u16 player_health,game_frame,monster_contacts,player_hits,monster_moves;
#define LEVEL_ARMOUR_DAMAGE 16352UL
#if GAUNTLET_DIAGNOSTICS
#define GAME_METRIC(x) do{x;}while(0)
#else
#define GAME_METRIC(x) do{}while(0)
#endif
static u8 trace[160],length,choice,near,fire,free_mask;
static void byte(u8 x){trace[length++]=x;}
static void word(u16 x){byte(x);byte(x>>8);}
static void rec(Monster *m){for(u8 i=0;i<8;++i)byte(((u8*)m)[i]);}
static void special(u8 tag,u8 s,Monster *m){byte(tag);byte(s);rec(m);m->due+=7;}
void Dragon(u8 s,Monster*m){special(1,s,m);}
void Slime(u8 s,Monster*m){special(2,s,m);}
void Teleporter(u8 s,Monster*m){special(3,s,m);}
void QueueDraw(void){byte(4);}
u8 GameBit(u8 b){return 1U<<b;}
u8 NesRead(u16 a){return s240_cache[NES_CACHE_ZERO+54];}
u8 Pursuit(u8 s,Monster*m,u8 f){byte(5);byte(s);rec(m);byte(f);return choice;}
u8 DemonFire(u8 s,Monster*m,u8 d){byte(6);byte(s);byte(d);if(fire){m->due=80;m->direction=d;}return fire;}
u8 MoveMask(u8 x,u8 y,u8 s){byte(7);byte(x);byte(y);byte(s);return free_mask;}
u8 MoveMaskForDirection(u8 x,u8 y,u8 s,u8 direction){
 return MoveMask(x,y,s)&(((const u8[]){1,7,4,28,16,112,64,193})[direction]);
}
u8 Lobber(u8 s,Monster*m,u8 d,u8 f){byte(8);byte(s);byte(d);byte(f);m->due=60;return choice;}
u8 ClearDirection(u8 f,u8 d){byte(9);byte(f&(((const u8[]){1,7,4,28,16,112,64,193})[d]));byte(d);return choice;}
u8 NearTarget(const Monster*m){byte(10);rec((Monster*)m);return near;}
void Remove(u8 s,Monster*m){byte(11);byte(s);rec(m);m->kind=0;}
u8 SpiReadByte0(u16 a){byte(12);word(a);return (a^(a>>8))&31;}
u8 SpiRamReadU8(u8 bank,u16 a){return SpiReadByte0(a);}
void GameHurtVoice(u16 h){byte(13);word(h);word(player_hits);word(monster_contacts);byte(player_dirty);}
void GameSound(u8 cue){byte(14);byte(cue);}
#define SFX_HIT 0x1b
void ObjectUnlink(u8 s,u8 x){byte(15);byte(s);byte(x);}
void Occupy(u8 x,u8 y,u8 v){byte(16);byte(x);byte(y);byte(v);}
void LevelRestore(u8 x,u8 y){byte(17);byte(x);byte(y);}
void LevelRestorePart(u8 x,u8 y,u8 mask){byte(18);byte(x);byte(y);byte(mask);}
void ObjectInsert(u8 s,u8 x){byte(19);byte(s);byte(x);}
void LevelMonster(u8 x,u8 y,u8 k,u8 d){byte(20);byte(x);byte(y);byte(k);byte(d);}
void PutMotion(u8 s,Monster*m){byte(21);byte(s);rec(m);}
#include "reference/monster_move.c"
extern void Move(u8,Monster*);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 rng=57;
static u16 rand16(void){rng=rng*25173+13849;return rng;}
int main(void){
 const u8 kinds[]={3,18,19,20,21,22,23,24,25,26,27};
 for(u32 n=0;n<32768;++n){
  u16 r=rand16();u8 slot=r&127;
  Monster a={(u8)r,(u8)(r>>8),kinds[n%11],(u8)(r>>4),(u8)(n>>3),(u8)(n>>5),r},b=a;
  choice=(n>>1)%9;near=(n>>4)&1;fire=(n%13)==0;free_mask=r>>7;
  player_enabled=(n>>2)&1;player_invulnerable=(n>>6)&1;player_effects[0]=(n>>2)&32;
  player_upgrades=r;player_class=(n>>8)&3;monster_animation_phase=(n>>9)&4;
  s240_cache[NES_CACHE_ZERO+54]=r;game_frame=n;
  player_health=r&1023;player_dirty=7;player_hits=65535;monster_contacts=65535;monster_moves=65535;
  u16 health=player_health;length=0;MoveReference(slot,&a);
  u8 expected[160],count=length,dirty=player_dirty;memcpy(expected,trace,count);
  u16 h=player_health,hits=player_hits,contacts=monster_contacts,moves=monster_moves;
  player_health=health;player_dirty=7;player_hits=65535;monster_contacts=65535;monster_moves=65535;length=0;
  Move(slot,&b);
  CHECK(!memcmp(&a,&b,8));CHECK(count==length);CHECK(!memcmp(expected,trace,count));
  CHECK(player_health==h&&player_dirty==dirty&&player_hits==hits&&monster_contacts==contacts&&monster_moves==moves);
  ++cases;
 }
 passed=1;test_done();for(;;);
}
