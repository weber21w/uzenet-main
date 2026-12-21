/* Common end of a kernel-owned picture. Included inline by frame-entry.S
 * so its HUD/world return falls straight into the final HSYNC; other frame
 * entries jump here with the same calibrated inter-line lead-in.
 * Deliberately inherits the including source's text section.
 */
#include <avr/io.h>
.global fc_frame_finish,fc_frame_exit
fc_frame_finish:
    call fc_hsync_pulse
    lds r30,fc_sync_flags
    ori r30,1
    ldi r20,2
    eor r30,r20
    sts fc_sync_flags,r30
    ldi r16,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    clr r1
fc_frame_exit:
    ret
