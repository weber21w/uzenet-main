/* Packed actor/timer persistence; motion callers preserve kind mirrors. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
u8 s240_cache[2048];
volatile u8 passed;volatile u16 failure,cases;
static u8 kinds[256],neskinds[256],ys[256],native[8],expected_native[8];
static u8 trace[64],expected_trace[64],length,owner;
static u16 cached_y,cached_timer;
extern void Put(u8,Monster *),PutMotion(u8,Monster *);
extern void SpiRamWriteFrom(u8,u16,const u8 *,u16),SpiRamWriteU8(u8,u16,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
void BulkModel(u8 bank,u16 a,const u8 *p,u16 n){
 CHECK(bank==1&&a==(u16)(96064UL+owner*8)&&n==8);
 byte(0);byte(bank);word(a);word(n);for(u8 i=0;i<8;++i){byte(p[i]);native[i]=p[i];}
}
void ByteModel(u8 bank,u16 a,u8 value){
 byte(1);byte(bank);word(a);byte(value);byte(s240_cache[cached_y]);
 if(bank==0){CHECK(a==15808+owner);kinds[owner]=value;}
 else if(a==(u16)(97088UL+0x400+owner))neskinds[owner]=value;
 else {CHECK(a==(u16)(97088UL+0x500+owner));ys[owner]=value;}
}
static void Reference(u8 slot,Monster *m,u8 motion){
 SpiRamWriteFrom(1,(u16)(96064UL+slot*8),(const u8 *)m,8);
 if(!motion){SpiRamWriteU8(0,15808+slot,m->kind);SpiRamWriteU8(1,(u16)(97088UL+0x400+slot),m->kind);}
 u8 y=m->y*4;if(s240_cache[cached_y]!=y){s240_cache[cached_y]=y;SpiRamWriteU8(1,(u16)(97088UL+0x500+slot),y);}
 s240_cache[cached_timer]=m->kind?m->due:0;
}
static void Init(u8 slot,Monster *m,u8 seed,u8 motion){
 owner=slot;cached_y=1024+(slot&63)+((slot&64)?256:0);cached_timer=cached_y+512;
 kinds[slot]=motion?m->kind:m->kind^255;neskinds[slot]=motion?m->kind:m->kind^127;
 ys[slot]=seed*17;s240_cache[cached_y]=m->y*4^((seed&1)?0:128);s240_cache[cached_timer]=255;
 length=0;memset(native,0x5a,8);
}
int main(void){
 for(u16 slot=0;slot<256;++slot)for(u8 seed=0;seed<16;++seed)for(u8 motion=0;motion<2;++motion){
  Monster m={slot*13+seed,slot*29+seed*17,slot*17+seed*13,seed,seed*19,slot^seed,(u16)((u16)seed*4369U+slot)};
  u8 mode=motion;
#if GAUNTLET_TAS_COMPAT
  mode=0;
#endif
  Init(slot,&m,seed,mode);Reference(slot,&m,mode);
  u8 n=length,y=s240_cache[cached_y],timer=s240_cache[cached_timer],k=kinds[slot],nk=neskinds[slot],sy=ys[slot];
  memcpy(expected_native,native,8);memcpy(expected_trace,trace,n);
  Init(slot,&m,seed,mode);if(motion)PutMotion(slot,&m);else Put(slot,&m);
  CHECK(n==length&&!memcmp(trace,expected_trace,n));CHECK(!memcmp(native,expected_native,8));
  CHECK(y==s240_cache[cached_y]&&timer==s240_cache[cached_timer]&&k==kinds[slot]&&nk==neskinds[slot]&&sy==ys[slot]);++cases;
 }
 CHECK(cases==8192);passed=1;test_done();for(;;){}
}
