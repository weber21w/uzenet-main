/* Public release identity used by the official ROM catalog and updater. */
#include "rom_identity.inc"
.section .progmem.wolf_identity,"a",@progbits
.global wolf_rom_identity
wolf_rom_identity:
    .ascii "UZROMID1"
    .ascii OW_ROM_ID
    .long OW_ROM_BUILD
