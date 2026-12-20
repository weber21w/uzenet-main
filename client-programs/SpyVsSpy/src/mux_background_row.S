/* Second-pass background for the native MUXR producer. The original mask is
 * unchanged in canonical state; only this compositor call disables sprites.
 * r25:r24=278-byte workspace, r22=PPUCTRL, r20=PPUMASK, r18=Y.
 * Return r24=status0/1/2; on success background64 bytes at workspace+192.
 * Preserve r2-r17/Y, r1=0. Own SPI, hold the same NT/CHR/control snapshot as
 * the FG pass. The FG mask selects complete composed cell rows, so original
 * BG pixels under those cells are irrelevant; every other cell must match.
 * No OAM read occurs with sprites disabled. No full BG plane is allocated.
 */
.section .text.spy_mux_background_row,"ax",@progbits
.global spy_mux_background_row
spy_mux_background_row:
    push r24
    push r25
    andi r20,0xef
    call spy_sparse_oam_line
    pop r25
    pop r18
    tst r24
    breq .Lmux_background_ok
    ret
.Lmux_background_ok:
    mov r24,r18
    jmp spy_direct_split
