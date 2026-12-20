/* Native source-timestamped APU counter bus, not an original opcode runner.
 * All APIs: r25:r24=context, preserve r2-r17/Y, r1=0; r24=status.
 * reset: power model and timestamp zero.
 * sync: r21:r18=32-bit little-endian source CPU timestamp;
 *       r22/r23=elapsed quarter/half clocks on success.
 * read/write: same timestamp, r23:r22=source address, r26=open-bus/write byte.
 * read returns r22=value. Only $4015 reads are supported. Writes support
 * $4000..$4013/$4015/$4017, excluding DMC enable. Failed calls change no state.
 * A scheduler must service at least every 65535 source clocks. The timestamp
 * provider and production source-device callback binding remain separate.
 */
#include "source_abi.h"
#include "apu_bus.h"
SPUBLIC spy_apu_bus_reset,.Lreset
SPUBLIC spy_apu_bus_sync,.Lsync
.macro BPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r12,r26
    mov r16,r22
    mov r17,r23
    call \target
    SLEAVE
.endm
BPUBLIC spy_apu_bus_read,.Lread
BPUBLIC spy_apu_bus_write,.Lwrite

.section .text.spy_apu_bus,"ax",@progbits
.Lreset:
    movw r24,r14
    call spy_apu_reset
    movw r28,r14
    std Y+SPY_APU_BUS_CLOCK,r1
    std Y+SPY_APU_BUS_CLOCK+1,r1
    std Y+SPY_APU_BUS_CLOCK+2,r1
    std Y+SPY_APU_BUS_CLOCK+3,r1
    ret
.Lsync:
    movw r28,r14
    movw r22,r18
    movw r30,r20
    ldd r0,Y+SPY_APU_BUS_CLOCK
    sub r22,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+1
    sbc r23,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+2
    sbc r30,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+3
    sbc r31,r0
    or r30,r31
    breq .Ltime_valid
    ldi r24,3
    ret
.Ltime_valid:
    std Y+SPY_APU_BUS_CLOCK,r18
    std Y+SPY_APU_BUS_CLOCK+1,r19
    std Y+SPY_APU_BUS_CLOCK+2,r20
    std Y+SPY_APU_BUS_CLOCK+3,r21
    movw r24,r14
    jmp spy_apu_advance
.Lread:
    cpi r17,0x40
    brne .Lunsupported
    cpi r16,0x15
    brne .Lunsupported
    call .Lsync
    tst r24
    brne .Lreturn
    movw r24,r14
    mov r20,r12
    jmp spy_apu_status
.Lwrite:
    cpi r17,0x40
    brne .Lunsupported
    cpi r16,0x14
    brlo .Lwrite_valid
    cpi r16,0x17
    breq .Lwrite_valid
    cpi r16,0x15
    brne .Lunsupported
    sbrc r12,4
    rjmp .Lunsupported
.Lwrite_valid:
    call .Lsync
    tst r24
    brne .Lreturn
    movw r24,r14
    mov r22,r16
    mov r23,r17
    mov r20,r12
    jmp spy_apu_write
.Lunsupported:
    ldi r24,2
.Lreturn:
    ret
