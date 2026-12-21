#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void HudInventoryText(u16 health,u16 treasure);
u8 s240_pair_lut[257];
volatile u8 player_keys,player_bombs,player_notice,player_rank;
volatile u8 passed;volatile u16 failure;
static u8 expected[257];
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void DecimalReference(u8 *end,u16 value,u8 count){
    do{*--end=value%10;value/=10;}while(--count);
}
#include "reference/hud_inventory_text.c"
static void check(u16 health,u16 treasure){
    memset(s240_pair_lut,0xa5,sizeof(s240_pair_lut));
    HudInventoryTextReference(health,treasure);
    memcpy(expected,s240_pair_lut,sizeof(expected));
    memset(s240_pair_lut,0xa5,sizeof(s240_pair_lut));
    HudInventoryText(health,treasure);
    CHECK(!memcmp(expected,s240_pair_lut,sizeof(expected)));
    asm volatile("tst r1\n\tbreq 1f\n\tsts failure,r1\n1:" ::: "memory");
    CHECK(!failure);
}
int main(void){
    u16 value=0;
    do{
        player_keys=value;player_bombs=value>>8;player_rank=value;
        player_notice=0;check(value,(u16)(value*109U+17U));
        player_notice=1;check(value,(u16)(value*109U+17U));
    }while(++value);
    for(u16 n=0;n<256;++n){
        player_notice=n;
        for(u8 r=0;r<3;++r){player_rank=r==0?0:r==1?9:255;check(65535,65535);}
    }
    passed=1;test_done();for(;;);
}
