/* Three mission sprite forms occupy bank-zero row holes 80..111.
 * Only sprite pixels use SPI; source scripts/descriptors stay in AVR flash. */
#include <avr/io.h>
/* The linker clears the gap between initialized data and the aligned palette.
 * Its first 128 bytes are the sprite cache; build.py verifies the bounds. */
.set wolf_sprite_cache,__bss_start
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
     * The low bit marks validity; show_stage clears tags before atlas loading.
     * Preserve r18 (sprite X); other caller-saved registers are scratch. */
    push r18
    mov r18,r24
    mov r25,r30
    andi r25,15
    push r25
    andi r30,240
    /* All atlas replacements are preceded by WolfAtlasReset. */
    ori r30,1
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
    /* Tile-group index = atlas offset / 64 (0..95). Divide by three
     * exactly using floor(n*171/512), replacing the 192-byte address table.
     * Each row has three 64-byte chunks at SPI columns 320,384,448.
     */
    movw r22,r30
    .rept 6
    lsr r23
    ror r22
    .endr
    mov r24,r22
    ldi r25,171
    mul r24,r25
    mov r23,r1
    clr r1
    lsr r23
    mov r25,r23
    lsl r25
    add r25,r23
    sub r22,r25
    swap r22
    lsl r22
    lsl r22
    subi r22,-64
    lsl r23
    subi r23,-0xa1
    pop r25
    add r22,r25
    adc r23,r1
    ldi r20,lo8(wolf_sprite_cache)
    ldi r21,hi8(wolf_sprite_cache)
    mov r24,r18
    swap r24
    add r20,r24
    adc r21,r1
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
    mov r24,r18
    swap r24
    add r26,r24
    adc r27,r1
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

.section .text.WolfSceneryReset,"ax",@progbits
.global WolfSceneryReset
WolfSceneryReset:
    sts wolf_scenery_pending,r1
    sts wolf_scenery_pending+1,r1
    sts wolf_scenery_pending+2,r1
    sts wolf_scenery_pending+3,r1
    sts wolf_scenery_phase,r1
    ret
