#include "../nes-cache.h"
/* Ordered effects of the retained C rules, independent of the assembly's
 * register allocation. Mock adapters retain each helper's private ABI. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 s240_cache[2048],nes_cache_prefix;
volatile u16 player_px,player_py;
volatile u8 player_x;
static u8 trace[96],expected_trace[96],length,salt;
volatile u8 passed;
volatile u16 failure,cases;
extern void PlayerRelink(u8),ObjectFree(u8,u8),NesCache(u8);
extern u8 SpiReadByte1(u16);
extern void ObjectUnlink(u8,u8),NesWriteSlow(u16,u8);
extern void SpiRamWriteU8(u8,u16,u8),SpiRamReadInto(u8,u16,u8 *,u16),SpiRamWriteFrom(u8,u16,const u8 *,u16);
extern void NesCachePair(u16,u8 *,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 SpiReadByte1(u16 a){byte(0);word(a);u8 v=a*13+salt;byte(v);return v;}
void UnlinkModel(u8 slot,u8 x){byte(1);byte(slot);byte(x);s240_cache[525+NES_CACHE_LINKS]^=slot+x;}
void WriteModel(u16 a,u8 value){byte(2);word(a);byte(value);byte(s240_cache[525+NES_CACHE_LINKS]);}
void SpiRamWriteU8(u8 bank,u16 a,u8 value){byte(3);byte(bank);word(a);byte(value);}
void ObjectInsert(u8 slot,u8 x){byte(4);byte(slot);byte(x);}
void QueueDraw(void){byte(5);byte(s240_cache[525+NES_CACHE_LINKS]);}
void ReadModel(u8 bank,u16 a,u8 *p,u16 n){byte(6);byte(bank);word(a);word(p-s240_cache);word(n);}
void BulkWriteModel(u8 bank,u16 a,const u8 *p,u16 n){byte(7);byte(bank);word(a);word(p-s240_cache);word(n);}
void PairModel(u16 a,u8 *p,u8 load){byte(8);word(a);word(p-s240_cache);byte(load!=0);}
static void PlayerRelinkReference(u8 who){
    ObjectUnlink(who,SpiReadByte1((u16)(97088UL+0x480+who))>>2);
    SpiRamWriteU8(1,(u16)(97088UL+0x480+who),player_px>>1);
    NesWriteSlow(0x500+who,player_py>>1);ObjectInsert(who,player_x);
}
static void ObjectFreeReference(u8 slot,u8 x){
    ObjectUnlink(slot,x);
    NesWriteSlow(0x380+slot,s240_cache[525+NES_CACHE_LINKS]);s240_cache[525+NES_CACHE_LINKS]=slot;
    NesWriteSlow(0x400+slot,0);QueueDraw();
}
static void Transfer(u16 a,u8 *p,u8 n,u8 load){
    if(load)SpiRamReadInto(1,(u16)(97088UL+a),p,n);
    else SpiRamWriteFrom(1,(u16)(97088UL+a),p,n);
}
static void NesCacheReference(u8 load){
    u8 *scratch=s240_cache+NES_CACHE_LINKS+512;
    Transfer(0,scratch,8,load);Transfer(0x60,scratch+8,40,load);
    if(load){
        Transfer(0xc0,scratch+48,8,1);Transfer(0x100,s240_cache+NES_CACHE_LINKS+768,32,1);
        NesCachePair((u16)(97088UL+0x380),s240_cache+NES_CACHE_LINKS,1);
        NesCachePair((u16)(97088UL+0x500),s240_cache+NES_CACHE_LINKS+1024,1);
    }
    NesCachePair((u16)(97088UL+0x600),s240_cache+NES_CACHE_LINKS+1536,load);
}
int main(void){
    const u16 words[16]={0,1,2,254,255,256,257,511,512,513,1023,32767,32768,65533,65534,65535};
    for(u16 owner=0;owner<256;++owner)for(u8 seed=0;seed<16;++seed){
        salt=owner^seed;u8 x=seed*17,head=salt*29;
        s240_cache[525+NES_CACHE_LINKS]=head;length=0;ObjectFreeReference(owner,x);
        u8 n=length,expected_head=s240_cache[525+NES_CACHE_LINKS];memcpy(expected_trace,trace,n);
        s240_cache[525+NES_CACHE_LINKS]=head;length=0;ObjectFree(owner,x);
        CHECK(length==n&&!memcmp(trace,expected_trace,n)&&s240_cache[525+NES_CACHE_LINKS]==expected_head);++cases;
        player_px=words[seed]+owner*257;player_py=words[(seed+5)&15]^(owner*173);player_x=salt;
        s240_cache[525+NES_CACHE_LINKS]=head;length=0;PlayerRelinkReference(owner);
        n=length;expected_head=s240_cache[525+NES_CACHE_LINKS];memcpy(expected_trace,trace,n);
        s240_cache[525+NES_CACHE_LINKS]=head;length=0;PlayerRelink(owner);
        CHECK(length==n&&!memcmp(trace,expected_trace,n)&&s240_cache[525+NES_CACHE_LINKS]==expected_head);++cases;
    }
    for(u16 load=0;load<256;++load){
        length=0;NesCacheReference(load);u8 n=length;memcpy(expected_trace,trace,n);
        length=0;nes_cache_prefix=64;NesCache(load);CHECK(length==n&&!memcmp(trace,expected_trace,n));++cases;
    }
    CHECK(cases==8448);passed=1;test_done();for(;;){}
}
