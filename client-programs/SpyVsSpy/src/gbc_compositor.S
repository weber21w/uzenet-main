/* Native GBC scene compositor. Persistent SPI background records contain
 * 32 pixel bytes and eight original BG-nonzero masks. Cache overflow flushes
 * and evicts a slot; no sprite is discarded because the cache is full.
 * Pixel/flush work follows the Mode14 SPI renderer. No SM83 interpretation. */
#include <avr/io.h>
#ifdef GBC_LIVE_INPUT
#include "../data/gbc/live/config.inc"
#else
#include "../data/gbc/compositor/config.inc"
#endif
#ifdef GBC_TEST_CACHE_COUNT
#undef GBC_CACHE_COUNT
#define GBC_CACHE_COUNT GBC_TEST_CACHE_COUNT
#endif
.macro GB_EQ target
    brne .Lgb_skip\@
    rjmp \target
.Lgb_skip\@:
.endm
.macro GB_HS target
    brlo .Lgb_skip\@
    rjmp \target
.Lgb_skip\@:
.endm
.section .bss
.global gbc_cache,attributes,gbc_commands,gbc_sprite,gbc_header
.global gbc_live_count,gbc_peak,gbc_evictions,gbc_frame_index
gbc_cache: .skip GBC_CACHE_COUNT*40
#ifdef GBC_LIVE_INPUT
.global gbc_room_tiles,gbc_room_attrs,gbc_room_world,gbc_room_records
.global gbc_room_coords,gbc_room_special,gbc_room_doors
.global gbc_room_kind,gbc_room_view,gbc_room_fault
.set gbc_room_tiles,gbc_cache
.set gbc_room_attrs,gbc_cache+288
.set gbc_room_world,gbc_cache+576
.set gbc_room_records,gbc_cache+912
.set gbc_room_coords,gbc_cache+1008
.set gbc_room_special,gbc_cache+1011
.set gbc_room_doors,gbc_cache+1016
.set gbc_room_kind,gbc_cache+1020
.set gbc_room_view,gbc_cache+1021
.set gbc_room_fault,gbc_cache+1022
#endif
attributes: .skip 360
gbc_commands: .skip 320
gbc_sprite: .skip 80
gbc_header: .skip 8
gbc_masks: .skip 80
gbc_counts: .skip 72
gbc_cells: .skip GBC_CACHE_COUNT*2
gbc_live_count: .skip 1
gbc_peak: .skip 1
gbc_evictions: .skip 2
gbc_frame_index: .skip 1
.Lstage: .skip 1
.Levict_next: .skip 1
.Lslot: .skip 1
.Lcell: .skip 2
.Lcomposite: .skip 1
.Lfetch_addr: .skip 2
.Lfetch_dest: .skip 2
.Lfetch_rows: .skip 1
.Lbg_row: .skip 4
.Lpatch: .skip 5
.Lpatch_ptr: .skip 2
.Lpatch_count: .skip 1

.section .text.gbc_cache,"ax",@progbits
/* Cell r23:r22 -> slot r24 and tile base X. Preserve cell and low registers. */
gbc_cache_cell:
    push r22
    push r23
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r22
    adc r31,r23
    ld r24,Z
    cpi r24,254
    brsh .Lcache_miss
    andi r24,127
    st Z,r24
    rjmp .Lcache_pointer
.Lcache_miss:
    sts .Lcell,r22
    sts .Lcell+1,r23
    sts .Lcomposite,r1
    cpi r24,254
    brne .Lcache_choose
    lds r18,.Lstage
    sts .Lcomposite,r18
.Lcache_choose:
    lds r24,gbc_live_count
    cpi r24,GBC_CACHE_COUNT
    brsh .Lcache_evict
    mov r18,r24
    inc r18
    sts gbc_live_count,r18
    lds r19,gbc_peak
    cp r19,r18
    brsh .Lcache_chosen
    sts gbc_peak,r18
    rjmp .Lcache_chosen
