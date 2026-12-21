#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void HudInventoryText(u16,u16);
u8 s240_pair_lut[257],player_keys,player_bombs,player_notice,player_rank;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void digits(u8 *end,u16 value,u8 width){
    while(width--){*--end=value%10;value/=10;}
}
int main(void){
    u16 value=0;
    do{
        u16 treasure=(u16)(value*4369U);
        u8 expected[18]={13,0,0,0,0,12,10,12,0,12,14,12,0,12,11,0,0,0};
        player_keys=value;player_bombs=value>>8;
        player_notice=value&1;player_rank=value>>8;
        digits(expected+5,value,4);digits(expected+9,player_keys,1);
        digits(expected+13,player_bombs,1);digits(expected+18,treasure,3);
        if(player_notice){
            const u8 notice[12]={15,16,17,16,15,12,18,19,12,0,(u8)(player_rank+1),12};
            memcpy(expected+6,notice,12);
        }
        memset(s240_pair_lut,0xa5,sizeof s240_pair_lut);
        HudInventoryText(value,treasure);
        CHECK(!memcmp(s240_pair_lut,expected,sizeof expected));
        for(u16 i=18;i<257;++i)CHECK(s240_pair_lut[i]==0xa5);
        ++cases;
    }while(++value);
    passed=1;test_done();for(;;){}
}
