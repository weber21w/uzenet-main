#include <stdint.h>
#include <string.h>
#include "joust7800_ram.h"
u8 ram[JOUST7800_RAM_SIZE];
extern u8 PackedRead(u8 slot,u8 field);
extern void PackedWrite(u8 slot,u8 field,u8 value);
extern u8 JoustReadScenery(u16 address);
volatile u8 packed_result,packed_error,packed_marker;
volatile uint16_t packed_case;
static const u16 bases[5]={0xf3,0x2272,0x14a,0x233a,0x202e};
static const u8 counts[5]={10,25,10,25,10},shifts[5]={0,1,2,3,5};
#define MARK(n) do{__asm__ volatile("":::"memory");packed_marker=(n);__asm__ volatile("":::"memory");}while(0)
int main(void){
 memset(ram,0xa6,sizeof ram);
 for(u16 raw=0;raw<256;raw++)for(u8 field=0;field<5;field++)for(u8 slot=0;slot<counts[field];slot++)for(u8 v=0;v<(field<3?2:3);v++){
  u8 value=v==2?255:v,mask=field<3?1:3,shift=shifts[field];
  u8 encoded=v==2?3:v,expected=(raw&~(mask<<shift))|(encoded<<shift);
  u8 *out=ram+JOUST_PACKED_FLAGS_OFFSET+slot;
  *out=raw;MARK(1);PackedWrite(slot,field,value);u8 got=PackedRead(slot,field);MARK(2);
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(*out!=expected || got!=value || zero){packed_error=1;goto fail;}
  *out=raw;MARK(3);W8Array(bases[field],slot,value);got=R8Array(bases[field],slot);MARK(4);
  if(*out!=expected || got!=value || R8(bases[field]+slot)!=value){packed_error=2;goto fail;}
  for(u8 k=0;k<25;k++)if(k!=slot && ram[JOUST_PACKED_FLAGS_OFFSET+k]!=0xa6){packed_error=3;goto fail;}
  *out=0xa6;packed_case++;
 }
 for(u16 k=0;k<sizeof ram;k++)if(ram[k]!=0xa6){packed_error=4;goto fail;}
 for(u8 seed=0;seed<16;seed++){
  for(u16 k=0;k<sizeof ram;k++)ram[k]=(u8)(k*7+seed*13);
#define CHECK_SCENERY(base,length,offset) if(base>=0x1a00u && base<0x2000u)for(u16 k=0;k<length;k++){ \
   u8 value=JoustReadScenery(base+k); \
   if(value!=ram[offset+k]){packed_error=5;goto fail;} \
  }
  JOUST_COMPACT_RAM_REGIONS(CHECK_SCENERY)
#undef CHECK_SCENERY
  for(u16 k=0;k<sizeof ram;k++)if(ram[k]!=(u8)(k*7+seed*13)){packed_error=6;goto fail;}
 }
 packed_result=0xa5;for(;;){}
fail:packed_result=0x5a;for(;;){}
}