.Lcache_evict:
    lds r24,.Levict_next
    sts .Lslot,r24
    mov r18,r24
    inc r18
    cpi r18,GBC_CACHE_COUNT
    brlo .Lcache_evict_next
    clr r18
.Lcache_evict_next:
    sts .Levict_next,r18
    mov r30,r24
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_cells))
    sbci r31,hi8(-(gbc_cells))
    ld r22,Z+
    ld r23,Z
    push r22
    push r23
    call gbc_flush_cell
    pop r23
    pop r22
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r22
    adc r31,r23
    ld r18,Z
    ldi r19,254
    sbrc r18,7
    ldi r19,255
    st Z,r19
    lds r18,gbc_evictions
    lds r19,gbc_evictions+1
    subi r18,255
    sbci r19,255
    sts gbc_evictions,r18
    sts gbc_evictions+1,r19
    lds r24,.Lslot
.Lcache_chosen:
    sts .Lslot,r24
    lds r22,.Lcell
    lds r23,.Lcell+1
    mov r30,r24
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_cells))
    sbci r31,hi8(-(gbc_cells))
    st Z+,r22
    st Z,r23
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r22
    adc r31,r23
    st Z,r24
    rcall .Lcache_base
    movw r20,r26
    rcall gbc_background_address
    ldi r24,0
    ldi r18,40
    clr r19
    call SpiRamReadInto
    lds r18,.Lcomposite
    tst r18
    breq .Lcache_fetch_done
    /* Revisit an evicted cell composed earlier in this field. Original
     * masks stay from the canonical record; recover its composed pixels. */
    lds r22,.Lcell
    lds r23,.Lcell+1
    rcall gbc_framebuffer_address
    sts .Lfetch_addr,r24
    sts .Lfetch_addr+1,r25
    lds r24,.Lslot
    rcall .Lcache_base
    sts .Lfetch_dest,r26
    sts .Lfetch_dest+1,r27
    ldi r18,8
    sts .Lfetch_rows,r18
.Lcache_read_row:
    lds r22,.Lfetch_addr
    lds r23,.Lfetch_addr+1
    lds r20,.Lfetch_dest
    lds r21,.Lfetch_dest+1
    ldi r24,1
    ldi r18,4
    clr r19
    call SpiRamReadInto
    subi r22,lo8(-80)
    sbci r23,hi8(-80)
    sts .Lfetch_addr,r22
    sts .Lfetch_addr+1,r23
    subi r20,lo8(-4)
    sbci r21,hi8(-4)
    sts .Lfetch_dest,r20
    sts .Lfetch_dest+1,r21
    lds r18,.Lfetch_rows
    dec r18
    sts .Lfetch_rows,r18
    brne .Lcache_read_row
.Lcache_fetch_done:
    lds r24,.Lslot
.Lcache_pointer:
    rcall .Lcache_base
    pop r23
    pop r22
    ret
.Lcache_base:
    ldi r18,40
    mul r24,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(gbc_cache))
    sbci r27,hi8(-(gbc_cache))
    ret
/* Cell r23:r22 -> canonical SPI address r23:r22. */
gbc_background_address:
    ldi r18,40
    mul r22,r18
    movw r24,r0
    mul r23,r18
    add r25,r0
    clr r1
    movw r22,r24
    ret
/* Cell -> scanout address r25:r24, original cell arguments retained. */
gbc_framebuffer_address:
    movw r24,r22
    clr r18
.Ldivide_cell:
    tst r25
    brne .Ldivide_more
    cpi r24,20
    brlo .Ldivide_done
.Ldivide_more:
    subi r24,20
    sbci r25,0
    inc r18
    rjmp .Ldivide_cell
.Ldivide_done:
    mov r21,r24
    lsl r21
    lsl r21
    ldi r19,160
    mul r18,r19
    movw r24,r0
    clr r1
    .rept 2
    lsl r24
    rol r25
    .endr
    add r24,r21
    adc r25,r1
    subi r25,lo8(-0x20)
    ret
