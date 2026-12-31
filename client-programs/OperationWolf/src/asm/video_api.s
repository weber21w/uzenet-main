/* Mode setup is performed by the game before scanout is enabled. */
#include <avr/io.h>
.section .text.wolf_video_api,"ax",@progbits
.global InitializeVideoMode,DisplayLogo,ClearVram,VideoModeVsync
InitializeVideoMode:
    out _SFR_IO_ADDR(GPIOR0),r1
    /* Kernel defaults enable unused-pin pull-ups. Release the ESP's 3.3 V
     * PA7 line immediately, including throughout offline play. */
    cbi _SFR_IO_ADDR(DDRA),7
    cbi _SFR_IO_ADDR(PORTA),7
    /* Keep UART TX idle high when TXEN is off. New firmware treats a long
     * GPIO-low TX interval as BREAK/reset, including around a warm join. */
    sbi _SFR_IO_ADDR(PORTD),1
    /* The custom kernel bypasses stock sound initialization. Seed the
     * nonzero noise LFSR before interrupts start; zero would lock it silent. */
    jmp InitSound
DisplayLogo:
ClearVram:
VideoModeVsync:
    ret
