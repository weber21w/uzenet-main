#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
extern void DescriptorWindow(u8 tx,u8 ty);
u8 cached_x,cached_y,s240_busy,rows[777];
u16 gauntlet_vram_updates;
#define ROW(n) (u16)(rows+1+(n)*31)
const u16 s240_map_rows[25] PROGMEM={ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),ROW(16),ROW(17),ROW(18),ROW(19),ROW(20),ROW(21),ROW(22),ROW(23),ROW(24)};
static u8 expected_rows[777],trace[300],expected_trace[300];
static u16 length;
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void byte(u8 v){CHECK(length<300);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
static void range(const u8 *p,u8 n){CHECK(n && n<=31 && p>=rows+1 && p+n<=rows+776);}
void ReadDescriptors(u16 address,void *dst,u8 count){
    u8 *p=dst;range(p,count);CHECK(address>=7968 && address+count<=11808);
    byte(1);word(address);word(p-rows);byte(count);
    for(u8 i=0;i<count;++i)p[i]=(u8)((address+i)*173U+((address+i)>>6)*11U);
}
void MoveDescriptors(void *dst,const void *src,u8 count){
    range(dst,count);range(src,count);
    byte(2);word((const u8 *)src-rows);word((u8 *)dst-rows);byte(count);
    memmove(dst,src,count);
}
#include "reference/descriptor_window.c"
static void setup(u8 x,u8 y,u16 seed){
    cached_x=x;cached_y=y;s240_busy=(seed&3)==3?255:seed&3;gauntlet_vram_updates=seed;
    for(u16 i=0;i<777;++i)rows[i]=i*13U+(seed>>5);
    length=0;
}
static void check(u8 tx,u8 ty,u8 cx,u8 cy){
    u16 seed=(u16)tx*1023U+ty*31U+cx+cy;
    setup(cx,cy,seed);DescriptorWindowReference(tx,ty);
    u16 n=length,updates=gauntlet_vram_updates;u8 x=cached_x,y=cached_y,busy=s240_busy;
    memcpy(expected_rows,rows,777);memcpy(expected_trace,trace,n);
    setup(cx,cy,seed);if(tx!=cached_x||ty!=cached_y)DescriptorWindow(tx,ty);
    CHECK(n==length && !memcmp(trace,expected_trace,n));
    CHECK(!memcmp(rows,expected_rows,777));
    CHECK(x==cached_x && y==cached_y && updates==gauntlet_vram_updates && busy==s240_busy);
}
int main(void){
    const u8 ys[8]={0,1,34,35,58,59,60,255};
    for(u8 tx=0;tx<64;++tx){
        for(u16 ty=0;ty<256;++ty)check(tx,ty,255,255);
        for(u8 yi=0;yi<8;++yi)for(s8 dx=-1;dx<=1;++dx)for(s8 dy=-1;dy<=1;++dy)
            check(tx,ys[yi],(tx-dx)&63,ys[yi]-dy);
        for(u8 cx=0;cx<64;++cx)check(tx,35,cx,35);
    }
    /* A valid old X with sentinel Y must not pass a byte-only dy test. */
    for(u16 ty=0;ty<256;++ty)check(17,ty,16,255);
    passed=1;test_done();for(;;);
}
