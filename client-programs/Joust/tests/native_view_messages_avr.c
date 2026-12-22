#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_flash.h"
volatile u8 messages_result,messages_error,messages_marker;
volatile u32 messages_case;
static u8 reference,calls[2],mode,seed;
static JoustViewFrame frame;
static u8 saved[JOUST7800_RAM_SIZE];
static struct Record {void *context;u8 x,y,tile;} trace[2][64];
static const u16 buffers[4] JOUST_FLASH={MessageLine0Buffer,MessageLine1Buffer,MessageLine2Buffer,MessageLine3Buffer};
extern void RefMessages(JoustViewFrame *),JoustView_MessageGlyphs(JoustViewFrame *);
static void sink(void *ctx,u8 x,u8 y,u8 tile){
 u8 i=calls[reference]++;if(i>=64){messages_error=1;return;}
 trace[reference][i]=(struct Record){ctx,x,y,tile};
 if(mode&2){
  frame.sink_context=(void *)(i&1?0xbeef:0xca7e);
  W8(MessageLine0Timer+3,0);W8(MessageLine0Enable+3,0);
  u16 addr=MessageLine0Buffer+((i+1)&15);W8(addr,R8(addr)^seed);
 }
 if((mode&8) && i==seed%64)frame.tile_sink=0;
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void init(u8 timer,u8 pending,u8 glyph){
 memset(&frame,0x5a,sizeof frame);frame.tile_sink=mode&16?0:sink;frame.sink_context=mode&4?0:(void *)0xbeef;
 for(u8 line=0;line<4;line++){
  W8(MessageLine0Timer+line,timer);W8(MessageLine0Enable+line,pending+line*17);
  u8 *buffer=RP(JOUST_READ_WORD(buffers,line));
  for(u8 col=0;col<16;col++)buffer[col]=mode&1?glyph+line*17+col*13:col?0:glyph;
 }
}
static u8 run(u8 timer,u8 pending,u8 glyph){
 seed=glyph;calls[0]=calls[1]=0;u8 check_ram=timer==0 && pending==0 && !(glyph&15);
 reference=0;init(timer,pending,glyph);messages_marker=1;JoustView_MessageGlyphs(&frame);messages_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)messages_error=2;
 JoustViewFrame after=frame;if(check_ram)memcpy(saved,ram,sizeof saved);
 reference=1;init(timer,pending,glyph);messages_marker=3;RefMessages(&frame);messages_marker=4;
 if(calls[0]!=calls[1] || memcmp(trace[0],trace[1],calls[0]*sizeof trace[0][0]) || memcmp(&after,&frame,sizeof frame))messages_error=3;
 if(check_ram && memcmp(saved,ram,sizeof saved))messages_error=4;
 messages_case++;return !messages_error;
}
int main(void){
 memset(ram,0xa5,JOUST7800_RAM_SIZE);
 for(u16 timer=GATE_BEGIN;timer<GATE_END;timer++)for(u16 pending=0;pending<256;pending++)if(!run(timer,pending,1))goto bad;
#if GLYPH_CASES
 for(mode=0;mode<32;mode++)for(u16 glyph=0;glyph<256;glyph++)if(!run(0,0,glyph))goto bad;
#endif
 messages_result=0xa5;for(;;){}
bad:messages_result=0x5a;for(;;){}
}
