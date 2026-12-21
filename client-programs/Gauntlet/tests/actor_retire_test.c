#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
#define LEVEL_BASE_MAP 80704UL
#define LEVEL_BASE_ATTR 84544UL
volatile u8 monster_active,player_keys;
static u8 trace[96],length;
static void byte(u8 v){trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
void DragonRemove(u8 slot){byte(1);byte(slot);}
void ObjectFree(u8 slot,u8 x){byte(2);byte(slot);byte(x);}
void Occupy(u8 x,u8 y,u8 v){byte(3);byte(x);byte(y);byte(v);}
void LevelRestore(u8 x,u8 y){byte(4);byte(x);byte(y);}
void Put(u8 slot,Monster*m){byte(5);byte(slot);for(u8 i=0;i<8;++i)byte(((u8*)m)[i]);byte(monster_active);}
void Write(u32 address,void *p,u16 n){byte(6);byte(address>>16);word(address);word(n);for(u8 i=0;i<n;++i)byte(((u8*)p)[i]);}
void __attribute__((used,noinline)) TestWord(u8 bank,u16 address,u16 value){Write(((u32)bank<<16)|address,&value,2);}
/* Match the fixed SPI word writer's register contract, not GCC's broader
 * set of allowed clobbers. Real-helper tests verify that contract too. */
asm(".global SpiRamWriteU16\nSpiRamWriteU16:\n"
    "push r20\npush r21\npush r22\npush r23\npush r24\n"
    "call TestWord\npop r24\npop r23\npop r22\npop r21\npop r20\nret\n");
#include "reference/actor_remove.c"
#include "reference/walkover.c"
extern void Remove(u8,Monster*);extern u8 Walkover(u8);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    for(u32 n=0;n<8192;++n){
        Monster a={(u8)(n*29),(u8)(n>>5),(u8)n,(u8)(n>>4),123,5,(u16)n},b=a;
        u8 slot=(n>>3)&127,initial=n>>2;monster_active=initial;length=0;
        RemoveReference(slot,&a);u8 expected[96],count=length,active=monster_active;
        memcpy(expected,trace,count);monster_active=initial;length=0;
        Remove(slot,&b);
        CHECK(!memcmp(&a,&b,8));CHECK(count==length);CHECK(!memcmp(expected,trace,count));CHECK(monster_active==active);++cases;
    }
    for(u32 n=0;n<65536;++n){player_keys=n>>8;CHECK(Walkover((u8)n)==WalkoverReference((u8)n));++cases;}
    passed=1;test_done();for(;;);
}
