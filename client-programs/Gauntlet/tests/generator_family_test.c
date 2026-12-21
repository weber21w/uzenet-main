#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
extern u8 GeneratorFamily(u8);
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    for(u16 kind=0;kind<256;++kind){
        int expected=((int)kind-28)/3;
        u8 family=GeneratorFamily(kind),zero;
        asm volatile("mov %0,r1":"=r"(zero));
        CHECK(!zero);
        CHECK(family==(u8)expected);
        CHECK((u8)(18+family)==(u8)(18+expected));
        for(u16 hp=0;hp<256;++hp)
            CHECK((u8)(28+family*3+hp-1)==(u8)(28+expected*3+hp-1));
    }
    passed=1;test_done();for(;;);
}
