#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void HeroSlots(u16,u16,u8,u8 *);
extern void HeroSlotsMasked(u16,u16,u8,u8 *,u16);
static u16 reference_mask=65535;static u8 start_count;
u8 cached_x,cached_y,sprite_count,s240_lut[1];
static u8 rows[25][32],calls,trace[36];
#define ROW(n) rows[n]
const u8 *const s240_map_rows[] PROGMEM={
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),
 ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),
 ROW(16),ROW(17),ROW(18),ROW(19),ROW(20),ROW(21),ROW(22),ROW(23),ROW(24)};
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u8 SpriteBackground(u8 x,u8 y,u8 palette){
    CHECK(calls<12);
    trace[calls*3]=x;trace[calls*3+1]=y;trace[calls*3+2]=palette;
    rows[y-cached_y][(x-cached_x)&63]=96+sprite_count*4;
    ++calls;return sprite_count++;
}
#include "reference/hero_slots.c"
static void restore(void){
    for(u8 i=0;i<calls;++i)
        rows[trace[i*3+1]-cached_y][(trace[i*3]-cached_x)&63]=trace[i*3+2]+((u16)s240_lut>>8);
    calls=0;sprite_count=start_count;
}
int main(void){
    const u8 origins_x[3]={0,31,63},origins_y[4]={0,1,35,58};
    const int8_t offsets_x[6]={-2,0,29,30,31,32};
    const u8 offsets_y[5]={0,1,23,24,25};
    for(u8 c=0;c<12;++c){
        cached_x=origins_x[c%3];cached_y=origins_y[c/3];
        for(u8 y=0;y<25;++y)for(u8 x=0;x<32;++x)rows[y][x]=(x*13+y*31+c);
        for(u8 a=0;a<6;++a)for(u8 b=0;b<5;++b)for(u8 fine=0;fine<64;++fine)for(u8 h=8;h<=24;h+=8){
            u16 px=(cached_x+64+offsets_x[a])*8+(fine&7);
            u16 py=(cached_y+offsets_y[b])*8+(fine>>3);
            u8 actual[14],expected[14],saved[36],expected_calls;
            memset(actual,0xa5,14);memset(expected,0xa5,14);
            HeroSlotsReference(px,py,h,expected+1);
            expected_calls=calls;memcpy(saved,trace,calls*3);restore();
            HeroSlots(px,py,h,actual+1);
            CHECK(!memcmp(actual,expected,14));
            CHECK(calls==expected_calls && !memcmp(trace,saved,calls*3));
            restore();
        }
    }
    for(u8 start=23;start<28;++start)for(u8 fine=0;fine<64;++fine)for(u8 which=0;which<16;++which){
        reference_mask=which==15?4095:which==14?0:(u16)1<<which;
        start_count=start;sprite_count=start;cached_x=63;cached_y=0;
        for(u8 y=0;y<25;++y)for(u8 x=0;x<32;++x)rows[y][x]=(u16)s240_lut>>8;
        /* Include an already allocated cell: reuse remains legal at the cap. */
        rows[2][1]=96;
        u8 actual[14],expected[14],saved[36],expected_calls,expected_count;
        memset(actual,165,14);memset(expected,165,14);
        u16 px=63*8+(fine&7),py=8+(fine>>3);
        HeroSlotsReference(px,py,24,expected+1);
        expected_calls=calls;expected_count=sprite_count;memcpy(saved,trace,calls*3);restore();
        HeroSlotsMasked(px,py,24,actual+1,reference_mask);
        CHECK(!memcmp(actual,expected,14));
        CHECK(calls==expected_calls&&sprite_count==expected_count&&!memcmp(trace,saved,calls*3));restore();
    }
    passed=1;test_done();for(;;);
}
