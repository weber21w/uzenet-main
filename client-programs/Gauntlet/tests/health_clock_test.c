#include "../nes-cache.h"
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
volatile u16 player_health;
volatile u8 player_count,player_exit,player_transition,gauntlet_level_request;
u8 health_clock,arrival_health_due,player_dirty,player_teleport;
u8 player_repellent,player_repellent_time,monster_animation_clock,monster_animation_phase;
u16 game_frame;
struct {u16 px,py,health,treasure,moves,cx,cy;
        u8 x,y,direction,keys,bombs,pose,attack,invulnerable,dirty,held,firing,rank,notice,exit,character,upgrades,teleport,repellent,repellent_time;
} other;
u8 s240_cache[2048];
#define NesRead(a) (s240_cache[512+(a)-0x60+8])
#define NesWrite(a,v) (NesRead(a)=(v))
#include "../build/health-clock/reference.inc"
extern void HealthTick(u8 elapsed);
volatile u8 passed;
volatile u16 failure,cases;
static u16 seed;

static void reset(void){
    static const u8 clocks[8]={0,1,2,59,60,61,254,255};
    static const u16 health[4]={0,1,256,65535};
    static const u8 positions[4]={0,1,99,255};
    static const u8 requests[4]={0,99,100,255};
    health_clock=clocks[seed&7];player_health=health[(seed>>3)&3];
    player_count=(seed>>5)&3;player_exit=(seed&64)?0:positions[(seed>>7)&3];
    player_transition=(seed>>6)&3;gauntlet_level_request=requests[(seed>>9)&3];
    player_teleport=positions[(seed>>8)&3];
    arrival_health_due=seed>>2;player_dirty=seed>>3;
    player_repellent=seed>>3;player_repellent_time=(seed&16)?0:(seed&32)?1:seed>>7;
    memset(&other,(u8)(seed*37U),sizeof(other));
    other.health=health[(seed>>5)&3];other.exit=(seed&128)?0:positions[(seed>>4)&3];
    other.teleport=positions[(seed>>6)&3];other.repellent=seed>>1;
    other.repellent_time=(seed&256)?0:(seed&512)?1:seed>>4;
    game_frame=(seed*2731U)^(seed>>5);
    monster_animation_clock=(seed&1024)?seed>>3:seed%12;
    monster_animation_phase=seed>>2;
    s240_cache[533+NES_CACHE_LINKS]=0xa5;s240_cache[536+NES_CACHE_LINKS]=0x5a;
    NesRead(0x6e)=seed*37U+(seed>>4);NesRead(0x6f)=seed>>4;
}
static u8 snapshot(u8 *out){
    u8 *p=out;
#define SAVE(x) do {memcpy(p,(const void *)&x,sizeof(x));p+=sizeof(x);}while(0)
    SAVE(player_health);SAVE(player_dirty);SAVE(health_clock);SAVE(arrival_health_due);
    SAVE(player_repellent);SAVE(player_repellent_time);SAVE(game_frame);
    SAVE(monster_animation_clock);SAVE(monster_animation_phase);SAVE(other);
    memcpy(p,s240_cache+NES_CACHE_LINKS+533,4);p+=4;
#undef SAVE
    return p-out;
}
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
int main(void){
    u8 expected[64],actual[64];
    for(seed=0;seed<8192;++seed){
        u8 elapsed=seed>>3;
        reset();ReferenceHealthTick(elapsed);u8 length=snapshot(expected);
        reset();HealthTick(elapsed);snapshot(actual);
        if(memcmp(expected,actual,length)){failure=seed+1;goto done;}
        ++cases;
    }
    passed=1;
done:test_done();for(;;){}
}
