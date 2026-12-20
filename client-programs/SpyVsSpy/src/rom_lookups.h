#pragma once
/* Optional resident-size build: Z addresses the original $8000..$FFFF PRG,
 * already cached from the single UZE payload. Match LPM's register/flag ABI.
 * The caller owns SPI; this is not an interrupt-safe bus arbitration layer. */
.macro SPY_ROM_LPM reg,advance=0
    push r0
    .if \advance
    call spy_rom_lpm_post
    .else
    call spy_rom_lpm
    .endif
    mov \reg,r0
    pop r0
.endm
