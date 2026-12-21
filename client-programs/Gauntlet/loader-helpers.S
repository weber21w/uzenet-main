#include <avr/io.h>
#include "asset-catalog.h"
#define loader_input (s240_workspace+41)
/* Cold copies use the inactive filesystem input buffer. Both ranges may
 * cross a 64K boundary; neither may overlap this 512-byte staging buffer. */
.section .text.SpiCopy,"ax",@progbits
.global SpiCopy
.type SpiCopy,@function
SpiCopy:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lcopy_start))
    ldi r31,hi8(pm(.Lcopy_start))
    jmp __prologue_saves__+20
.Lcopy_start:
    mov r12,r24
    mov r13,r20
    movw r14,r22
    movw r28,r18
.Lcopy_chunk:
    movw r30,r16
    cpi r31,2
    brlo 1f
    clr r30
    ldi r31,2
1:  mov r18,r30
    or r18,r31
    breq .Lcopy_done
    movw r18,r30
    mov r24,r12
    movw r22,r14
    ldi r20,lo8(loader_input)
    ldi r21,hi8(loader_input)
    call SpiRamReadInto
    add r14,r30
    adc r15,r31
    adc r12,r1
    mov r24,r13
    movw r22,r28
    movw r18,r30
    call SpiRamWriteFrom
    add r28,r30
    adc r29,r31
    adc r13,r1
    sub r16,r30
    sbc r17,r31
    rjmp .Lcopy_chunk
.Lcopy_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
    jmp __epilogue_restores__+20
.size SpiCopy,.-SpiCopy
#if !GAUNTLET_TAS_COMPAT
/* Raw kernel bulk primitives preserve r0, r20:r23 and Z. Use that private
 * contract for cold GUI transfers without a saved register or local frame. */
.section .text.GuiWriteTile,"ax",@progbits
.global GuiWriteTile
.type GuiWriteTile,@function
GuiWriteTile:
    movw r20,r22
    movw r22,r24
    ldi r24,8
    mov r0,r24
    clr r24
.Lgui_write_row:
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    subi r22,lo8(-62)
    sbci r23,hi8(-62)
    subi r20,lo8(-2)
    sbci r21,hi8(-2)
    dec r0
    brne .Lgui_write_row
    ret
.size GuiWriteTile,.-GuiWriteTile

.section .text.GuiReadTiles,"ax",@progbits
.global GuiReadTiles
.type GuiReadTiles,@function
GuiReadTiles:
    mov r0,r24
    ldi r20,lo8(s240_cache)
    ldi r21,hi8(s240_cache)
.Lgui_read_tiles:
    mov r24,r0
    ldi r18,128
    clr r19
    call SpiRamReadInto
    ldi r24,128
    add r22,r24
    adc r23,r1
    adc r0,r1
    inc r21
    cpi r21,hi8(s240_cache+2048)
    brne .Lgui_read_tiles
    ret
.size GuiReadTiles,.-GuiReadTiles

.section .text.GuiReadMap,"ax",@progbits
.global GuiReadMap
.type GuiReadMap,@function
GuiReadMap:
    movw r22,r24
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    ldi r24,28
    mov r0,r24
.Lgui_read_map:
    lpm r20,Z+
    lpm r21,Z+
    clr r24
    ldi r18,31
    clr r19
    call SpiRamReadInto
    subi r22,lo8(-31)
    sbci r23,hi8(-31)
    dec r0
    brne .Lgui_read_map
    ret
.size GuiReadMap,.-GuiReadMap

.section .text.PauseNumber,"ax",@progbits
.global PauseNumber
.type PauseNumber,@function
/* Four low decimal digits, units always visible, leading zeroes blank.
 * x r24, y r22, value r21:r20. The existing byte-exact word divider owns
 * caller-clobbered scratch; Y and the remaining value survive each digit. */
