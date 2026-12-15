#include "serial_dump.h"
#include "console_history.h"
#include "spiram.h"
#include "ui_layout.h"
#include <string.h>
/* Bank 0 is scratch while the terminal owns the ROM. Bank 1's tool-return
 * marker and saved configuration must remain intact. */
#define WIDTH 76u
#define LINES 768u
static u16 head,count,back;
static u8 column,row;
extern u8 vram[];
static u16 address(u16 line){return line*WIDTH;}
static void clear_line(void){
    char spaces[WIDTH];memset(spaces,' ',sizeof(spaces));
    SpiRamWriteFrom(0,address(head),spaces,sizeof(spaces));
}
u8 ConsoleHistoryInit(void){
    head=back=column=row=0;count=1;
    if(!SerialDumpRamInit())return 0;
    clear_line();return 1;
}
void ConsoleHistoryLive(void){back=0;}
void ConsoleHistoryPut(u8 c){
    if(c=='\r')return;
    if(c=='\n' || column==WIDTH){
        head=(head+1)%LINES;if(count<LINES)count++;
        if(back && back<count-1)back++;
        column=0;clear_line();
    }
    if(c!='\n')SpiRamWriteU8(0,address(head)+column++,c>=32&&c<=126?c:'.');
}
void ConsoleHistoryScroll(s16 lines,u8 bottom){
    u16 rows=bottom-4,max=count>rows?count-rows:0;
    s32 next=(s32)back+lines;
    back=next<0?0:next>max?max:(u16)next;
}
void ConsoleHistoryRender(u8 bottom){
    char text[WIDTH];u8 rows=bottom-4;
    ConsoleHistoryScroll(0,bottom);
    if(row>=rows)row=0;
    u16 visible=count-back,shown=visible>rows?rows:visible;
    if(row<shown){
        u16 line=(head+LINES-back-shown+1+row)%LINES;
        SpiRamReadInto(0,address(line),text,WIDTH);
    }else memset(text,' ',WIDTH);
    memcpy(vram+(u16)(row+4)*SCREEN_TILES_H+UI_ORIGIN_X+2,text,WIDTH);
    row++;
    /* The same marker remains visible with the virtual keyboard open. */
    const char* state=back?"HISTORY":"LIVE   ";
    memcpy(vram+3*SCREEN_TILES_H+UI_ORIGIN_X+2,state,7);
}
