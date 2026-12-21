#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define HUD_FONT_SPI 130690UL
#include "../build/hud-glyph/tables.h"
u8 s240_pair_lut[256],s240_cache[2176];
extern void HudGlyph(u8 c,u8 slot);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
static u8 trace[64],expected_trace[64],expected_lut[256],length,salt;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
void TestRead(u8 bank,u16 address,void *dst,u16 n){
    CHECK(bank==1&&n==8&&dst==s240_pair_lut+48);
    byte(1);byte(bank);word(address);byte(n);
    u8 *p=dst;for(u8 i=0;i<8;++i){p[i]=(address+i)*173U+(address>>8)+salt;byte(p[i]);}
}
void SpiReadSmall1(u16 a,void *dst,u8 n){TestRead(1,a,dst,n);}
/* Preserve r0 as the production SPI kernel does; it carries the slot. */
asm(".global SpiRamReadInto\nSpiRamReadInto:\n"
    "push r0\npush r20\npush r21\npush r22\npush r23\npush r30\npush r31\n"
    "call TestRead\npop r31\npop r30\npop r23\npop r22\npop r21\npop r20\npop r0\nret\n");
void MonoTile(const u8 *bits,u8 *dst,u16 stride,const u8 *pairs){
    CHECK(bits==s240_pair_lut+48&&stride==256&&pairs==hud_pair);
    byte(2);word(dst-s240_cache);word(stride);
    for(u8 y=0;y<8;++y)for(u8 x=0;x<4;++x)byte(pgm_read_byte(pairs+((bits[y]>>(6-x*2))&3)));
}
#include "reference/hud_glyph.c"
static void check(u8 c,u8 slot){
    salt=c^slot;
    for(u16 i=0;i<256;++i)s240_pair_lut[i]=i*31U+salt;
    length=0;HudGlyphReference(c,slot);u8 n=length;memcpy(expected_trace,trace,n);memcpy(expected_lut,s240_pair_lut,256);
    for(u16 i=0;i<256;++i)s240_pair_lut[i]=i*31U+salt;
    length=0;HudGlyph(c,slot);
    CHECK(n==length&&!memcmp(trace,expected_trace,n)&&!memcmp(s240_pair_lut,expected_lut,256));++cases;
}
int main(void){
    for(u16 c=0;c<256;++c)for(u16 slot=0;slot<256;++slot)check(c,slot);
    CHECK(cases==65536UL);passed=1;test_done();for(;;){}
}
