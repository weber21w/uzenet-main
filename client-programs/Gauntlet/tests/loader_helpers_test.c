#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
extern void GuiReadTiles(u32),GuiReadMap(u16),GuiWriteTile(u16,const u8 *),PauseNumber(u8,u8,u16);
u8 s240_cache[2048];static u8 rows[28][33],source[16];
#define ROW(n) (rows[n]+1)
const u8 *const s240_map_rows[] PROGMEM={
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),ROW(8),ROW(9),
 ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),ROW(16),ROW(17),ROW(18),ROW(19),
 ROW(20),ROW(21),ROW(22),ROW(23),ROW(24),ROW(25),ROW(26),ROW(27)};
const u8 pause_digits[10] PROGMEM={188,156,204,216,220,224,228,232,196,236};
static u16 expected_address;static u8 written;
#include "../build/level-compression/choice.inc"
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static u8 pixel(u32 a){a&=131071UL;return a*37U^(a>>8)^(a>>16);}
void MockRead(u8 bank,u16 address,u8 *dest,u16 count){
    CHECK(count==31||count==128);
    for(u16 i=0;i<count;++i)dest[i]=pixel(((u32)(bank&1)<<16)+address+i);
}
void MockWrite(u8 bank,u16 address,const u8 *src,u16 count){
    CHECK(bank==0 && count==2 && address==expected_address && written<8);
    CHECK(!memcmp(src,source+written*2,2));expected_address+=62;++written;
}
int main(void){
    for(u16 seed=0;seed<256;++seed){
        u32 address=(seed&1?65536UL:0)+(u16)(seed*257U+65280U);
        memset(s240_cache,0xa5,sizeof s240_cache);GuiReadTiles(address);
        for(u8 y=0;y<8;++y)for(u16 x=0;x<256;++x)
            CHECK(s240_cache[(u16)y*256+x]==(x<128?pixel(address+(u16)y*128+x):0xa5));
        memset(rows,0xa5,sizeof rows);u16 start=seed*257U+65520U;GuiReadMap(start);
        for(u8 y=0;y<28;++y){
            CHECK(rows[y][0]==0xa5 && rows[y][32]==0xa5);
            for(u8 x=0;x<31;++x)CHECK(rows[y][1+x]==pixel((u16)(start+(u16)y*31)+(u32)x));
        }
        for(u8 i=0;i<16;++i)source[i]=seed+i*37;
        written=0;expected_address=start;GuiWriteTile(start,source);CHECK(written==8);cases+=3;
    }
    for(u16 seed=0;seed<4096;++seed){
        u16 value=seed*4369U;u8 x=3+seed%28,y=seed%28;u16 rest=value;
        u8 expected[33];memset(expected,0xa5,33);memset(rows[y],0xa5,33);
        for(u8 i=0;i<4;++i){expected[1+x-i]=i&&!rest?128:pgm_read_byte(pause_digits+rest%10);rest/=10;}
        PauseNumber(x,y,value);CHECK(!memcmp(rows[y],expected,33));++cases;
    }
    for(u8 count=1;count<=24;++count)for(u16 phase=0;phase<256;++phase){
        u8 seed=phase*37U,salt=phase*19U;
        u16 expected=(u8)phase^seed^salt;
        CHECK(PackedChoice(phase,seed,salt,count)==expected%count);++cases;
    }
    passed=1;test_done();for(;;){}
}
