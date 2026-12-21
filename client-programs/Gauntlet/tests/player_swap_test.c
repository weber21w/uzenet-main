#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
typedef struct {u16 px,py,health,treasure,moves,cx,cy;
    u8 x,y,direction,keys,bombs,pose,attack,invulnerable,dirty,held,firing,rank,notice,exit,character,upgrades,teleport,repellent,repellent_time;
} Context;
/* Defined sections let GAS export offset aliases; COMMON symbols cannot. */
u8 primary_raw[35]={1},other_raw[35]={1};
#include "../build/player-swap/layout.h"
extern void PlayerSwap(void);
#define PlayerSwap PlayerSwapPrevious
#include "reference/player_swap_inline.c"
#undef PlayerSwap
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
int main(void){
    u8 primary[35],secondary[35];
    for(u32 seed=0;seed<65536;++seed){
        for(u8 i=0;i<35;++i){
            primary_raw[i]=primary[i]=(seed*29+(seed>>8)*13+i*37)^(seed>>(i&7));
            other_raw[i]=secondary[i]=seed*17+(seed>>8)*7+i*53;
        }
        PlayerSwapPrevious();
        CHECK(!memcmp(primary_raw+1,secondary+1,33)&&!memcmp(other_raw+1,primary+1,33));
        CHECK(primary_raw[0]==primary[0]&&primary_raw[34]==primary[34]);
        CHECK(other_raw[0]==secondary[0]&&other_raw[34]==secondary[34]);
        memcpy(primary_raw,primary,35);memcpy(other_raw,secondary,35);
        PlayerSwap();
        CHECK(!memcmp(primary_raw+1,secondary+1,33)&&!memcmp(other_raw+1,primary+1,33));
        CHECK(primary_raw[0]==primary[0]&&primary_raw[34]==primary[34]);
        CHECK(other_raw[0]==secondary[0]&&other_raw[34]==secondary[34]);
        PlayerSwap();CHECK(!memcmp(primary_raw,primary,35)&&!memcmp(other_raw,secondary,35));
        ++cases;
    }
    passed=1;test_done();for(;;){}
}
