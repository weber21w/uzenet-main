#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui_log.h"
#include "esp_mode.h"
u8 vram[86*24];
#ifdef UNTOOL_RUNTIME_LAYOUT
u8 ui_text_shift=UI_TEXT_SHIFT;
#endif
u16 GetVsyncCounter(void){return 0;}
void WaitVsync(int n){(void)n;}
void ClearVram(void){memset(vram,' ',sizeof(vram));}
void SetRenderingParameters(u8 first,u8 lines){(void)first;(void)lines;}
static void label(const char* text,u8 row,u8 column){assert(!memcmp(vram+row*86+UI_ORIGIN_X+column,text,strlen(text)));}
int main(void){
    UiClear();label("ESP:UNKNOWN",23,55);
    UiPrint(2,23,"Controls");UiPrint(UI_TEXT_WIDTH-11,23,"20 of 20");
    EspModeSet(ESP_MODE_AT);label("ESP:AT     ",23,55);
    label("Controls",23,2);label("20 of 20",23,UI_TEXT_WIDTH-11);
    EspModeSet(ESP_MODE_TUNNEL);label("ESP:TUNNEL ",23,55);
    UiClear();label("ESP:TUNNEL ",23,55);
    UiProgressBegin();label("ESP:TUNNEL ",0,UI_PROGRESS_MODE_X);
    u8* scratch=UiProgressWorkspace();assert(scratch);memset(scratch,0xa5,1024);
    EspModeSet(ESP_MODE_ROM);label("ESP:ROM    ",0,UI_PROGRESS_MODE_X);
    UiProgressUpdateCount("Writing",2048,4096);UiProgressStats(2048,4096);
    label("ESP:ROM    ",0,UI_PROGRESS_MODE_X);
    for(unsigned n=0;n<1024;n++)assert(scratch[n]==0xa5);
    UiProgressEnd();label("ESP:ROM    ",23,55);
    for(u8 x=UI_PROGRESS_MODE_X;x<UI_TEXT_WIDTH;x++)assert(vram[UI_ORIGIN_X+x]==' ');
    EspModeSet(255);label("ESP:UNKNOWN",23,55);
    UiClear();UiPrint(6,5,"Selected item");UiSelection(5,1);
    label(">",5,4);label("<",5,UI_SELECTION_RIGHT);label("Selected item",5,6);
    /* Either marker remains useful if one display edge is clipped. */
    for(unsigned col=0;col<3;col++)vram[5*86+col]='?';
    label(">",5,4);label("<",5,UI_SELECTION_RIGHT);
    UiSelection(5,0);label(" ",5,4);label(" ",5,UI_SELECTION_RIGHT);label("Selected item",5,6);
    UiClear();UiPrint(0,7,"First");label("First",7,0);
    for(u8 i=0;i<UI_ORIGIN_X;i++)assert(vram[7*86+i]==' ');
    UiPrint(UI_TEXT_WIDTH-2,7,"ABCDE");label("AB",7,UI_TEXT_WIDTH-2);
    for(u8 i=UI_ORIGIN_X+UI_TEXT_WIDTH;i<86;i++)assert(vram[7*86+i]==' ');
    for(u8 i=0;i<86;i++)assert(vram[8*86+i]==' ');
#ifdef UNTOOL_RUNTIME_LAYOUT
    for(u8 shift=0;shift<=6;shift++){
        ui_text_shift=shift;UiClear();UiPrint(0,7,"EDGE");label("EDGE",7,0);
        UiPrint(UI_TEXT_WIDTH-2,8,"ABCDE");label("AB",8,UI_TEXT_WIDTH-2);
        for(u8 i=UI_ORIGIN_X+UI_TEXT_WIDTH;i<86;i++)assert(vram[8*86+i]==' ');
    }
#endif
    UiClear();UiFrame_P(PSTR(" A deliberately very long window title that must be clipped before the right border even on an overscanned screen "),21);
    label("+",1,0);label("+",1,UI_TEXT_WIDTH-2);label("|",10,0);label("|",10,UI_TEXT_WIDTH-2);
    label("+",21,UI_TEXT_WIDTH-2);
    UiLogClear_P(PSTR("Framed log"));
    for(unsigned row=0;row<40;row++)UiLogAdd_P(PSTR("Long log line must not overwrite the vertical frame even when longer than a calibrated viewport can display ................................"));
    for(u8 row=4;row<20;row++){label("|",row,0);label("|",row,UI_TEXT_WIDTH-2);}
    puts("PASS: framed dialog bounds and clipped title");
    puts("PASS: shared configurable inset preserves both edges and clips within a row");
    puts("PASS: SCART-safe dual markers preserve text and survive edge cropping");
    puts("PASS: mode footer, progress status, controls/counter spacing and scratch isolation");
}
