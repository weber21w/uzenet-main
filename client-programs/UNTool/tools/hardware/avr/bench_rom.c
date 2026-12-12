/* Bench-only RAM loader extensions. Production ESP ROM API stays unchanged. */
#include "../../../esp_rom.c"
#include "bench_rom.h"
#include "bench_stub.h"
#include <string.h>
u8 BenchReadPacket(u8 *buffer,u16 bytes){
 u16 n=0;
 return read_slip(buffer,bytes+1,&n,600)&&n==bytes;
}
u8 BenchStubStart(u8 *buffer){
 const u8 *segments[2]={bench_stub_text,bench_stub_data};
 const u32 addresses[2]={BENCH_STUB_TEXT_START,BENCH_STUB_DATA_START};
 const u16 sizes[2]={sizeof(bench_stub_text),sizeof(bench_stub_data)};
 for(u8 i=0;i<2;i++){
  u8 args[16];u16 size=sizes[i];
  wr32(args,size);wr32(args+4,(size+511u)/512u);wr32(args+8,512);wr32(args+12,addresses[i]);
  send_cmd(5,args,16,0);if(!wait_reply(5,120,0))return 0;
  for(u16 offset=0,seq=0;offset<size;offset+=512,seq++){
   u16 n=size-offset>512?512:size-offset;memcpy_P(buffer,segments[i]+offset,n);
   wr32(args,n);wr32(args+4,seq);wr32(args+8,0);wr32(args+12,0);
   send_cmd_parts(7,args,16,buffer,n,checksum(buffer,n));if(!wait_reply(7,120,0))return 0;
  }
 }
 u8 args[8];wr32(args,0);wr32(args+4,BENCH_STUB_ENTRY);send_cmd(6,args,8,0);
 /* ROM's MEM_END acknowledgement can be truncated. The stub's framed OHAI
  * handshake proves execution and replaces that unreliable acknowledgement. */
 u16 n;for(u8 i=0;i<5;i++){
  if(!read_slip(buffer,32,&n,120))return 0;
  if(n==4&&!memcmp_P(buffer,PSTR("OHAI"),4))return 1;
 }
 return 0;
}
u8 BenchReadStart(u32 address,u32 bytes){
 u8 args[16];wr32(args,address);wr32(args+4,bytes);wr32(args+8,128);wr32(args+12,128);
 send_cmd(0xd2,args,16,0);return wait_reply(0xd2,120,0);
}
void BenchReadAck(u32 bytes){
 EspUartPut(SLIP_END);for(u8 i=0;i<4;i++){slip_byte((u8)bytes);bytes>>=8;}EspUartPut(SLIP_END);
}
u8 BenchFlashDigest(u32 address,u32 bytes,u8 digest[16]){
 u8 args[16]={0},reply[48];u16 n;wr32(args,address);wr32(args+4,bytes);
 send_cmd(0x13,args,16,0);
 if(!read_slip(reply,sizeof(reply),&n,3600)||n!=26||reply[0]!=1||reply[1]!=0x13||!reply_status_ok(reply,n))return 0;
 memcpy(digest,reply+8,16);return 1;
}

/* Full-chip ROM erases can exceed production's small-image timeout.
 * Espressif's esptool allows 30 s/MiB, bounded at 240 s per command. */
u8 BenchFlashBeginLong(u32 address,u32 bytes){
 u8 args[16];wr32(args,EspRomEraseSize(address,bytes));
 wr32(args+4,(bytes+1023UL)/1024UL);wr32(args+8,1024);wr32(args+12,address);
 EspUartFlushRx();send_cmd(ESP_FLASH_BEGIN,args,16,0);
 return wait_reply(ESP_FLASH_BEGIN,14400,0);
}
