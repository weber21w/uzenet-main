/* Native sequential SPI receive support for the sparse renderer.
 * begin: r24=bank0/1, r23:r22=address. Ends any old selection, issues READ,
 * starts the first pending byte. read: r25:r24=destination, r22=count1..100.
 * read preserves r2-r17/Y/r1=0, returns r24=0; invalid count returns1 without
 * touching SPI/destination. begin has the kernel sequence-start register ABI.
 * No source state, program flash or SPI memory writes. Caller owns the bus.
 * Each receive keeps one additional byte pending for the next call; the first
 * wait permits immediate back-to-back begin/read or read/read calls.
 */
#include <avr/io.h>
.section .text.spy_sparse_prefetch_begin,"ax",@progbits
.global spy_sparse_prefetch_begin
spy_sparse_prefetch_begin:
    sbi _SFR_IO_ADDR(PORTA),PA4
    jmp SpiRamSeqReadStart
.section .text.spy_sparse_prefetch_read,"ax",@progbits
.global spy_sparse_prefetch_read
spy_sparse_prefetch_read:
    tst r22
    breq .Lprefetch_invalid
    cpi r22,101
    brsh .Lprefetch_invalid
    movw r26,r24
    mov r18,r22
    .rept 8
    nop
    .endr
.Lprefetch_byte:
    in r24,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r1
    st X+,r24
    dec r18
    breq .Lprefetch_done
    .rept 10
    nop
    .endr
    rjmp .Lprefetch_byte
.Lprefetch_done:
    clr r24
    ret
.Lprefetch_invalid:
    ldi r24,1
    ret
