#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
volatile u8 passed;
volatile u16 failure;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
int main(void){
    u16 value=0,quotient=0;u8 remainder=0;
    do{
        register u16 result asm("r24")=value;
        register u16 divided asm("r22");
        /* Check the private ABI used by Decimal and DrawShots too. */
        register u8 bias asm("r18")=0xa5;
        register u8 count asm("r20")=0x5a;
        register u16 destination asm("r30")=0x9876;
        asm volatile("call DivideByTen"
            : "+r"(result),"=r"(divided),"+r"(bias),"+r"(count),"+r"(destination)
            : : "r0","r1","r19","r21","r26","cc");
        CHECK(divided==quotient && result==remainder);
        CHECK(bias==0xa5 && count==0x5a && destination==0x9876);
        u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(zero==0);
        ++cases;
        if(++remainder==10){remainder=0;++quotient;}
    }while(++value);
    passed=1;test_done();for(;;){}
}
