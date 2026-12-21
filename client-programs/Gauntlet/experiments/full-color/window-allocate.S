/* Cold-window allocator. Legacy IDs below FC_FLASH_COUNT are flash patterns;
 * subsequent IDs index FC_BACKGROUND_TILES_BASE. At most 128 IDs and
 * 64 unique RAM patterns are permitted by this prototype's input contract.
 * FC_WORLD_MAP uses render-ready flash IDs 64..127 and RAM IDs 0..63.
 * Borrow HUD bytes 0x501..0x580 as ID->slot dictionary, then rebuild HUD.
 * Resolves both map regions in place; uploads each RAM pattern once.
 */
#include "spi-layout.h"
.global FullColorWindowAllocate
FullColorWindowAllocate:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
#ifdef FC_RAM_PATTERN_COUNT
#if FC_WORLD_MAP
    ldi r26,lo8(0x501)
    ldi r27,hi8(0x501)
#else
    ldi r26,lo8(0x501+FC_FLASH_COUNT)
    ldi r27,hi8(0x501+FC_FLASH_COUNT)
#endif
    ldi r18,255
    ldi r24,FC_RAM_PATTERN_COUNT
0:  st X+,r18
    dec r24
    brne 0b
    ldi r26,0x81
    ldi r27,5
    ldi r24,FC_BACKGROUND_GROUP_COUNT
#else
    ldi r26,1
    ldi r27,5
    ldi r18,255
#ifdef FC_BACKGROUND_GROUP_COUNT
    ldi r24,128+FC_BACKGROUND_GROUP_COUNT
#else
    ldi r24,128
#endif
#endif
1:  st X+,r18
    dec r24
    brne 1b
    clr r14
    ldi r28,0
    ldi r29,1
    ldi r24,lo8(0x100+744)
    mov r16,r24
    ldi r24,hi8(0x100+744)
    mov r17,r24
    rcall .Lallocate_region
    ldi r28,lo8(FC_LAST_ROW)
    ldi r29,hi8(FC_LAST_ROW)
    ldi r24,lo8(FC_LAST_ROW+31)
    mov r16,r24
    ldi r24,hi8(FC_LAST_ROW+31)
    mov r17,r24
    rcall .Lallocate_region
    mov r24,r14
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lallocate_region:
    ld r18,Y
#if FC_WORLD_MAP
    sbrs r18,6
    rjmp .Lallocate_ram
.Lallocate_store:
    st Y+,r18
    cp r28,r16
    cpc r29,r17
    brne .Lallocate_region
    ret
.Lallocate_ram:
#else
    cpi r18,FC_FLASH_COUNT
    brlo .Lallocate_flash
#endif
    mov r15,r18
    ldi r30,1
    ldi r31,5
    add r30,r18
    /* IDs are below 128: 0x501 + ID never crosses the page. */
    ld r18,Z
    cpi r18,255
    brne .Lallocate_store
    st Z,r14
    mov r22,r15
#if !FC_WORLD_MAP
    subi r22,FC_FLASH_COUNT
#endif
    ldi r18,32
    mul r22,r18
    movw r22,r0
    clr r1
#if (FC_BACKGROUND_TILES_BASE & 255)
    subi r22,lo8(-FC_BACKGROUND_TILES_BASE)
    sbci r23,hi8(-FC_BACKGROUND_TILES_BASE)
#elif (FC_BACKGROUND_TILES_BASE & 65535)
    /* Page-aligned bank starts need only the high-byte adjustment. */
    subi r23,hi8(-FC_BACKGROUND_TILES_BASE)
#endif
    ldi r24,(FC_BACKGROUND_TILES_BASE >> 16)
    mov r20,r14
#ifdef FC_BACKGROUND_ALIAS
    call FullColorBackgroundLoad
#else
    call FullColorTileLoad
#endif
    mov r18,r14
    inc r14
    rjmp .Lallocate_store
#if !FC_WORLD_MAP
.Lallocate_flash:
    subi r18,-64
.Lallocate_store:
    st Y+,r18
    cp r28,r16
    cpc r29,r17
    brne .Lallocate_region
    ret
#endif
