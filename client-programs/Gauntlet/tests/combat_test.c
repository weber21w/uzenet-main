/* Compare ordered effects and all record bytes with the unmodified C. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
volatile u16 player_kills;
static u8 trace[64],expected[64],length;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
void Put(u8 slot,Monster *m){byte(1);byte(slot);for(u8 i=0;i<8;++i)byte(((u8 *)m)[i]);}
void Remove(u8 slot,Monster *m){byte(2);byte(slot);for(u8 i=0;i<8;++i)byte(((u8 *)m)[i]);m->kind=0;}
void LevelObject(u8 x,u8 y,u8 kind){byte(3);byte(x);byte(y);byte(kind);}
void QueueDraw(void){byte(4);}
extern u8 GeneratorFamily(u8 kind);
extern void Damage(u8,Monster *,u8);
#include "combat-reference.inc"
static void check(u8 kind,u8 hp,u8 amount,u8 seed){
    Monster m={seed,seed*3,kind,seed^85,hp,seed^170,seed*257U},original=m;
    u16 kills=seed&1?65535:seed*257U;
    player_kills=kills;length=0;DamageReference(seed,&m,amount);
    Monster result=m;u16 result_kills=player_kills;u8 n=length;memcpy(expected,trace,n);
    m=original;player_kills=kills;length=0;Damage(seed,&m,amount);
    CHECK(n==length&&!memcmp(trace,expected,n));
    CHECK(!memcmp(&m,&result,8)&&player_kills==result_kills);
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    for(u16 kind=0;kind<256;++kind)for(u16 hp=0;hp<256;++hp)
        check(kind,hp,(kind*73+hp*19)&255,kind+hp);
    const u8 kinds[]={0,3,18,22,24,25,26,27,28,30,36,37,39,40,45,46};
    const u8 amounts[]={0,1,2,3,126,127,128,255};
    for(u8 k=0;k<16;++k)for(u16 hp=0;hp<256;++hp)for(u8 a=0;a<8;++a)
        check(kinds[k],hp,amounts[a],hp+a);
    passed=1;test_done();for(;;){}
}
