#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../console_history.c"
u8 vram[86*24];
static u8 ram[65536],ready=1;
u8 SpiRamInit(void){return ready;}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(!b&&(u32)a+n<=58368);memcpy(ram+a,p,n);}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(!b&&(u32)a+n<=58368);memcpy(p,ram+a,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 c){assert(!b&&a<58368);ram[a]=c;}
static void line(unsigned n){char text[24];sprintf(text,"line %04u\n",n);for(char* p=text;*p;p++)ConsoleHistoryPut(*p);}
static void render(u8 bottom){for(u8 i=0;i<14;i++)ConsoleHistoryRender(bottom);}
int main(void){
 memset(ram,0xa5,sizeof(ram));assert(ConsoleHistoryInit());
 for(unsigned i=0;i<25;i++)line(i);
 render(18);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0012",9));
 ConsoleHistoryScroll(13,18);render(18);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0000",9));
 line(25);render(18);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0000",9));
 ConsoleHistoryLive();render(11);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0020",9));
 for(unsigned i=26;i<900;i++)line(i);
 ConsoleHistoryScroll(30000,18);render(18);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0133",9));
 ConsoleHistoryLive();render(18);assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"line 0887",9));
 for(unsigned i=58368;i<65536;i++)assert(ram[i]==0xa5);
 assert(ConsoleHistoryInit());for(unsigned i=0;i<77;i++)ConsoleHistoryPut('A');
 assert(count==2&&column==1);ConsoleHistoryPut('\r');assert(column==1);
 ready=0;assert(!ConsoleHistoryInit());
 puts("PASS: SPI history wrap, paging, live view, anchored incoming output, keyboard resize, bank bounds and unavailable RAM");
}
