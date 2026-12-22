#include "joust_net.h"
#include "joust_chat.h"
#if WITH_UZENET
#include "joust_frontend.h"
#include "uzebox.h"
#include <avr/pgmspace.h>
#include <string.h>
#define VISIBLE 128u
#define READY 64u
#define COUNT 31u
#define NEXT 128u
JoustChatState joust_chat __attribute__((used,externally_visible));
extern u8 JoustFrontendGlyph(u8);
extern const u8 JoustUzeboxTileBankBgRemap[] PROGMEM;
#if !defined(__AVR__) || defined(JOUST_C_CHAT_REFERENCE)
u8 JoustChat_Op(void){
 if((joust_chat.flags&(VISIBLE|READY)) || joust_chat.step==255 || !(joust_chat.stamp&64))return 0;
 u8 op=joust_chat.step==NEXT?7:(joust_chat.stamp&128)?6:0;
 if(op)joust_chat.stamp&=(u8)~64u;
 return op;
}
void JoustChat_Receive(u8 status,u8 n,const u8 *v){
 if(n==3 && (status==0 || status==128)){joust_chat.flags=joust_chat.step=0;joust_chat.stamp&=63;return;}
 if(status!=128){joust_chat.flags=0;joust_chat.step=255;return;}
 u8 count=joust_chat.flags&COUNT;
 u8 size=n-8;
 u8 offset=n>=8?v[7]:0;while(offset>=28)offset-=28;
 if(n<9 || n>22 || !v[6] || v[6]>128 || v[7]>=v[6] || size>v[6]-v[7] || (size!=14 && size!=v[6]-v[7]) || v[5] || (count!=0 && count!=14) || offset!=count){
  joust_chat.flags=31;joust_chat.step=NEXT;return;
 }
 if(!count)memset(joust_chat.data,0,21);
 for(u8 i=0;i<size && count<28;i++,count++){
  u8 c=v[8+i];if((u8)(c-'a')<26)c-=32;
  u8 g=JoustFrontendGlyph(c);if(!g && c!=' ')g=52;
  u8 bit=(count*6)&7,at=(count*6)>>3;
  joust_chat.data[at]|=g<<bit;
  if(bit>2)joust_chat.data[at+1]|=g>>(8-bit);
 }
 joust_chat.flags=count;
 joust_chat.step=NEXT;
 if(count==28 || v[7]+size==v[6]){joust_chat.flags|=READY;joust_chat.step=0;}
}
void JoustChat_Frame(void){
 u8 tick=(u8)GetVsyncCounter()&63;
 if(joust_chat.flags&READY){joust_chat.flags=(joust_chat.flags&COUNT)|VISIBLE;joust_chat.step=25;joust_chat.pad=152;}
 else{
  if(!(joust_chat.flags&VISIBLE) || ((tick-joust_chat.stamp)&63)<6)return;
  if(joust_chat.step){joust_chat.step--;joust_chat.pad-=6;}
  else{
   for(u8 i=0;i<20;i++)joust_chat.data[i]=(joust_chat.data[i]>>6)|(joust_chat.data[i+1]<<2);
   joust_chat.data[20]>>=6;
   /* VISIBLE pages always contain at least one validated glyph. */
   if(!((--joust_chat.flags)&COUNT)){joust_chat.flags=0;joust_chat.step=NEXT;}
  }
 }
 joust_chat.stamp=(joust_chat.stamp&192)|tick;
 joust_chat.first=pgm_read_byte(JoustUzeboxTileBankBgRemap+32+(joust_chat.data[0]&63));
}
#endif
#endif
