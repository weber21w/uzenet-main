#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
#include "../player_codec.h"
static const u8 pair_encode[256] PROGMEM __attribute__((used));
static const u8 pair_decode[256] PROGMEM __attribute__((used));
asm(".global pair_encode,pair_decode");
u8 s240_cache[1952],s240_pair_lut[257];
static u8 source[128],expected[8][104],read_start,read_count,read_calls;
volatile u8 passed;volatile u16 failure,cases;
extern void HeroArtReadClipped(u16,u8 *,u8);
extern void ComposeHeroRows(const u8 *,const u8 *,u8,u8,u8,u8);
extern void ComposeHeroRowReference(const u8 *,const u8 *,u8 *,u8,u8,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
void LoadWorld(void) __attribute__((alias("test_done")));
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
void SpiReadSmall1(u16 address,u8 *dst,u8 count){
    CHECK(address>=0x4000 && address+count<=0x4080 && count);
    read_start=address-0x4000;read_count=count;++read_calls;
    CHECK(dst==s240_pair_lut+read_start);
    memcpy(dst,source+read_start,count);
}
static u8 pattern(u16 i,u8 seed){return (u8)(i*37U+(i>>8)*19U+seed*71U);}
int main(void){
    const u8 flashes[4]={0,128,133,255};
    for(u8 fx=0;fx<8;++fx)for(u8 fy=0;fy<8;++fy)
    for(u8 mask=0;mask<8;++mask)for(u8 f=0;f<4;++f)for(u8 seed=0;seed<3;++seed){
        for(u16 i=0;i<sizeof(s240_cache);++i)s240_cache[i]=pattern(i,seed);
        for(u8 y=0;y<8;++y)memcpy(expected[y],s240_cache+(u16)y*256,104);
        memset(s240_pair_lut,0xa5,sizeof(s240_pair_lut));
        u8 *slots=s240_pair_lut+144;
        for(u8 i=0;i<9;++i)slots[i]=(mask&(1<<(i/3)))?(i%3==seed?25-i:255):254+(i&1);
        for(u8 i=0;i<128;++i)source[i]=(u8)(i*53U+fx*17U+fy*29U+seed);
        u8 first=16,last=0;
        for(u8 y=0;y<16;++y){
            u8 yy=y+fy,band=yy>>3;
            if(slots[band*3]<254||slots[band*3+1]<254||slots[band*3+2]<254){
                if(first==16)first=y;last=y+1;
            }
            ComposeHeroRowReference(source+(u16)y*8,slots+band*3,expected[yy&7],fx,flashes[f],8);
        }
        read_calls=read_start=read_count=0;
        HeroArtReadClipped(0x4000,s240_pair_lut,fy);
        CHECK(read_calls==(last!=0));
        if(last)CHECK(read_start==first*8 && read_count==(last-first)*8);
        for(u16 i=0;i<128;++i)CHECK(s240_pair_lut[i]==(last&&i>=first*8&&i<last*8?source[i]:0xa5));
        for(u8 i=128;i<144;++i)CHECK(s240_pair_lut[i]==0xa5);
        for(u16 i=153;i<257;++i)CHECK(s240_pair_lut[i]==0xa5);
        ComposeHeroRows(s240_pair_lut,slots,fx,fy,flashes[f],16);
        for(u16 i=0;i<sizeof(s240_cache);++i){
            u8 value=(i&255)<104?expected[i>>8][i&255]:pattern(i,seed);
            CHECK(s240_cache[i]==value);
        }
        ++cases;
    }
    passed=1;test_done();for(;;){}
}
