#include "../src/source_abi.h"
#include "ending_fixture.S"
/* Repeated explicit original audio ticks, test-only. Count zero means 256. */
.section .text.test_audio_ticks,"ax",@progbits
.global test_audio_ticks_cd06
test_audio_ticks_cd06:
    SENTER
    mov r16,r20
.Laudio_ticks:
    SCALL spy_audio_tick_cd06
    tst r24
    brne .Laudio_return
    dec r16
    brne .Laudio_ticks
.Laudio_return:
    SLEAVE
