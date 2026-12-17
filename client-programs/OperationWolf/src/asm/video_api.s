/* Mode setup is performed by the game before scanout is enabled. */
.section .text.wolf_video_api,"ax",@progbits
.global InitializeVideoMode,DisplayLogo,ClearVram,VideoModeVsync
InitializeVideoMode:
DisplayLogo:
ClearVram:
VideoModeVsync:
    ret
