#include <stdint.h>
#include "uos_display.h"
#include "gfx/uos_gfx.h"
#include "desktop.h"

static const uint8_t desktop_pattern[8]={
    0x00,0x22,0x00,0x88,0x00,0x22,0x00,0x88
};

static void draw_menu_bar(void){
    UosRect bar={0,0,UZEOS_SCREEN_W,12};
    UosGfxFillRect(&bar,0);
    UosGfxHLine(0,11,UZEOS_SCREEN_W,1);
    UosGfxFrameRect(&(UosRect){5,2,14,10},1);
    UosGfxHLine(7,7,5,1); UosGfxVLine(7,4,4,1); UosGfxVLine(11,4,4,1);
    UosGfxDrawString(19,2,"UNOS",0);
    UosGfxDrawString(48,2,"FILE",0);
    UosGfxDrawString(82,2,"EDIT",0);
    UosGfxDrawString(116,2,"VIEW",0);
    UosGfxDrawString(150,2,"SPECIAL",0);
}

void UosDesktopDraw(void){
    UosRect desktop={0,12,UZEOS_SCREEN_W,UZEOS_SCREEN_H};
    UosGfxBegin();
    UosGfxClear(0);
    UosGfxPatternRect(&desktop,desktop_pattern);
    draw_menu_bar();
    UosGfxEnd();
}
