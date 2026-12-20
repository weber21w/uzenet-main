/* Native compositor fixture, using the production raster/platform/compositor.
 * Reference capture data is linked only into this verification cartridge. */
#include <avr/io.h>
#include "../data/tests/compositor/fixture.inc"
.section .bss
.global compose_status
compose_status: .skip 1
.section .progmem.spy_fixture,"a",@progbits
fixture_palette:
    .incbin "../data/tests/compositor/palette.bin"
fixture_sprite_colors:
    .incbin "../data/tests/compositor/sprite-colors.bin"
.section .spy_rom_tiles,"a",@progbits
.global spy_fixed_rom_tiles
spy_fixed_rom_tiles:
    .incbin "../data/tests/compositor/rom-tiles.bin"
.section .spy_chr_source,"a",@progbits
fixture_ram:
    .incbin "../data/tests/compositor/ram-tiles.bin"
fixture_vram:
    .incbin "../data/tests/compositor/vram.bin"
fixture_chr:
    .incbin "../data/tests/compositor/chr.bin"
fixture_opacity:
    .incbin "../data/tests/compositor/opacity.bin"
fixture_oam:
    .incbin "../data/tests/compositor/oam.bin"

.macro COPY from,to,count
    ldi r30,lo8(\from)
    ldi r31,hi8(\from)
    ldi r26,lo8(\to)
    ldi r27,hi8(\to)
    ldi r24,lo8(\count)
    ldi r25,hi8(\count)
    call fixture_copy
.endm
.section .text.main,"ax",@progbits
.global main,compose_begin,compose_end,compose_repeat_end,compose_restore_end,compose_ready
main:
    cli
    COPY fixture_palette,palette,256
    COPY fixture_sprite_colors,spy_sprite_colors,16
    COPY fixture_ram,ram_tiles,1792
    COPY fixture_vram,vram,990
    COPY fixture_oam,spy_oam,256
    ldi r18,FIXTURE_PINNED
    sts spy_pinned_tiles,r18
    ldi r18,FIXTURE_LEFT
    sts spy_sprite_left,r18
    ldi r18,FIXTURE_ENABLED
    sts spy_sprite_enabled,r18
    ldi r18,lo8(fixture_chr)
    sts spy_sprite_chr_ptr,r18
    ldi r18,hi8(fixture_chr)
    sts spy_sprite_chr_ptr+1,r18
    ldi r18,lo8(fixture_opacity)
    sts spy_bg_opacity_ptr,r18
    ldi r18,hi8(fixture_opacity)
    sts spy_bg_opacity_ptr+1,r18
compose_begin:
    call spy_compose_oam
compose_end:
    sts compose_status,r24
    call spy_compose_oam
compose_repeat_end:
    sts compose_status,r24
    call spy_restore_background
compose_restore_end:
    call spy_compose_oam
compose_ready:
    sts compose_status,r24
    sei
.Lframe:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lframe
fixture_copy:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne fixture_copy
    ret
