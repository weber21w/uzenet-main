#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
static u16 addresses[3];
static u8 values[3],count,salt;
volatile u8 passed;
volatile u16 failure,cases;
extern void ObjectInsert(u8 slot,u8 x);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
u8 ReadModel(u16 a){CHECK(!count);addresses[count]=a;values[count++]=(a*173)^salt;return values[0];}
void WriteModel(u16 a,u8 value){CHECK(count<3);addresses[count]=a;values[count++]=value;}
int main(void){
    const u8 xs[12]={0,1,2,31,62,63,64,65,126,127,254,255};
    for(u16 slot=0;slot<256;++slot)for(u8 i=0;i<12;++i){
        u8 x=xs[i];count=0;salt=slot^x;
        ObjectInsert(slot,x);
        CHECK(count==3);CHECK(addresses[0]==0x100+(x>>1));
        CHECK(addresses[1]==0x380+slot&&values[1]==values[0]);
        CHECK(addresses[2]==addresses[0]&&values[2]==slot);++cases;
    }
    passed=1;test_done();for(;;){}
}
