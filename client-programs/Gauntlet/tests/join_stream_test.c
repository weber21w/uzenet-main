#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
static u8 calls, direction, bank, length, data[255];
static u16 address;
static void *pointer;
volatile u8 passed;
volatile u16 failure;
volatile uint32_t cases;

void __attribute__((noinline)) test_done(void) { asm volatile("nop"); }
#define CHECK(x) do { if (!(x)) { failure=__LINE__; test_done(); for (;;); } } while (0)

void SpiReadSmall(u8 b,u16 a,void *p,u8 n) {
    ++calls; direction=0; bank=b; address=a; pointer=p; length=n;
}
void SpiWriteSmall(u8 b,u16 a,void *p,u8 n) {
    SpiReadSmall(b,a,p,n); direction=1;
}
extern void JoinStreamRead(u16,void *,u8), JoinStreamWrite(u16,void *,u8);

int main(void) {
    const u8 sizes[]={0,1,32,255};
    for (uint32_t offset=0;offset<65536;offset++) {
        for (u8 i=0;i<4;i++) for (u8 write=0;write<2;write++) {
            calls=0;
            if (write) JoinStreamWrite(offset,data,sizes[i]);
            else JoinStreamRead(offset,data,sizes[i]);
            CHECK(calls==(sizes[i]!=0));
            if (sizes[i]) {
                uint32_t expected=46976UL+offset;
                CHECK(direction==write && bank==expected>>16);
                CHECK(address==(u16)expected && pointer==data && length==sizes[i]);
            }
            ++cases;
        }
    }
    passed=1; test_done(); for (;;);
}
