#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
volatile u16 player_px,player_py;
#define LOBBER_REFERENCE_TABLE
#include "lobber-tables.h"
asm(".global lobber_quadrant,lobber_aim_packed,lobber_range");
static u8 pool[256],expected_pool[256],trace[64],expected_trace[64],length;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
u8 ReadModel(u8 bank,u16 a){CHECK(bank==1&&a>=(u16)97088UL);u8 offset=a-(u16)97088UL;byte(1);byte(offset);return pool[offset];}
void WriteModel(u8 bank,u16 a,u8 value){CHECK(bank==1&&a>=(u16)97088UL);u8 offset=a-(u16)97088UL;byte(2);byte(offset);byte(value);pool[offset]=value;}
void QueueDraw(void){byte(3);}
extern u8 ClearDirectionCore(u8,u8);
u8 ClearDirection(u8 free,u8 desired){byte(4);byte(free);byte(desired);return ClearDirectionCore(free,desired);}
extern u8 LobRead(u8);extern void LobWrite(u8,u8);
#include "lobber-reference.inc"
extern u8 Lobber(u8,Monster *,u8,u8);
static void reset(u8 mask,u8 seed){
    length=0;for(u16 a=0;a<256;++a)pool[a]=a*71+seed;
    for(u8 i=0;i<4;++i)pool[0x39+i]=(mask&(1<<i))?i*31:128+(seed&127);
}
static void check(u8 mx,u8 my,u8 rx,u8 ry,u8 desired,u8 free,u8 mask,u8 slot){
    Monster m={mx,my,21,77,123,85,0x9abc},original=m;
    player_px=(u16)((mx*4+(s8)rx)*2U)+(rx&1);
    player_py=(u16)((my*4+(s8)ry)*2U)+(ry&1);
    reset(mask,slot);u8 result=LobberReference(slot,&m,desired,free),n=length;
    memcpy(expected_trace,trace,n);memcpy(expected_pool,pool,256);Monster expected=m;
    m=original;reset(mask,slot);u8 actual=Lobber(slot,&m,desired,free);
    CHECK(result==actual&&n==length&&!memcmp(trace,expected_trace,n));
    CHECK(!memcmp(pool,expected_pool,256)&&!memcmp(&m,&expected,8));
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    for(u16 rx=0;rx<256;++rx)for(u16 ry=0;ry<256;++ry){
        check(32,30,rx,ry,(rx+ry)&7,rx^ry,(rx+ry)&15,rx+ry);
        check(63,59,rx,ry,(rx^ry)&7,rx+ry,(rx^ry)&15,rx-ry);
    }
    for(u8 q=0;q<4;++q)for(u8 x=0;x<10;++x)for(u8 y=0;y<10;++y)for(u8 mask=0;mask<16;++mask)
        check(32,30,q&2?x*4:(u8)-(x*4),q&1?y*4:(u8)-(y*4),(x+y)&7,mask*17,mask,x*10+y);
    for(u16 free=0;free<256;++free)for(u8 desired=0;desired<8;++desired)for(u8 i=0;i<8;++i)
        check(32,30,128,128+i,desired,free,15,free);
    passed=1;test_done();for(;;){}
}
