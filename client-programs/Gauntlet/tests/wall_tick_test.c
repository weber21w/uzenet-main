#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#include "../default/level.h"
#include "../wall_data.h"
asm(".global wall_dx, wall_dy, wall_shape, wall_shape_rows");
#define WALL_QUEUE 120236UL
extern u8 LevelWallTick(void);
volatile u8 passed;volatile u16 failure;
volatile u32 cases;
static u8 trace[400],expected_trace[400],queue[3],neighbor_mask,found_at,object,kind;
static u8 search_calls,found,neighbor_count;
static u16 length;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void byte(u8 value){CHECK(length<sizeof trace);trace[length++]=value;}
static void transfer(u8 op,u32 address,u16 count){
    CHECK(count && count<=4);byte(op);byte(address);byte(address>>8);byte(address>>16);byte(count);
}
static void Read(u32 address,void *dst,u16 count){
    u8 *p=dst;transfer(1,address,count);
    for(u8 i=0;i<count;++i){
        u8 value=address==WALL_QUEUE?queue[i]:
            address>=LEVEL_INTERACTION&&address<LEVEL_INTERACTION+3840?object:
            address>=LEVEL_OBJECT_KIND&&address<LEVEL_OBJECT_KIND+256?kind:
            (u8)((address+i)*173UL+(address>>8));
        p[i]=value;byte(value);
    }
}
static void Write(u32 address,const void *src,u16 count){
    const u8 *p=src;transfer(2,address,count);
    for(u8 i=0;i<count;++i){byte(p[i]);if(address==WALL_QUEUE)queue[i]=p[i];}
}
u8 WallPresent(u8 x,u8 y){
    u8 result;
    if(!found){result=search_calls++==found_at;if(result)found=1;}
    else {CHECK(neighbor_count<8);result=neighbor_mask&(128>>neighbor_count++);}
    byte(3);byte(x);byte(y);byte(result);return result;
}
void Stamp(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask){
    CHECK(mask==15);byte(4);byte(x);byte(y);byte(mask);
    for(u8 i=0;i<4;++i)byte(refs[i]);
    for(u8 i=0;i<4;++i)byte(pal[i]);
}
void TestRead(u8 bank,u16 address,void *dst,u16 count){Read(((u32)bank<<16)|address,dst,count);}
void TestWrite(u8 bank,u16 address,const void *src,u16 count){Write(((u32)bank<<16)|address,src,count);}
u8 TestByte(u8 bank,u16 address){u8 value;Read(((u32)bank<<16)|address,&value,1);return value;}
/* Match the stronger kernel ABI, preserving r20..r23/Z and r0. */
#define BULK(name,target) asm(".global " name "\n" name ":\n" \
    "push r0\npush r20\npush r21\npush r22\npush r23\npush r30\npush r31\n" \
    "call " target "\npop r31\npop r30\npop r23\npop r22\npop r21\npop r20\npop r0\nret\n")
BULK("SpiRamReadInto","TestRead");
BULK("SpiRamWriteFrom","TestWrite");
asm(".global SpiRamReadU8\nSpiRamReadU8:\n"
    "push r0\npush r18\npush r19\npush r20\npush r21\npush r22\npush r23\n"
    "push r26\npush r27\npush r30\npush r31\ncall TestByte\nclr r25\n"
    "pop r31\npop r30\npop r27\npop r26\npop r23\npop r22\npop r21\n"
    "pop r20\npop r19\npop r18\npop r0\nret\n");
#include "reference/wall_tick.c"
static void setup(u8 x,u8 y,u8 pending){
    queue[0]=x;queue[1]=y;queue[2]=pending;length=0;found=search_calls=neighbor_count=0;
}
static void check(u8 x,u8 y,u8 pending){
    setup(x,y,pending);u8 result=LevelWallTickReference(),left=queue[2],search=search_calls,neighbors=neighbor_count;
    u16 n=length;memcpy(expected_trace,trace,n);
    setup(x,y,pending);CHECK(LevelWallTick()==result);
    CHECK(left==queue[2] && search==search_calls && neighbors==neighbor_count);
    CHECK(length==n && !memcmp(trace,expected_trace,n));++cases;
}
int main(void){
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y){
        found_at=(x^y)%9;neighbor_mask=x^y;object=x+y;kind=x*31U+y;
        check(x,y,(x+y)%9);
    }
    const u8 ys[5]={0,2,58,60,255};
    for(u16 mask=0;mask<256;++mask)for(u8 pending=0;pending<=8;++pending)
      for(u8 hit=0;hit<=8;++hit)for(u8 row=0;row<5;++row){
        found_at=hit;neighbor_mask=mask;object=mask;kind=mask&1?5:4;
        check(63,ys[row],pending);
      }
    const u8 objects[4]={0,1,128,255};
    for(u16 k=0;k<256;++k)for(u8 o=0;o<4;++o)for(u8 hit=0;hit<8;++hit){
        found_at=hit;neighbor_mask=k;object=objects[o];kind=k;
        check(62,30,8);
    }
    CHECK(cases==177408UL);passed=1;test_done();for(;;);
}