gbc_flush_cell:
    rcall gbc_framebuffer_address
    subi r22,lo8(-(vram))
    sbci r23,hi8(-(vram))
    ldi r20,1
    jmp FlushRows

.section .text.gbc_flush_all,"ax",@progbits
/* Low register row/column iterators survive the borrowed Mode14 flush. */
gbc_flush_all:
    clr r2
.Lflush_slot:
    lds r18,gbc_live_count
    cp r2,r18
    brsh .Lflush_done
    mov r30,r2
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_cells))
    sbci r31,hi8(-(gbc_cells))
    ld r4,Z+
    ld r5,Z+
    movw r22,r4
    rcall gbc_framebuffer_address
    movw r12,r24
    mov r6,r21
    lsr r6
    lsr r6
    clr r3
.Lflush_run:
    inc r3
    inc r2
    inc r6
    lds r18,gbc_live_count
    cp r2,r18
    brsh .Lflush_emit
    ldi r18,20
    cp r6,r18
    brsh .Lflush_emit
    mov r30,r2
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_cells))
    sbci r31,hi8(-(gbc_cells))
    ld r22,Z+
    ld r23,Z
    movw r24,r4
    add r24,r3
    adc r25,r1
    cp r22,r24
    cpc r23,r25
    breq .Lflush_run
.Lflush_emit:
    movw r24,r12
    movw r22,r4
    subi r22,lo8(-(vram))
    sbci r23,hi8(-(vram))
    mov r20,r3
    call FlushRows
    rjmp .Lflush_slot
.Lflush_done:
    ret

.section .text.gbc_admission,"ax",@progbits
gbc_admission:
    ldi r26,lo8(gbc_counts)
    ldi r27,hi8(gbc_counts)
    ldi r18,72
.Lcounts_clear:
    st X+,r1
    dec r18
    brne .Lcounts_clear
    clr r2
.Ladmit_object:
    rcall gbc_command_pointer
    ld r3,Z
    ldd r5,Z+3
    clr r10
    clr r11
    clr r6
    ldi r18,1
    mov r12,r18
    clr r13
    mov r18,r3
    cpi r18,160
    brsh .Ladmit_store
.Ladmit_row:
    mov r18,r3
    add r18,r6
    subi r18,16
    cpi r18,144
    brsh .Ladmit_next
    mov r19,r18
    lsr r19
    ldi r26,lo8(gbc_counts)
    ldi r27,hi8(gbc_counts)
    add r26,r19
    adc r27,r1
    ld r20,X
    mov r21,r20
    sbrc r18,0
    swap r20
    andi r20,15
    cpi r20,10
    brsh .Ladmit_next
    inc r20
    sbrc r18,0
    rjmp .Ladmit_high
    andi r21,240
    or r20,r21
    rjmp .Ladmit_count
.Ladmit_high:
    swap r20
    andi r21,15
    or r20,r21
.Ladmit_count:
    st X,r20
    or r10,r12
    or r11,r13
.Ladmit_next:
    lsl r12
    rol r13
    inc r6
    cp r6,r5
    brlo .Ladmit_row
.Ladmit_store:
    mov r30,r2
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_masks))
    sbci r31,hi8(-(gbc_masks))
    st Z+,r10
    st Z,r11
    inc r2
    ldi r18,40
    cp r2,r18
    brlo .Ladmit_object
    ret
gbc_command_pointer:
    mov r30,r2
    clr r31
    .rept 3
    lsl r30
    rol r31
    .endr
    subi r30,lo8(-(gbc_commands))
    sbci r31,hi8(-(gbc_commands))
    ret

