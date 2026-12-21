/* A flash-only diagnostic remains drawable even when SD or SPI RAM is absent. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "mole_video.h"
#include "../data/spi_error_font.inc"
extern void KernelSetTile(char,char,unsigned int) __asm__("SetTile");
extern void KernelClearVram(void) __asm__("ClearVram");
extern void KernelSetTable(const char*) __asm__("SetTileTable");
static void Text(uint8_t x,uint8_t y,const char *text) {
    char ch;
    while ((ch=pgm_read_byte(text++))) {
        uint8_t i=0;
        while (pgm_read_byte(mole_error_alphabet+i) && pgm_read_byte(mole_error_alphabet+i)!=ch) ++i;
        KernelSetTile(x++,y,i);
    }
}
void MoleVideoErrorScreen(void) {
    live_enabled=0; live_busy=0;
    KernelSetTable((const char*)mole_error_font);
    KernelClearVram();
    Text(5,5,PSTR("MOLE MANIA"));
    Text(2,8,live_error==1?PSTR("SD CARD ERROR"):live_error==2?PSTR("SPI RAM REQUIRED"):PSTR("ASSET ERROR"));
    Text(7,10,PSTR("CODE"));
    uint8_t i=0;
    while (pgm_read_byte(mole_error_alphabet+i)!='0'+live_error) ++i;
    KernelSetTile(12,10,i);
}
