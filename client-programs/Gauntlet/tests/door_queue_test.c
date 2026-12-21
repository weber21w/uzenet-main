#include <stdint.h>
#include <string.h>
#include "nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
#define LEVEL_NES_RAM 97088UL
u8 s240_cache[600],door_cursor,door_group;
volatile u16 player_doors;
static u8 trace[64],expected[64],length,next_value,neighbor_value,mutate_cursor;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
static void word(u16 v){byte(v);byte(v>>8);}
void EraseObject(u8 slot){byte(1);byte(slot);word(player_doors);byte(door_cursor);byte(door_group);if(mutate_cursor)door_cursor=128;}
u8 DoorNeighbor(u8 slot,u8 *direction){byte(2);byte(slot);byte(*direction);CHECK(*direction==4);*direction=slot&3;return neighbor_value;}
u8 ReadModel(u8 bank,u16 a){byte(3);byte(bank);word(a);CHECK(bank==1&&a==(u16)(LEVEL_NES_RAM+0x580+door_cursor));return next_value;}
extern u8 SpiRamReadU8(u8,u16);
#define NesCached(a) (s240_cache+NES_CACHE_ZERO+(a)-0x60+8)
#define NesRead(a) (*NesCached(a))
#include "door-queue-reference.inc"
extern void EraseDoor(u8),OpenKeyDoors(void),OpenNextDoor(void);
static void reset(u8 a,u8 b,u8 head,u8 tail,u8 cursor){
    *NesCached(0x6b)=a;*NesCached(0x6c)=b;*NesCached(0x6e)=head;*NesCached(0x6f)=tail;
    door_cursor=cursor;door_group=91;player_doors=a&1?65535:a*257U;length=0;
}
static void check(u8 mode,u8 a,u8 b,u8 head,u8 tail,u8 cursor){
    reset(a,b,head,tail,cursor);
    if(mode==0)OpenKeyDoorsReference();else if(mode==1)OpenNextDoorReference();else EraseDoorReference(cursor);
    u8 n=length,end0=*NesCached(0x6b),end1=*NesCached(0x6c),end_cursor=door_cursor,group=door_group;u16 doors=player_doors;
    memcpy(expected,trace,n);reset(a,b,head,tail,cursor);
    if(mode==0)OpenKeyDoors();else if(mode==1)OpenNextDoor();else EraseDoor(cursor);
    CHECK(n==length&&!memcmp(trace,expected,n));
    CHECK(*NesCached(0x6b)==end0&&*NesCached(0x6c)==end1&&door_cursor==end_cursor&&door_group==group&&player_doors==doors);
    CHECK(*NesCached(0x6e)==head&&*NesCached(0x6f)==tail);
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    for(u16 a=0;a<256;++a)for(u16 b=0;b<256;++b){neighbor_value=a&1?b:a+b;check(0,a,b,0,0,128);}
    for(u16 head=0;head<256;++head)for(u16 tail=0;tail<256;++tail){next_value=head+tail;mutate_cursor=head&1;check(1,head,tail,head,tail,head^tail);}
    for(u16 delta=0;delta<256;++delta)for(u16 cursor=0;cursor<256;++cursor){next_value=cursor*73+delta;mutate_cursor=0;check(1,cursor,128,delta,0,cursor);}
    for(u16 slot=0;slot<256;++slot)check(2,slot,128,0,0,slot);
    passed=1;test_done();for(;;){}
}
