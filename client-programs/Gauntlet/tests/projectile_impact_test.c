#include <stdint.h>
#include <string.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
u8 s240_cache[768],other[37],player_class,player_upgrades,bomb_class,bomb_cursor;
static Monster object_record;static u8 object_kind,properties,trace[32],count;
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void record(u8 tag,u8 slot,u8 amount){trace[count++]=tag;trace[count++]=slot;trace[count++]=amount;}
u8 NesReadSlow(u16 a){return object_kind;}
#define NesRead NesReadSlow
void NesWrite(u16 a,u8 v){s240_cache[NES_CACHE_ZERO+(a==4?4:46)]=v;}
u8 ShotFlags(u8 kind){return properties;}
void Get(u8 slot,Monster *m){*m=object_record;record(0,slot,0);}
void Damage(u8 slot,Monster *m,u8 amount){record(1,slot,amount);}
void Remove(u8 slot,Monster *m){record(2,slot,0);}
void Reveal(u8 object,u8 amount){record(3,object,amount);}
void EraseObject(u8 slot){record(4,slot,0);}
void GameSound(u8 sound){record(5,sound,0);}
#define SFX_SHOT_HIT 0x17
extern u8 ProjectileImpact(u8,u8,u8,u8);
/* The C reference expects named fields at the native context offsets. */
typedef struct {u8 padding[28],character,upgrades;} Context;
#define other (*(Context *)(void *)other)
#include "../build/missing-gameplay/impact-reference.inc"
#undef other
int main(void){
    u8 expected[32],state[4];
    for(u8 kind=0;kind<76;++kind)for(u8 p=0;p<8;++p)for(u8 f=0;f<4;++f)for(u8 who=0;who<3;++who){
        object_kind=kind;properties=p;object_record=(Monster){1,2,kind<46&&kind>=18?kind:0,0,(kind+p)&1?128:17,0,0};
        player_class=kind&3;player_upgrades=kind;other[28]=p&3;other[29]=p*7;
        u8 flags=(f&1?4:0)|(f&2?16:0),amount=kind+1;
        count=0;bomb_class=93;bomb_cursor=128;s240_cache[NES_CACHE_ZERO+4]=7;s240_cache[NES_CACHE_ZERO+46]=8;
        u8 result=ProjectileImpactReference(13,amount,flags,who),n=count;
        memcpy(expected,trace,n);state[0]=bomb_class;state[1]=bomb_cursor;state[2]=s240_cache[NES_CACHE_ZERO+4];state[3]=s240_cache[NES_CACHE_ZERO+46];
        count=0;bomb_class=93;bomb_cursor=128;s240_cache[NES_CACHE_ZERO+4]=7;s240_cache[NES_CACHE_ZERO+46]=8;
        CHECK(ProjectileImpact(13,amount,flags,who)==result);
        CHECK(count==n&&!memcmp(expected,trace,n));
        CHECK(bomb_class==state[0]&&bomb_cursor==state[1]&&s240_cache[NES_CACHE_ZERO+4]==state[2]&&s240_cache[NES_CACHE_ZERO+46]==state[3]);
        ++cases;
    }
    passed=1;test_done();for(;;);
}
