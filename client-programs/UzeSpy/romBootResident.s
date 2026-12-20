/* Minimal wrappers for the published Bootlib 5.0.06+ ABI, as in kernel
 * bootlib.s. No compatibility FAT code: older loaders cannot chainload. */
#include <avr/io.h>
.section .text.RomBoot_Available,"ax",@progbits
.global RomBoot_Available
RomBoot_Available:
    ldi r30, lo8(0xF002)
    ldi r31, hi8(0xF002)
    lpm r24, Z+
    cpi r24, 0xB0
    brne 9f
    lpm r24, Z+
    cpi r24, 0x07
    brne 9f
    lpm r24, Z+
    cpi r24, 0x10
    brne 9f
    lpm r24, Z+
    cpi r24, 0xAD
    brne 9f
    lpm r24, Z+
    cpi r24, 0x50
    brlo 9f
    brne 8f
    lpm r24, Z+
    cpi r24, 6
    brlo 9f
8:  ldi r24, 1
    ret
9:  clr r24
    ret

.section .text.UzeBoot_Init,"ax",@progbits
.global UzeBoot_Init
UzeBoot_Init:
    call 0xF01C
    /* Restore shared SPI RAM speed just like FS_Init in kernel bootlib. */
    ldi r30, (1 << MSTR) | (1 << SPE)
    out _SFR_IO_ADDR(SPCR), r30
    ldi r30, (1 << SPI2X)
    out _SFR_IO_ADDR(SPSR), r30
    ret

.section .text.UzeBoot_SelectCluster,"ax",@progbits
.global UzeBoot_SelectCluster
UzeBoot_SelectCluster:
    jmp 0xF02A

.section .text.UzeBoot_Request,"ax",@progbits
.global UzeBoot_Request
UzeBoot_Request:
    jmp 0xF030
