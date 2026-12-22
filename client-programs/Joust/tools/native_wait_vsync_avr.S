/* Signed int count; zero/negative requests perform no flag callbacks.
 * The initial flag is consumed as C does: there is no clear on entry.
 * Flag callbacks may clobber all caller registers. */
.section .text.WaitVsync,"ax",@progbits
.global WaitVsync
.type WaitVsync,@function
WaitVsync:
    cp r1,r24
    cpc r1,r25
    brge .Lwait_return
    push r28
    push r29
    movw r28,r24
.Lwait_poll:
    call GetVsyncFlag
    tst r24
    breq .Lwait_poll
    call ClearVsyncFlag
    sbiw r28,1
    brne .Lwait_poll
    pop r29
    pop r28
.Lwait_return:
    ret
.size WaitVsync,.-WaitVsync
