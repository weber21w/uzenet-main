/* Final sync/flag publication for blank, loading and join HUD screens. */
#include <avr/io.h>
.section .text.fc_frame_finish,"ax",@progbits
.global fc_frame_finish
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
    ret
