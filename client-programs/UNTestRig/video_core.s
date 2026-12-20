/* Keep the kernel's four-cycle CALL contract with --relax enabled elsewhere.
 * The ATmega644 has 64 KiB of flash, so this CALL word encoding covers its
 * full address space. Based on UNTool/video_core.s, without its CLI gates.
 */
#ifdef RIG_GUARD_SYNC_CALLS
.macro call destination
    .word 0x940e
    .word pm(\destination)
.endm
#endif
#include "uzeboxVideoEngineCore.s"
