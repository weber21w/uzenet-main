#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
extern u8 PlayerGuide(s8 x,s8 y);
volatile u16 player_px,player_py,player_moves;
volatile u8 player_class,player_upgrades,player_attack,player_direction;
/* Include every boundary value, beyond the game's 1..3 diagonal speeds. */
const u8 hero_diagonal[8] PROGMEM={0,1,2,3,4,7,8,255};
static u8 trace[1280],expected_trace[1280],mode,mutations,delay;
static u16 length,probes;
volatile u8 passed;volatile u16 failure;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void byte(u8 value){CHECK(length<sizeof trace);trace[length++]=value;}
u16 PlayerObstruction(s16 x,s16 y){
    byte(1);byte(x);byte(x>>8);byte(y);byte(y>>8);++probes;
    if(mutations&1){player_px+=3;player_py-=5;player_moves+=7;player_attack^=0x81;}
    if(mutations&2){player_class^=1;player_upgrades^=4;}
    if(mode==1)return probes==1?257:0;
    if(mode==2)return 513;
    if(mode==3 && probes>1 && probes<=delay)return 1;
    return 0;
}
static u8 PlayerClear(s16 x,s16 y,u8 touch){CHECK(!touch);return !PlayerObstruction(x,y);}
#include "reference/player_guide.c"
static void setup(u16 seed,u8 hero,u8 upgrades){
    player_px=seed;player_py=seed^0x81ff;player_moves=seed*173U;
    player_class=hero;player_upgrades=upgrades;player_attack=0xa5;player_direction=0x5a;
    length=probes=0;
}
static void check(s8 x,s8 y,u16 seed,u8 hero,u8 upgrades){
    setup(seed,hero,upgrades);u8 result=PlayerGuideReference(x,y);
    u16 px=player_px,py=player_py,moves=player_moves,n=length,calls=probes;
    u8 attack=player_attack,facing=player_direction,character=player_class,equipment=player_upgrades;
    memcpy(expected_trace,trace,n);
    setup(seed,hero,upgrades);CHECK(PlayerGuide(x,y)==result);
    CHECK(px==player_px && py==player_py && moves==player_moves);
    CHECK(attack==player_attack && facing==player_direction);
    CHECK(character==player_class && equipment==player_upgrades);
    CHECK(n==length && calls==probes && !memcmp(trace,expected_trace,n));
    ++cases;
}
int main(void){
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){
        mode=(x^y)&3;mutations=(x+y)&3;delay=x^y;
        check(x,y,(x<<8)|y,x&3,y);
    }
    const u16 origins[6]={0,1,464,511,32768,65535};
    /* Valid cardinal calls: both alternate diagonals, all equipment bytes,
     * two obstruction phases, and callback side effects at coordinate wraps. */
    for(u8 dir=0;dir<4;++dir)for(u8 hero=0;hero<4;++hero)
      for(u16 gear=0;gear<256;++gear)for(u8 m=0;m<4;++m)for(u8 origin=0;origin<6;++origin){
        mode=m;mutations=gear&3;delay=gear;
        check(dir==0?-1:dir==1?1:0,dir==2?-1:dir==3?1:0,origins[origin],hero,gear);
      }
    passed=1;test_done();for(;;);
}
