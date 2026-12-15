/* SPDX-License-Identifier: GPL-3.0-or-later
 * Uzebox startup derived from Alec Bourque's 2008-2009 kernel/uzeboxCore.c.
 * Hand-maintained for the frozen Jump'n Bump Mode-18 production profile.
 * Included at the original positions in assembly/support.s: no new object
 * ordering, SRAM layout, raster timing or SPI-transfer changes.
 */
.text
.global SetRenderingParameters
.type SetRenderingParameters,@function
SetRenderingParameters:
    /* ABI: r24 = first line, r22 = line count. Preserve store order. */
    sts render_lines_count,r22
    sts first_render_line,r24
    ret
.size SetRenderingParameters,.-SetRenderingParameters

.section .init8,"ax",@progbits
.global Initialize
.type Initialize,@function
Initialize:
    /* Naked CRT stage: must fall through, never RET or use the stack before
     * the SPL/SPH table entries. The CRT has already established r1 == 0.
     * Z streams the flash pairs; X addresses the hardware register.
     * Exactly the same 25 I/O writes, including their original ordering.
     */
    cli
    ldi r30,lo8(io_table)
    ldi r31,hi8(io_table)
    ldi r20,(io_table_end-io_table)/2
.Ljnb_init_io:
    lpm r26,Z+
    lpm r18,Z+
    mov r27,r1
    st X,r18
    dec r20
    brne .Ljnb_init_io
    sts uart_rx_tail,r1
    sts uart_rx_head,r1
    sts uart_tx_tail,r1
    sts uart_tx_head,r1
    sts sync_phase,r1
    sts sync_flags,r1
    ldi r24,18
    sts sync_pulse,r24
    ldi r24,168
    sts render_lines_count,r24
    ldi r24,36
    sts first_render_line,r24
    sts joypad1_status_hi+1,r1
    sts joypad1_status_hi,r1
    sts joypad2_status_hi+1,r1
    sts joypad2_status_hi,r1
    ldi r24,1
    sts sound_enabled,r24
    call InitializeVideoMode
    sei
    call DisplayLogo
    /* CRT falls through into .init9/main. */
.size Initialize,.-Initialize

.section .init7,"ax",@progbits
.global wdt_init
.type wdt_init,@function
wdt_init:
    /* Preserve the AVR-libc timed watchdog-disable sequence exactly.
     * MCUSR (I/O 0x34), SREG (0x3f), WDTCSR (data 0x60).
     */
    out 0x34,r1
    in r0,0x3f
    cli
    wdr
    lds r24,0x60
    ori r24,24
    sts 0x60,r24
    sts 0x60,r1
    out 0x3f,r0
.size wdt_init,.-wdt_init