.macro GBC_PIXEL source, high=0
    sbrs r9,7
    rjmp .Lpixel_next\@
    mov r18,r7
    cpi r18,8
    brlo .Lpixel_next\@
    cpi r18,168
    brsh .Lpixel_next\@
    mov r17,\source
    .if \high
    swap r17
    .endif
    andi r17,15
    tst r27
    brne .Lpixel_ready\@
    rcall gbc_resolve_pixel
.Lpixel_ready\@:
    sbrs r16,7
    rjmp .Lpixel_merge\@
    /* A higher-priority OBJ behind BG must also erase any lower OBJ. */
    mov r30,r7
    andi r30,7
    lsr r30
    clr r31
    subi r30,lo8(-(.Lbg_row))
    sbci r31,hi8(-(.Lbg_row))
    ld r17,Z
    sbrs r7,0
    swap r17
    andi r17,15
.Lpixel_merge\@:
    ld r18,X
    sbrc r7,0
    rjmp .Lpixel_low\@
    swap r17
    andi r18,15
    rjmp .Lpixel_write\@
.Lpixel_low\@:
    andi r18,240
.Lpixel_write\@:
    or r17,r18
    st X,r17
.Lpixel_next\@:
    lsl r9
    lsl r16
    inc r7
    sbrs r7,0
    adiw r26,1
    mov r18,r7
    andi r18,7
    brne .Lpixel_same\@
    clr r26
    clr r27
.Lpixel_same\@:
.endm
.macro GBC_PAIR source, next=0
    /* Destination is byte-aligned; retain source opacity separately because
     * native color zero can be an opaque cartridge color. */
    mov r18,r9
    andi r18,192
    breq .Lpair_next\@
    mov r18,r7
    cpi r18,8
    brlo .Lpair_next\@
    cpi r18,168
    brsh .Lpair_next\@
    mov r17,\source
    .ifnc \next,0
    swap r17
    andi r17,240
    mov r18,\next
    swap r18
    andi r18,15
    or r17,r18
    .endif
    tst r27
    brne .Lpair_ready\@
    rcall gbc_resolve_pixel
.Lpair_ready\@:
    mov r18,r16
    and r18,r9
    andi r18,192
    breq .Lpair_merge\@
    mov r30,r7
    andi r30,7
    lsr r30
    clr r31
    subi r30,lo8(-(.Lbg_row))
    sbci r31,hi8(-(.Lbg_row))
    ld r20,Z
    ldi r19,255
    sbrc r18,7
    andi r19,15
    sbrc r18,6
    andi r19,240
    and r17,r19
    com r19
    and r20,r19
    or r17,r20
.Lpair_merge\@:
    ldi r19,255
    sbrc r9,7
    andi r19,15
    sbrc r9,6
    andi r19,240
    ld r18,X
    and r18,r19
    or r18,r17
    st X,r18
.Lpair_next\@:
    .rept 2
    lsl r9
    lsl r16
    inc r7
    .endr
    adiw r26,1
    mov r18,r7
    andi r18,7
    brne .Lpair_same\@
    clr r26
    clr r27
.Lpair_same\@:
.endm
.section .text.gbc_draw_objects,"ax",@progbits
gbc_draw_objects:
    ldi r18,39
    mov r2,r18
.Ldraw_object:
    rcall gbc_command_pointer
    ld r3,Z
    ldd r4,Z+1
    ldd r8,Z+2
    ldd r5,Z+3
    ldd r22,Z+4
    ldd r23,Z+5
    mov r18,r4
    tst r18
    GB_EQ .Ldraw_next_object
    cpi r18,168
    GB_HS .Ldraw_next_object
    mov r30,r2
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(gbc_masks))
    sbci r31,hi8(-(gbc_masks))
    ld r10,Z+
    ld r11,Z
    mov r18,r10
    or r18,r11
    GB_EQ .Ldraw_next_object
    ldi r18,5
    mul r5,r18
    movw r18,r0
    clr r1
    ldi r20,lo8(gbc_sprite)
    ldi r21,hi8(gbc_sprite)
    ldi r24,0
    call SpiRamReadInto
    clr r6
