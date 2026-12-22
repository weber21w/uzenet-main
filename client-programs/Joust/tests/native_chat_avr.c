#include "joust_chat.h"
#include <string.h>
#include <avr/pgmspace.h>
u8 joust_frontend_mode;
static u8 tick;
u16 GetVsyncCounter(void){return tick;}
const u8 JoustUzeboxTileBankBgRemap[96] PROGMEM __attribute__((aligned(256)))={
 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,
 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,
 64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95};
volatile u8 chat_result,chat_error;
volatile u32 chat_cases;
static u8 reply[24],before[26],actual[26];
extern void RefReceive(u8,u8,const u8*);
extern u8 RefGlyph(u8),JoustFrontendGlyph(u8);
extern void RefFrame(void);
extern u8 RefOp(void);
static void check(u8 status,u8 n){
 memcpy(before,&joust_chat,26);
 JoustChat_Receive(status,n,reply);
 memcpy(actual,&joust_chat,26);
 memcpy(&joust_chat,before,26);
 RefReceive(status,n,reply);
 if(memcmp(actual,&joust_chat,26)){chat_error=1;chat_result=0x5a;for(;;){}}
 chat_cases++;
}
int main(void){
 for(u16 c=0;c<256;c++)if(JoustFrontendGlyph(c)!=RefGlyph(c)){chat_error=2;chat_result=0x5a;for(;;){}}
 for(u8 i=0;i<24;i++)reply[i]=i*29+97;
 for(u16 status=0;status<256;status++)for(u16 flags=0;flags<256;flags++){
  memset(&joust_chat,0xa6,26);joust_chat.flags=flags;
  reply[5]=(flags&32)?1:0;reply[6]=28;reply[7]=(flags&64)?14:0;
  check(status,flags%24);
 }
 for(u16 total=1;total<=128;total++)for(u8 offset=0;offset<128;offset++)for(u8 half=0;half<2;half++){
  memset(&joust_chat,0x59,26);joust_chat.flags=half*14;
  reply[5]=0;reply[6]=total;reply[7]=offset;
  check(128,22);
 }
 for(u16 c=0;c<256;c++)for(u8 size=1;size<=14;size++)for(u8 half=0;half<2;half++){
  memset(&joust_chat,0x69,26);joust_chat.flags=half*14;
  reply[5]=0;reply[6]=half*14+size;reply[7]=half*14;
  memset(reply+8,c,14);check(128,size+8);
 }
 for(u16 flags=0;flags<256;flags++)for(u16 stamp=0;stamp<256;stamp++)for(u8 variant=0;variant<2;variant++){
  for(u8 i=0;i<26;i++)((u8*)&joust_chat)[i]=i*37+flags;
  joust_frontend_mode=(stamp&8)?2+(stamp&1):stamp&7;
  joust_chat.flags=flags;joust_chat.stamp=stamp;
  joust_chat.step=variant?0:flags;tick=stamp*19;
  memcpy(before,&joust_chat,26);JoustChat_Frame();memcpy(actual,&joust_chat,26);
  memcpy(&joust_chat,before,26);RefFrame();
  if(memcmp(actual,&joust_chat,26)){chat_error=3;chat_result=0x5a;for(;;){}}
  memcpy(before,&joust_chat,26);u8 result=JoustChat_Op();memcpy(actual,&joust_chat,26);
  memcpy(&joust_chat,before,26);
  if(result!=RefOp() || memcmp(actual,&joust_chat,26)){chat_error=4;chat_result=0x5a;for(;;){}}
  chat_cases++;
 }
 /* A full 128-byte message crosses five local pages. Firmware keeps unread
  * bytes; NEXT only advances after each page has completely scrolled away. */
 memset(&joust_chat,0,26);joust_chat.stamp=192;joust_frontend_mode=2;
 u8 offset=0,pages=0;
 if(JoustChat_Op()!=6 || JoustChat_Op()!=0)goto protocol_error;
 while(offset<128){
  u8 start=offset;
  do{
   u8 size=128-offset;if(size>14)size=14;
   reply[5]=0;reply[6]=128;reply[7]=offset;
   for(u8 i=0;i<size;i++)reply[8+i]='a'+(offset+i)%26;
   JoustChat_Receive(128,size+8,reply);offset+=size;
   if(joust_chat.flags&64)break;
   joust_chat.stamp|=64;
   if(JoustChat_Op()!=7 || JoustChat_Op()!=0)goto protocol_error;
  }while(offset<128);
  if(!(joust_chat.flags&64))goto protocol_error;
  JoustChat_Frame();
  while(joust_chat.step){tick+=6;JoustChat_Frame();}
  for(u8 i=start;i<offset;i++){
   if(!(joust_chat.flags&128) || (joust_chat.data[0]&63)!=23+i%26)goto protocol_error;
   joust_chat.stamp|=64;if(JoustChat_Op()!=0)goto protocol_error;
   tick+=6;JoustChat_Frame();
  }
  if(joust_chat.flags || joust_chat.step!=128)goto protocol_error;
  joust_chat.stamp|=64;
  if(JoustChat_Op()!=7 || JoustChat_Op()!=0)goto protocol_error;
  pages++;
 }
 if(pages!=5)goto protocol_error;
 JoustChat_Receive(0,3,reply);
 joust_chat.stamp|=64;
 if(joust_chat.flags || joust_chat.step || JoustChat_Op())goto protocol_error;
 chat_result=0xa5;for(;;){}
protocol_error:
 chat_error=5;chat_result=0x5a;for(;;){}
}
