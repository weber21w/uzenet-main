/* Window coordination, ordinary AVR ABI. One stack byte retains the needed
 * line count across callbacks; no saved registers or persistent scratch.
 */
.section .text.JoustWaitCompositorWindow,"ax",@progbits
.global JoustWaitCompositorWindow
.type JoustWaitCompositorWindow,@function
JoustWaitCompositorWindow:
    lds r24,planned_work
    lds r25,planned_work+1
    lds r22,joust_native_sprite_overflow
    andi r22,127
    lds r20,planned_blits
    call JoustCompositorLines
    push r24
    call GetVsyncFlag
    tst r24
    brne .Lwindow_pending
    call JoustBlankLinesRemaining
    pop r18
    cp r24,r18
    brlo .Lwindow_wait
    ret
.Lwindow_pending:
    pop r18
.Lwindow_wait:
    jmp JoustWaitFreshVsync
.size JoustWaitCompositorWindow,.-JoustWaitCompositorWindow