.Ldraw_row:
    lsr r11
    ror r10
    brcs .Ldraw_visible_row
    rjmp .Ldraw_next_row
.Ldraw_visible_row:
    ldi r18,5
    mul r6,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(gbc_sprite))
    sbci r31,hi8(-(gbc_sprite))
    ld r12,Z+
    ld r13,Z+
    ld r14,Z+
    ld r15,Z+
    ld r9,Z
    mov r7,r4
    clr r26
    clr r27
    clr r16
    mov r18,r3
    add r18,r6
    subi r18,16
    .rept 3
    lsr r18
    .endr
    ldi r19,20
    mul r18,r19
    movw r28,r0
    clr r1
    sbrc r7,0
    rjmp .Ldraw_odd
    GBC_PAIR r12
    GBC_PAIR r13
    GBC_PAIR r14
    GBC_PAIR r15
    rjmp .Ldraw_next_row
.Ldraw_odd:
    GBC_PIXEL r12,1
    GBC_PAIR r12,r13
    GBC_PAIR r13,r14
    GBC_PAIR r14,r15
    GBC_PIXEL r15
.Ldraw_next_row:
    inc r6
    cp r6,r5
    breq .Ldraw_next_object
    rjmp .Ldraw_row
.Ldraw_next_object:
    dec r2
    brmi .Ldraw_done
    rjmp .Ldraw_object
.Ldraw_done:
    ret
gbc_resolve_pixel:
    movw r22,r28
    mov r18,r7
    subi r18,8
    .rept 3
    lsr r18
    .endr
    add r22,r18
    adc r23,r1
    rcall gbc_cache_cell
    clr r16
    ldi r30,lo8(attributes)
    ldi r31,hi8(attributes)
    add r30,r22
    adc r31,r23
    ld r18,Z
    or r18,r8
    sbrs r18,7
    rjmp .Lresolve_offset
    lds r18,gbc_header+7
    sbrs r18,0
    rjmp .Lresolve_offset
    mov r19,r3
    add r19,r6
    subi r19,16
    andi r19,7
    movw r30,r26
    adiw r30,32
    add r30,r19
    adc r31,r1
    ld r16,Z
    tst r16
    breq .Lresolve_offset
    push r26
    push r27
    rcall gbc_background_address
    lsl r19
    lsl r19
    add r22,r19
    adc r23,r1
    ldi r24,0
    ldi r20,lo8(.Lbg_row)
    ldi r21,hi8(.Lbg_row)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    pop r27
    pop r26
    mov r18,r7
    andi r18,7
.Lmask_align:
    tst r18
    breq .Lresolve_offset
    lsl r16
    dec r18
    rjmp .Lmask_align
.Lresolve_offset:
    mov r18,r3
    add r18,r6
    subi r18,16
    andi r18,7
    lsl r18
    lsl r18
    mov r19,r7
    andi r19,7
    lsr r19
    add r18,r19
    add r26,r18
    adc r27,r1
    ret

.section .text.gbc_compose_frame,"ax",@progbits
.global gbc_compose_frame,gbc_compositor_init
gbc_compose_frame:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
#ifndef GBC_LIVE_INPUT
    lds r18,gbc_frame_index
    ldi r19,8
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-GBC_TRACE_HEADERS)
    sbci r23,hi8(-GBC_TRACE_HEADERS)
    ldi r24,0
    ldi r20,lo8(gbc_header)
    ldi r21,hi8(gbc_header)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    lds r22,gbc_header
    lds r23,gbc_header+1
    ldi r24,0
    ldi r20,lo8(gbc_commands)
    ldi r21,hi8(gbc_commands)
    ldi r18,lo8(320)
    ldi r19,hi8(320)
    call SpiRamReadInto
    lds r22,gbc_header+2
    lds r23,gbc_header+3
    ldi r24,0
    ldi r20,lo8(live_palette)
    ldi r21,hi8(live_palette)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    sts gbc_live_count,r1
