/* Three mission sprite forms occupy bank-zero row holes 80..111.
 * Only sprite pixels use SPI; source scripts/descriptors stay in AVR flash. */
#include <avr/io.h>
.section .data
/* Occupy the existing gap before the aligned scanout palette. */
wolf_sprite_cache: .space 128
.section .bss.wolf_sprite_tags,"aw",@nobits
wolf_sprite_tags: .space 16
.section .text.wolf_asset_reads,"ax",@progbits
.global WolfReadAtlas
.global WolfAtlasReset
WolfAtlasReset:
    ldi r26,lo8(wolf_sprite_tags)
    ldi r27,hi8(wolf_sprite_tags)
    ldi r24,16
1:  st X+,r1
    dec r24
    brne 1b
    ret
.Lasset_wait:
    lds r24,video_ready
    tst r24
    breq .Lasset_safe
    lds r24,sync_phase
    tst r24
    breq .Lasset_safe
    lds r24,sync_pulse
    cpi r24,37
    brlo .Lasset_safe
    cpi r24,207
    brlo .Lasset_wait
.Lasset_safe:
    ldi r24,1
    sts video_busy,r24
    ret
WolfReadAtlas:
    /* Z is the atlas byte offset, r24 the position in the eight-sprite row
     * list. Cache a complete 4x8 tile for reuse over adjacent raster rows.
     * Mission number occupies the otherwise zero low bits of each tag.
     * Preserve r18 (sprite X); other caller-saved registers are scratch. */
    push r18
    mov r18,r24
    mov r25,r30
    andi r25,15
    push r25
    andi r30,240
    lds r24,wolf_game+0x5a
    tst r24
    breq .Lasset_normal_tag
    ldi r24,6
    rjmp .Lasset_tag
.Lasset_normal_tag:
    lds r24,wolf_game+0x102
.Lasset_tag:
    inc r24
    or r30,r24
    ldi r26,lo8(wolf_sprite_tags)
    ldi r27,hi8(wolf_sprite_tags)
    add r26,r18
    adc r27,r1
    add r26,r18
    adc r27,r1
    ld r20,X+
    ld r21,X+
    cp r20,r30
    cpc r21,r31
    breq .Lcache_read
    st -X,r31
    st -X,r30
    andi r30,240
    push r18
    mov r25,r30
    andi r25,48
    push r25
    movw r22,r30
    .rept 5
    lsr r23
    ror r22
    .endr
    andi r22,254
    ldi r30,lo8(wolf_atlas_pages)
    ldi r31,hi8(wolf_atlas_pages)
    add r30,r22
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    pop r25
    add r22,r25
    adc r23,r1
    ldi r20,lo8(wolf_sprite_cache)
    ldi r21,hi8(wolf_sprite_cache)
    ldi r24,16
    mul r18,r24
    add r20,r0
    adc r21,r1
    clr r1
    rcall .Lasset_wait
    clr r24
    ldi r18,16
    clr r19
    call SpiRamReadInto
    sts video_busy,r1
    pop r18
.Lcache_read:
    ldi r26,lo8(wolf_sprite_cache)
    ldi r27,hi8(wolf_sprite_cache)
    ldi r24,16
    mul r18,r24
    add r26,r0
    adc r27,r1
    clr r1
    pop r25
    add r26,r25
    adc r27,r1
    ld r24,X+
    ld r25,X
    pop r18
    ret

.global WolfBackground
.type WolfBackground,@function
WolfBackground:
    /* y=r24, camera=r22, byte offset=r20, count=r18. Only a span
     * crossing immutable column 192 needs the general split routine. */
    mov r25,r22
    clr r23
    add r25,r20
    adc r23,r1
    tst r23
    brne .Lbackground_address
    cpi r25,192
    brsh .Lbackground_address
    ldi r26,192
    sub r26,r25
    cp r26,r18
    brsh .Lbackground_address
    rjmp .Lbackground_split
.Lbackground_address:
    mov r27,r24
    lsl r27
    inc r27
    mov r22,r25
    tst r23
    brne .Lbackground_bank1
    cpi r22,192
    brsh .Lbackground_bank1
    clr r24
    rjmp .Lbackground_offset
.Lbackground_bank1:
    ldi r24,1
    subi r22,192
    sbci r23,0
.Lbackground_offset:
    ldi r26,64
    add r22,r26
    adc r23,r1
    add r23,r27
    ldi r20,lo8(work)
    ldi r21,hi8(work)
    clr r19
    push r24
    rcall .Lasset_wait
    pop r24
    call SpiRamReadInto
    sts video_busy,r1
    ret
.Lbackground_split:
    /* Crossing column 192 needs two reads into one complete compose span.
     * Keep row, first length and remainder in call-preserved registers. */
    push r16
    push r17
    push r28
    mov r16,r26
    mov r17,r18
    sub r17,r16
    mov r28,r24
    lsl r28
    inc r28
    mov r22,r25
    subi r22,-64
    mov r23,r28
    mov r18,r16
    clr r19
    ldi r20,lo8(work)
    ldi r21,hi8(work)
    rcall .Lasset_wait
    clr r24
    call SpiRamReadInto
    sts video_busy,r1
    ldi r22,64
    mov r23,r28
    ldi r20,lo8(work)
    ldi r21,hi8(work)
    add r20,r16
    adc r21,r1
    mov r18,r17
    clr r19
    rcall .Lasset_wait
    ldi r24,1
    call SpiRamReadInto
    sts video_busy,r1
    pop r28
    pop r17
    pop r16
    ret
.size WolfBackground,.-WolfBackground

.global WolfWorldWrite
.type WolfWorldWrite,@function
WolfWorldWrite:
    /* bank=r24, y=r22, camera=r20, offset=r18, count=r16. */
    mov r25,r22
    lsl r25
    mov r22,r20
    clr r23
    add r22,r18
    adc r23,r1
    add r23,r25
    mov r18,r16
    clr r19
    ldi r20,lo8(work)
    ldi r21,hi8(work)
    push r24
    rcall .Lasset_wait
    pop r24
    call SpiRamWriteFrom
    sts video_busy,r1
    ret
.size WolfWorldWrite,.-WolfWorldWrite
