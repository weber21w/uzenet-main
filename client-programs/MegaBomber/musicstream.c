/*
 * MegaBomber external multi-song music loader.
 *
 * MUSIC.DAT is read once through resident Bootloader5 FAT routines into SPI
 * RAM during EngineInit(). Runtime playback uses only a 16-byte AVR SRAM cache
 * and never touches SD.
 */
#include <stdint.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "musicstream.h"
#include "bootfs.h"
#include "kernel/spiram.h"

static u8 music_cache[MUSIC_STREAM_CACHE_SIZE];
static u16 music_cache_base = 0xffffU;
static u8 music_ready;

u8 MusicStreamInit(void){
    music_ready=0;
    music_cache_base=0xffffU;

#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT)
    /* Legacy MAP0 caches the complete common asset tail exactly once. */
    if(!BootFsLoadBundleAssets())
        return 0;
#else
    /* Gameplay ROMs consume the dedicated BASE ROM's persistent image and
       never touch SD here. */
    if(!BootFsBundleAssetsReady())
        return 0;
#endif

    music_ready=1;
    return 1;
}

u8 MusicStreamReady(void){
    return music_ready;
}

u8 MusicStreamReadByte(u16 pos){
    u16 base=(u16)(pos & (u16)~(MUSIC_STREAM_CACHE_SIZE-1U));
    if(base != music_cache_base){
#ifdef MB_RESIDENT_MIDI
        /* This runs in the music callback, beneath the interrupted bot's
           stack. A fixed bank-0 refill avoids nested SPI address calls and
           keeps every temporary in call-clobbered registers. Each transfer
           waits at least 17 CPU cycles at the configured 14 MHz SPI clock. */
        _Static_assert(MUSIC_STREAM_CACHE_SIZE==16,"native music refill size");
        u8 *dst=music_cache;
        __asm__ __volatile__(
            "cbi %[csport],%[csbit]\n\t"
            "ldi r18,3\n\tout %[data],r18\n\t"
            "ldi r19,6\n\t1: dec r19\n\tbrne 1b\n\t"
            "out %[data],__zero_reg__\n\t" /* bank 0 */
            "ldi r19,6\n\t1: dec r19\n\tbrne 1b\n\t"
            "out %[data],%B[base]\n\t"
            "ldi r19,6\n\t1: dec r19\n\tbrne 1b\n\t"
            "out %[data],%A[base]\n\t"
            "ldi r19,6\n\t1: dec r19\n\tbrne 1b\n\t"
            "ldi r20,255\n\tldi r18,16\n\tout %[data],r20\n\t"
            "2: ldi r19,6\n\t1: dec r19\n\tbrne 1b\n\t"
            "in r19,%[data]\n\tst X+,r19\n\t"
            "dec r18\n\tbreq 3f\n\tout %[data],r20\n\trjmp 2b\n\t"
            "3: sbi %[csport],%[csbit]\n\t"
            : "+x"(dst)
            : [base] "r"(base),[csport] "I"(_SFR_IO_ADDR(PORTA)),
              [csbit] "I"(PA4),[data] "I"(_SFR_IO_ADDR(SPDR))
            : "r18","r19","r20","memory","cc");
#else
        SpiRamReadInto(0,base,music_cache,MUSIC_STREAM_CACHE_SIZE);
#endif
        music_cache_base=base;
    }
    return music_cache[pos & (MUSIC_STREAM_CACHE_SIZE-1U)];
}
