/* Mode setup is performed by the game before scanout is enabled. */
.section .text.wolf_video_api,"ax",@progbits
.global InitializeVideoMode,DisplayLogo,ClearVram,VideoModeVsync
InitializeVideoMode:
    /* The custom kernel bypasses stock sound initialization. Seed the
     * nonzero noise LFSR before interrupts start; zero would lock it silent. */
    jmp InitSound
DisplayLogo:
ClearVram:
VideoModeVsync:
    ret
