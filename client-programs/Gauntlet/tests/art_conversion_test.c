#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
extern void HeroRemap(u8 *,const u8 *);
extern void ArrowExpand(u8 *,const u8 *);
volatile u8 passed;
volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do {if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u8 block[514],original[512],map[16];
int main(void){
    for(u8 seed=0;seed<16;++seed){
        for(u8 i=0;i<16;++i)map[i]=(i*7+seed)&15;
        block[0]=0x5a;block[513]=0xa5;
        for(u16 i=0;i<512;++i)original[i]=block[i+1]=(u8)(i+seed*17);
        HeroRemap(block+1,map);
        for(u16 i=0;i<512;++i)
            CHECK(block[i+1]==(u8)((map[original[i]>>4]<<4)|map[original[i]&15]));
        CHECK(block[0]==0x5a&&block[513]==0xa5);
        for(u8 parity=0;parity<2;++parity){
            memset(block,0xa5,sizeof block);
            for(u16 i=0;i<128;++i)original[i]=block[i+1]=(u8)(i*2+parity);
            ArrowExpand(block+1,map);
            for(u16 i=0;i<128;++i){
                u8 v=original[i];
                CHECK(block[i*2+1]==(u8)((map[v>>6]<<4)|map[(v>>4)&3]));
                CHECK(block[i*2+2]==(u8)((map[(v>>2)&3]<<4)|map[v&3]));
            }
            CHECK(block[0]==0xa5);
            for(u16 i=257;i<514;++i)CHECK(block[i]==0xa5);
        }
    }
    passed=1;test_done();for(;;);
}
