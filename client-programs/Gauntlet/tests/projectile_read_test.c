#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u16 x,y;u8 direction,life;} Shot;
extern void FireballGet(u8 slot,Shot *shot);
static u8 ram[256],reads[8],count,small_count;
static u16 small_address;
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u8 reference_read(u8 a){reads[count++]=a;return ram[a];}
u8 TestSpiReadByte1(u16 a){
    CHECK(a>=(u16)97088UL && a<(u16)97088UL+256);
    return reference_read(a-(u16)97088UL);
}
void SpiReadSmall1(u16 a,void *dst,u8 n){
    small_address=a;small_count=n;
    for(u8 i=0;i<n;++i)((u8*)dst)[i]=ram[(u8)(a+i)];
}
/* Pre-assembly implementation, including u8 address/slot wrap and life wrap. */
static void reference(u8 slot,Shot *shot){
    if(slot<6){SpiReadSmall1((u16)120160UL+slot*6,shot,6);return;}
    slot=9-slot;
    shot->life=0;if(reference_read(0x39+slot)&128)return;
    shot->x=reference_read(0x43+slot)*2+(reference_read(0x57+slot)>>7);
    shot->y=reference_read(0x4d+slot)*2+(reference_read(0x5b+slot)>>7);
    shot->direction=reference_read(0x25+slot)>>2;
    shot->life=reference_read(0x2f+slot)+1;
}
int main(void){
    for(u16 seed=0;seed<256;++seed){
        for(u16 i=0;i<256;++i)ram[i]=seed+i*73;
        for(u16 slot=0;slot<256;++slot){
            struct {u8 before;Shot shot;u8 after;} actual;
            Shot expected;
            u8 expected_reads[8],expected_count,expected_small;
            u16 expected_address;
            memset(&actual,0xa5,sizeof actual);memset(&expected,0xa5,sizeof expected);
            count=small_count=0;small_address=0;
            reference(slot,&expected);
            expected_count=count;expected_small=small_count;expected_address=small_address;
            memcpy(expected_reads,reads,count);
            count=small_count=0;small_address=0;
            FireballGet(slot,&actual.shot);
            CHECK(!memcmp(&actual.shot,&expected,sizeof expected));
            CHECK(actual.before==0xa5 && actual.after==0xa5);
            CHECK(count==expected_count && !memcmp(reads,expected_reads,count));
            CHECK(small_count==expected_small && small_address==expected_address);
        }
    }
    passed=1;test_done();for(;;);
}
