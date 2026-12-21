#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;
#include "../player_codec.h"
static const u8 pair_decode[256] PROGMEM __attribute__((used));
asm(".global pair_encode,pair_decode");
extern u8 PairEncode(u8),PairEncodeReference(u8);
extern void ComposeHeroRow(const u8 *,const u8 *,u8 *,u8,u8,u8);
extern void ComposeHeroRowReference(const u8 *,const u8 *,u8 *,u8,u8,u8);
static u8 source[8],slots[3],before[26],after[26];
u8 s240_cache[1952]; /* Base referenced by the sibling whole-sprite entry. */
volatile u8 passed;
volatile uint16_t failure;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
int main(void){
    const u8 flashes[4]={0,128,133,255};
    for(uint16_t p=0;p<256;++p){
        CHECK(PairEncode(p)==pgm_read_byte(pair_encode+p));
        CHECK(PairEncode(p)==PairEncodeReference(p));++cases;
        for(u8 fx=0;fx<8;++fx)for(u8 f=0;f<4;++f)for(u8 mode=0;mode<2;++mode){
            for(u8 i=0;i<8;++i)source[i]=p+i*53;
            for(u8 i=0;i<26;++i)before[i]=p*29+i*37;
            memcpy(after,before,sizeof before);
            slots[0]=mode?254:0;slots[1]=mode?255:1;slots[2]=2;
            u8 pairs=p&1?4:8;
            ComposeHeroRowReference(source,slots,before+1,fx,flashes[f],pairs);
            ComposeHeroRow(source,slots,after+1,fx,flashes[f],pairs);
            CHECK(!memcmp(before,after,sizeof before));++cases;
        }
    }
    passed=1;test_done();for(;;){}
}
