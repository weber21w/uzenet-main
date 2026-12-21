#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
#define GAME_METRIC(x) do{}while(0)
#define BTN_A 256
#define BTN_B 1
#define BTN_X 512
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define SFX_BOMB 0x15
#define SFX_SHOT 0x18
#define BYTES(X) X(player_attack) X(player_direction) X(player_class) X(player_upgrades) X(player_transition) X(interaction_work) X(collect_fraction) X(bomb_held) X(player_firing) X(player_notice) X(player_invulnerable) X(player_teleport) X(dead_players) X(player_exit) X(player_bombs) X(bomb_cursor) X(bomb_class) X(player_pose)
#define WORDS(X) X(player_px) X(player_py) X(player_moves) X(player_health) X(game_frame)
#define BYTE(n) volatile u8 n;
#define WORD(n) volatile u16 n;
BYTES(BYTE) WORDS(WORD)
u8 player_effects[4],s240_cache[1024];
typedef struct{u16 x,y;u8 direction,life;}Shot;
Shot shots[2];
const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1},dy[8] PROGMEM={-1,-1,0,1,1,1,0,-1};
static u8 trace[128],length,pattern;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void record(u8 a,u8 b){CHECK(length<=sizeof trace-2);trace[length++]=a;trace[length++]=b;}
u8 GameBit(u8 who){record(1,who);return (u8)(1<<who);}
void PlayerDeath(u8 who){record(2,who);dead_players|=1<<who;interaction_work=1;}
u16 HealthLimit(void){record(3,0);return 9999;}
u8 TeleportTick(u16 buttons,u8 who){record(4,buttons);record(5,buttons>>8);record(6,who);return pattern==0;}
u8 ContactAt(u8 x,u8 y,u8 monster){record(7,x);record(8,y);record(9,monster);return pattern&7;}
u8 NesReadSlow(u16 a){record(10,a);record(11,a>>8);const u8 kind[]={0,1,16,17,0x2e,0x40,0x4a,1};return kind[pattern&7];}
#define NesRead NesReadSlow
#define NesWrite(a,b) do{s240_cache[552+((a)==4?4:46)]=(b);}while(0)
void Touch(u8 object){record(12,object);interaction_work=(pattern>>2)&1;if(pattern&32)player_exit=1;}
void GameSound(u8 sfx){record(13,sfx);}
u8 Facing(s8 x,s8 y){record(14,x);record(15,y);return (u8)(x+y*3+4)&7;}
u16 PlayerMotion(s8 x,s8 y,u8 who,u8 prior){
 record(16,x);record(17,y);record(18,who);record(19,prior);
 player_px+=x;player_py+=y;player_moves++;player_direction=3;
 if(pattern&16)interaction_work=1;
 return (u8)(-x)|((u16)(u8)y<<8);
}
void LobWrite(u8 a,u8 v){record(20,a);record(21,v);}
void CollectAt(u8 x,u8 y){record(22,x);record(23,y);if(pattern&64)interaction_work=2;}
void CameraUpdate(u8 v){record(24,v);}
#include "reference/player_tick.c"
extern void PlayerTick(u16 buttons,u8 who);
static u16 random;
static u8 next(void){random=random*25173+13849;return random>>8;}
static void init(u16 n){
 random=n;pattern=n>>3;length=0;
#define SET(n) n=next();
 BYTES(SET) WORDS(SET)
#undef SET
 player_class&=3;player_health=(n&3)?1000:0;interaction_work=(n>>2)&1;
 player_teleport=(n%17)==0;player_exit=(n%19)==0;player_transition=(n%23)==0;
 player_bombs=n&3;bomb_cursor=(n&8)?128:0;bomb_held=(n>>4)&1;
 const u8 attacks[]={0,1,6,7,17,18,127,128,129,255};player_attack=attacks[n%10];
 for(u8 i=0;i<4;i++)player_effects[i]=next();
 player_effects[3]&=1;
 memset(shots,0,sizeof shots);shots[0].life=(n>>6)&1;shots[1].life=(n>>7)&1;
 memset(s240_cache,0xa5,sizeof s240_cache);
}
static void snap(u8 *out){
#define SAVE8(n) *out++=n;
#define SAVE16(n) *out++=n;*out++=n>>8;
 BYTES(SAVE8) WORDS(SAVE16)
 memcpy(out,player_effects,4);out+=4;memcpy(out,shots,sizeof shots);out+=sizeof shots;
 *out++=s240_cache[556];*out=s240_cache[598];
}
int main(void){
 for(u16 n=0;n<32768;n++){
  u8 expected[46],actual[46],calls[128];u16 buttons=n&1023;u8 who=(n>>10)&1;
  init(n);PlayerTickReference(buttons,who);snap(expected);u8 count=length;memcpy(calls,trace,count);
  init(n);PlayerTick(buttons,who);snap(actual);
  CHECK(!memcmp(expected,actual,sizeof expected));CHECK(count==length);CHECK(!memcmp(calls,trace,count));++cases;
 }
 passed=1;test_done();for(;;);
}
