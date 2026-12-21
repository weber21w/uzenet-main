#include <avr/io.h>
#include "nes-cache.h"
/* Untimed foreground queue handling; original C remains in TAS builds. */
#if !GAUNTLET_TAS_COMPAT
.section .text.DoorNeighbor,"ax",@progbits
.global DoorNeighbor
.type DoorNeighbor,@function
/* slot r24, direction pointer r23:r22 (input 0..4). All four callees
 * preserve X, r19:r21 and Y: X holds the candidate tile, r20 the source,
 * r19 first the direction and then the list slot, r21 delta then kind.
 * ObjectX/MovingX use SPI; NesReadSlow preserves the cache access rules.
 * Keep the original read order and reload source coordinates each direction.
 * Only Y needs saving; the old C search saved twelve registers. */
DoorNeighbor:
    push r28
    push r29
    movw r28,r22
    mov r20,r24
.Lneighbor_direction:
    ld r19,Y
    tst r19
    brne .Lneighbor_probe
    ldi r24,128
    rjmp .Lneighbor_done
.Lneighbor_probe:
    dec r19
    st Y,r19
    mov r24,r20
    call ObjectX
    ldi r21,lo8(-8)
    sbrc r19,1
    neg r21
    sbrs r19,0
    add r24,r21
    lsr r24
    lsr r24
    mov r26,r24
    mov r24,r20
    ldi r25,5
    call NesReadSlow
    sbrc r19,0
    sub r24,r21
    lsr r24
    lsr r24
    mov r27,r24
    or r24,r26
    sbrc r24,0
    rjmp .Lneighbor_head
    mov r24,r26
    mov r22,r27
    call TerrainAt
    tst r24
    brne .Lneighbor_direction
.Lneighbor_head:
    mov r24,r26
    lsr r24
    ldi r25,1
    call NesReadSlow
.Lneighbor_node:
    mov r19,r24
    sbrc r19,7
    rjmp .Lneighbor_direction
    cpi r19,2
    brlo .Lneighbor_next
    ldi r25,5
    call NesReadSlow
    lsr r24
    lsr r24
    cp r24,r27
    brne .Lneighbor_next
    mov r24,r19
    ldi r25,4
    call NesReadSlow
    mov r21,r24
    mov r22,r24
    mov r24,r19
    call MovingX
    lsr r24
    lsr r24
    cp r24,r26
    brne .Lneighbor_next
    subi r21,13
    cpi r21,2
    brlo .Lneighbor_found
    rjmp .Lneighbor_direction
.Lneighbor_found:
    mov r24,r19
.Lneighbor_done:
    pop r29
    pop r28
    ret
.Lneighbor_next:
    mov r24,r19
    ori r24,128
    ldi r25,3
    call NesReadSlow
    rjmp .Lneighbor_node
.size DoorNeighbor,.-DoorNeighbor

.section .text.EraseDoor,"ax",@progbits
.global EraseDoor
.type EraseDoor,@function
EraseDoor:
    call EraseObject
#if GAUNTLET_DIAGNOSTICS
    lds r24,player_doors
    lds r25,player_doors+1
    adiw r24,1
    sts player_doors+1,r25
    sts player_doors,r24
#endif
    ret
.size EraseDoor,.-EraseDoor

.section .text.OpenKeyDoors,"ax",@progbits
.global OpenKeyDoors
.type OpenKeyDoors,@function
/* End zero always precedes end one. Reload end one and its peer after the
 * first mutation, including the case where the new first end equals it.
 * No saved-register frame. Only an active end uses two temporary bytes. */
OpenKeyDoors:
    lds r24,s240_cache+NES_CACHE_ZERO+19
    cpi r24,128
    brsh .Lkey_second
    lds r25,s240_cache+NES_CACHE_ZERO+20
    cp r24,r25
    breq .Lkey_second
    rcall .Lkey_advance
    sts s240_cache+NES_CACHE_ZERO+19,r24
.Lkey_second:
    lds r24,s240_cache+NES_CACHE_ZERO+20
    cpi r24,128
    brsh .Lkey_done
    lds r25,s240_cache+NES_CACHE_ZERO+19
    cp r24,r25
    brne .Lkey_advance_second
    ldi r24,128
    rjmp .Lkey_store_second
.Lkey_advance_second:
    rcall .Lkey_advance
.Lkey_store_second:
    sts s240_cache+NES_CACHE_ZERO+20,r24
.Lkey_done:
    ret
.Lkey_advance:
    push r24
    ldi r18,4
    push r18
    call EraseDoor
    in r30,_SFR_IO_ADDR(SPL)
    in r31,_SFR_IO_ADDR(SPH)
    ldd r24,Z+2
    movw r22,r30
    subi r22,-1
    sbci r23,-1
    call DoorNeighbor
    pop r0
    pop r0
    ret
.size OpenKeyDoors,.-OpenKeyDoors

.section .text.OpenNextDoor,"ax",@progbits
.global OpenNextDoor
.type OpenNextDoor,@function
/* Keep the unsigned byte subtraction gate, including wrapped head/tail
 * differences. Rejected work must not clear an already exhausted group. */
OpenNextDoor:
    lds r24,s240_cache+NES_CACHE_ZERO+22
    lds r25,s240_cache+NES_CACHE_ZERO+23
    sub r24,r25
    cpi r24,5
    brsh .Lnext_done
    lds r24,door_cursor
    cpi r24,128
    brsh .Lnext_clear
    mov r18,r24
    ldi r25,0
    subi r24,lo8(-(97088+0x580))
    sbci r25,hi8(-(97088+0x580))
    /* Byte SPI adapter preserves r18 for the slot being erased. */
    call SpiReadByte1
    sts door_cursor,r24
    mov r24,r18
    call EraseDoor
    lds r24,door_cursor
    cpi r24,128
    brlo .Lnext_done
.Lnext_clear:
    sts door_group,r1
.Lnext_done:
    ret
.size OpenNextDoor,.-OpenNextDoor
#endif
