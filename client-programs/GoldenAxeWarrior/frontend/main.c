/* Disposable BL5 front ends. The title, story and game share one SD bundle,
 * but occupy application flash one at a time, following the Zelda3 design. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "storage/music.h"
#include "audio/game_audio.h"
#include "game/save.h"
#ifdef GAW_STORY
#include "default/.build/story_assets.h"
#else
#include "default/.build/title_assets.h"
#endif
volatile uint8_t front_screen,front_line,front_mode,front_menu,front_error,front_ready,front_has_save;
/* Published between fields; the raster reads only this atomic byte. */
volatile uint8_t front_fine;
volatile uint16_t front_scroll;
static uint8_t picture;
static volatile uint8_t action_count[4];
static void capture_actions(void){
    static uint16_t previous;
    uint16_t pad=ReadJoypad(0),pressed=pad&~previous;previous=pad;
    if(pressed&BTN_A)++action_count[0];
    if(pressed&BTN_B)++action_count[1];
    if(pressed&BTN_START)++action_count[2];
    if(pressed&BTN_SELECT)++action_count[3];
}
static void fade_out(void){
    /* A queued skip can arrive during fade-in. Finish that ramp rather than
     * jumping straight to the brightest level when reversing direction. */
    for(uint8_t i=0;i<24&&DDRC!=255;i++){WaitVsync(1);game_audio_update(0,music_status!=MUSIC_READY);}
    FadeOut(1,false);
    /* Twelve native DAC levels, two fields each. Keep PSG commands advancing
     * while VSYNC applies the fade, and retain action edges in the callback. */
    for(uint8_t i=0;i<24;i++){WaitVsync(1);game_audio_update(0,music_status!=MUSIC_READY);}
}
#ifndef GAW_STORY
static uint8_t blink;
#endif
#ifdef GAW_STORY
static const uint8_t *tiles(uint8_t n){
    if(!n)return front_tiles_0;
#ifdef GAW_STORY
    return n==1?front_tiles_1:front_tiles_2;
#else
    return front_tiles_1;
#endif
}
#endif
static const uint8_t *font(uint8_t n){
    if(!n)return front_font_0;
#ifdef GAW_STORY
    return n==1?front_font_1:front_font_2;
#else
    return front_font_1;
#endif
}
static void put(uint8_t x,uint8_t y,uint8_t c){
    uint8_t bank=picture;uint8_t *p=vram+(uint16_t)y*32+x;
#ifndef GAW_STORY
    bank=y<13?0:1;p=y<13?overlay_vram+(uint16_t)y*32+x:vram+(uint16_t)(y-13)*32+x;
#endif
    if(c<32||c>95)c='?';*p=pgm_read_byte(font(bank)+c-32);
}
#ifndef GAW_STORY
static void text(uint8_t x,uint8_t y,const char *s){uint8_t c;while((c=pgm_read_byte(s++)))put(x++,y,c);}
#endif
static void launch(uint8_t image,uint8_t action){
    if(front_ready)fade_out();
    game_audio_update(0,1);bundle_request(action);front_error=bundle_chainload(image);
    bundle_take_request();DDRC=0;FadeIn(1,false);
}
#ifdef GAW_STORY
static void draw(void){
    picture=front_scroll<256?0:front_scroll<736?1:2;
    SetTileTable((const char*)tiles(picture));
    Screen.overlayTileTable=(const char*)tiles(picture);Screen.overlayHeight=12;
    const uint8_t *map=picture==0?front_map_0:picture==1?front_map_1:front_map_2;
    for(uint16_t i=0;i<384;i++)overlay_vram[i]=pgm_read_byte(map+i);
    /* Thirteen rows cover the 96-pixel text window at every fine offset.
     * Source lines are eight pixels tall with an eight-pixel blank between. */
    for(uint8_t row=0;row<13;row++){
        int16_t text_row=(int16_t)(front_scroll>>3)+row-13;
        for(uint8_t x=0;x<32;x++)put(x,row,' ');
        if(text_row>=0&&!(text_row&1)&&text_row/2<(int16_t)STORY_LINES)
            for(uint8_t x=0;x<30;x++)put(x+1,row,pgm_read_byte(story_lines+(uint16_t)(text_row/2)*30+x));
    }
    front_line=front_scroll>>4;front_fine=front_scroll&7;
}
#else
static uint8_t saved(void){
    uint8_t data[GAME_SAVE_BYTES];
    return game_save_read(data);
}
static void draw(void){
    SetTileTable((const char*)front_tiles_1);Screen.overlayTileTable=(const char*)front_tiles_0;Screen.overlayHeight=13;
    for(uint16_t i=0;i<416;i++)overlay_vram[i]=pgm_read_byte(front_map_0+i);
    for(uint16_t i=0;i<352;i++)vram[i]=pgm_read_byte(front_map_1+i);
    for(uint8_t x=0;x<32;x++)put(x,9,' ');
    if(front_screen==1){text(8,9,PSTR("SOLO     UZENET"));put(front_menu?16:7,9,blink?' ':'>');}
    else {text(3,9,front_has_save?PSTR("CONTINUE NEW GAME BACK"):PSTR("         NEW GAME BACK"));put(front_menu==0?2:front_menu==1?11:20,9,blink?' ':'>');}
    for(uint8_t x=0;x<32;x++)put(x,23,' ');
    text(8,23,front_error?PSTR("SD LOAD FAILED"):PSTR("SELECT: STORY"));
}
#endif
int main(void){
    SetUserPostVsyncCallback(capture_actions);
    uint8_t dac=DDRC;DDRC=0;WaitVsync(1);
    music_load();front_error=music_status;
    uint8_t action=music_status==MUSIC_READY?bundle_take_request():0;
    game_audio_init();
#ifdef GAW_STORY
    game_audio_select(0x82);front_screen=3;front_line=0;draw();
#else
    game_audio_select(0x81);front_screen=1;
    /* A cold boot shows the story first. Returning from either overlay skips it. */
    if(!action&&music_status==MUSIC_READY)launch(1,8);
    front_has_save=saved();front_menu=front_mode=0;draw();
#endif
    SetRenderingParameters(FIRST_RENDER_LINE,192);DDRC=dac;FadeIn(1,false);DDRC=0;front_ready=1;
    uint16_t previous=ReadJoypad(0),timer=0;uint8_t locked=1,last_action[4]={0};
    for(;;){
        WaitVsync(1);uint16_t pad=ReadJoypad(0),pressed=pad&~previous;previous=pad;
        for(uint8_t i=0;i<4;i++){
            uint8_t count=action_count[i];
            if(count!=last_action[i]){pressed|=i==0?BTN_A:i==1?BTN_B:i==2?BTN_START:BTN_SELECT;last_action[i]=count;}
        }
        game_audio_update(0,music_status!=MUSIC_READY);
        if(locked){if(!(pad&(BTN_A|BTN_B|BTN_START|BTN_SELECT)))locked=0;pressed=0;}
#ifdef GAW_STORY
        (void)action;
        if(pressed&(BTN_A|BTN_B|BTN_START|BTN_SELECT)){launch(0,8);locked=1;}
        if(++timer==6){
            timer=0;
            if(++front_scroll>=STORY_LINES*16u+104u){launch(0,8);front_scroll=0;}
            uint8_t next=front_scroll<256?0:front_scroll<736?1:2;
            uint8_t changing=next!=picture;
            if(changing)fade_out();
            draw();
            if(changing){DDRC=0;FadeIn(1,false);}
        }
#else
        if(pressed){timer=0;blink=0;
            if(pressed&BTN_SELECT){launch(1,8);locked=1;}
            else if(pressed&BTN_B){front_screen=1;front_menu=front_mode;}
            else if(pressed&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)){
                uint8_t count=front_screen==1?2:3;
                do {
                    if(pressed&(BTN_UP|BTN_LEFT))front_menu=front_menu?front_menu-1:count-1;
                    else front_menu=(front_menu+1)%count;
                }while(front_screen==2&&!front_has_save&&!front_menu);
            }else if(pressed&(BTN_A|BTN_START)){
                if(front_screen==1){front_mode=front_menu;front_screen=2;front_menu=front_has_save?0:1;}
                else if(front_menu==2){front_screen=1;front_menu=front_mode;}
                else {launch(2,(front_menu?START_NEW:START_CONTINUE)|(front_mode?START_NETWORK:0));locked=1;}
            }
            draw();
        }else if(++timer==32){timer=0;blink^=1;draw();}
#endif
    }
}
