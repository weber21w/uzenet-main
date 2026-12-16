/* uint32_t update(uint32_t crc, const uint8_t *p, uint8_t n).
   crc/return:r22..25, p:r20..21, n:r18. All touched registers are
   call-clobbered; no stack, r1, or input bytes are changed. */
.section .text.MmArchiveCrc32Update,"ax",@progbits
.global MmArchiveCrc32Update
.type MmArchiveCrc32Update,@function
MmArchiveCrc32Update:
    movw r30,r20
    tst r18
    breq 4f
1:  ld r19,Z+
    eor r22,r19
    ldi r20,8
2:  lsr r25
    ror r24
    ror r23
    ror r22
    brcc 3f
    ldi r19,0x20
    eor r22,r19
    ldi r19,0x83
    eor r23,r19
    ldi r19,0xb8
    eor r24,r19
    ldi r19,0xed
    eor r25,r19
3:  dec r20
    brne 2b
    dec r18
    brne 1b
4:  ret
.size MmArchiveCrc32Update,.-MmArchiveCrc32Update
