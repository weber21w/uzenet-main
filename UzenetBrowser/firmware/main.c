/* GPL-3.0-or-later. Mode 748 server-assisted Uzebox browser. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "display.h"
#include "protocol.h"
#include "link.h"
#include "assets.h"
#include "release.h"
#include "status.h"
#include "input.h"
#ifndef BROWSER_TEST
#define BROWSER_TEST 0
#endif
UZENET_ROM_IDENTITY_DEFINE(browser_release_identity, "UZWEB001", UZENET_BROWSER_BUILD);
volatile uint32_t browser_frame_count;
volatile uint8_t browser_boot_ready,browser_asset_loaded;
#if BROWSER_TEST
volatile uint8_t browser_test_input[80],browser_test_length;
volatile uint8_t browser_test_pending,browser_test_result;
#endif
static uint16_t previous_buttons;
static uint16_t previous_pointer=0xffff;
static uint8_t previous_mouse;
static uint16_t mouse_x;
static uint8_t mouse_y,mouse_present;
static uint8_t keyboard,picked='a',repeat_frames;
static uint8_t footer[64];
static BrowserLinkStatus displayed_status;
static uint8_t local_status;
static const uint8_t palette[8]={0,255,7,56,192,63,248,199};
static void text(uint8_t row,const char *s) {
    uint8_t line[64],n=0;
    while(n<64 && s[n]){line[n]=(uint8_t)s[n];++n;}
    while(n<64)line[n++]=' ';
    BrowserDisplayText(row,0,0,64,line);
}
static void demo_image(void) {
    uint8_t y,g,p[72];
    BrowserDisplayPalette(palette);
    for(y=0;y<64;y++) {
        for(g=0;g<24;g++) {
            uint8_t a=(g/3u+y/16u)&7u;
            /* Native 3bpp group: 60006111 62227333 74447555. */
            p[g*3]=((a>>2)<<7)|(a<<4)|(((a>>1)&1)<<3)|a;
            p[g*3+1]=((a&1)<<7)|(a<<4)|((a>>2)<<3)|a;
            p[g*3+2]=((a&2)<<6)|(a<<4)|((a&1)<<3)|a;
        }
        BrowserDisplayImage(y,0,64,p);BrowserDisplayImage(y,64,8,p+64);
    }
    for(y=0;y<8;y++)BrowserDisplayRowMode(y,5);
}
static void welcome(void) {
    BrowserDisplayClear();
#if !BROWSER_TEST
    browser_asset_loaded=BrowserAssetsLoad();
#endif
    if(!browser_asset_loaded)demo_image();
    text(9,"UZENET BROWSER   /   MIXED DISPLAY PREVIEW");
    text(11,"64 columns of locally rendered text and 8-color pictures.");
    text(13,"Connecting to your provisioned Uzenet service...");
    text(15,"D-pad up/down: scroll       Left/right: select link");
    text(16,"A: open     B: back         L/R: previous/next page");
    text(17,"X: URL      Y: picture      START: reload");
    text(18,"SELECT: keyboard   Arrows: choose   A: type");
    text(19,"Keyboard: B deletes, START saves/opens, X cancels.");
    text(22,"One cartridge: UZEBROWS.UZE, including its asset payload.");
    text(24,"ABCDEFGHIJKLMNOPQRSTUVWXYZ  abcdefghijklmnopqrstuvwxyz");
    text(25,"0123456789  !?@#$%&*()[]{}  https://example.com/");
}
static void keyboard_draw(void) {
    uint8_t line[64],i;
    const char *s="KEYBOARD  Arrows: choose  A: type  B: delete  START: save/go  [ ]";
    for(i=0;i<64;i++)line[i]=' ';
    for(i=0;s[i] && i<64;i++)line[i]=(uint8_t)s[i];
    line[60]=picked;
    BrowserDisplayRowMode(27,7);BrowserDisplayText(27,0,1,64,line);
}
void BrowserCommandApplied(const uint8_t *p,uint8_t n) {
    uint8_t i;(void)n;
    if(p[0]==BROWSER_CLEAR)for(i=0;i<64;i++)footer[i]=' ';
    else if(p[0]==BROWSER_TEXT && p[1]==27)
        for(i=0;i<p[4];i++)footer[p[2]+i]=p[5+i];
}
static void keyboard_close(void) {
    keyboard=0;
    BrowserDisplayRowMode(27,7);BrowserDisplayText(27,0,0,64,footer);
}
static void connection_status(void) {
    BrowserLinkStatus status,key;
    uint8_t line[64];
    if(BrowserLinkOnline()) {
        if(local_status) {
            local_status=0;
            if(keyboard)keyboard_draw();
            else {BrowserDisplayRowMode(27,7);BrowserDisplayText(27,0,0,64,footer);}
        }
        return;
    }
    keyboard=0;
    BrowserLinkGetStatus(&status);key=status;
    /* Update countdown text once per displayed second, not every video field. */
    key.retry_frames=(key.retry_frames+59u)/60u;
    if(local_status && key.stage==displayed_status.stage &&
       key.failure==displayed_status.failure && key.error==displayed_status.error &&
       key.attempt==displayed_status.attempt && key.retry_frames==displayed_status.retry_frames)return;
    displayed_status=key;local_status=1;
    BrowserStatusFormat(&status,line);
    BrowserDisplayRowMode(27,7);BrowserDisplayText(27,0,0,64,line);
}
static void input(void) {
    BrowserInput sample;BrowserInputRead(&sample);
    mouse_x=sample.x;mouse_y=sample.y;mouse_present=sample.mouse;
    uint16_t buttons=sample.buttons,pressed=buttons&~previous_buttons;
    uint16_t arrows=buttons&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT),act=pressed;
    if(arrows && buttons==previous_buttons) {
        if(++repeat_frames>=24 && !(repeat_frames&3))act|=arrows;
    }else repeat_frames=0;
    previous_buttons=buttons;
    if(!BrowserLinkOnline()) {
        BrowserInputKeyConsumed();previous_mouse=sample.mouse_buttons;
        keyboard=repeat_frames=0;
        if((pressed&BTN_START) && browser_link_state==LINK_FAILED)BrowserLinkInit();
        return;
    }
    if(sample.key && BrowserLinkEvent(BROWSER_KEY,sample.key))BrowserInputKeyConsumed();
    if(sample.mouse){
        uint16_t cell=((uint16_t)(sample.y/8u)<<6)|(sample.x/6u);
        uint8_t clicked=sample.mouse_buttons&~previous_mouse;
        if(clicked&2){if(BrowserLinkEvent(BROWSER_BACK,0))previous_mouse|=2;}
        if(clicked&1){if(BrowserLinkEvent(BROWSER_CLICK,cell)){previous_mouse|=1;previous_pointer=cell;}}
        else if(cell!=previous_pointer && BrowserLinkEvent(BROWSER_POINTER,cell))previous_pointer=cell;
        previous_mouse&=sample.mouse_buttons;
    }else previous_mouse=0;
    if(!act)return;
    if(pressed&BTN_SELECT){
        if(keyboard)keyboard_close();else {keyboard=1;keyboard_draw();}
        return;
    }
    if(keyboard) {
        if(act&BTN_LEFT)picked=picked>32?picked-1:126;
        if(act&BTN_RIGHT)picked=picked<126?picked+1:32;
        if(act&BTN_UP)picked=(uint8_t)(32+(picked-32+87)%95);
        if(act&BTN_DOWN)picked=(uint8_t)(32+(picked-32+8)%95);
        if(pressed&BTN_A)BrowserLinkEvent(BROWSER_TYPE,picked);
        if(pressed&BTN_B)BrowserLinkEvent(BROWSER_BACKSPACE,0);
        if(pressed&BTN_START){BrowserLinkEvent(BROWSER_SUBMIT,0);keyboard_close();}
        if(pressed&BTN_X){BrowserLinkEvent(BROWSER_BACK,0);keyboard_close();}
        if(keyboard)keyboard_draw();
        return;
    }
    if(act&BTN_UP)BrowserLinkEvent(BROWSER_UP,0);
    if(act&BTN_DOWN)BrowserLinkEvent(BROWSER_DOWN,0);
    if(act&BTN_LEFT)BrowserLinkEvent(BROWSER_PREV,0);
    if(act&BTN_RIGHT)BrowserLinkEvent(BROWSER_NEXT,0);
    if(pressed&BTN_A)BrowserLinkEvent(BROWSER_ACTIVATE,0);
    if(pressed&BTN_B)BrowserLinkEvent(BROWSER_BACK,0);
    if(pressed&BTN_SL)BrowserLinkEvent(BROWSER_PAGE_UP,0);
    if(pressed&BTN_SR)BrowserLinkEvent(BROWSER_PAGE_DOWN,0);
    if(pressed&BTN_X){BrowserLinkEvent(BROWSER_URL,0);keyboard=1;keyboard_draw();}
    if(pressed&BTN_Y)BrowserLinkEvent(BROWSER_TOGGLE_IMAGE,0);
    if(pressed&BTN_START)BrowserLinkEvent(BROWSER_RELOAD,0);
}
int main(void) {
    uint8_t i;
    UZENET_ROM_IDENTITY_KEEP(browser_release_identity);
    for(i=0;i<64;i++)footer[i]=' ';
    DDRC=0xff;PORTC=0;
    GPIOR0=0;
    BrowserDisplayInit();
    if(!BrowserDisplayReady()) {m74_discol=7;for(;;){}}
    welcome();BrowserDisplayEnable(1);browser_boot_ready=1;
#if !BROWSER_TEST
    BrowserInputInit();
    BrowserLinkInit();
#endif
    /* Stable emulator handoff signal; no controller topology changes while
     * the resident SD bootloader is still deciding which cartridge to start. */
    GPIOR0=0xb3;
    for(;;) {
#if BROWSER_TEST
        if(browser_test_pending) {
            browser_test_result=BrowserApplyCommand((const uint8_t *)browser_test_input,browser_test_length)?1:2;
            browser_test_pending=0;
        }
#else
        uint16_t applied=browser_protocol.applied;
        BrowserLinkPump();
        if(keyboard && applied!=browser_protocol.applied)keyboard_draw();
#endif
        if(GetVsyncFlag()) {
            ClearVsyncFlag();++browser_frame_count;
#if !BROWSER_TEST
            input();BrowserLinkFrame();connection_status();
            BrowserDisplayCursor(mouse_x,mouse_y,mouse_present && BrowserLinkOnline());
#endif
        }
    }
}
