/* Native options front end. Source logic is $E56E/$E5B0, executed by the
 * resumable AVR routines, with controller samples held for each iteration.
 * This presentation adapter has no source/NMI work clock or gameplay handoff.
 * Phase 4 stops at menu confirmation until that handoff is implemented.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "state_access.h"
#include "ppu_config.h"
#include "../data/menu-screen/config.inc"
.macro FJEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro FJHS target
    brlo .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.section .bss
.global spy_frontend_phase,spy_frontend_status,spy_frontend_iterations
spy_frontend_phase: .skip 1
spy_frontend_status: .skip 1
spy_frontend_iterations: .skip 2
spy_frontend_pads: .skip 2
.section .spy_menu_tiles,"a",@progbits
.global spy_menu_rom_tiles
spy_menu_rom_tiles: .incbin "../data/menu-screen/rom-tiles.bin"
.section .spy_chr_source,"a",@progbits
spy_menu_source_map: .incbin "../data/menu-screen/source-map.bin"
spy_menu_templates: .incbin "../data/menu-screen/templates.bin"
spy_menu_palette: .incbin "../data/menu-screen/palette.bin"

.section .text.spy_frontend_sample,"ax",@progbits
.global spy_frontend_sample
spy_frontend_sample:
    lds r24,spy_frontend_pads
    lds r22,spy_frontend_pads+1
    clr r20
    ret

.section .text.spy_frontend_tick,"ax",@progbits
.global spy_frontend_tick
spy_frontend_tick:
    SENTER
    ldi r24,lo8(SPY_STATE_ZP)
    mov r14,r24
    ldi r24,hi8(SPY_STATE_ZP)
    mov r15,r24
    lds r16,spy_frontend_phase
    cpi r16,4
    FJHS .Ltick_done
    clr r24
    call ReadJoypad
    call spy_frontend_pad
    sts spy_frontend_pads,r24
    ldi r24,1
    call ReadJoypad
    call spy_frontend_pad
    sts spy_frontend_pads+1,r24
    tst r16
    brne .Lnot_title
    lds r18,spy_frontend_pads
    tst r18
    FJEQ .Ltick_done
    ldi r18,1
    sts spy_frontend_phase,r18
    rjmp .Ltick_done
.Lnot_title:
    cpi r16,1
    SJNE .Lmenu_tick
    /* Temporary transition pacing: release the title button before entering
     * the options loop. Original fade/audio/source-time scheduling is pending. */
    lds r18,spy_frontend_pads
    tst r18
    SJNE .Ltick_done
    ldi r18,2
    sts spy_frontend_phase,r18
    sts render_lines_count,r1
    call spy_state_load
    /* Original title return $DA1D..$DA23 changes BG/sprite CHR banks. */
    ZGET r18,0
    andi r18,0xe7
    ori r18,0x10
    ZSET 0,r18
    SCALL spy_options_prepare_e56e
    tst r24
    SJNE .Ltick_error
    SCALL spy_options_step_e5b0
    tst r24
    SJNE .Ltick_error
.Ldrain:
    ZGET r18,7
    tst r18
    breq .Lprepared
    call spy_gfx_wait
    rjmp .Ldrain
.Lprepared:
    call spy_state_commit
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    ldi r22,lo8(SPY_PPU_NAMETABLES)
    ldi r23,hi8(SPY_PPU_NAMETABLES)
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,4
    call SpiRamReadInto
    call spy_menu_map
    tst r24
    SJNE .Ltick_error
    ldi r30,lo8(spy_menu_palette)
    ldi r31,hi8(spy_menu_palette)
    ldi r26,lo8(palette)
    ldi r27,hi8(palette)
    clr r18
.Lload_palette:
    lpm r19,Z+
    st X+,r19
    inc r18
    brne .Lload_palette
    ldi r18,0x30             /* $2000 bank high byte XOR $10 */
    sts spy_rom_bank_xor,r18
    call spy_menu_project
    tst r24
    SJNE .Ltick_error
    /* Resume only at a blank-field boundary, with the complete map/bank ready. */
    lds r18,sync_flags
    andi r18,0xfe
    sts sync_flags,r18
    ldi r24,1
    clr r25
    call WaitVsync
    ldi r18,240
    sts render_lines_count,r18
    ldi r18,3
    sts spy_frontend_phase,r18
    rjmp .Ltick_done
