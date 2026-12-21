#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
volatile u16 player_px,player_py,player_moves;
volatile u8 player_attack,player_direction,player_class,player_upgrades,player_x,player_y,player_transition,interaction_work;
const u8 hero_speed[8] PROGMEM={1,2,2,3,2,3,3,4};
const u8 hero_diagonal[8] PROGMEM={1,1,1,2,1,2,2,3};
static u8 trace[100],expected[100],length,probe,pattern;
static u16 queries[16][3],saved_queries[16][3];
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof(trace));trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 Facing(s8 x,s8 y){byte(1);byte(x);byte(y);return (u8)(x+y*3+4);}
u16 PlayerObstruction(s16 x,s16 y){
    /* Production collision reads are immutable during one PlayerMotion.
     * Vary results by endpoint, never by the number of reads. */
    const u16 values[]={0,1,256,512};
    u8 key=((u16)x^((u16)x>>1)^(u16)y^((u16)y<<1))&3;
    u16 result=values[(pattern>>(2*key))&3];
    CHECK(probe<16);queries[probe][0]=x;queries[probe][1]=y;queries[probe++][2]=result;
    return result;
}
void PlayerBumpAt(s16 x,s16 y){byte(3);word(x);word(y);interaction_work=7;player_attack=18;}
void PlayerAxis(s8 x,s8 y,u8 speed,u8 guide,u8 prior){
    byte(4);byte(x);byte(y);byte(speed);byte(guide);byte(prior);
    player_px+=x*speed;player_py+=y*speed;player_moves+=speed;player_attack=0;
    if(pattern&128)++interaction_work;
    if(pattern&64)player_transition=1;
}
void PlayerRelink(u8 who){byte(5);byte(who);}
#define GAUNTLET_TAS_COMPAT 1
#define NesWrite(a,b) ((void)0)
#define PlayerMotion PlayerMotionReference
#include "../player-motion.inc"
#undef PlayerMotion
extern u16 PlayerMotion(s8 x,s8 y,u8 who,u8 prior);
static void reset(u8 hero,u8 attack,u8 upgrade,u8 where){
    player_px=where?511:200;player_py=where?0:176;player_moves=250;
    player_class=hero;player_upgrades=upgrade;player_attack=attack;
    player_direction=6;player_x=19;player_y=20;player_transition=0;interaction_work=3;length=probe=0;
}
int main(void){
    for(u8 hero=0;hero<4;++hero)for(u8 upgrade=0;upgrade<=4;upgrade+=4)
    for(s8 x=-1;x<=1;++x)for(s8 y=-1;y<=1;++y){if(!x&&!y)continue;
    for(u8 where=0;where<2;++where)for(u16 p=0;p<256;++p){
        pattern=p;u8 attack=p&16?17:18;
        reset(hero,attack,upgrade,where);u16 result=PlayerMotionReference(x,y,1,3);
        u8 reads=probe;memcpy(saved_queries,queries,reads*sizeof queries[0]);
        u8 n=length;memcpy(expected,trace,n);u16 px=player_px,py=player_py,moves=player_moves;
        u8 a=player_attack,d=player_direction,tx=player_x,ty=player_y,t=player_transition,w=interaction_work;
        reset(hero,attack,upgrade,where);CHECK(PlayerMotion(x,y,1,3)==result);
        CHECK(length==n&&!memcmp(expected,trace,n));
        /* Only repeated reads may disappear; all remaining queries retain
         * order and return the same value as the reference. */
        u8 cursor=0;
        for(u8 i=0;i<probe;++i){
            while(cursor<reads&&memcmp(queries[i],saved_queries[cursor],sizeof queries[0]))++cursor;
            CHECK(cursor<reads);++cursor;
        }
        CHECK(player_px==px&&player_py==py&&player_moves==moves&&player_attack==a);
        CHECK(player_direction==d&&player_x==tx&&player_y==ty&&player_transition==t&&interaction_work==w);
        ++cases;
    }}
    passed=1;test_done();for(;;){}
}
