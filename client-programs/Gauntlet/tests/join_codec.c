/* Production container and baseline relocation, with a bounded 128K SPI model. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "snapshot.h"
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define NET_BASE 16384U
#define NET_STREAM 46976UL
#define NET_STATE_MAX 32528U
#define memcpy_P memcpy
static u8 ram[131072],original[30592],wanted[30592],s240_workspace[2047];
static volatile u8 s240_busy;
static u8 gauntlet_level=10;
static u16 gauntlet_asset_crc=0x1234,gn_size,gn_crc;
static const char state_magic[]="GND3";
static u32 StateAddress(u16 at){return GnSnapshotAddress((at-16)/128)+(at-16)%128;}
static void SpiRamReadInto(u8 bank,u16 address,void *dst,u16 size){
 u32 a=((u32)bank<<16)|address;assert(a+size<=sizeof ram);memcpy(dst,ram+a,size);
}
static void SpiRamWriteFrom(u8 bank,u16 address,const void *src,u16 size){
 u32 a=((u32)bank<<16)|address;assert(a+size<=sizeof ram);memcpy(ram+a,src,size);
}
static u16 BlockCrc(u16 crc,const void *data,u16 n){
 const u8 *p=data;while(n--){crc^=*p++;for(u8 b=0;b<8;b++)crc=(crc>>1)^((crc&1)?0xa001:0);}return crc;
}
static u8 LinkBaseline(void){
 memset(ram+NET_BASE,0xcc,43905);
 for(unsigned block=0;block<237;block++){
  u16 a=(u16)StateAddress(block*128+16)+(block<93?16384U:17600U);
  memcpy(ram+a,original+block*128,128);
 }return 1;
}
#include "../network/join-codec.inc"
static void live(const u8 *state){for(unsigned b=0;b<239;b++)memcpy(ram+GnSnapshotAddress(b),state+b*128,128);}
static void compare(const u8 *state){for(unsigned b=0;b<239;b++)assert(!memcmp(ram+GnSnapshotAddress(b),state+b*128,128));}
static void test(const char *name){
 memset(ram,0xa5,sizeof ram);live(wanted);
 assert(JoinBaseline());compare(wanted);assert(!memcmp(ram+NET_BASE,original,sizeof original));
 gn_size=JoinCodec(0);assert(gn_size>=32&&gn_size<=NET_STATE_MAX&&!(gn_size&15));
 assert(!memcmp(ram+NET_STREAM,state_magic,4));
 assert((ram[NET_STREAM+7]|ram[NET_STREAM+8]<<8)==gn_size);
 gn_crc=ram[NET_STREAM+9]|ram[NET_STREAM+10]<<8;
 memset(s240_workspace,0,1024);live(original);
 assert(JoinCodec(1));compare(wanted);
 gn_crc^=1;assert(!JoinCodec(1));gn_crc^=1;
 printf("%s: %u bytes, exact 30592-byte restoration\n",name,gn_size);
}
int main(int argc,char **argv){
 if(argc==3){FILE *b=fopen(argv[1],"rb"),*s=fopen(argv[2],"rb");assert(b&&s);
  assert(fread(original,1,sizeof original,b)==sizeof original);assert(fread(wanted,1,sizeof wanted,s)==sizeof wanted);
  fclose(b);fclose(s);test(argv[2]);return 0;}
 memset(original,0,sizeof original);memset(wanted,0,sizeof wanted);test("unchanged");
 memset(wanted,0xa5,sizeof wanted);test("dense, across 64K bank boundary");assert(gn_size==NET_STATE_MAX);
 for(unsigned i=0;i<sizeof wanted;i++)wanted[i]=(i&1)?0:0x7e;
 test("alternating bytes");
 /* Out of order, invalid payload, premature sentinel, bad checksum and length. */
 const u8 malformed[][5]={{1,1,127,0,255},{0,128,0,0,255},{0,127,255,0,255},{255,0,0,0,0},{239,0,0,0,255}};
 gn_size=32;gn_crc=0;
 for(unsigned i=0;i<sizeof malformed/sizeof *malformed;i++){
  memcpy(ram+NET_STREAM+16,malformed[i],5);assert(!JoinCodec(1));
 }
 puts("PASS: baseline relocation preserves live state; malformed containers rejected");return 0;
}
