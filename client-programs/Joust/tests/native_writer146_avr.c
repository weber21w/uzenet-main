#include "joust7800_ram.h"
#include "joust_asm_offsets.h"
#include <string.h>
typedef char NativeMap[(JO_RAM_BYTES==988 && JOUST7800_RAM_SIZE==988)?1:-1];
u8 storage[990] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
static u8 after[990];
volatile u8 writer_result,writer_error,writer_marker,writer_zero;
volatile u32 writer_case;
volatile u16 translated;
volatile u8 translations;
extern void RefWriter(u16,u8);
/* All 16-bit inputs are defined in this fixture, including unmapped logical
 * addresses. Record exact forwarding, map to a safe byte and clobber the same
 * caller registers the production translator uses. */
u16 __attribute__((noinline)) JoustRam_Translate(u16 addr){
 translated=addr;translations++;
 __asm__ volatile("ldi r18,213\n\tldi r19,87\n\tldi r20,41\n\tldi r21,99\n\tldi r22,146\n\tldi r23,35\n\tldi r26,213\n\tldi r27,87\n\tldi r30,146\n\tldi r31,35":::"r18","r19","r20","r21","r22","r23","r26","r27","r30","r31");
 return addr%988;
}
static u8 zero(void){u8 v;__asm__ volatile("mov %0,r1":"=r"(v));return v;}
int main(void){
 for(u32 c=WRITER_FIRST;c<WRITER_FIRST+8192UL;c++){
  u16 addr;u8 value,flags;
#if WRITER_MODE == 0
  addr=c;value=c*137+(c>>8);flags=c*73+(c>>8);
#else
  static const u16 bases[5]={0xf3,0x2272,0x14a,0x233a,0x202e};
  static const u8 lengths[5]={10,25,10,25,10};
  flags=c>>8;value=c;addr=bases[WRITER_MODE-1]+((flags+value)%lengths[WRITER_MODE-1]);
#endif
  memset(storage,0x69,sizeof storage);
  u8 code=JoustPackedLocation(addr);
  u16 target=code==255?addr%988:code<8?JOUST_WAVE_FLAGS_OFFSET:JOUST_PACKED_FLAGS_OFFSET+(code&31);
  ram[target]=flags;translations=0;translated=0xa55a;
  writer_marker=1;JoustWritePackedRam(addr,value);writer_marker=2;
  writer_zero=zero();if(writer_zero){writer_error=1;goto bad;}
  u8 calls=translations;u16 forwarded=translated;
  memcpy(after,storage,sizeof storage);ram[target]=flags;translations=0;translated=0xa55a;
  writer_marker=3;RefWriter(addr,value);writer_marker=4;
  if(zero() || memcmp(after,storage,sizeof storage)){writer_error=2;goto bad;}
  if(translations!=calls || translated!=forwarded || calls!=(code==255) || forwarded!=(code==255?addr:0xa55a)){writer_error=3;goto bad;}
  for(u16 i=0;i<sizeof storage;i++)if(i!=target+1 && storage[i]!=0x69){writer_error=4;goto bad;}
  writer_case=c+1;
 }
 writer_result=0xa5;for(;;){}
bad:writer_result=0x5a;for(;;){}
}
