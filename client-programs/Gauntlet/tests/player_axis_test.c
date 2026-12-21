#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
extern void PlayerAxis(s8 x,s8 y,u8 speed,u8 guide,u8 prior_work);
volatile u16 player_px,player_py,player_moves;
volatile u8 player_attack,interaction_work,player_transition;
static u8 trace[1400],expected_trace[1400];
static u16 length,obstructions,first_hit,near_hit;
static u8 mutations,stop_at,guide_result,partial_pattern;
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void byte(u8 x){CHECK(length<1400);trace[length++]=x;}
static void word(u16 x){byte(x);byte(x>>8);}
u16 PlayerObstruction(s16 x,s16 y){
    byte(1);word(x);word(y);++obstructions;
    if(mutations&1){player_px+=3;player_py-=5;player_moves+=7;player_attack^=0x81;}
    if(obstructions==stop_at){
        if(mutations&2)++interaction_work;
        if(mutations&4)player_transition=1;
    }
    return obstructions==1?first_hit:obstructions==2?near_hit:((obstructions&partial_pattern)==0);
}
void BumpMonster(u8 owner){byte(2);byte(owner);interaction_work=3;player_attack=18;}
void BumpObject(u8 object){byte(3);byte(object);interaction_work=7;player_attack=19;}
u8 PlayerGuide(s8 x,s8 y){
    byte(4);byte(x);byte(y);
    if(mutations&8){++interaction_work;player_transition=2;player_px+=9;player_py-=11;}
    return guide_result;
}
#include "reference/player_axis.c"
static void setup(u16 seed){
    player_px=seed;player_py=seed^0x81ff;player_moves=seed*173U;
    player_attack=0xa5;interaction_work=seed&1;player_transition=(mutations&16)?1:0;
    length=obstructions=0;
}
static void check(s8 x,s8 y,u8 speed,u8 guide,u8 prior,u16 seed){
    setup(seed);PlayerAxisReference(x,y,speed,guide,prior);
    u16 px=player_px,py=player_py,moves=player_moves,n=length,calls=obstructions;
    u8 attack=player_attack,work=interaction_work,transition=player_transition;
    memcpy(expected_trace,trace,n);
    setup(seed);PlayerAxis(x,y,speed,guide,prior);
    CHECK(px==player_px && py==player_py && moves==player_moves);
    CHECK(attack==player_attack && work==interaction_work && transition==player_transition);
    CHECK(n==length && calls==obstructions && !memcmp(trace,expected_trace,n));
}
int main(void){
    /* Full signed-byte axis domain, including arithmetic/coordinate wraps. */
    first_hit=0;mutations=1;
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y)
        check(x,y,x^y,1,0,(x<<8)|y);
    const u8 speeds[8]={0,1,2,3,4,7,8,255};
    const u16 hits[6]={0,1,257,513,769,0x8000};
    first_hit=1;
    for(s8 x=-1;x<=1;++x)for(s8 y=-1;y<=1;++y)
      for(u8 s=0;s<8;++s)for(u8 h=0;h<6;++h)for(u8 flags=0;flags<32;++flags){
        mutations=flags;near_hit=hits[h];stop_at=1+(flags&3);
        guide_result=(flags>>1)&1;partial_pattern=flags&7;
        check(x,y,speeds[s],flags&1,(flags>>2)&1,(u16)(flags*2047U+h));
      }
    passed=1;test_done();for(;;);
}
