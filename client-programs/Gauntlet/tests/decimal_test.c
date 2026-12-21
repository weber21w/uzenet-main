#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
extern void Decimal(u8 *,u16,u8);
extern void DecimalAscii(u8 *,u16,u8);
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    u16 value=0;
    do{
        u8 digits[5];u16 rest=value;
        for(u8 i=5;i;){digits[--i]=rest%10;rest/=10;}
        for(u8 width=1;width<=5;++width){
            u8 raw[7],ascii[7];
            memset(raw,0xa5,7);memset(ascii,0xa5,7);
            Decimal(raw+1+width,value,width);
            DecimalAscii(ascii+1+width,value,width);
            for(u8 i=0;i<width;++i){
                CHECK(raw[1+i]==digits[5-width+i]);
                CHECK(ascii[1+i]==digits[5-width+i]+48);
            }
            CHECK(raw[0]==0xa5 && ascii[0]==0xa5);
            for(u8 i=1+width;i<7;++i)CHECK(raw[i]==0xa5 && ascii[i]==0xa5);
        }
    }while(++value);
    passed=1;test_done();for(;;);
}
