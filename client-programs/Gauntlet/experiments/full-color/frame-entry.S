/* Experimental VMODE entry for the existing kernel's register-saving ISR.
 * Timer1 stays in CTC mode; interrupts remain disabled during visible lines.
 * The caller preserves all registers. No second save frame or static SRAM.
 * FC_ENTRY_WAIT is calibrated against the selected kernel/mixer ISR path.
 * This fixed 192-line prototype expects the HUD/map/cache already populated.
 */
#ifndef FC_FLASH_TILES
#define FC_FLASH_TILES 0x4000
#endif
#include "raster-wait.h"
.global fc_frame_entry,fc_frame_exit,fc_frame_finish
fc_frame_entry:
    ldi r30,0
    ldi r31,1
    movw r10,r30
    ldi r30,0x21
    ldi r31,5
    movw r12,r30
    ldi r30,1
    movw r14,r30
    ldi r20,184
#ifdef FC_RUNTIME_ENTRY
    mov r1,r20
#endif
    lds r25,fc_yfine
    ldi r22,hi8(FC_FLASH_TILES)
    ldi r23,6
    fc_wait FC_ENTRY_WAIT-FC_DISPATCH_CYCLES
    call fc_hud_handoff
    /* The HUD/world RET plus this CALL has the same eight-cycle lead-in
     * as CALL timed_line + CALL hsync on every world scanline. */
#include "frame-finish.S"
