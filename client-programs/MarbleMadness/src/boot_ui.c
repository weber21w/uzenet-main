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
extern const char direct_boot_font_chars[] PROGMEM;
extern volatile uint8_t direct_fine_y;
extern volatile uint16_t direct_frame;
static const char retry[] PROGMEM="\042\043\031\041\043\016\041\033\043\041\044";
static void text(const char *p,uint8_t x,uint8_t y){
    uint8_t ch;uint8_t *out=vram+(uint16_t)y*28+x;
    while((ch=pgm_read_byte(p++))) *out++=ch+30;
}
extern const uint8_t direct_font_tiles[] PROGMEM;
extern volatile uint8_t direct_bank_rows;
static void font(uint8_t first){
    (void)first;SetTileTable((const char *)direct_font_tiles);direct_bank_rows=255;
    direct_fine_y=0;memset(vram,44,700);
}
void MmDirectBootMessage(uint8_t status){
    font(40);
    if(!status){text(PSTR("\036\040\031\032\035\037\034"),10,10);return;}
    text(PSTR("\036\040\031\032\016\033\041\041\040\041\016"),7,9);
    vram[9*28+18]=45+status/10;vram[9*28+19]=45+status%10;
    text(retry,8,11);
}
void MmDirectResults(void){
    font(0);direct_frame=game.frame;text(PSTR("\041\031\012\033\016\040\015\033\041"),9,4);
    for(uint8_t seat=0;seat<2;++seat){
        uint8_t y=8+seat*4;
        text(seat?PSTR("\041\033\032"):PSTR("\011\036\014\033"),6,y);
        const Marble *p=game.player+seat;
        if(SimFinished(p)){
            text(PSTR("\034\040\031\036"),11,y);uint8_t place=p->falling&63;
            vram[(uint16_t)y*28+16]=45+place;
            text(place==1?PSTR("\042\043"):PSTR("\037\032"),17,y);
        }else text(PSTR("\043\035\013\033\016\040\014\043"),11,y);
        text(PSTR("\042\012\040\041\033"),6,y+1);uint16_t units=game.score_units[seat];
        uint8_t *out=vram+(uint16_t)(y+1)*28+12;out[5]=45;
        for(uint8_t i=5;i;){out[--i]=45+units%10;units/=10;}
    }
    if(SimNextCourse(&game)!=SIM_COURSE_NONE)text(PSTR("\042\043\031\041\043\016\012\040\037\043\035\037\014\033"),7,17);
    else{
        text(retry,8,17);
        if(game.course==5 && (SimFinished(game.player)||SimFinished(game.player+1)))
            text(PSTR("\031\036\036\016\012\040\014\041\042\033\042\016\012\036\033\031\041"),5,19);
        else text(PSTR("\034\031\013\033\016\040\015\033\041"),9,19);
    }
    text(PSTR("\012\040\014\041\042\033\016"),10,6);vram[6*28+17]=46+game.course;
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
    direct_hud_enabled=1;
}
