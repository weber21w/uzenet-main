/* Full-picture raster diagnostic, independent of the incomplete game loop. */
#include <avr/io.h>
#if SPY_TITLE
#include "../data/title/config.inc"
#endif
#if SPY_STORAGE
#include "storage_config.h"
#endif
.section .bss
.global spy_page
spy_page: .skip 1
spy_previous: .skip 1
#if SPY_TITLE
.global spy_title_status
spy_title_status: .skip 1
#endif
#if SPY_STORAGE
.global spy_storage_status
spy_storage_status: .skip 1
.section .progmem.spy_storage,"a",@progbits
spy_storage_filename: .ascii "SPYVSSPYUZE"
#endif
.section .progmem.spy_map,"a",@progbits
#if !SPY_STORAGE
spy_native_map:
#if SPY_TITLE
    .incbin "../data/title/vram.bin"
#else
    .incbin "../data/native-vram.bin"
#endif
#endif
spy_native_palette:
#if SPY_TITLE
    .incbin "../data/title/palette.bin"
#else
    .incbin "../data/native-palette.bin"
#endif
.section .spy_rom_tiles,"a",@progbits
.global spy_fixed_rom_tiles
spy_fixed_rom_tiles:
#if SPY_TITLE
    .incbin "../data/title/rom-tiles.bin"
#else
    .incbin "../data/native-tiles.bin",0,4096
#endif
.section .spy_chr_source,"a",@progbits
spy_native_pages:
#if SPY_TITLE
    .incbin "../data/title/ram-tiles.bin"
#else
    .incbin "../data/native-cache-pages.bin"
#endif
#if SPY_TITLE
spy_title_chr:
    .incbin "../data/title/sprite-chr.bin"
spy_title_opacity:
    .incbin "../data/title/opacity.bin"
#if !SPY_STORAGE
spy_title_oam:
    .incbin "../data/title/oam-all.bin"
#endif
spy_title_colors:
    .incbin "../data/title/sprite-colors.bin"
#endif

.section .text.main,"ax",@progbits
.global main
main:
    cli
#if SPY_STORAGE
    ldi r24,lo8(spy_storage_filename)
    ldi r25,hi8(spy_storage_filename)
    call spy_storage_start
    sts spy_storage_status,r24
    tst r24
    breq .Lstorage_loaded
.Lstorage_failed:
    rjmp .Lstorage_failed
.Lstorage_loaded:
    /* The cold loader occupied the first tiles and compositor workspace.
     * Rebuild both before enabling scanout; cache metadata is phase-local. */
    call spy_cold_title
    sts spy_title_status,r24
    tst r24
    breq .Lnative_title_built
    rjmp .Ltitle_failed
.Lnative_title_built:
#endif
    ldi r30,lo8(spy_native_palette)
    ldi r31,hi8(spy_native_palette)
    ldi r26,lo8(palette)
    ldi r27,hi8(palette)
    clr r18
.Lpalette:
    lpm r19,Z+
    st X+,r19
    inc r18
    brne .Lpalette
#if !SPY_STORAGE
    ldi r30,lo8(spy_native_map)
    ldi r31,hi8(spy_native_map)
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    ldi r24,lo8(33*30)
    ldi r25,hi8(33*30)
.Lmap:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne .Lmap
#endif
    call spy_native_page
#if SPY_TITLE
#if !SPY_STORAGE
    ldi r30,lo8(spy_title_oam)
    ldi r31,hi8(spy_title_oam)
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    ldi r24,lo8(256)
    ldi r25,hi8(256)
    call spy_title_copy
#endif
    ldi r30,lo8(spy_title_colors)
    ldi r31,hi8(spy_title_colors)
    ldi r26,lo8(spy_sprite_colors)
    ldi r27,hi8(spy_sprite_colors)
    ldi r24,16
    clr r25
    call spy_title_copy
    ldi r18,SPY_TITLE_PINNED
    sts spy_pinned_tiles,r18
    ldi r18,SPY_TITLE_LEFT
    sts spy_sprite_left,r18
    ldi r18,SPY_TITLE_SPRITES
    sts spy_sprite_enabled,r18
    ldi r18,lo8(spy_title_chr)
    sts spy_sprite_chr_ptr,r18
    ldi r18,hi8(spy_title_chr)
    sts spy_sprite_chr_ptr+1,r18
    ldi r18,lo8(spy_title_opacity)
    sts spy_bg_opacity_ptr,r18
    ldi r18,hi8(spy_title_opacity)
    sts spy_bg_opacity_ptr+1,r18
    call spy_compose_oam
    sts spy_title_status,r24
    tst r24
    breq .Ltitle_ready
.Ltitle_failed:
    rjmp .Ltitle_failed          /* never present a partial title */
.Ltitle_ready:
#endif
    sei
.Lframe:
    ldi r24,1
    clr r25
    call WaitVsync
#if SPY_TITLE
#if SPY_STORAGE
    call spy_frontend_tick
#endif
    rjmp .Lframe
#else
    clr r24
    call ReadJoypad
    lds r18,spy_previous
    sts spy_previous,r24
    com r18
    and r24,r18
    lds r19,spy_page
    sbrs r24,6
    rjmp .Lnot_left
    subi r19,1
    brcc .Lnot_left
    ldi r19,9
.Lnot_left:
    andi r24,128|8
    breq .Lnot_right
    inc r19
    cpi r19,10
    brlo .Lnot_right
    clr r19
.Lnot_right:
    lds r18,spy_page
    cp r18,r19
    breq .Lframe
    sts spy_page,r19
    call spy_native_page
    rjmp .Lframe
#endif

.section .text.spy_native_page,"ax",@progbits
spy_native_page:
    lds r18,spy_page
    ldi r19,7                    /* 56 packed tiles = 7 pages of 256 bytes */
    mul r18,r19
    ldi r30,lo8(spy_native_pages)
    ldi r31,hi8(spy_native_pages)
    add r31,r0
    clr r1
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    ldi r24,lo8(56*32)
    ldi r25,hi8(56*32)
.Lcache:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne .Lcache
    ret

#if SPY_TITLE
.section .text.spy_title_copy,"ax",@progbits
spy_title_copy:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne spy_title_copy
    ret
#endif
