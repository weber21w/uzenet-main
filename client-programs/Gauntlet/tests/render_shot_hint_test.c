#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef struct {u16 x,y;u8 direction,life;} Shot;
#define FIREBALL_COUNT 6
#define ENEMY_SHOT_COUNT 10
#define SFX_HIT 1
u8 render_enemy_shots,player_count=2,player_dirty,player_invulnerable,player_class,player_upgrades;
u16 player_health,player_px,player_py,player_hits,monster_tick;
static Shot records[10];static u8 mode;
struct {u16 px;} other;
static const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
void FireballGet(u8 i,Shot *s){*s=records[i];}
void FireballPut(u8 i,Shot *s){records[i]=*s;}
void LobberAdvance(u8 i){(void)i;}
u8 LobRead(u8 a){(void)a;return mode==5?67:0;}
u8 NesRead(u16 a){(void)a;return 0;}
u8 ProjectileTerrain(u8 x,u8 y){(void)x;(void)y;return mode==3;}
u8 ContactAt(u8 x,u8 y,u8 skip){(void)x;(void)y;(void)skip;return 0;}
u8 FireballContact(u8 object,u8 family){(void)object;(void)family;return 0;}
void PlayerSwap(void){}
void GameSound(u8 id){(void)id;}
void GameHurtVoice(u16 h){(void)h;}
#include "../build/render-handoff/fireballs-under-test.inc"
int main(void){
 for(monster_tick=0;monster_tick<2;++monster_tick)for(u8 slot=0;slot<10;++slot)for(mode=0;mode<6;++mode){
  memset(records,0,sizeof records);render_enemy_shots=173;
  if(mode)records[slot]=(Shot){mode==2?600:mode==1||mode==5?128:130,mode==1||mode==5?128:130,0,slot+1};
  FireballsTick(0);CHECK(render_enemy_shots==(mode!=0&&!((slot^monster_tick)&1)));++cases;
 }
 memset(records,0,sizeof records);render_enemy_shots=173;FireballsTick(1);CHECK(render_enemy_shots==173);++cases;
 passed=1;test_done();for(;;){}
}
