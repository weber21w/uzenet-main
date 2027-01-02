/* SPDX-License-Identifier: GPL-3.0-or-later
 * Uzebox UART ring operation derived from kernel/uzeboxCore.c (Alec Bourque,
 * 2008-2009), plus JnbUzeNet.c's boolean um_write board hook.
 * Hand-written for the canonical 64-byte, single-producer transmit ring.
 * The ISR only advances tail. Store the payload before publishing head;
 * an intervening consumer interrupt may make a full result conservative,
 * but cannot overwrite or expose an uncommitted byte. No CLI required.
 */
.text
.global um_write
.type um_write,@function
um_write:
    /* A frame delimiter opens or closes a frame. While one is open the sync
     * interrupt must not queue its music request; the flag is up during the
     * decision too. New state = old state, flipped if the byte was accepted. */
    cpi r24,0x7e
    brne jnb_tx_put
    lds r25,jnb_tx_busy
    push r25
    ldi r25,1
    sts jnb_tx_busy,r25
    rcall jnb_tx_put
    pop r25
    eor r25,r24
    sts jnb_tx_busy,r25
    ret
.size um_write,.-um_write
.global jnb_tx_put
.type jnb_tx_put,@function
jnb_tx_put:
    /* r24 = byte; return r24 = accepted (1) or full (0).
     * Scratch r18,r19,r25,Z; r1/callee-saved registers untouched.
     */
    lds r25,uart_tx_head
    mov r18,r25
    inc r18
    andi r18,63
    lds r19,uart_tx_tail
    cp r18,r19
    breq .Ljnb_tx_full
    mov r30,r25
    ldi r31,0
    subi r30,lo8(-(uart_tx_buf))
    sbci r31,hi8(-(uart_tx_buf))
    st Z,r24
    sts uart_tx_head,r18
    ldi r24,1
    ret
.Ljnb_tx_full:
    clr r24
    ret
.size jnb_tx_put,.-jnb_tx_put
