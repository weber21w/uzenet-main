/* Test the native shader, not a playable port. No music is included. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "CompactGame.h"
#include "NativeTestAssets.h"
#ifdef NATIVE_CACHE_BENCH
#include "CacheBench.h"
#endif
const u8 qbert_rom_identity[] __attribute__((used,section(".progmem.data.uzromid")))="UZROMID1QBERTM7N";
u8 native_palette[256] __attribute__((aligned(256)));
#ifdef NATIVE_CACHE_BENCH
u8 native_ram_tiles[32*32] __attribute__((aligned(32)));
#else
u8 native_ram_tiles[40*32] __attribute__((aligned(32)));
#endif
u16 native_vram[17*17];
u8 native_edge_first[8],native_edge_last[8];
volatile u16 native_line,native_fields,native_updates;
volatile u8 native_enabled,native_fine_x,native_fine_y,native_late[3];
#ifndef NATIVE_CACHE_BENCH
volatile QbertGame native_reserved_game;
#endif
static void WaitLine(u16 t){while(TCNT1<t){}}
void NativeBlankLine(void){
    u16 line=native_line;
    if(line<3||line>=6){
        WaitLine(167);PORTB|=_BV(PB0);WaitLine(1009);PORTB&=~_BV(PB0);WaitLine(1077);PORTB|=_BV(PB0);
    }else{
        WaitLine(882);PORTB|=_BV(PB0);WaitLine(1018);PORTB&=~_BV(PB0);WaitLine(1782);PORTB|=_BV(PB0);
    }
    native_line=line+1;
}
void NativeTestPresented(void) __attribute__((noinline));
void NativeTestPresented(void){__asm__ __volatile__("" ::: "memory");}
void NativeWorkStarted(void) __attribute__((noinline));
void NativeWorkStarted(void){__asm__ __volatile__("" ::: "memory");}
int main(void){
    for(u16 i=0;i<256;i++){
        u8 role=i>>4;
        native_palette[i]=pgm_read_byte((const u8 *)NATIVE_TEST_PAL+pgm_read_byte(native_roles+(role<7?role:0)));
    }
    for(u8 c=0;c<16;c++){
        u8 rgb=pgm_read_byte((const u8 *)NATIVE_TEST_PAL+c);
        native_palette[0x40+c]=rgb;native_palette[(c<<4)|4]=rgb;
    }
    memcpy_P(native_ram_tiles,(const void *)NATIVE_TEST_RAM,NATIVE_TEST_RAM_BYTES);
    for(u16 i=0;i<289;i++){
        u16 p=pgm_read_word((const void *)(NATIVE_TEST_MAP+i*2));
        native_vram[i]=p<0x8000?(u16)native_ram_tiles+p:p;
    }
#ifdef NATIVE_CACHE_BENCH
    NativeCacheBenchInit();
#else
    native_reserved_game.frame=0;
#endif
    DDRC=255;PORTC=0;DDRB|=_BV(PB0);PORTB|=_BV(PB0);
    native_enabled=1;
    TCCR1A=0;TCCR1B=_BV(WGM12)|_BV(CS10);OCR1A=1819;TCNT1=0;
    TIMSK1=_BV(OCIE1A);sei();
    u16 target=2;
    for(;;){
        u16 field;
        do{cli();field=native_fields;sei();}while((s16)(field-target)<0);
        NativeWorkStarted();
#ifdef NATIVE_CACHE_BENCH
        NativeCacheBenchStep();
#else
        native_reserved_game.frame++;
#endif
        native_updates++;NativeTestPresented();
        target+=2;
        cli();field=native_fields;sei();
        if((s16)(field-target)>=0)target=field+1;
    }
}
