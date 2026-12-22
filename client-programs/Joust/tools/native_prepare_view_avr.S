/* Foreground view preparation and background seeding. Ordinary AVR ABI,
 * no saved registers, local frame, or permanent scratch.
 */
#define BITMAP_BYTES ((20*((FRAME_LINES+7)/8)+7)/8)
.section .text.joust_native_build_view,"ax",@progbits
.global joust_native_build_view
.type joust_native_build_view,@function
joust_native_build_view:
    sts joust_native_cell_count,r1
    sts joust_native_sprite_overflow,r1
    sts joust_native_admitted_birds,r1
    sts joust_native_admitted_birds+1,r1
    sts planned_blits,r1
    sts planned_work,r1
    sts planned_work+1,r1
    sts joust_native_rejected,r1
    sts joust_native_rejected+1,r1
    sts joust_native_rejected+2,r1
    ldi r30,lo8(joust_native_tile_scratch)
    ldi r31,hi8(joust_native_tile_scratch)
    ldi r24,BITMAP_BYTES
1:  st Z+,r1
    dec r24
    brne 1b
    call JoustObjectPlanReset
    lds r24,joust_frontend_mode
    cpi r24,2
    breq .Lprepare_objects
    cpi r24,3
    breq .Lprepare_objects
    cpi r24,5
    breq .Lprepare_objects
    ret
.Lprepare_objects:
    jmp JoustPlanObjects
.size joust_native_build_view,.-joust_native_build_view
.section .text.JoustSeedBackground,"ax",@progbits
.global JoustSeedBackground
.type JoustSeedBackground,@function
JoustSeedBackground:
    ldi r24,lo8(pm(JoustMarkBackgroundTile))
    ldi r25,hi8(pm(JoustMarkBackgroundTile))
    clr r22
    clr r23
    call JoustView_VisitBackgroundPatches
    ldi r24,lo8(pm(JoustMarkShakeSpan))
    ldi r25,hi8(pm(JoustMarkShakeSpan))
    clr r22
    clr r23
    jmp JoustView_VisitShakeSpans
.size JoustSeedBackground,.-JoustSeedBackground
