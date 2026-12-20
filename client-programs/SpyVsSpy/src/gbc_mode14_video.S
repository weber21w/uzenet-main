/* Keep calibrated kernel CALL/JMP widths while using the selected Mode14
 * assembly implementation. No source CPU interpreter or flash handoff. */
.macro call target
    .word 0x940e,pm(\target)
.endm
.macro jmp target
    .word 0x940c,pm(\target)
.endm
#include <uzeboxVideoEngineCore.s>
