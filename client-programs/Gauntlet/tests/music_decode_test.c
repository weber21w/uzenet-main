#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
extern u8 GameMusicDecode(const u8 *,u8 *,u8);
extern u8 EffectByte(const u8 *);
static u8 spi_bank,spi_calls;
static u16 spi_address;
u8 SpiRamReadU8(u8 bank,u16 address){
    spi_bank=bank;spi_address=address;++spi_calls;
    return bank+(u8)address+(address>>8);
}
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
/* Original GameAudioTick loops. */
static u8 reference(const u8 *block,u8 *state,u8 frontend){
    u8 n;
    if(frontend){
        u8 mask=block[1];n=2;
        for(u8 c=0;c<4;++c,mask>>=1)if(mask&1){
            memcpy(state+c*4,block+n,4);n+=4;
        }
    }else{
        u16 mask=block[1]|((u16)block[2]<<8);n=3;
        for(u8 c=0;c<16;++c,mask>>=1)if(mask&1)state[c]=block[n++];
    }
    return n;
}
static void check(u16 mask,u8 frontend){
    u8 block[19],saved[19],expected[16];
    struct {u8 guard;u8 state[16];u8 end;} actual;
    for(u8 i=0;i<19;++i)block[i]=i*73+(mask>>8);
    block[1]=mask;block[2]=mask>>8;
    memcpy(saved,block,19);
    memset(&actual,0xa5,sizeof actual);memset(expected,0xa5,16);
    u8 n=reference(block,expected,frontend);
    CHECK(GameMusicDecode(block,actual.state,frontend)==n);
    CHECK(!memcmp(actual.state,expected,16));
    CHECK(actual.guard==0xa5 && actual.end==0xa5);
    CHECK(!memcmp(block,saved,19));
}
int main(void){
    u16 mask=0;
    do{check(mask,0);}while(++mask);
    for(u16 f=1;f<256;++f)for(u8 m=0;m<16;++m)check((f<<8)|(f&240)|m,f);
    u16 a=0;
    do{
        spi_calls=0;
        u8 actual=EffectByte((const u8 *)a);
        if(a<0x7000){CHECK(!spi_calls);CHECK(actual==pgm_read_byte(a));}
        else{
            u8 bank=(a>>8)!=0x80;
            u16 address=bank?a:a-0x8000+16064;
            CHECK(spi_calls==1 && spi_bank==bank && spi_address==address);
            CHECK(actual==(u8)(bank+(u8)address+(address>>8)));
        }
    }while(++a);
    passed=1;test_done();for(;;);
}