#else
    /* Native game code supplies commands/palette; source trace packets are
     * used only by the separate renderer regression fixture. */
    sts gbc_live_count,r1
#endif
    sts .Levict_next,r1
    sts .Lstage,r1
    rcall gbc_apply_patches
    clr r12
    clr r13
.Lrestore_old:
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r12
    adc r31,r13
    ld r18,Z
    cpi r18,254
    brne .Lrestore_next
    movw r22,r12
    rcall gbc_cache_cell
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r12
    adc r31,r13
    ori r24,128
    st Z,r24
.Lrestore_next:
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(360)
    cp r12,r18
    ldi r18,hi8(360)
    cpc r13,r18
    brlo .Lrestore_old
    ldi r18,1
    sts .Lstage,r18
    rcall gbc_admission
    rcall gbc_draw_objects
    rcall gbc_flush_all
    rcall gbc_finalize
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
gbc_finalize:
    /* Evicted entries were finalized when published. Visit only resident
     * slots; untouched map cells already retain their clean/dirty markers. */
    ldi r26,lo8(gbc_cells)
    ldi r27,hi8(gbc_cells)
    lds r20,gbc_live_count
    tst r20
    breq .Lfinal_done
.Lfinal_cell:
    ld r30,X+
    ld r31,X+
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r18,Z
    ldi r19,254
    sbrc r18,7
    ldi r19,255
    st Z,r19
    dec r20
    brne .Lfinal_cell
.Lfinal_done:
    ret
gbc_apply_patches:
    lds r18,gbc_header+6
    sts .Lpatch_count,r18
    tst r18
    GB_EQ .Lpatches_done
    lds r18,gbc_header+4
    sts .Lpatch_ptr,r18
    lds r18,gbc_header+5
    sts .Lpatch_ptr+1,r18
.Lpatch_record:
    lds r22,.Lpatch_ptr
    lds r23,.Lpatch_ptr+1
    ldi r24,0
    ldi r20,lo8(.Lpatch)
    ldi r21,hi8(.Lpatch)
    ldi r18,5
    clr r19
    call SpiRamReadInto
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
    sts .Lpatch_ptr,r22
    sts .Lpatch_ptr+1,r23
    lds r22,.Lpatch+3
    lds r23,.Lpatch+4
    ldi r24,0
    ldi r20,lo8(gbc_sprite)
    ldi r21,hi8(gbc_sprite)
    ldi r18,40
    clr r19
    call SpiRamReadInto
    lds r22,.Lpatch
    lds r23,.Lpatch+1
    rcall gbc_background_address
    ldi r24,0
    ldi r20,lo8(gbc_sprite)
    ldi r21,hi8(gbc_sprite)
    ldi r18,40
    clr r19
    call SpiRamWriteFrom
    lds r22,.Lpatch
    lds r23,.Lpatch+1
    ldi r30,lo8(attributes)
    ldi r31,hi8(attributes)
    add r30,r22
    adc r31,r23
    lds r18,.Lpatch+2
    st Z,r18
    rcall gbc_cache_cell
    lds r22,.Lpatch
    lds r23,.Lpatch+1
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r22
    adc r31,r23
    ori r24,128
    st Z,r24
    lds r18,.Lpatch_count
    dec r18
    sts .Lpatch_count,r18
    breq .Lpatches_done
    rjmp .Lpatch_record
.Lpatches_done:
    ret
gbc_compositor_init:
    sts gbc_live_count,r1
    sts .Levict_next,r1
    sts .Lstage,r1
    clr r12
    clr r13
.Linit_cell:
    movw r22,r12
    rcall gbc_cache_cell
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r12
    adc r31,r13
    ori r24,128
    st Z,r24
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(360)
    cp r12,r18
    ldi r18,hi8(360)
    cpc r13,r18
    brlo .Linit_cell
    rcall gbc_flush_all
    rjmp gbc_finalize
