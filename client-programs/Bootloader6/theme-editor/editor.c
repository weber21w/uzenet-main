/* BL6 WYSIWYG theme editor. GPL-3.0-or-later. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "bootlib.h"
#include "../include/uzenet_display.h"

extern uint8_t vram[], tileset[], pal_fg[], pal_bg[], linecol[], progress_tile[];
extern volatile uint8_t icon_valid;
extern const uint8_t default_theme[] PROGMEM, preview_header[] PROGMEM;
extern const uint8_t font_terminal[] PROGMEM, font_bold[] PROGMEM;
extern void WaitVsync(uint8_t frames);
extern uint16_t ReadJoypad(uint8_t player);

uint8_t res_sd_sector[512];
static sdc_struct_t sd;
uint8_t editor_theme[224], editor_undo[760];
uint8_t editor_page, editor_field, editor_slot, editor_bank, editor_rom;
uint8_t editor_first, editor_last, editor_dirty, editor_status, editor_error;
uint8_t editor_font;
static uint8_t undo_valid, preview, actions;

enum { B=1, Y=2, SELECT=4, START=8, UP=16, DOWN=32, LEFT=64, RIGHT=128,
       A=256, X=512, L=1024, R=2048 };
enum { READY, CHANGED, SAVED, LOADED, DEFAULTS, UNDONE, IO_ERROR };
enum { CLASSIC, TERMINAL, BOLD, CUSTOM };

static const uint8_t *font_data(uint8_t font) {
    if (font==TERMINAL) return font_terminal;
    if (font==BOLD) return font_bold;
    return default_theme;
}
static void identify_font(void) {
    for (editor_font=CLASSIC;editor_font<CUSTOM;editor_font++)
        if (!memcmp_P(tileset,font_data(editor_font),760)) break;
}

static const char titles[16][33] PROGMEM = {
    "Astrostack", "Tower Of Rubble", "Astrostack EX", "Arkanoid",
    "Uzemod", "Video Mode 80 Demo", "SD / SPI RAM Interface demo", "DuckHunt",
    "SudokUze", "IKD", "E.T. 2600", "3dPong", "Amoebax", "Kung Fu",
    "SFA2", "BL6 Theme Editor"
};

static void text(uint8_t row, uint8_t col, PGM_P string) {
    uint16_t pos=(uint16_t)row*38+col;
    uint8_t c;
    while (pos<912 && (c=pgm_read_byte(string++)))
        vram[pos++]=(c>=32 && c<=126)?c-32:0;
}
#define TEXT(r,c,s) text(r,c,PSTR(s))

static void decimal(uint8_t row,uint8_t col,uint8_t value) {
    uint16_t p=(uint16_t)row*38+col;
    vram[p]=('0'-32)+value/100;
    vram[p+1]=('0'-32)+(value/10)%10;
    vram[p+2]=('0'-32)+value%10;
}

static void remember(void) {
    memcpy(editor_undo,editor_theme,224);
    undo_valid=1;
}
static void changed(void) { editor_dirty=1; editor_status=CHANGED; }
static void undo(void) {
    if (!undo_valid) return;
    uint8_t *data=undo_valid==2?tileset:editor_theme;
    uint16_t length=undo_valid==2?760:224;
    for (uint16_t i=0;i<length;i++) {
        uint8_t x=data[i];data[i]=editor_undo[i];editor_undo[i]=x;
    }
    if (undo_valid==2) identify_font();
    editor_dirty=1;editor_status=UNDONE;
}

/* Locate the exact existing resource file; never allocate or resize FAT data.
 * Validate its directory length and UZE header before permitting any write. */
