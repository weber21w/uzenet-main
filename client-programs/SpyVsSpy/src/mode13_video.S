/* Keep the kernel's calibrated CALL/JMP widths while relaxing game logic.
 * All resident AVR targets fit15 word-address bits, so these fixed instruction
 * words have ordinary R_AVR_16_PM target relocations, not relaxable CALL ones.
 * Source kernel/video files are included unchanged, with their attribution.
 */
.macro call target
    .word 0x940e,pm(\target)
.endm
.macro jmp target
    .word 0x940c,pm(\target)
.endm
#include <uzeboxVideoEngineCore.s>
