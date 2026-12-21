/* Resolve byte pattern IDs in-place to renderer descriptors using a fixed
 * 256-byte, page-aligned flash dictionary. Main 744 bytes + guard 31 bytes.
 * C ABI, no scratch SRAM. All IDs must be allocated by the scene dictionary
 * before calling; this does not allocate cache slots or composite pixels.
 */
.global FullColorWindowResolve
FullColorWindowResolve:
    ldi r26,0
    ldi r27,1
    ldi r24,lo8(744)
    ldi r25,hi8(744)
    rcall 1f
    ldi r26,lo8(FC_LAST_ROW)
    ldi r27,hi8(FC_LAST_ROW)
    ldi r24,31
    clr r25
1:  ldi r31,hi8(FC_PATTERN_TABLE)
2:  ld r30,X
    lpm r18,Z
    st X+,r18
    sbiw r24,1
    brne 2b
    ret
