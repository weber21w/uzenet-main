/* Ordered object removal effects versus the retained C. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define SACK_BASE 120224UL
#define LEVEL_INTERACTION 11840UL
#define LEVEL_BLOCKED 88384UL
#define LEVEL_BASE_MAP 80704UL
#define LEVEL_BASE_ATTR 84544UL
#define LEVEL_OBJECT_KIND 15808UL
#define LEVEL_DOOR_GROUP 15680UL
volatile u8 interaction_work;
static u8 trace[192],expected[192],length,input_slot,input_x,input_y,input_kind,ticks;
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 ReadModel(u8 bank,u16 a){
    byte(1);byte(bank);word(a);
    if(bank==0){CHECK(a==LEVEL_OBJECT_KIND+input_slot);return input_kind;}
    CHECK(input_slot<2);u16 base=(u16)(SACK_BASE+input_slot*6);
    CHECK(a==base||a==base+1);return a==base?input_x:input_y;
}
void WriteModel(u8 bank,u16 a,void *p,u16 n){
    CHECK(n==2);byte(2);byte(bank);word(a);byte(n);
    for(u8 i=0;i<n;++i)byte(((u8 *)p)[i]);
}
void ByteModel(u8 bank,u16 a,u8 v){byte(3);byte(bank);word(a);byte(v);}
u8 ObjectX(u8 slot){byte(4);byte(slot);CHECK(slot==input_slot);return input_x;}
u8 NesReadSlow(u16 a){byte(5);word(a);CHECK(a==0x500+input_slot);return input_y;}
void LevelWallRemoved(u8 x,u8 y){byte(6);byte(x);byte(y);}
void ObjectFree(u8 slot,u8 x){byte(7);byte(slot);byte(x);}
void LevelRestore(u8 x,u8 y){byte(8);byte(x);byte(y);}
u8 LevelWallTick(void){byte(9);if(ticks){--ticks;return 255;}return 0;}
void QueueDraw(void){byte(10);}
extern u8 SpiRamReadU8(u8,u16);
extern void SpiRamWriteFrom(u8,u16,void *,u16),SpiRamWriteU8(u8,u16,u8);
#define Read(a,p,n) do{CHECK(n==1);*(u8 *)(p)=SpiRamReadU8((u32)(a)>>16,(u16)(a));}while(0)
#define Write(a,p,n) do{if(n==1)SpiRamWriteU8((u32)(a)>>16,(u16)(a),*(u8 *)(p));else SpiRamWriteFrom((u32)(a)>>16,(u16)(a),p,n);}while(0)
#define NesRead(a) NesReadSlow(a)
#include "object-erase-reference.inc"
extern void EraseObject(u8);
static void check(u8 slot,u8 x,u8 y,u8 kind){
    input_slot=slot;input_x=x;input_y=y;input_kind=kind;
    ticks=(x+y)&3;interaction_work=170;length=0;EraseObjectReference(slot);
    CHECK(interaction_work==1);u8 n=length;memcpy(expected,trace,n);
    ticks=(x+y)&3;interaction_work=170;length=0;EraseObject(slot);
    CHECK(interaction_work==1&&n==length&&!memcmp(trace,expected,n));
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    for(u16 slot=0;slot<256;++slot)for(u16 kind=0;kind<256;++kind)
        check(slot,kind*13+slot,slot*31+kind*7,kind);
    const u8 kinds[]={0,4,5,6,7,8,9,255};
    for(u8 slot=0;slot<2;++slot)for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y)
        check(slot,x,y,kinds[(x+y)&7]);
    passed=1;test_done();for(;;){}
}
