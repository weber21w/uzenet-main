#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
volatile u8 player_count,player_exit;volatile u16 player_health;
static u16 cap,other_cap,other_health;static u8 other_exit,selected;
static u8 trace[64],expected[64],length;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
static void word(u16 w){byte(w);byte(w>>8);}
void PlayerSwap(void){
    byte(1);byte(selected);word(player_health);word(other_health);
    u16 h=player_health;player_health=other_health;other_health=h;
    h=cap;cap=other_cap;other_cap=h;
    u8 e=player_exit;player_exit=other_exit;other_exit=e;selected^=1;
}
u16 HealthLimit(void){byte(2);byte(selected);word(player_health);word(cap);return cap;}
#include "results-award-reference.inc"
extern u8 PlayerResults(u8);
static void reset(u8 count,u16 health,u16 limit,u8 exits){
    player_count=count;player_health=health;cap=limit;player_exit=exits&1;
    other_health=65535-health;other_cap=limit+73;other_exit=exits&2;selected=0;length=0;
}
static void check(u8 count,u8 pending,u16 health,u16 limit,u8 exits){
    reset(count,health,limit,exits);u8 result=PlayerResultsReference(pending);
    u8 n=length;memcpy(expected,trace,n);u16 hp=player_health,other_hp=other_health;
    reset(count,health,limit,exits);CHECK(PlayerResults(pending)==result);
    CHECK(player_health==hp&&other_health==other_hp&&selected==0);
    CHECK(cap==limit&&other_cap==(u16)(limit+73)&&player_exit==(exits&1)&&other_exit==(exits&2));
    CHECK(length==n&&!memcmp(expected,trace,n));++cases;
}
int main(void){
    for(uint32_t hp=0;hp<65536UL;++hp)for(u8 exit=0;exit<2;++exit)check(2,3,hp,820,exit?3:0);
    for(u16 pending=0;pending<256;++pending)for(u8 count=0;count<=2;++count)for(u8 exits=0;exits<4;++exits)
        check(count,pending,pending&1?65535:819,820,exits);
    const u8 base[4]={49,45,40,41},step[4]={4,5,5,6};
    for(u8 hero=0;hero<4;++hero)for(u8 rank=0;rank<9;++rank){
        u8 units=base[hero]+rank*step[hero];u16 limit=(units>80?80:units)*20U;
        u16 edges[]={0,(u16)(limit-1),limit,(u16)(limit+255),(u16)(limit+256),65534,65535};
        for(u8 i=0;i<7;++i)for(u8 exits=0;exits<4;++exits)check(2,3,edges[i],limit,exits);
    }
    passed=1;test_done();for(;;){}
}