PauseNumber:
    push r14
    push r15
    push r16
    push r28
    push r29
    lsl r22
    ldi r30,lo8(s240_map_rows)
    ldi r31,hi8(s240_map_rows)
    add r30,r22
    adc r31,r1
    lpm r28,Z+
    lpm r29,Z
    add r28,r24
    adc r29,r1
    movw r14,r20
    ldi r16,4
.Lpause_digit:
    ldi r24,128
    mov r18,r14
    or r18,r15
    brne .Lpause_digit_number
    cpi r16,4
    brne .Lpause_digit_store
.Lpause_digit_number:
    movw r24,r14
#if GAUNTLET_TAS_COMPAT
    call DivideByTen
#else
    call DivideByTen
#endif
    movw r14,r22
    ldi r30,lo8(pause_digits)
    ldi r31,hi8(pause_digits)
    add r30,r24
    adc r31,r1
    lpm r24,Z
.Lpause_digit_store:
    st Y,r24
    sbiw r28,1
    dec r16
    brne .Lpause_digit
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    ret
.size PauseNumber,.-PauseNumber
#endif

#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
.section .text.GuiLoad,"ax",@progbits
.global GuiLoad
.type GuiLoad,@function
GuiLoad:
    push r16
    push r17
    push r28
    push r29
    movw r28,r22
    clr r17
    cpi r22,lo8(106852)
    ldi r24,hi8(106852)
    cpc r23,r24
    brne 1f
    inc r17
1:
#if GAUNTLET_BL5
    ldi r24,ASSET_GUI
    call BootFsOpen
#else
 ldi r24,lo8(loader_input)
    ldi r25,hi8(loader_input)
    ldi r22,lo8(.Lgui_filename)
    ldi r23,hi8(.Lgui_filename)
#if GAUNTLET_TAS_COMPAT
    call strcpy_P
#else
    call strcpy_P
#endif
    ldi r24,lo8(loader_input)
    ldi r25,hi8(loader_input)
    call pf_open
#endif
    tst r24
    brne .Lgui_open_error
    clr r16
.Lgui_chunk:
    rcall .Lgui_chunk_size
    ldi r24,lo8(loader_input)
    ldi r25,hi8(loader_input)
    call ReadExact
    tst r24
    breq .Lgui_read_error
    tst r16
    breq .Lgui_chunk_write
    tst r17
    brne .Lgui_chunk_next
.Lgui_chunk_write:
    rcall .Lgui_chunk_size
    movw r18,r22
    movw r22,r28
    rcall .Lgui_write
.Lgui_chunk_next:
    inc r29
    inc r16
    cpi r16,3
    brne .Lgui_chunk
    ldi r24,lo8(loader_input)
    ldi r25,hi8(loader_input)
    ldi r22,lo8(478)
    ldi r23,hi8(478)
    call ReadExact
    tst r24
    breq .Lgui_read_error
    ldi r22,lo8(130690)
    ldi r23,hi8(130690)
    ldi r18,lo8(378)
    ldi r19,hi8(378)
    rcall .Lgui_write
    /* Gameplay cues overlap the frontend mouth/title archive. */
    tst r17
    breq .Lgui_success
    ldi r22,lo8(119895)
    ldi r23,hi8(119895)
    ldi r20,lo8(loader_input+378)
    ldi r21,hi8(loader_input+378)
    ldi r18,100
    clr r19
    ldi r24,1
    call SpiRamWriteFrom
.Lgui_success:
    clr r24
    rjmp .Lgui_return
.Lgui_open_error:
    ldi r24,23
    rjmp .Lgui_return
.Lgui_read_error:
    ldi r24,24
.Lgui_return:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lgui_chunk_size:
    clr r22
    ldi r23,1
    cpi r16,2
    brne 1f
    ldi r22,1
    clr r23
1:  ret
.Lgui_write:
    ldi r20,lo8(loader_input)
    ldi r21,hi8(loader_input)
    ldi r24,1
    jmp SpiRamWriteFrom
.size GuiLoad,.-GuiLoad
.section .progmem.data.gui_loader,"a",@progbits
#if !GAUNTLET_BL5
.Lgui_filename: .asciz "GUI.DAT"
#endif
#endif
