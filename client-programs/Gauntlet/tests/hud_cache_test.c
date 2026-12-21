#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 s240_cache[1952],s240_hud_map[31],s240_pair_lut[256],hud_valid,player_notice;
extern u8 hud_glyph_ids[14],hud_glyph_count;
extern void HudDraw(u8);
volatile u8 passed;volatile u16 failure,cases;
static u16 calls;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
void HudGlyph(u8 c,u8 slot){
    CHECK(slot<14);++calls;
    for(u8 y=0;y<8;++y)for(u8 x=0;x<4;++x)s240_cache[y*256+104+slot*4+x]=c*13U+y*31U+x;
}
static void check(u8 length){
    HudDraw(length);CHECK((hud_glyph_count&127)<=14);CHECK(!!(hud_glyph_count&128)==!!player_notice);
    for(u8 col=0;col<31;++col){
        u8 c=col<length?s240_pair_lut[col]:12,offset=s240_hud_map[col]-96;
        CHECK(offset>=104&&offset<=156&&!(offset&3));
        for(u8 y=0;y<8;++y)for(u8 x=0;x<4;++x)CHECK(s240_cache[y*256+offset+x]==(u8)(c*13U+y*31U+x));
    }
    for(u16 i=0;i<1952;++i)if((i&255)<104||(i&255)>=160)CHECK(s240_cache[i]==165);
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    memset(s240_cache,165,sizeof s240_cache);
    for(u16 n=0;n<4096;++n){
        const u8 valid[]={0,1,2,128};hud_valid=valid[n&3];player_notice=n&1;
        /* 13 distinct symbols plus blank; old/new unions often overflow. */
        for(u8 i=0;i<31;++i)s240_pair_lut[i]=(n*17U+i%13)&255;
        check(n%32);
        hud_valid=1;u16 old=calls;check(n%32);CHECK(calls==old);
    }
    passed=1;test_done();for(;;){}
}
