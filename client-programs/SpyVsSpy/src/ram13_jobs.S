/* Resident cooperative render support. No executable overlays. Saved work is
 * separate from the canonical game cache and from displayed RAM tiles. */
#include <avr/io.h>
#include "ram13_config.h"
.section .text.spy_r13_sparse_enter,"ax",@progbits
.global spy_r13_sparse_enter,spy_r13_sparse_leave
spy_r13_sparse_enter:
    pop r0
    pop r1
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r14,r24
    push r1
    push r0
    push r18
    ldi r18,0
    mov r1,r18
    pop r18
    ret
spy_r13_sparse_leave:
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret

.section .text.spy_r13_job_snapshot,"ax",@progbits
.global spy_r13_job_snapshot
/* Observability boundary: source cache is committed, canonical OAM/PPU now
 * define this job's picture. The next source tick cannot alter staged inputs. */
spy_r13_job_snapshot:
    lds r18,spy_oam_front_extent
    sts spy_r13_job_count,r18
    ret

.section .text.spy_r13_job_transfer,"ax",@progbits
.global spy_r13_job_save,spy_r13_job_load
spy_r13_job_save:
    ldi r30,lo8(pm(SpiRamWriteFrom))
    ldi r31,hi8(pm(SpiRamWriteFrom))
    rjmp .Ltransfer
spy_r13_job_load:
    ldi r30,lo8(pm(SpiRamReadInto))
    ldi r31,hi8(pm(SpiRamReadInto))
.Ltransfer:
    ldi r24,1
    ldi r22,lo8(SPY_R13_JOB_WORK)
    ldi r23,hi8(SPY_R13_JOB_WORK)
    ldi r20,lo8(SPY_R13_WORK)
    ldi r21,hi8(SPY_R13_WORK)
    ldi r18,128
    ldi r19,1
    ijmp
