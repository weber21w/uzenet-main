#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;
extern void ProjectileSlots(u8,s16,u8 *);
u8 cached_x,cached_y;
static u8 rows[25][32];
#define ROW(n) rows[n]
const u8 *const s240_map_rows[] PROGMEM={
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),
 ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),
 ROW(16),ROW(17),ROW(18),ROW(19),ROW(20),ROW(21),ROW(22),ROW(23),ROW(24)};
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void reference(u8 left,s16 top,u8 *slots){
    memset(slots,255,6);
    for(u8 y=0;y<2;++y){
        s16 ty=top+y;
        if(ty<=cached_y||ty>=cached_y+25||ty>=60)continue;
        u8 *row=(u8 *)pgm_read_word(s240_map_rows+ty-cached_y);
        for(u8 x=0;x<2;++x){
            u8 column=(left+x-cached_x)&63;
            if(column>=31)continue;
            u8 descriptor=row[column];
            slots[y*3+x]=descriptor>=96?(descriptor-96)>>2:254;
        }
    }
}
int main(void){
    const s16 extremes[4]={-4096,4095,255,256};
    for(u16 seed=0;seed<256;++seed){
        cached_x=seed*73;cached_y=seed;
        for(u8 y=0;y<25;++y)for(u8 x=0;x<32;++x)rows[y][x]=seed+y*31+x*13;
        for(u8 left=0;left<64;++left)for(u8 t=0;t<68;++t){
            s16 top=t<64?(s16)t-2:extremes[t-64];
            u8 actual[8],expected[8];
            memset(actual,0xa5,8);memset(expected,0xa5,8);
            reference(left,top,expected+1);
            ProjectileSlots(left,top,actual+1);
            CHECK(!memcmp(actual,expected,8));
        }
    }
    passed=1;test_done();for(;;);
}
