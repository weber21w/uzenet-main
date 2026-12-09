/* The kernel budgets four cycles for CALL VMODE_FUNC. GNU ld --relax may
 * otherwise replace it with a three-cycle RCALL, shortening the first line.
 * Emit CALL as words so the linker cannot change its timing. Keep the other
 * kernel calls fixed too; this wrapper does not alter the shared kernel.
 */
.macro call destination
    .word 0x940e
    .word pm(\destination)
.endm
/* Gate explicit kernel runtime critical sections as well. */
.macro cli
    call VideoSyncFence
    .word 0x94f8
.endm
#include "uzeboxVideoEngineCore.s"
