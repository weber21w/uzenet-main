/* Source-buffer reads for the original native $930C..$959A PPU producer
 * when the complete source RAM is authoritative in internal SRAM.
 * Link with --wrap=SpiRamReadU8 in place of copying 2 KiB before every PPU
 * tick. Only physical SPI $10000..$107FF maps to the live source image;
 * all video registers/NT/palettes, assets and history keep actual SPI reads.
 * Explicit snapshot transfer uses the unaffected bulk SPI primitives.
 * ABI matches SpiRamReadU8: r24=bank,r23:r22=offset -> r24=byte,r25=0;
 * preserve every other register, as the kernel's read primitive does;
 * r1 remains zero. No new mutable state.
 */
#include "resident_state.h"
#include "storage_config.h"
#if SPY_BANKED_STATE
#error "Resident source PPU adapter requires flat source RAM"
#endif
.section .text.spy_resident_source_read,"ax",@progbits
.global spy_resident_source_read,__wrap_SpiRamReadU8
spy_resident_source_read:
__wrap_SpiRamReadU8:
    cpi r24,hh8(SPY_SPI_STATE)
    brne .Lexternal
    cpi r23,8
    brsh .Lexternal
    push r26
    push r27
    movw r26,r22
    subi r26,lo8(-SPY_RESIDENT_STATE_BASE)
    sbci r27,hi8(-SPY_RESIDENT_STATE_BASE)
    ld r24,X
    pop r27
    pop r26
    clr r25
    ret
.Lexternal:
    jmp __real_SpiRamReadU8
