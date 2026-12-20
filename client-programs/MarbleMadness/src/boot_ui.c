/* Loading uses font tiles14..36; results may reclaim tiles9..13 after SD. */
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "sim.h"
#include "config.h"
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 4 || DIRECT_COURSE == 5
#include "black_presentation.h"
#endif
extern uint8_t vram[],ram_tiles[];
extern const uint8_t direct_boot_font_masks[] PROGMEM;
extern const uint8_t direct_boot_font_chars[] PROGMEM;
extern volatile uint8_t direct_fine_y;
extern volatile uint16_t direct_frame;
#ifdef MM_RUNTIME_APP
#define UI_BASE 0
#else
#define UI_BASE 39
#endif
static const char retry[] PROGMEM="\042\043\031\041\043\016\041\033\043\041\044";
static void text(const char *p,uint8_t x,uint8_t y){
    uint8_t ch;uint8_t *out=vram+(uint16_t)y*28+x;
    while((ch=pgm_read_byte(p++))) *out++=ch+UI_BASE-9;
}
extern const uint8_t direct_font_tiles[] PROGMEM;
extern volatile uint8_t direct_bank_rows;
#ifdef MM_RUNTIME_APP
extern const uint8_t direct_background_tiles[],direct_font_pairs[],direct_loading_indices[] PROGMEM;
static void glyph(uint8_t source,uint8_t target){
    uint8_t *out=ram_tiles+(uint16_t)target*32;
    for(uint8_t row=0;row<8;++row){
        uint8_t bits=pgm_read_byte(direct_boot_font_masks+(uint16_t)source*8+row);
        for(uint8_t pair=0;pair<4;++pair){*out++=pgm_read_byte(direct_font_pairs+(bits>>6));bits<<=2;}
    }
}
#endif
static void font(uint8_t first){
    (void)first;direct_bank_rows=255;direct_fine_y=0;
#ifdef MM_RUNTIME_APP
    SetTileTable((const char *)direct_background_tiles);
    for(uint8_t i=0;i<DIRECT_FONT_CHAR_COUNT;++i)glyph(i,i);
#else
    SetTileTable((const char *)direct_font_tiles);
#endif
    memset(vram,UI_BASE+5,DIRECT_VRAM_BYTES);
}
static void menu_text(const char *p,uint8_t x,uint8_t y){
    uint8_t ch;
    while((ch=pgm_read_byte(p++))){
        uint8_t i=0;
        while(pgm_read_byte(direct_boot_font_chars+i)!=ch)++i;
        vram[(uint16_t)y*28+x++]=UI_BASE+i;
    }
}
#if DIRECT_COURSE == 0
uint8_t MmDirectPlayerMenu(void){
    uint8_t count=2;uint16_t previous=ReadJoypad(0);
    extern volatile uint8_t direct_hud_enabled;direct_hud_enabled=0;
    font(0);SetRenderingParameters(52,160);
    menu_text(PSTR("MARBLE MADNESS"),7,5);
    menu_text(PSTR("1 PLAYER"),10,10);menu_text(PSTR("2 PLAYERS"),10,13);
    menu_text(PSTR("UZENET"),10,16);menu_text(PSTR("A OR START"),9,18);
    for(;;){
        vram[10*28+8]=count==1?46:44;vram[13*28+8]=count==2?47:44;
        vram[16*28+8]=count==3?48:44;
        __asm__ volatile(".global mm_direct_menu_wait\nmm_direct_menu_wait:":::"memory");
        WaitVsync(1);uint16_t pad=ReadJoypad(0),pressed=pad&~previous;previous=pad;
        if(pressed&(BTN_UP|BTN_LEFT))count=count==1?3:count-1;
        if(pressed&(BTN_DOWN|BTN_RIGHT))count=count==3?1:count+1;
        if(pressed&(BTN_A|BTN_START))break;
    }
    /* The following SD-selection VSync still needs the running scanout.
       Boot suspends rendering after its final VSync/SD operations. */
    return count;
}
#endif
void MmDirectNetworkMessage(uint8_t error){
    font(0);menu_text(PSTR("ONLINE"),11,7);
    if(error){menu_text(PSTR("ERROR"),10,10);vram[10*28+16]=UI_BASE+6+error/10;vram[10*28+17]=UI_BASE+6+error%10;}
    else menu_text(PSTR("CONNECTING"),9,10);
    menu_text(PSTR("B CANCEL"),10,15);
}
void MmDirectBootMessage(uint8_t status){
#ifdef MM_RUNTIME_APP
    if(!status){
        /* Tiles31..38 are above the checked cold SD/context workspace. */
        SetTileTable((const char *)direct_background_tiles);direct_bank_rows=255;direct_fine_y=0;
        for(uint8_t i=0;i<8;++i)glyph(pgm_read_byte(direct_loading_indices+i),31+i);
        memset(vram,31,DIRECT_VRAM_BYTES);for(uint8_t i=0;i<7;++i)vram[10*28+10+i]=32+i;
        return;
    }
#endif
    font(40);
    if(!status){text(PSTR("\036\040\031\032\035\037\034"),10,10);return;}
    text(PSTR("\036\040\031\032\016\033\041\041\040\041\016"),7,9);
    vram[9*28+18]=UI_BASE+6+status/10;vram[9*28+19]=UI_BASE+6+status%10;
    text(retry,8,11);
}
void MmDirectResults(void){
    font(0);direct_frame=game.frame;text(PSTR("\041\031\012\033\016\040\015\033\041"),9,4);
    for(uint8_t seat=0;seat<game.count;++seat){
        uint8_t y=8+seat*4;
        text(seat?PSTR("\041\033\032"):PSTR("\011\036\014\033"),6,y);
        const Marble *p=game.player+seat;
        if(SimFinished(p)){
            text(PSTR("\034\040\031\036"),11,y);uint8_t place=p->falling&63;
            vram[(uint16_t)y*28+16]=UI_BASE+6+place;
            text(place==1?PSTR("\042\043"):PSTR("\037\032"),17,y);
        }else text(PSTR("\043\035\013\033\016\040\014\043"),11,y);
        text(PSTR("\042\012\040\041\033"),6,y+1);uint16_t units=game.score_units[seat];
        uint8_t *out=vram+(uint16_t)(y+1)*28+12;out[5]=UI_BASE+6;
        for(uint8_t i=5;i;){out[--i]=UI_BASE+6+units%10;units/=10;}
    }
    extern uint8_t direct_online;
    if(direct_online)menu_text(PSTR("A CONTINUE"),9,DIRECT_VIEW_HEIGHT/8-1<17?DIRECT_VIEW_HEIGHT/8-1:17);
    else if(SimNextCourse(&game)!=SIM_COURSE_NONE)text(PSTR("\042\043\031\041\043\016\012\040\037\043\035\037\014\033"),7,DIRECT_VIEW_HEIGHT/8-1<17?DIRECT_VIEW_HEIGHT/8-1:17);
    else{
        text(retry,8,DIRECT_VIEW_HEIGHT/8-2<17?DIRECT_VIEW_HEIGHT/8-2:17);
        if(game.course==5 && (SimFinished(game.player)||SimFinished(game.player+1)))
            text(PSTR("\031\036\036\016\012\040\014\041\042\033\042\016\012\036\033\031\041"),5,DIRECT_VIEW_HEIGHT/8-1);
        else text(PSTR("\034\031\013\033\016\040\015\033\041"),9,DIRECT_VIEW_HEIGHT/8-1);
    }
    text(PSTR("\012\040\014\041\042\033\016"),10,6);vram[6*28+17]=UI_BASE+7+game.course;
}

