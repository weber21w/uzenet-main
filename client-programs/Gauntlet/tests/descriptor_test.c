#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void Descriptor(u8,u8,u8);
u8 cached_x,cached_y,s240_lut[1];
static u8 rows[28*32+2];
#define ROW(n) (rows+1+(n)*32)
const u8 *const s240_map_rows[] PROGMEM={
 ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),
 ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),ROW(15),
 ROW(16),ROW(17),ROW(18),ROW(19),ROW(20),ROW(21),ROW(22),ROW(23),
 ROW(24),ROW(25),ROW(26),ROW(27)};
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    const u8 origins[8][2]={{0,0},{1,1},{31,230},{63,231},{64,240},{254,254},{255,0},{0,255}};
    for(u8 c=0;c<8;++c){
        cached_x=origins[c][0];cached_y=origins[c][1];
        for(u16 y=0;y<256;++y){
            for(u16 x=0;x<256;++x){
                u8 palette=x+y,relative=(x-cached_x)&63;
                u8 visible=cached_x!=255&&relative<31&&y>=cached_y&&y<cached_y+25;
                Descriptor(x,y,palette);
                if(visible){
                    u8 *cell=rows+1+(y-cached_y)*32+relative;
                    CHECK(*cell==(u8)(((u16)s240_lut>>8)+(palette&3)));
                    *cell=0;
                }
            }
            /* Every allowed write was checked and cleared; any other write
             * remains visible, including row gaps and the external guards. */
            for(u16 i=0;i<sizeof rows;++i)CHECK(!rows[i]);
        }
    }
    passed=1;test_done();for(;;);
}