.Lmenu_tick:
    SCALL spy_options_step_e5b0
    tst r24
    SJNE .Ltick_error
    call spy_state_commit
    /* Logic may span a field. Present its completed OAM during a fresh blank;
     * this adapter does not equate one source iteration with one video frame. */
    ldi r24,1
    clr r25
    call WaitVsync
    call spy_menu_project
    tst r24
    SJNE .Ltick_error
    lds r24,spy_frontend_iterations
    lds r25,spy_frontend_iterations+1
    adiw r24,1
    sts spy_frontend_iterations,r24
    sts spy_frontend_iterations+1,r25
    DREAD 0x0795
    tst r24
    FJEQ .Ltick_done
    ldi r18,4
    sts spy_frontend_phase,r18
    rjmp .Ltick_done
.Ltick_error:
    sts spy_frontend_status,r24
    ldi r18,255
    sts spy_frontend_phase,r18
    sts render_lines_count,r1
.Ltick_done:
    SLEAVE

/* Exact aligned options sprites only. Restore eleven possible cells, read
 * actual published native OAM, then select each exact four-byte template.
 * Full OAM is checked; an unexpected live record returns status 2.
 * RAM tiles are scratch here: this screen uses only resident ROM patterns.
 */
.section .text.spy_menu_project,"ax",@progbits
.global spy_menu_project
spy_menu_project:
    SENTER
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    ldi r22,lo8(SPY_SPI_STATE+0x200)
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    ldi r30,lo8(spy_menu_templates)
    ldi r31,hi8(spy_menu_templates)
    ldi r16,SPY_MENU_TEMPLATES
.Lrestore_cell:
    adiw r30,4
    lpm r26,Z+
    lpm r27,Z+
    lpm r18,Z+
    adiw r30,1
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    st X,r18
    dec r16
    brne .Lrestore_cell
    ldi r28,lo8(ram_tiles)
    ldi r29,hi8(ram_tiles)
    ldi r16,64
.Loam_record:
    ld r12,Y+
    ld r13,Y+
    ld r20,Y+
    ld r21,Y+
    ldi r18,240
    cp r12,r18
    breq .Loam_next
    ldi r30,lo8(spy_menu_templates)
    ldi r31,hi8(spy_menu_templates)
    ldi r17,SPY_MENU_TEMPLATES
.Lmatch_record:
    lpm r18,Z+
    lpm r19,Z+
    lpm r22,Z+
    lpm r23,Z+
    lpm r26,Z+
    lpm r27,Z+
    lpm r24,Z+
    lpm r25,Z+
    cp r12,r18
    brne .Lmatch_next
    cp r13,r19
    brne .Lmatch_next
    cp r20,r22
    brne .Lmatch_next
    cp r21,r23
    brne .Lmatch_next
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    st X,r25
    rjmp .Loam_next
.Lmatch_next:
    dec r17
    brne .Lmatch_record
    ldi r24,2
    rjmp .Lproject_return
.Loam_next:
    dec r16
    brne .Loam_record
    clr r24
.Lproject_return:
    SLEAVE

/* Convert the actual native-produced nametable in ram_tiles. */
.section .text.spy_menu_map,"ax",@progbits
.global spy_menu_map
spy_menu_map:
    clr r16                    /* source tile row */
    ldi r28,lo8(vram)
    ldi r29,hi8(vram)
.Lmap_row:
    clr r17
.Lmap_cell:
    mov r18,r16
    lsr r18
    lsr r18
    lsl r18
    lsl r18
    lsl r18
    mov r19,r17
    lsr r19
    lsr r19
    add r18,r19
    ldi r26,lo8(ram_tiles+960)
    ldi r27,hi8(ram_tiles+960)
    add r26,r18
    adc r27,r1
    ld r20,X
    mov r18,r16
    andi r18,2
    mov r19,r17
    andi r19,2
    lsr r19
    or r18,r19
    lsl r18
    breq .Lattribute_shifted
.Lattribute_shift:
    lsr r20
    dec r18
    brne .Lattribute_shift
.Lattribute_shifted:
    andi r20,3
    mov r18,r16
    mov r19,r16
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    lsr r19
    lsr r19
    lsr r19
    add r18,r17
    adc r19,r1
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    add r26,r18
    adc r27,r19
    ld r21,X
    ldi r30,lo8(spy_menu_source_map)
    ldi r31,hi8(spy_menu_source_map)
    add r30,r21
    adc r31,r1
    add r31,r20
    lpm r18,Z
    tst r18
    breq .Lmap_unknown
    st Y+,r18
    inc r17
    cpi r17,32
    brne .Lmap_cell
    ldi r18,63
    st Y+,r18
    inc r16
    cpi r16,30
    brne .Lmap_row
    clr r24
    ret
.Lmap_unknown:
    ldi r24,2
    ret
