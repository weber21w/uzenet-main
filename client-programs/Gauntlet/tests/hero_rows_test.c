#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
#include "../player_codec.h"
static const u8 pair_encode[256] PROGMEM __attribute__((used));
static const u8 pair_decode[256] PROGMEM __attribute__((used));
asm(".global pair_encode,pair_decode");
u8 s240_cache[1952];
static u8 art[194],slots[12],expected[8][104];
volatile u8 passed;
volatile u16 failure,cases;
extern void ComposeHeroRows(const u8 *,const u8 *,u8,u8,u8,u8);
extern void ComposeHeroRowReference(const u8 *,const u8 *,u8 *,u8,u8,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static u8 pattern(u16 i,u8 seed){return (u8)(i*37U+(i>>8)*19U+seed*71U);}
int main(void){
    const u8 heights[4]={0,8,16,24},flashes[4]={0,128,133,255};
    for(u8 fx=0;fx<8;++fx)for(u8 fy=0;fy<8;++fy)
    for(u8 h=0;h<4;++h)for(u8 f=0;f<4;++f)for(u8 seed=0;seed<4;++seed){
        for(u16 i=0;i<sizeof(s240_cache);++i)s240_cache[i]=pattern(i,seed);
        for(u8 y=0;y<8;++y)memcpy(expected[y],s240_cache+(u16)y*256,104);
        for(u8 i=0;i<194;++i)art[i]=(u8)(i*53U+fx*17U+fy*29U+seed);
        for(u8 i=0;i<12;++i)slots[i]=seed&1?(i%3==1?254:i%3==2?255:i):i==8?25:i;
        for(u8 y=0;y<heights[h];++y){
            u8 yy=y+fy;
            ComposeHeroRowReference(art+1+(u16)y*8,slots+(yy>>3)*3,expected[yy&7],fx,flashes[f],8);
        }
        ComposeHeroRows(art+1,slots,fx,fy,flashes[f],heights[h]);
        for(u16 i=0;i<sizeof(s240_cache);++i){
            u8 value=(i&255)<104?expected[i>>8][i&255]:pattern(i,seed);
            CHECK(s240_cache[i]==value);
        }
        ++cases;
    }
    passed=1;test_done();for(;;){}
}
