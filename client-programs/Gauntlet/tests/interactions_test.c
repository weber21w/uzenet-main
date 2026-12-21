/* Dispatch ordering, flags and byte-boundary inputs versus retained C. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
#define LEVEL_OBJECT_KIND 15808UL
#define LEVEL_OBJECT_STATE 15936UL
#define LEVEL_INTERACTION 11840UL
volatile u8 interaction_work,player_attack,player_firing,player_keys;
volatile u16 player_attacks;
static u8 trace[32],expected[32],length,input_object,input_kind,input_state,input_x,input_y,input_sack;
static u8 mode;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
static void word(u16 v){byte(v);byte(v>>8);}
void Touch(u8 object){byte(1);byte(object);byte(interaction_work);byte(player_attack);byte(player_keys);word(player_attacks);}
void CollectGhost(u8 object){byte(2);byte(object);}
void InitContents(u8 slot,u8 kind,u8 seed){byte(3);byte(slot);byte(kind);byte(seed);byte(player_keys);byte(player_attack);word(player_attacks);}
u8 ReadModel(u8 bank,u16 a){
    CHECK(bank==0);byte(4);word(a);
    if(mode){CHECK(a==LEVEL_INTERACTION+(input_y>>2)*64+(input_x>>2));return input_sack;}
    u8 slot=input_object-1;
    if(a==LEVEL_OBJECT_KIND+slot)return input_kind;
    CHECK(a==LEVEL_OBJECT_STATE+slot);return input_state;
}
u8 NesReadSlow(u16 a){byte(5);word(a);CHECK(a==0x400+input_object-1);return input_kind;}
u8 ContactModel(u8 x,u8 y,u8 skip){byte(6);byte(x);byte(y);byte(skip);CHECK(x==input_x&&y==input_y&&!skip);return input_object;}
extern u8 SpiRamReadU8(u8,u16),ContactAt(u8,u8,u8);
#define NesRead(a) NesReadSlow(a)
#include "interactions-reference.inc"
extern void BumpObject(u8),CollectAt(u8,u8);
static void bump(u8 object,u8 kind,u8 flags,u8 keys){
    mode=0;input_object=object;input_kind=kind;input_state=object*71+kind;
    interaction_work=flags&1;player_attack=flags&2;player_firing=flags&4;
    player_keys=keys;player_attacks=object&1?65535:object*257U;length=0;
    BumpObjectReference(object);u8 n=length;memcpy(expected,trace,n);
    u8 work=interaction_work,attack=player_attack,fire=player_firing,result_keys=player_keys;u16 attacks=player_attacks;
    interaction_work=flags&1;player_attack=flags&2;player_firing=flags&4;
    player_keys=keys;player_attacks=object&1?65535:object*257U;length=0;
    BumpObject(object);
    CHECK(n==length&&!memcmp(trace,expected,n));
    CHECK(work==interaction_work&&attack==player_attack&&fire==player_firing&&result_keys==player_keys&&attacks==player_attacks);
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
static void collect(u8 x,u8 y,u8 object,u8 kind,u8 sack){
    mode=1;input_x=x;input_y=y;input_object=object;input_kind=kind;input_sack=sack;
    length=0;CollectAtReference(x,y);u8 n=length;memcpy(expected,trace,n);
    length=0;CollectAt(x,y);CHECK(n==length&&!memcmp(trace,expected,n));
    u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
}
int main(void){
    for(u16 object=0;object<256;++object)for(u16 kind=0;kind<256;++kind)
        bump(object,kind,(object+kind)&7,object^kind);
    for(u8 flags=0;flags<8;++flags)for(u16 keys=0;keys<256;++keys)for(u8 i=0;i<4;++i)
        bump(i*85,47,flags,keys);
    for(u16 x=0;x<256;++x)for(u16 y=0;y<256;++y)
        collect(x,y,0,0,x*13+y*7);
    for(u16 object=1;object<256;++object)for(u16 kind=0;kind<256;++kind)
        collect(object*13,kind*7,object,kind,255);
    passed=1;test_done();for(;;){}
}
