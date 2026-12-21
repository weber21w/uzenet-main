#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void GameEffectDecode(void);
extern u8 EffectByte(const u8 *);
const u8 *effect;
u8 effect_wait,effect_mask,state_storage[10]={0xa5};
extern u8 effect_state[];
asm(".global effect_state\n.set effect_state,state_storage+1\n");
static u16 start,trace[18],expected_trace[18];
static u8 data_mask,wait_value,calls,expected_state[10];
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u8 TestEffectByte(u16 address){
    CHECK(calls<18);trace[calls++]=address;
    u16 offset=address-start;
    return offset==0?wait_value:offset==1?data_mask:(u8)(offset*173U+start);
}
/* Match EffectByte's actual register contract; its SPI and flash paths are
 * separately exercised by check_music_decode and the emulator fixture. */
asm(".global EffectByte\nEffectByte:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r26\npush r27\n"
    "call TestEffectByte\n"
    "pop r27\npop r26\npop r21\npop r20\npop r19\npop r18\npop r0\nret\n");
#include "reference/effect_decode.c"
static void check(void){
    effect=(const u8 *)start;effect_wait=0xa5;calls=0;memset(state_storage,0xa5,10);
    EffectDecodeReference(&effect,&effect_wait,effect_state,effect_mask);
    u16 end=(u16)effect;u8 wait=effect_wait,n=calls;
    memcpy(expected_state,state_storage,10);memcpy(expected_trace,trace,n*2);
    effect=(const u8 *)start;effect_wait=0xa5;calls=0;memset(state_storage,0xa5,10);
    GameEffectDecode();
    CHECK((u16)effect==end && effect_wait==wait && calls==n);
    CHECK(!memcmp(expected_state,state_storage,10));
    CHECK(!memcmp(expected_trace,trace,n*2));
}
int main(void){
    for(u16 mask=0;mask<256;++mask)for(u16 channels=0;channels<256;++channels){
        data_mask=mask;effect_mask=channels;start=0xfff0;wait_value=mask^channels;check();
    }
    start=0;
    do{data_mask=start;effect_mask=(start>>8)^0x55;wait_value=start>>8;check();}while(++start);
    passed=1;test_done();for(;;);
}