/* Four digit offsets; the raster replaces only the top seven physical lines. */
extern volatile uint8_t direct_hud_enabled,direct_hud_digits[4];
void MmDirectHud(void){
    for(uint8_t seat=0;seat<2;++seat){
        uint8_t time=SimTime(game.player+seat);
        uint8_t tens=((uint16_t)time*205u)>>11;
        direct_hud_digits[seat*2]=tens*8;
        direct_hud_digits[seat*2+1]=(time-tens*10)*8;
#if DIRECT_COURSE == 1 || DIRECT_COURSE == 5
        /* The two existing HUD glyphs acknowledge a 1000-point defeat award
           without allocating composite tiles in a crowded enemy encounter. */
        if(!SimTimedOut(game.player+seat) && !MmBlackPopupKind(&game.black,seat) && MmBlackPopup(&game.black,seat)>=24){
            direct_hud_digits[seat*2]=8;direct_hud_digits[seat*2+1]=176;
        }
#endif
#if DIRECT_COURSE == 4
        /* A brief +3 uses the existing timer pixels and no composite tiles.
           The original popup remains active for the gameplay countdown. */
        if(!SimTimedOut(game.player+seat) && MmBlackPopupKind(&game.black,seat)==8 && MmBlackPopup(&game.black,seat)>=24){
            direct_hud_digits[seat*2]=176;
            direct_hud_digits[seat*2+1]=24;
        }
#endif
    }
    if(game.count==1)direct_hud_digits[2]=direct_hud_digits[3]=DIRECT_HUD_BLANK;
    direct_hud_enabled=1;
}
