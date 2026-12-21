#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
#include "../player_codec.h"
extern void HeroTables(u8 *,const u8 *);
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u8 source[272],dest[81];
int main(void){
    u16 value=0;
    do{
        u8 *map=source+(value&255),*out=dest+1+(value&15),saved[16];
        for(u8 p=0;p<4;++p)for(u8 i=0;i<4;++i)
            map[p*4+i]=((value>>(i*4))+p)&15;
        memcpy(saved,map,16);memset(dest,0xa5,sizeof dest);
        HeroTables(out,map);
        for(u8 p=0;p<4;++p)for(u8 v=0;v<16;++v){
            u8 pair=(map[p*4+(v>>2)]<<4)|map[p*4+(v&3)];
            CHECK(out[p*16+v]==pgm_read_byte(pair_encode+pair));
        }
        CHECK(!memcmp(saved,map,16));
        CHECK(out[-1]==0xa5 && out[64]==0xa5);
    }while(++value);
    passed=1;test_done();for(;;);
}
