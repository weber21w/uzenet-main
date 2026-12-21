/* Translate a complete native-ID viewport through the per-level resident
 * table. Shared flash tiles cost no RAM slot; other patterns upload once.
 * Input map contains native IDs 0..127. Return r24 used slots/r25 status:
 * 0 success, 1 capacity, 2 invalid ID. Caller owns busy until publication.
 * Dictionary borrows HUD 0x501..580. No static SRAM or persistent ROM writes.
 */
#include "spi-layout.h"
.section .text.FullColorCatalogWindow,"ax",@progbits
.global FullColorCatalogWindow
.type FullColorCatalogWindow,@function
FullColorCatalogWindow:
    .irp n,14,15,16,17,28,29
    push r\n
    .endr
    ldi r24,(FC_RESIDENT_TABLE_BASE >> 16)
    ldi r22,lo8(FC_RESIDENT_TABLE_BASE)
    ldi r23,hi8(FC_RESIDENT_TABLE_BASE)
    ldi r20,1
    ldi r21,5
    ldi r18,128
    clr r19
    call SpiRamReadInto
    clr r14
    ldi r28,0
    ldi r29,1
    ldi r18,lo8(0x100+744)
    mov r16,r18
    ldi r18,hi8(0x100+744)
    mov r17,r18
    rcall .Lcatalog_region
    tst r25
    brne .Lcatalog_done
    ldi r28,lo8(FC_LAST_ROW)
    ldi r29,hi8(FC_LAST_ROW)
    ldi r18,lo8(FC_LAST_ROW+31)
    mov r16,r18
    ldi r18,hi8(FC_LAST_ROW+31)
    mov r17,r18
    rcall .Lcatalog_region
.Lcatalog_done:
    mov r24,r14
    .irp n,29,28,17,16,15,14
    pop r\n
    .endr
    ret
.Lcatalog_region:
    ld r15,Y
    ldi r18,128
    cp r15,r18
    brsh .Lcatalog_invalid
    ldi r30,1
    ldi r31,5
    add r30,r15
    ld r18,Z
    cpi r18,254
    breq .Lcatalog_invalid
    cpi r18,255
    brne .Lcatalog_store
    ldi r18,64
    cp r14,r18
    brsh .Lcatalog_full
    st Z,r14
    ldi r18,32
    mul r15,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-FC_CATALOG_TILES_BASE)
    sbci r23,hi8(-FC_CATALOG_TILES_BASE)
    ldi r24,(FC_CATALOG_TILES_BASE >> 16)
    mov r20,r14
    call FullColorTileLoad
    mov r18,r14
    inc r14
.Lcatalog_store:
    st Y+,r18
    cp r28,r16
    cpc r29,r17
    brne .Lcatalog_region
    clr r25
    ret
.Lcatalog_full:
    ldi r25,1
    ret
.Lcatalog_invalid:
    ldi r25,2
    ret
.size FullColorCatalogWindow,.-FullColorCatalogWindow