static uint8_t locate(void) {
    icon_valid=0;
    sd.bufp=res_sd_sector;
    uint8_t result=FS_Init(&sd);
    if (result) return result;
    FS_Select_Root(&sd);
    do {
        result=FS_Read_Sector(&sd);
        if (result) return result;
        for (uint16_t i=0;i<512;i+=32) {
            uint8_t *entry=res_sd_sector+i;
            if (!entry[0]) return 20;
            if ((entry[11]&0x18) || memcmp_P(entry,PSTR("UZENET  UZE"),11)) continue;
            if (entry[28] || entry[29]!=0xF6 || entry[30] || entry[31]) return 21;
            uint32_t cluster=FS_Get_File_Cluster(&sd,entry);
            if (!cluster) return 21;
            FS_Select_Cluster(&sd,cluster);
            result=FS_Read_Sector(&sd);
            if (result) return result;
            if (memcmp_P(res_sd_sector,PSTR("UZEBOX"),6) || res_sd_sector[7] ||
                res_sd_sector[10] || res_sd_sector[11] ||
                (uint16_t)(res_sd_sector[8]|((uint16_t)res_sd_sector[9]<<8))>61440 ||
                !((uint16_t)res_sd_sector[8]|((uint16_t)res_sd_sector[9]<<8)) ||
                res_sd_sector[0x195] || res_sd_sector[0x196]!=4 ||
                res_sd_sector[0x197] || res_sd_sector[0x198]) return 22;
            for (uint8_t sector=0;sector<121;sector++)
                if (FS_Next_Sector(&sd)) return 23;
            return 0;
        }
    } while (!FS_Next_Sector(&sd));
    return 20;
}

static uint8_t load(void) {
    uint8_t result=locate();
    if (result) return result;
    /* Reuse undo storage for staging instead of putting 512 bytes on the
     * stack. Reload clears undo, but never commits a partial font/theme. */
    undo_valid=0;
    for (uint8_t sector=0;sector<2;sector++) {
        if ((result=FS_Read_Sector(&sd))) return result;
        if (!sector) memcpy(editor_undo,res_sd_sector,512);
        else {
            /* Commit only after both reads succeed, keeping the current
             * font/theme usable if an SD read fails halfway through reload. */
            memcpy(tileset,editor_undo,512);
            memcpy(tileset+512,res_sd_sector,248);
            memcpy(editor_theme,res_sd_sector+248,224);
        }
        if (!sector && FS_Next_Sector(&sd)) return 23;
    }
    identify_font();
    editor_dirty=0;editor_status=LOADED;
    return 0;
}

static uint8_t save(void) {
    uint8_t result=locate();
    if (result) return result;
    for (uint8_t sector=0;sector<2;sector++) {
        if ((result=FS_Read_Sector(&sd))) return result;
        if (!sector) memcpy(res_sd_sector,tileset,512);
        else {
            memcpy(res_sd_sector,tileset+512,248);
            memcpy(res_sd_sector+248,editor_theme,224);
            /* Keep the final 40 reserved bytes exactly as they were on SD. */
        }
        if ((result=FS_Write_Sector(&sd))) return result;
        if ((result=FS_Read_Sector(&sd))) return result;
        if ((!sector && memcmp(res_sd_sector,tileset,512)) ||
            (sector && (memcmp(res_sd_sector,tileset+512,248) ||
                        memcmp(res_sd_sector+248,editor_theme,224)))) return 24;
        if (!sector && FS_Next_Sector(&sd)) return 23;
    }
    editor_dirty=0;editor_status=SAVED;
    return 0;
}

static void io_result(uint8_t result) {
    editor_error=result;
    if (result) editor_status=IO_ERROR;
}

