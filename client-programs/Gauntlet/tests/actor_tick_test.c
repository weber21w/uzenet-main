/* Compile with the extracted production ActorTick, not a rewritten copy. */
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
u8 player_count,monster_work_limit,monster_cursor,bomb_cursor,player_enabled;
u16 player_health;
struct {u16 health;} other;
static u8 cache[256],selected,scans,timers;
volatile u8 passed;
volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
#define NesRead(a) cache[a]
#define NesWrite(a,v) (cache[a]=(v))
void ActorViewport(u8 side){selected=side;}
void NesActorScan(void){++scans;cache[0x75]=219;}
void ActorTimers(void){++timers;}
#include "actor-tick-production.c"
int main(void){
    const u16 hp[]={0,1,256,65535};
    for(u8 count=1;count<=2;++count)for(u8 a=0;a<4;++a)for(u8 b=0;b<4;++b)
    for(u8 side=0;side<2;++side)for(u8 scan=0;scan<2;++scan)
    for(u8 partial=0;partial<2;++partial)for(u8 potion=0;potion<2;++potion){
        player_count=count;player_health=hp[a];other.health=hp[b];
        cache[0x87]=side;cache[0x86]=partial;cache[4]=potion?64:0;cache[0x75]=77;
        monster_work_limit=scan;monster_cursor=0;bomb_cursor=7;scans=timers=0;selected=255;
        ActorTick();
        u8 want=count==1?0:!hp[a]?1:!hp[b]?0:side;
        CHECK(selected==want);CHECK(scans==scan&&timers==1);
        CHECK(monster_cursor==(scan?219:77));CHECK(bomb_cursor==(potion?7:128));
        CHECK(cache[0x87]==(partial?side:(want^1)));
        ++cases;
    }
    CHECK(cases==512);passed=1;test_done();for(;;){}
}
