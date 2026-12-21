/* Full current37-byte context, scattered primary fields and memory guards. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
u8 primary_raw[128]={1},other_raw[39]={1};
#include "swap-layout.h"
static u8 initial_primary[128],initial_other[39],expected_primary[128],expected_other[39];
volatile u8 passed;volatile u16 failure;volatile u32 cases;
extern void PlayerSwap(void);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
void LoadWorld(void) __attribute__((alias("test_done")));
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
int main(void){
    for(u32 seed=0;seed<65536;++seed){
        for(u8 i=0;i<128;++i)primary_raw[i]=initial_primary[i]=(seed*29+(seed>>8)*13+i*37)^(seed>>(i&7));
        for(u8 i=0;i<39;++i)other_raw[i]=initial_other[i]=seed*17+(seed>>8)*7+i*53;
        memcpy(expected_primary,primary_raw,128);memcpy(expected_other,other_raw,39);
        for(u8 i=0;i<37;++i){
            u8 address=pgm_read_byte(byte_map+i);
            expected_primary[address]=initial_other[i+1];expected_other[i+1]=initial_primary[address];
        }
        PlayerSwap();
        CHECK(!memcmp(primary_raw,expected_primary,128) && !memcmp(other_raw,expected_other,39));
        PlayerSwap();
        CHECK(!memcmp(primary_raw,initial_primary,128) && !memcmp(other_raw,initial_other,39));
        ++cases;
    }
    passed=1;test_done();for(;;){}
}
