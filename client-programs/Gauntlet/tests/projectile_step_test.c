/* Ordered lobber integration and dragon-tail effects against retained C. */
#include <stdint.h>
#include <string.h>
#define PROGMEM __attribute__((__progmem__))
typedef uint8_t u8;typedef uint16_t u16;
#include "lobber-tables.h"
asm(".global lobber_velocity");
#include <avr/pgmspace.h>
u8 s240_cache[600],ram[256];
volatile u8 monster_work,passed;
volatile u16 failure,cases;
static u8 trace[96],expected[96],length,salt;
extern void LobberAdvance(u8),DragonTail(u8);
extern u8 SpiRamReadU8(u8,u16),ObjectX(u8),NesReadSlow(u16);
extern void SpiRamWriteU8(u8,u16,u8);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 ReadModel(u8 bank,u16 a){byte(1);byte(bank);word(a);return ram[(u8)(a-97088UL)];}
void WriteModel(u8 bank,u16 a,u8 v){byte(2);byte(bank);word(a);byte(v);ram[(u8)(a-97088UL)]=v;}
u8 XModel(u8 slot){byte(3);byte(slot);return slot*19+salt;}
u8 NesReadModel(u16 a){byte(4);word(a);return a*37+salt;}
void NesWriteSlow(u16 a,u8 v){byte(5);word(a);byte(v);}
void LevelMonster(u8 x,u8 y,u8 kind,u8 frame){byte(6);byte(x);byte(y);byte(kind);byte(frame);}
void QueueDraw(void){byte(7);++s240_cache[534];}
static u8 Read(u8 a){return SpiRamReadU8(1,(u16)(97088UL+a));}
static void Write(u8 a,u8 v){SpiRamWriteU8(1,(u16)(97088UL+a),v);}
static void LobberReference(u8 slot){
 u8 direction=Read(0x25+slot);
 for(u8 axis=0;axis<2;++axis){
  u8 v=pgm_read_byte(lobber_velocity+direction+axis*32),f=0x57+slot+axis*4,p=0x43+slot+axis*10;
  u16 fraction=Read(f)+(v&254);
  Write(f,fraction);Write(p,Read(p)+(fraction>>8)-(v&1));
 }
 Write(0x39+slot,Read(0x39+slot)-1);
}
static void TailReference(u8 slot){
 if(((s240_cache[534]-s240_cache[535])&15)>=10)return;
 u8 x=ObjectX(slot)>>2,y=NesReadSlow(0x500+slot)>>2;
 u8 frame=(SpiRamReadU8(1,(u16)(97088UL+0x580+slot))+1)&3;
 SpiRamWriteU8(1,(u16)(97088UL+0x580+slot),frame|16);
 NesWriteSlow(0x600+slot,22);
 LevelMonster((x-2)&63,y,72,frame);QueueDraw();
 LevelMonster(x,y,72,frame|4);QueueDraw();++monster_work;
}
static void Init(u8 slot,u8 direction,u8 seed){
 for(u16 i=0;i<256;++i)ram[i]=i*73+seed;
 ram[(u8)(0x25+slot)]=direction;
 ram[(u8)(0x57+slot)]=seed;ram[(u8)(0x5b+slot)]=seed*29;
 length=0;
}
int main(void){
 for(u8 slot=0;slot<4;++slot)for(u8 dir=0;dir<32;++dir)for(u16 seed=0;seed<256;++seed){
  Init(slot,dir,seed);LobberReference(slot);u8 n=length;memcpy(expected,trace,n);
  u8 values[5]={ram[0x57+slot],ram[0x5b+slot],ram[0x43+slot],ram[0x4d+slot],ram[0x39+slot]};
  Init(slot,dir,seed);LobberAdvance(slot);
  CHECK(n==length&&!memcmp(trace,expected,n));
  CHECK(values[0]==ram[0x57+slot]&&values[1]==ram[0x5b+slot]&&values[2]==ram[0x43+slot]&&values[3]==ram[0x4d+slot]&&values[4]==ram[0x39+slot]);++cases;
 }
 for(u16 slot=0;slot<256;++slot)for(u8 pending=0;pending<16;++pending)for(u8 seed=0;seed<4;++seed){
  salt=slot+seed*83;Init(slot,0,salt);s240_cache[534]=251;s240_cache[535]=251-pending;monster_work=255;
  TailReference(slot);u8 n=length,head=s240_cache[534],work=monster_work,v=ram[(u8)(0x80+slot)];memcpy(expected,trace,n);
  Init(slot,0,salt);s240_cache[534]=251;s240_cache[535]=251-pending;monster_work=255;
  DragonTail(slot);CHECK(n==length&&!memcmp(trace,expected,n));CHECK(head==s240_cache[534]&&work==monster_work&&v==ram[(u8)(0x80+slot)]);++cases;
 }
 CHECK(cases==49152);passed=1;test_done();for(;;){}
}