static void draw(void) {
    icon_valid=0;
    memset(vram,0,912);
    memcpy(pal_fg,editor_theme,224);
    memcpy_P(res_sd_sector,preview_header,512);
    memset(progress_tile,0,8);progress_tile[7]=255;
    pal_fg[15]=7;pal_bg[15]=255;linecol[BL6_PROGRESS_LINE]=255;
    TEXT(0,1,"G");TEXT(0,26,"     /   16");
    if (editor_rom+1>=10) vram[29]='1'-32;
    vram[30]='0'-32+(editor_rom+1)%10;
    for (uint8_t row=0;row<16;row++) text(row+1,1,titles[row]);
    TEXT(4,33,"+~ 3s");
    TEXT(11,33,"+~ 3s");
    TEXT(15,33,"+~16m");
    text(18,4,(PGM_P)preview_header+46);
    text(20,4,(PGM_P)preview_header+0x153);
    for (uint8_t col=0;col<BL6_PROGRESS_CELLS/2;col++)
        vram[BL6_PROGRESS_ROW*38+BL6_PROGRESS_COLUMN+col]=123;
    if (!preview) {
        /* Use the already-reserved progress pair for readable controls.
         * This leaves every editable palette entry intact in the preview. */
        memset(vram+18*38,0,6*38);
        memset(linecol+144,0xFF,48);
        if (actions) {
            TEXT(18,4,"THEME ACTIONS");
            TEXT(19,6,"SAVE TO UZENET.UZE");
            TEXT(20,3,"RELOAD FROM SD");
            TEXT(21,3,"DEFAULT COLORS");
            TEXT(22,3,"SAVE + RETURN TO LOADER");
            vram[(19+editor_field)*38+(editor_field?1:4)]='>'-32;
            TEXT(23,1,"A:RUN  Y:BACK  START:PREVIEW");
        } else if (!editor_page) {
            TEXT(18,4,"COLORS  SLOT:");decimal(18,17,editor_slot);
            text(18,22,editor_bank?PSTR("BACKGROUND"):PSTR("TEXT"));
            TEXT(19,4,"EDIT:");
            switch(editor_field) {
                case 0: text(19,10,PSTR("TEXT / BACKGROUND"));break;
                case 1: text(19,10,PSTR("PALETTE SLOT"));break;
                case 2: text(19,10,PSTR("RED"));break;
                case 3: text(19,10,PSTR("GREEN"));break;
                default:text(19,10,PSTR("BLUE"));break;
            }
            uint8_t color=editor_theme[editor_bank*16+editor_slot];
            TEXT(20,1,"R:");decimal(20,3,color&7);
            TEXT(20,10,"G:");decimal(20,12,(color>>3)&7);
            TEXT(20,19,"B:");decimal(20,21,color>>6);
            TEXT(21,1,"U/D:FIELD  L/R:VALUE  A:TEXT/BG");
            TEXT(22,1,"SELECT:LINES X:SAVE B:UNDO Y:MENU");
        } else if (editor_page==1) {
            TEXT(18,4,"LINES:");decimal(18,11,editor_first);
            TEXT(18,14,"-");decimal(18,15,editor_last);
            TEXT(18,21,"FG:");decimal(18,24,editor_theme[32+editor_first]>>4);
            TEXT(18,29,"BG:");decimal(18,32,editor_theme[32+editor_first]&15);
            TEXT(19,4,"EDIT:");
            switch(editor_field) {
                case 0:TEXT(19,10,"FIRST SCANLINE");break;
                case 1:TEXT(19,10,"LAST SCANLINE");break;
                case 2:TEXT(19,10,"TEXT PALETTE FOR RANGE");break;
                default:TEXT(19,10,"BACKGROUND FOR RANGE");break;
            }
            TEXT(20,1,"U/D:FIELD L/R:VALUE (LIVE)");
            TEXT(21,1,"SHOULDERS:MOVE ROM HIGHLIGHT");
            TEXT(22,1,"SELECT:FONTS X:SAVE B:UNDO Y:MENU");
        } else {
            TEXT(18,4,"FONT:");
            switch(editor_font) {
                case CLASSIC:TEXT(18,10,"CLASSIC BL5");break;
                case TERMINAL:TEXT(18,10,"TERMINAL");break;
                case BOLD:TEXT(18,10,"BOLD");break;
                default:TEXT(18,10,"CUSTOM (SD)");break;
            }
            if (editor_font<CUSTOM) {
                vram[18*38+28]='1'-32+editor_font;
                TEXT(18,29,"/3");
            }
            TEXT(19,4,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");
            TEXT(20,1,"abcdefghijklmnopqrstuvwxyz 0123456789");
            TEXT(21,1,"L/R:FONT  SHOULDERS:ROM HIGHLIGHT");
            TEXT(22,1,"SELECT:COLORS X:SAVE B:UNDO Y:MENU");
        }
        if (!actions) {
            TEXT(23,1,"START:PREVIEW");
            switch(editor_status) {
                case IO_ERROR:TEXT(23,17,"SD ERROR:");decimal(23,27,editor_error);break;
                case SAVED:TEXT(23,17,"SAVED");break;
                case LOADED:TEXT(23,17,"LOADED");break;
                case DEFAULTS:TEXT(23,17,"DEFAULT COLORS");break;
                case UNDONE:TEXT(23,17,"UNDO / REDO");break;
                default:text(23,17,editor_dirty?PSTR("UNSAVED"):PSTR("READY"));break;
            }
        }
    }
    icon_valid=184-editor_rom*8;
    /* Editing controls cover the icon rows; disable only those icon pixels
     * by filling the buffer's icon with the same white as the toolbar. */
    if (!preview) memset(res_sd_sector+78,255,256);
}

static uint8_t step(uint8_t value,int8_t delta,uint8_t max) {
    if (delta<0) return value?value-1:max;
    return value>=max?0:value+1;
}

static void adjust(int8_t delta) {
    if (!editor_page) {
        if (!editor_field) { editor_bank^=1;return; }
        if (editor_field==1) { editor_slot=step(editor_slot,delta,14);return; }
        uint8_t shift=editor_field==2?0:(editor_field==3?3:6);
        uint8_t mask=editor_field==4?3:7;
        uint8_t *color=editor_theme+editor_bank*16+editor_slot;
        remember();
        *color=(*color&~(mask<<shift))|(step((*color>>shift)&mask,delta,mask)<<shift);
    } else if (editor_page==1) {
        if (!editor_field) {
            editor_first=step(editor_first,delta,191);
            if (editor_first==BL6_PROGRESS_LINE) editor_first=step(editor_first,delta,191);
            if (editor_last<editor_first) editor_last=editor_first;
            return;
        }
        if (editor_field==1) {
            editor_last=step(editor_last,delta,191);
            if (editor_last==BL6_PROGRESS_LINE) editor_last=step(editor_last,delta,191);
            if (editor_first>editor_last) editor_first=editor_last;
            return;
        }
        uint8_t shift=editor_field==2?4:0;
        uint8_t value=step((editor_theme[32+editor_first]>>shift)&15,delta,14);
        remember();
        for (uint8_t line=editor_first;line<=editor_last;line++)
            if (line!=BL6_PROGRESS_LINE)
                editor_theme[32+line]=(editor_theme[32+line]&~(15<<shift))|(value<<shift);
    } else {
        memcpy(editor_undo,tileset,760);undo_valid=2;
        editor_font=step(editor_font,delta,BOLD);
        memcpy_P(tileset,font_data(editor_font),760);
    }
    changed();
}

static void action(void) {
    if (editor_field==0) io_result(save());
    else if (editor_field==1) io_result(load());
    else if (editor_field==2) {
        remember();memcpy_P(editor_theme,default_theme+760,224);
        changed();editor_status=DEFAULTS;
    } else {
        uint8_t result=save();io_result(result);
        if (!result) {
            memset(&sd,0,sizeof(sd));sd.flags=0x80;
            Bootld_Request(&sd);
        }
    }
    actions=0;editor_field=0;
}

int main(void) {
    /* Startup clears SRAM; no initialized .data is linked into this app. */
    memcpy_P(tileset,default_theme,760);
    memcpy_P(editor_theme,default_theme+760,224);
    editor_slot=1;editor_bank=1;editor_field=2;editor_rom=9;
    editor_first=8;editor_last=135;
    sei();
    io_result(load());draw();
    uint16_t previous=0xFFFF;
    uint8_t repeat=0;
    for (;;) {
        WaitVsync(1);
        uint16_t buttons=ReadJoypad(0);
        uint16_t pressed=buttons&~previous;
        if (buttons!=previous) repeat=0;
        else if (buttons&(UP|DOWN|LEFT|RIGHT)) {
            if (++repeat>=24) { pressed|=buttons&(UP|DOWN|LEFT|RIGHT);repeat=20; }
        }
        previous=buttons;
        if (!pressed) continue;
        if (pressed&START) preview^=1;
        else if (preview) {
            if (pressed&(UP|L)) editor_rom=step(editor_rom,-1,15);
            if (pressed&(DOWN|R)) editor_rom=step(editor_rom,1,15);
            if (pressed&X) { io_result(save());preview=0; }
        } else if (pressed&Y) { actions^=1;editor_field=0; }
        else if (actions) {
            if (pressed&UP) editor_field=step(editor_field,-1,3);
            if (pressed&DOWN) editor_field=step(editor_field,1,3);
            if (pressed&A) action();
        } else {
            if (pressed&SELECT) { editor_page=step(editor_page,1,2);editor_field=0; }
            if (editor_page!=2) {
                if (pressed&UP) editor_field=step(editor_field,-1,editor_page?3:4);
                if (pressed&DOWN) editor_field=step(editor_field,1,editor_page?3:4);
            }
            if (pressed&LEFT) adjust(-1);
            if (pressed&RIGHT) adjust(1);
            if ((pressed&A) && editor_page!=2) editor_bank^=1;
            if (pressed&B) undo();
            if (pressed&X) io_result(save());
            if (pressed&L) editor_rom=step(editor_rom,-1,15);
            if (pressed&R) editor_rom=step(editor_rom,1,15);
        }
        draw();
    }
}
