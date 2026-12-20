/* Split scanout handoff, for inlining into the raster's fixed pixel schedule.
 * New transport glue, not a source-game routine. Include row_queue.h first.
 * queue=absolute state13 symbol, slots=its contiguous384-byte buffer symbol.
 * Single owner; init/begin/publish use the same queue layout. The caller has
 * already acquired at least one DISPLAY slot before enabling scanout.
 *
 * PEEK: exactly15 clocks. No state/slot/SPI writes. r23:r22=next slot address,
 *   or current DISPLAY address on underrun. r0=head index or255. Clobber
 *   r0/r20/r22-r24/flags; preserve masks r4-r19, counter r21 and X/Y/Z.
 * COMMIT: exactly17 clocks. Consume the peeked READY slot, releasing the old
 *   DISPLAY; NONE keeps it. Clobber r20/flags only. Packet pointer22:23 and r0
 *   remain intact. Current READY count is read at commit, so a publication
 *   after peek is retained. No other consumer/reset may run between these.
 *
 * Keep r0/r22/r23 intact between peek/commit. In particular commit must precede
 * the next HSYNC mixer, which owns r0. The current pixel helpers preserve these
 * registers after their first-cell setup. This file does not schedule these
 * instructions between pixels or implement a receive/publication state machine.
 */
.macro SPY_ROW_QUEUE_PEEK queue,slots
    lds r24,\queue+SPY_ROW_QUEUE_READY
    tst r24
    breq .Lrow_peek_display_\@
    lds r24,\queue+SPY_ROW_QUEUE_HEAD
    mov r0,r24
    lsr r24
    ldi r22,0
    ror r22
    mov r23,r24
    subi r22,lo8(-(\slots))
    sbci r23,hi8(-(\slots))
    rjmp .Lrow_peek_done_\@
.Lrow_peek_display_\@:
    lds r24,\queue+SPY_ROW_QUEUE_DISPLAY
    ldi r20,SPY_ROW_QUEUE_NONE
    mov r0,r20
    lsr r24
    ldi r22,0
    ror r22
    mov r23,r24
    subi r22,lo8(-(\slots))
    sbci r23,hi8(-(\slots))
.Lrow_peek_done_\@:
.endm

.macro SPY_ROW_QUEUE_COMMIT queue
    mov r20,r0
    cpi r20,SPY_ROW_QUEUE_NONE
    brne .Lrow_commit_ready_\@
    .rept 6
    rjmp .
    .endr
    rjmp .Lrow_commit_done_\@
.Lrow_commit_ready_\@:
    sts \queue+SPY_ROW_QUEUE_DISPLAY,r20
    inc r20
    cpi r20,SPY_ROW_QUEUE_SLOTS
    brlo .Lrow_commit_head_\@
    clr r20
.Lrow_commit_head_\@:
    sts \queue+SPY_ROW_QUEUE_HEAD,r20
    lds r20,\queue+SPY_ROW_QUEUE_READY
    dec r20
    sts \queue+SPY_ROW_QUEUE_READY,r20
.Lrow_commit_done_\@:
.endm
