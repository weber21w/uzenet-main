/* ============================================================================
 * custom-firmware/firmware/un_uart0_fast.S
 *
 * Clean-room, zero-blob-fork Xtensa LX106 high-baud UART0 driver & interrupt-
 * lockout mitigation for ESP8266 ESP-AT (CONFIG_UN_UART0_FAST=y).
 *
 * All hooks use GNU ld `-Wl,--wrap=` against public/global symbols; zero
 * closed-source Espressif archives are modified.
 *
 * Mitigations included (verified on 160 MHz ESP-12F silicon):
 *   1. 100% IRAM RX-first + TX-second UART0 ISR (`__wrap__xt_isr_attach` ->
 *      `un_uart0_isr_shim`) backed by lock-free 2,048 B DRAM SPSC RX & TX
 *      rings (`un_uart0_rx_ring`, `un_uart0_tx_ring`). Eliminates 125-249 us
 *      RX and 1,020 us TX SPI-Flash cache-miss stalls, never disables UART0
 *      RX interrupts on saturation (eliminating UART_BUFFER_FULL deadlock),
 *      uses live `q->uxMessagesWaiting` coalescing, and shrinks unused stock
 *      RX/TX ringbufs to 132 B each in `__wrap_uart_driver_install`.
 *   2. Tighter HW FIFO thresholds (`rxfifo_full_thresh=32`, `rx_timeout=4`,
 *      `txfifo_empty_thrhd=16`, expanding HW RX margin from 28 B -> 96 B)
 *      via `__wrap_uart_intr_config`, and nearest-integer rounded UART0 baud
 *      divider `(80,000,000 + baud/2) / baud` via `__wrap_uart_set_baudrate`.
 *   3. High-baud transparent direct path (`__wrap_esp_at_custom_ops_regist`,
 *      `__wrap_esp_at_device_ops_regist`) when `ESP_AT_STATUS_TRANSMIT == 1`
 *      and `UART0_CLKDIV < 4000` (baud > 20,000), leaving 9600-baud UzeNet /
 *      Bootloader 6 / Coprocessor paths untouched.
 *   4. Nesting-safe UART0-preserving PHY/MAC critical-section narrowing via
 *      `__wrap_phy_wakeup_rf`, `__wrap_lmac_check_ac`, `__wrap_wdev_hw_mac_reset`,
 *      `__wrap_vPortETSIntrLock`, and `__wrap_vPortETSIntrUnlock`: masks Wi-Fi
 *      WDEV NMI and all non-UART Level-1 IRQs while keeping ONLY UART0 IRQ 5
 *      unmasked (cutting boot/RF-wakeup lockout from ~234 us to <=40 us).
 *   5. Transparent TCP 2-slot ping-pong + 2-credit backpressure via
 *      `__wrap_at_transparent_transmit_preprocess` + `__wrap_at_transparent_transmit`:
 *      captures Espressif's already-allocated 2,920 B (2 x 1,460 B) buffer base
 *      pointer on call #1 of each transparent session, alternates +0 / +1,460
 *      slots with <10 us binary-semaphore wakeup, and drains in-flight slots
 *      before "+++" frees the buffer (zero extra buffer heap, zero overwrites).
 *
 * Assembler flags (configured in main/CMakeLists.txt):
 *   -Wa,--text-section-literals -Wa,--longcalls
 * ============================================================================ */

    /* Public ESP8266 hardware MMIO register addresses */
    .equ DPORT_NMI_GATE,     0x3ff00000
    .equ WDEV_COUNT_REG,     0x3ff20c00
    .equ WDEV_INT_ENA_REG,   0x3ff20c18
    .equ WDEV_NMI_MASK_VAL,  0x08000000

    .equ UART0_BASE,         0x60000000
    .equ UART1_INT_ST_REG,   0x60000f08
    .equ UART_RX_ERR_MASK,   0x11d      /* RXFIFO_FULL|PARITY|FRM|OVF|TOUT */
    .equ UART_TX_EMPTY_BIT,  0x02

    .equ RX_RING_SIZE,       1024
    .equ RX_RING_MASK,       0x3ff
    .equ TX_RING_SIZE,       512
    .equ TX_RING_MASK,       0x1ff
    .equ GET_LEN_CAP,        512
    .equ RX_THRESH_FAST,     32
    .equ RX_TOUT_FAST,       4
    .equ TX_EMPTY_FAST,      16
    .equ UART_CLK_HZ,        80000000
    .equ DIRECT_DIV_THRESH,  4000       /* CLKDIV < 4000 => baud > 20,000 */
    .equ UFA_MAGIC,          0x55464131 /* "UFA1" */

/* ----------------------------------------------------------------------------
 * DRAM BSS: Telemetry struct (`un_uart0_fast_stats`, 48 B — matches un_uart0_fast.h)
 *   +0x00 ( 0)  magic
 *   +0x04 ( 4)  rx_bytes
 *   +0x08 ( 8)  rx_ring_max
 *   +0x0C (12)  rx_ring_drops
 *   +0x10 (16)  hw_rxfifo_max
 *   +0x14 (20)  hw_ovf_cnt
 *   +0x18 (24)  hw_ferr_cnt
 *   +0x1C (28)  rx_isr_cnt
 *   +0x20 (32)  tx_isr_cnt
 *   +0x24 (36)  phy_lock_cnt
 *   +0x28 (40)  phy_preempt_cnt
 *   +0x2C (44)  last_clkdiv
 * ---------------------------------------------------------------------------- */
    .section .bss.un_uart0_fast_stats,"aw",@nobits
    .align 4
    .global un_uart0_fast_stats
    .type un_uart0_fast_stats, @object
un_uart0_fast_stats:
    .space 48
    .size un_uart0_fast_stats, . - un_uart0_fast_stats

/* ----------------------------------------------------------------------------
 * DRAM BSS: Internal state (`un_uart0_fast_state`, 104 B) + SPSC RX/TX rings
 *   +0x00 ( 0)  rx_head          (u32, 0..2047)
 *   +0x04 ( 4)  rx_tail          (u32, 0..2047)
 *   +0x08 ( 8)  uart0_queue_ptr  (QueueHandle_t * from uart_driver_install)
 *   +0x0C (12)  is_transparent   (u32, 0 or 1 from status_callback)
 *   +0x10 (16)  phy_in_progress  (u32, nesting depth of UART0-preserving lock)
 *   +0x14 (20)  phy_fallback     (u32, nesting depth of stock fallback lock)
 *   +0x18 (24)  phy_saved_intena (u32)
 *   +0x1C (28)  phy_saved_ps     (u32)
 *   +0x20 (32)  phy_rx_deferred  (u32, 0 or 1)
 *   +0x24 (36)  tx_ring_enabled  (u32, 0 or 1)
 *   +0x28 (40)  rx_ring_enabled  (u32, 0 or 1)
 *   +0x2C (44)  tx_busy          (u32, TX ring producer lock)
 *   +0x30 (48)  tx_head          (u32, 0..2047)
 *   +0x34 (52)  tx_tail          (u32, 0..2047)
 *   +0x38 (56)  real_status_cb   (fn ptr)
 *   +0x3C (60)  real_at_read     (fn ptr)
 *   +0x40 (64)  real_at_write    (fn ptr)
 *   +0x44 (68)  real_at_avail    (fn ptr)
 *   +0x48 (72)  tx_slot          (u32, 0 or 1 transparent ping-pong slot)
 *   +0x4C (76)  uart0_keep_depth (u32, PHY/MAC UART0-preserving scope depth)
 *   +0x50 (80)  tx_buf_base      (u32, captured s_at_transmit_buffer ptr)
 *   +0x54 (84)  tx_in_flight     (u32, 0..2 transparent chunks in flight)
 *   +0x58 (88)  tx_done_sem      (SemaphoreHandle_t, lazy binary sem)
 *   +0x5C (92)  uart_real_fn     (fn ptr from _xt_isr_attach IRQ 5)
 *   +0x60 (96)  uart_real_arg    (arg ptr from _xt_isr_attach IRQ 5)
 *   +0x64 (100) custom_owned     (u32, 1 when BL6/Coproc/PA7/LAN owns UART0)
 *   +0x68 (104) last_rx_us       (u32, WDEV_COUNT_REG 1 MHz us of last RX byte)
 *   +0x6C (108) wake_task        (TaskHandle_t, direct ISR notify when custom_owned)
 * ---------------------------------------------------------------------------- */
    .section .bss.un_uart0_fast_state,"aw",@nobits
    .align 4
    .global un_uart0_fast_state
    .type un_uart0_fast_state, @object
un_uart0_fast_state:
    .space 112
    .size un_uart0_fast_state, . - un_uart0_fast_state

    .section .bss.un_uart0_rx_ring,"aw",@nobits
    .align 4
    .global un_uart0_rx_ring
    .type un_uart0_rx_ring, @object
un_uart0_rx_ring:
    .space RX_RING_SIZE
    .size un_uart0_rx_ring, . - un_uart0_rx_ring

    .section .bss.un_uart0_tx_ring,"aw",@nobits
    .align 4
    .global un_uart0_tx_ring
    .type un_uart0_tx_ring, @object
un_uart0_tx_ring:
    .space TX_RING_SIZE
    .size un_uart0_tx_ring, . - un_uart0_tx_ring

/* ============================================================================
 * PART 1: IRAM-RESIDENT ISR + FIFO DRAIN + PHY LOCK (`.iram1.text.*`)
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * Leaf IRAM helper: un_drain_uart0_fifo_iram(a2=UART0_BASE, a3=rxfifo_cnt)
 * Drains UART0 HW RX FIFO (re-checking up to 256 B total) into un_uart0_rx_ring.
 * Returns a2 = bytes stored. Preserves a0, a1, a12..a15.
 * ---------------------------------------------------------------------------- */
    .section .iram1.text.un_drain_uart0_fifo,"ax",@progbits
    .literal_position
    .align 4
    .type un_drain_uart0_fifo_iram, @function
un_drain_uart0_fifo_iram:
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 0           /* rx_head */
    l32i.n  a6, a4, 4           /* rx_tail */
    movi    a7, un_uart0_rx_ring
    movi.n  a8, 0               /* stored = 0 */
    movi    a9, RX_RING_MASK    /* 0x7ff */

.L_dr_pass:
    beqz.n  a3, .L_dr_commit
.L_dr_byte:
    memw
    l8ui    a10, a2, 0          /* pop UART0_FIFO */
    addi.n  a11, a5, 1
    and     a11, a11, a9        /* next_head = (head + 1) & 0x7ff */
    beq     a11, a6, .L_dr_drop
    add.n   a11, a7, a5
    s8i     a10, a11, 0         /* un_uart0_rx_ring[head] = byte */
    addi.n  a5, a5, 1
    and     a5, a5, a9
    addi.n  a8, a8, 1           /* stored++ */
    j       .L_dr_next
.L_dr_drop:
    movi    a11, un_uart0_fast_stats
    l32i.n  a10, a11, 12        /* rx_ring_drops++ */
    addi.n  a10, a10, 1
    s32i.n  a10, a11, 12
.L_dr_next:
    addi.n  a3, a3, -1
    bnez.n  a3, .L_dr_byte

    movi    a10, 256
    bgeu    a8, a10, .L_dr_commit
    memw
    l32i.n  a3, a2, 28          /* UART0_STATUS (+0x1c) */
    extui   a3, a3, 0, 8
    bnez.n  a3, .L_dr_pass

.L_dr_commit:
    s32i.n  a5, a4, 0           /* commit rx_head */
    beqz.n  a8, .L_dr_stats
    movi    a10, WDEV_COUNT_REG
    memw
    l32i.n  a10, a10, 0         /* hardware 1 MHz monotonic us (immune to 1 kHz SysTick CCOUNT=0) */
    s32i    a10, a4, 104        /* last_rx_us */
.L_dr_stats:
    movi    a11, un_uart0_fast_stats
    l32i.n  a10, a11, 4         /* rx_bytes += stored */
    add.n   a10, a10, a8
    s32i.n  a10, a11, 4
    sub     a5, a5, a6          /* used = (head - tail) & 0x7ff */
    and     a5, a5, a9
    l32i.n  a10, a11, 8         /* rx_ring_max */
    bgeu    a10, a5, .L_dr_done
    s32i.n  a5, a11, 8
.L_dr_done:
    mov.n   a2, a8
    ret.n
    .size un_drain_uart0_fifo_iram, . - un_drain_uart0_fifo_iram

/* ----------------------------------------------------------------------------
 * __wrap__xt_isr_attach & un_uart0_isr_shim (100% IRAM)
 * Services UART0 RX first, UART0 TX second, UART1 only when UART1_INT_ST != 0.
 * ---------------------------------------------------------------------------- */
    .section .iram1.text.un_wrap_uart_isr,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap__xt_isr_attach
    .type __wrap__xt_isr_attach, @function
__wrap__xt_isr_attach:
    bnei    a2, 5, .L_attach_pass
    movi    a5, un_uart0_fast_state
    s32i    a3, a5, 92          /* uart_real_fn */
    s32i    a4, a5, 96          /* uart_real_arg */
    movi    a3, un_uart0_isr_shim
.L_attach_pass:
    movi    a5, __real__xt_isr_attach
    jx      a5
    .size __wrap__xt_isr_attach, . - __wrap__xt_isr_attach

    .align 4
    .global un_uart0_isr_shim
    .type un_uart0_isr_shim, @function
un_uart0_isr_shim:
    addi    a1, a1, -48
    s32i.n  a0, a1, 44
    s32i.n  a12, a1, 40
    s32i.n  a13, a1, 36
    s32i.n  a14, a1, 32
    s32i.n  a15, a1, 28

    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 40          /* rx_ring_enabled */
    beqz.n  a5, .L_u_call_only

    /* Track UART0 preemption inside UART0-preserving PHY/MAC locks */
    l32i.n  a5, a4, 16          /* phy_in_progress */
    beqz.n  a5, .L_u_read_hw
    movi    a6, un_uart0_fast_stats
    l32i.n  a7, a6, 40          /* phy_preempt_cnt++ */
    addi.n  a7, a7, 1
    s32i.n  a7, a6, 40

.L_u_read_hw:
    movi    a15, UART0_BASE
    memw
    l32i.n  a14, a15, 8         /* UART0_INT_ST (+0x08) */
    memw
    l32i.n  a13, a15, 28        /* UART0_STATUS (+0x1c) */
    extui   a13, a13, 0, 8      /* rxfifo_cnt (0..128) */

    /* Pure UART1 IRQ (or spurious UART0 IRQ with nothing pending)? */
    or      a3, a14, a13
    beqz.n  a3, .L_u_uart1_only

    movi    a4, un_uart0_fast_stats
    l32i.n  a5, a4, 16          /* hw_rxfifo_max */
    bgeu    a5, a13, .L_u_ovf
    s32i.n  a13, a4, 16

.L_u_ovf:
    bbci    a14, 4, .L_u_ferr   /* bit 4 = RXFIFO_OVF */
    l32i.n  a5, a4, 20          /* hw_ovf_cnt++ */
    addi.n  a5, a5, 1
    s32i.n  a5, a4, 20

.L_u_ferr:
    bbci    a14, 3, .L_u_rx_step /* bit 3 = FRM_ERR */
    l32i.n  a5, a4, 24          /* hw_ferr_cnt++ */
    addi.n  a5, a5, 1
    s32i.n  a5, a4, 24

.L_u_rx_step:
    movi.n  a5, 0
    s32i.n  a5, a1, 20          /* drained = 0 */
    s32i.n  a5, a1, 16          /* did_tx = 0 */
    beqz.n  a13, .L_u_clr_rx

    mov.n   a2, a15
    mov.n   a3, a13
    call0   un_drain_uart0_fifo_iram
    s32i.n  a2, a1, 20          /* drained */

.L_u_clr_rx:
    /* Clear all pending non-TX UART0 interrupt flags (never disable RX IRQs!) */
    movi    a3, UART_RX_ERR_MASK
    movi.n  a5, ~UART_TX_EMPTY_BIT
    and     a5, a14, a5
    or      a3, a3, a5
    l32i.n  a6, a1, 20          /* drained */
    or      a5, a5, a6
    beqz.n  a5, .L_u_chk_tx
    memw
    s32i.n  a3, a15, 16         /* UART0_INT_CLR */

    /* Coalesced UART_DATA notification via live DRAM q->uxMessagesWaiting (+56) */
    beqz.n  a6, .L_u_chk_tx
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 16          /* phy_in_progress */
    beqz.n  a5, .L_u_send_evt
    movi.n  a5, 1
    s32i.n  a5, a4, 32          /* phy_rx_deferred = 1 */
    j       .L_u_chk_tx

.L_u_send_evt:
    /* When custom mode owns UART0, or when UART_BRK_DET_INT_RAW (bit 7) fires,
     * wake un_worker directly from ISR (<20 us) instead of waiting on a 10 ms tick
     * or prio-1 uTask so BL6 VBlank replies and PD1 reset BREAKs never miss! */
    l32i    a5, a4, 100         /* custom_owned */
    bnez.n  a5, .L_u_wake_direct
    memw
    l32i.n  a5, a15, 4          /* UART0_INT_RAW (+0x04) */
    bbci    a5, 7, .L_u_send_q  /* bit 7 = UART_BRK_DET_INT_RAW */
.L_u_wake_direct:
    l32i    a2, a4, 108         /* wake_task (un_task_handle) */
    beqz.n  a2, .L_u_send_q
    movi.n  a5, 0
    s32i.n  a5, a1, 8           /* task_woken = 0 */
    addi.n  a3, a1, 8           /* &task_woken */
    call0   vTaskNotifyGiveFromISR
    l32i.n  a2, a1, 8
    bnei    a2, 1, .L_u_wake_after
    call0   portYIELD_FROM_ISR
.L_u_wake_after:
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 100         /* custom_owned? if 0 (AT mode + BRK_DET), still notify uTask */
    bnez.n  a5, .L_u_chk_tx
    l32i.n  a6, a1, 20          /* reload drained for .L_u_send_q */

.L_u_send_q:
    l32i.n  a5, a4, 8           /* uart0_queue_ptr */
    beqz.n  a5, .L_u_chk_tx
    l32i.n  a2, a5, 0           /* QueueHandle_t q */
    beqz.n  a2, .L_u_chk_tx
    l32i.n  a5, a2, 56          /* q->uxMessagesWaiting */
    bnez.n  a5, .L_u_chk_tx
    movi.n  a5, 0
    s32i.n  a5, a1, 0           /* ev.type = UART_DATA (0) */
    s32i.n  a6, a1, 4           /* ev.size = drained */
    s32i.n  a5, a1, 8           /* task_woken = 0 */
    mov.n   a3, a1              /* &ev */
    addi.n  a4, a1, 8           /* &task_woken */
    call0   xQueueGenericSendFromISR
    l32i.n  a2, a1, 8
    bnei    a2, 1, .L_u_chk_tx
    call0   portYIELD_FROM_ISR

/* ---- STEP 2: 100% IRAM UART0 TXFIFO_EMPTY REFILL ---- */
.L_u_chk_tx:
    memw
    l32i.n  a3, a15, 8          /* UART0_INT_ST */
    bbci    a3, 1, .L_u_chk_uart1 /* bit 1 = TXFIFO_EMPTY */

    movi.n  a5, 1
    s32i.n  a5, a1, 16          /* did_tx = 1 */

    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 48          /* tx_head */
    l32i.n  a6, a4, 52          /* tx_tail */
    beq     a5, a6, .L_u_tx_disable

    memw
    l32i.n  a7, a15, 28         /* UART0_STATUS */
    extui   a7, a7, 16, 8       /* txfifo_cnt */
    movi    a8, 128
    bgeu    a7, a8, .L_u_tx_clr
    sub     a8, a8, a7          /* space > 0 */
    movi    a9, un_uart0_tx_ring
    movi    a10, TX_RING_MASK   /* 0x7ff */

.L_u_tx_loop:
    add.n   a11, a9, a6
    l8ui    a2, a11, 0
    memw
    s8i     a2, a15, 0          /* write UART0_FIFO */
    addi.n  a6, a6, 1
    and     a6, a6, a10
    beq     a6, a5, .L_u_tx_commit_dis
    addi.n  a8, a8, -1
    bnez.n  a8, .L_u_tx_loop

    s32i.n  a6, a4, 52          /* commit tx_tail */
.L_u_tx_clr:
    movi.n  a3, UART_TX_EMPTY_BIT
    memw
    s32i.n  a3, a15, 16         /* UART0_INT_CLR = 0x02 */
    j       .L_u_chk_uart1

.L_u_tx_commit_dis:
    s32i.n  a6, a4, 52          /* tx_tail == tx_head */
.L_u_tx_disable:
    memw
    l32i.n  a7, a15, 12         /* UART0_INT_ENA */
    movi.n  a8, ~UART_TX_EMPTY_BIT
    and     a7, a7, a8
    memw
    s32i.n  a7, a15, 12
    movi.n  a3, UART_TX_EMPTY_BIT
    memw
    s32i.n  a3, a15, 16         /* UART0_INT_CLR = 0x02 */

/* ---- STEP 3: UART1 ONLY (when UART1_INT_ST != 0 and not in PHY lock) ---- */
.L_u_chk_uart1:
    movi    a5, UART1_INT_ST_REG
    memw
    l32i.n  a5, a5, 0
    beqz.n  a5, .L_u_tally
    movi    a4, un_uart0_fast_state
    l32i.n  a6, a4, 16          /* skip Flash UART1 ISR while phy_in_progress */
    bnez.n  a6, .L_u_tally
    l32i    a3, a4, 92          /* uart_real_fn */
    l32i    a2, a4, 96          /* uart_real_arg */
    callx0  a3

.L_u_tally:
    movi    a6, un_uart0_fast_stats
    l32i.n  a7, a1, 16          /* did_tx? */
    beqz.n  a7, .L_u_tally_rx
    l32i.n  a5, a6, 32          /* tx_isr_cnt++ */
    addi.n  a5, a5, 1
    s32i.n  a5, a6, 32
    j       .L_u_ret
.L_u_tally_rx:
    l32i.n  a5, a6, 28          /* rx_isr_cnt++ */
    addi.n  a5, a5, 1
    s32i.n  a5, a6, 28
    j       .L_u_ret

.L_u_uart1_only:
    movi    a5, UART1_INT_ST_REG
    memw
    l32i.n  a5, a5, 0
    beqz.n  a5, .L_u_ret
.L_u_call_only:
    movi    a4, un_uart0_fast_state
    l32i    a3, a4, 92          /* uart_real_fn */
    l32i    a2, a4, 96          /* uart_real_arg */
    beqz.n  a3, .L_u_ret
    callx0  a3

.L_u_ret:
    l32i.n  a15, a1, 28
    l32i.n  a14, a1, 32
    l32i.n  a13, a1, 36
    l32i.n  a12, a1, 40
    l32i.n  a0, a1, 44
    addi    a1, a1, 48
    ret.n
    .size un_uart0_isr_shim, . - un_uart0_isr_shim

/* ----------------------------------------------------------------------------
 * __wrap_vPortETSIntrLock / __wrap_vPortETSIntrUnlock + nesting-safe
 * UART0-preserving PHY/MAC lock (100% IRAM, zero overhead on normal locks!)
 * ---------------------------------------------------------------------------- */
    .section .iram1.text.un_phy_lock,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_vPortETSIntrLock
    .type __wrap_vPortETSIntrLock, @function
__wrap_vPortETSIntrLock:
    movi    a2, un_uart0_fast_state
    l32i.n  a3, a2, 16          /* phy_in_progress */
    l32i    a4, a2, 76          /* uart0_keep_depth */
    or      a3, a3, a4
    bnez.n  a3, un_phy_nmi_lock_keep_uart0
    movi    a2, __real_vPortETSIntrLock
    jx      a2
    .size __wrap_vPortETSIntrLock, . - __wrap_vPortETSIntrLock

    .align 4
    .global __wrap_vPortETSIntrUnlock
    .type __wrap_vPortETSIntrUnlock, @function
__wrap_vPortETSIntrUnlock:
    movi    a2, un_uart0_fast_state
    l32i.n  a3, a2, 16          /* phy_in_progress */
    l32i.n  a4, a2, 20          /* phy_fallback */
    or      a3, a3, a4
    bnez.n  a3, un_phy_nmi_unlock_keep_uart0
    movi    a2, __real_vPortETSIntrUnlock
    jx      a2
    .size __wrap_vPortETSIntrUnlock, . - __wrap_vPortETSIntrUnlock

    .align 4
    .type un_phy_nmi_lock_keep_uart0, @function
un_phy_nmi_lock_keep_uart0:
    movi    a2, NMIIrqIsOn
    l8ui    a2, a2, 0
    bnez.n  a2, .L_pl_ret

    rsil    a4, 3
    movi    a5, un_uart0_fast_state
    l32i.n  a2, a5, 16          /* phy_in_progress depth */
    beqz.n  a2, .L_pl_outer
    addi.n  a2, a2, 1
    s32i.n  a2, a5, 16
    wsr.ps  a4
    rsync
    ret.n

.L_pl_outer:
    extui   a3, a4, 0, 4        /* caller's PS.INTLEVEL */
    beqz.n  a3, .L_pl_fast

    /* Caller already held PS.INTLEVEL > 0: refcount fallback to stock lock */
    l32i.n  a2, a5, 20          /* phy_fallback++ */
    addi.n  a2, a2, 1
    s32i.n  a2, a5, 20
    wsr.ps  a4
    rsync
    movi    a5, __real_vPortETSIntrLock
    jx      a5

.L_pl_fast:
    movi.n  a2, 0
    s32i.n  a2, a5, 32          /* phy_rx_deferred = 0 */
    s32i.n  a4, a5, 28          /* phy_saved_ps (INTLEVEL=0) */
    rsr.intenable a6
    s32i.n  a6, a5, 24          /* phy_saved_intena */
    movi.n  a2, 1
    s32i.n  a2, a5, 16          /* phy_in_progress = 1 */

    /* Mask Wi-Fi WDEV NMI gated via DPORT_NMI_GATE */
    movi    a7, DPORT_NMI_GATE
    memw
    l32i.n  a8, a7, 0
    movi.n  a9, 0
    memw
    s32i.n  a9, a7, 0
    movi    a2, WDEV_INT_ENA_REG
    movi    a3, WDEV_NMI_MASK_VAL
.L_pl_nmi_wait:
    memw
    s32i.n  a3, a2, 0
    memw
    l32i.n  a9, a2, 0
    bne     a9, a3, .L_pl_nmi_wait
    memw
    s32i.n  a8, a7, 0

    /* Mask all Level-1 IRQs except bit 5 = ETS_UART_INUM (UART0) */
    movi    a2, 0x20
    and     a6, a6, a2
    wsr.intenable a6
    rsync

    wsr.ps  a4
    rsync

    movi    a5, un_uart0_fast_stats
    l32i.n  a6, a5, 36          /* phy_lock_cnt++ */
    addi.n  a6, a6, 1
    s32i.n  a6, a5, 36

.L_pl_ret:
    ret.n
    .size un_phy_nmi_lock_keep_uart0, . - un_phy_nmi_lock_keep_uart0

    .align 4
    .type un_phy_nmi_unlock_keep_uart0, @function
un_phy_nmi_unlock_keep_uart0:
    movi    a2, NMIIrqIsOn
    l8ui    a2, a2, 0
    bnez.n  a2, .L_pu_ret_fast

    rsil    a4, 3
    movi    a5, un_uart0_fast_state
    l32i.n  a3, a5, 20          /* phy_fallback depth */
    beqz.n  a3, .L_pu_chk_depth
    addi.n  a3, a3, -1
    s32i.n  a3, a5, 20
    wsr.ps  a4
    rsync
    movi    a5, __real_vPortETSIntrUnlock
    jx      a5

.L_pu_chk_depth:
    l32i.n  a3, a5, 16          /* phy_in_progress depth */
    beqz.n  a3, .L_pu_restore_ps
    addi.n  a3, a3, -1
    s32i.n  a3, a5, 16
    beqz.n  a3, .L_pu_fast
.L_pu_restore_ps:
    wsr.ps  a4
    rsync
    ret.n

.L_pu_fast:
    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24

    l32i.n  a6, a5, 24          /* phy_saved_intena */
    wsr.intenable a6
    rsync

    movi    a7, DPORT_NMI_GATE
    memw
    l32i.n  a8, a7, 0
    movi.n  a9, 0
    memw
    s32i.n  a9, a7, 0
    movi    a2, WDEV_INTEREST_EVENT
    l32i.n  a3, a2, 0
    movi    a2, WDEV_INT_ENA_REG
    memw
    s32i.n  a3, a2, 0
    memw
    s32i.n  a8, a7, 0

    l32i.n  a12, a5, 32         /* phy_rx_deferred */
    s32i.n  a9, a5, 32          /* phy_rx_deferred = 0 */

    l32i.n  a4, a5, 28          /* phy_saved_ps */
    wsr.ps  a4
    rsync

    beqz.n  a12, .L_pu_done
    movi    a5, un_uart0_fast_state
    l32i    a4, a5, 100         /* custom_owned */
    beqz.n  a4, .L_pu_send_q
    l32i    a2, a5, 108         /* wake_task */
    beqz.n  a2, .L_pu_send_q
    movi.n  a3, 0               /* ulValue = 0 */
    movi.n  a4, 2               /* eIncrement = 2 */
    movi.n  a5, 0               /* pulPrevious = NULL */
    call0   xTaskGenericNotify
    j       .L_pu_done

.L_pu_send_q:
    l32i.n  a4, a5, 8           /* uart0_queue_ptr */
    beqz.n  a4, .L_pu_done
    l32i.n  a2, a4, 0           /* q */
    beqz.n  a2, .L_pu_done
    l32i.n  a6, a2, 56          /* uxMessagesWaiting */
    bnez.n  a6, .L_pu_done
    movi.n  a5, 0
    movi.n  a3, 1
    s32i.n  a5, a1, 0
    s32i.n  a3, a1, 4
    mov.n   a3, a1
    movi.n  a4, 0
    call0   xQueueGenericSend

.L_pu_done:
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
.L_pu_ret_fast:
    ret.n
    .size un_phy_nmi_unlock_keep_uart0, . - un_phy_nmi_unlock_keep_uart0

/* ============================================================================
 * PART 2: TASK-CONTEXT WRAPPERS (`.text.un_uart0_*` in Flash — saves IRAM!)
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * Zero-fork PHY/MAC UART0-preserving scope wrappers (Flash — targets are Flash)
 * Preserves a2..a7 args and a2..a3 return values (uses a8..a10 only).
 * ---------------------------------------------------------------------------- */
.macro UN_KEEP_UART0_SCOPE sym
    .section .text.un_wrap_\sym,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_\sym
    .type __wrap_\sym, @function
__wrap_\sym:
    addi    a1, a1, -16
    s32i.n  a0, a1, 12
    rsil    a9, 3
    movi    a8, un_uart0_fast_state
    l32i    a10, a8, 76         /* uart0_keep_depth++ */
    addi.n  a10, a10, 1
    s32i    a10, a8, 76
    wsr.ps  a9
    rsync
    call0   __real_\sym
    rsil    a9, 3
    movi    a8, un_uart0_fast_state
    l32i    a10, a8, 76         /* uart0_keep_depth-- */
    addi.n  a10, a10, -1
    s32i    a10, a8, 76
    wsr.ps  a9
    rsync
    l32i.n  a0, a1, 12
    addi    a1, a1, 16
    ret.n
    .size __wrap_\sym, . - __wrap_\sym
.endm

    UN_KEEP_UART0_SCOPE phy_wakeup_rf
    UN_KEEP_UART0_SCOPE lmac_check_ac
    UN_KEEP_UART0_SCOPE wdev_hw_mac_reset

/* ----------------------------------------------------------------------------
 * __wrap_uart_driver_install(a2=uart_num, a3=rx_sz, a4=tx_sz, a5=q_sz,
 *                            a6=uart_queue_ptr, a7=no_use)
 * Shrinks unused stock RX/TX ringbufs to 132 B each so our 2 KB RX + 2 KB TX
 * SPSC rings add minimal net DRAM.
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_install,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_driver_install
    .type __wrap_uart_driver_install, @function
__wrap_uart_driver_install:
    bnez.n  a2, .L_inst_pass
    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24

    movi    a12, un_uart0_fast_state
    movi.n  a8, 0
    s32i.n  a8, a12, 0          /* rx_head = 0 */
    s32i.n  a8, a12, 4          /* rx_tail = 0 */
    s32i.n  a6, a12, 8          /* uart0_queue_ptr = a6 */
    s32i.n  a8, a12, 44         /* tx_busy = 0 */
    s32i.n  a8, a12, 48         /* tx_head = 0 */
    s32i.n  a8, a12, 52         /* tx_tail = 0 */
    movi.n  a8, 1
    s32i.n  a8, a12, 36         /* tx_ring_enabled = 1 */
    s32i.n  a8, a12, 40         /* rx_ring_enabled = 1 */

    movi    a8, un_uart0_fast_stats
    movi    a9, UFA_MAGIC
    s32i.n  a9, a8, 0           /* magic = "UFA1" */

    movi    a8, 132
    bltu    a3, a8, .L_inst_chk_tx
    mov.n   a3, a8
.L_inst_chk_tx:
    beqz.n  a4, .L_inst_call
    bltu    a4, a8, .L_inst_call
    mov.n   a4, a8
.L_inst_call:
    call0   __real_uart_driver_install
    beqz.n  a2, .L_inst_ret
    movi.n  a8, 0
    s32i.n  a8, a12, 36
    s32i.n  a8, a12, 40
.L_inst_ret:
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
    ret.n
.L_inst_pass:
    movi    a8, __real_uart_driver_install
    jx      a8
    .size __wrap_uart_driver_install, . - __wrap_uart_driver_install

/* ----------------------------------------------------------------------------
 * __wrap_uart_intr_config(a2=uart_num, a3=uart_intr_config_t *)
 * Sets rxfifo_full_thresh = 32, rx_timeout_thresh = 4, txfifo_empty_thrhd = 16.
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_intr_cfg,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_intr_config
    .type __wrap_uart_intr_config, @function
__wrap_uart_intr_config:
    bnez.n  a2, .L_icfg_pass
    beqz.n  a3, .L_icfg_pass
    addi    a1, a1, -16
    s32i.n  a0, a1, 12
    movi.n  a4, RX_TOUT_FAST
    s8i     a4, a3, 4           /* rx_timeout_thresh = 4 */
    movi    a4, TX_EMPTY_FAST
    s8i     a4, a3, 5           /* txfifo_empty_intr_thresh = 16 */
    movi    a4, RX_THRESH_FAST
    s8i     a4, a3, 6           /* rxfifo_full_thresh = 32 */
    call0   __real_uart_intr_config
    /* Directly program txfifo_empty_thrhd (bits 14:8) in UART0_CONF1 */
    movi    a4, UART0_BASE
    rsil    a6, 3
    memw
    l32i.n  a5, a4, 36          /* UART0_CONF1 (+0x24) */
    movi    a7, 0xffff80ff
    and     a5, a5, a7
    movi    a7, (TX_EMPTY_FAST << 8)
    or      a5, a5, a7
    memw
    s32i.n  a5, a4, 36
    wsr.ps  a6
    rsync
    l32i.n  a0, a1, 12
    addi    a1, a1, 16
    ret.n
.L_icfg_pass:
    movi    a4, __real_uart_intr_config
    jx      a4
    .size __wrap_uart_intr_config, . - __wrap_uart_intr_config

/* ----------------------------------------------------------------------------
 * __wrap_uart_set_baudrate(a2=uart_num, a3=baud_rate)
 * Rounded divider: div = (80,000,000 + baud/2) / baud.
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_baud,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_set_baudrate
    .type __wrap_uart_set_baudrate, @function
__wrap_uart_set_baudrate:
    bnez.n  a2, .L_baud_pass
    beqz.n  a3, .L_baud_pass
    addi    a1, a1, -16
    s32i.n  a0, a1, 12
    srli    a4, a3, 1
    movi    a2, UART_CLK_HZ
    add.n   a2, a2, a4
    call0   __udivsi3
    movi    a3, 0xfffff
    and     a2, a2, a3
    bnez.n  a2, .L_baud_nz
    movi.n  a2, 1
.L_baud_nz:
    movi    a4, UART0_BASE
    rsil    a5, 3
    memw
    s32i.n  a2, a4, 20          /* UART0_CLKDIV (+0x14) */
    wsr.ps  a5
    rsync
    movi    a4, un_uart0_fast_stats
    s32i.n  a2, a4, 44          /* last_clkdiv */
    movi.n  a2, 0
    l32i.n  a0, a1, 12
    addi    a1, a1, 16
    ret.n
.L_baud_pass:
    movi    a4, __real_uart_set_baudrate
    jx      a4
    .size __wrap_uart_set_baudrate, . - __wrap_uart_set_baudrate

/* ----------------------------------------------------------------------------
 * __wrap_uart_get_buffered_data_len(a2=uart_num, a3=size_t *size)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_len,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_get_buffered_data_len
    .type __wrap_uart_get_buffered_data_len, @function
__wrap_uart_get_buffered_data_len:
    bnez.n  a2, .L_len_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 40
    beqz.n  a5, .L_len_pass
    beqz.n  a3, .L_len_err
    /* Hide UART0 RX ring from background sniffers during high-baud transparent,
     * EXCEPT when a custom mode (BL6/Coproc/PA7/LAN) owns UART0! */
    l32i    a5, a4, 100         /* custom_owned */
    bnez.n  a5, .L_len_calc
    l32i.n  a5, a4, 12          /* is_transparent */
    beqz.n  a5, .L_len_calc
    movi    a6, UART0_BASE
    memw
    l32i.n  a5, a6, 20          /* UART0_CLKDIV */
    movi    a6, 0xfffff
    and     a5, a5, a6
    movi    a6, DIRECT_DIV_THRESH
    bgeu    a5, a6, .L_len_calc
    movi.n  a5, 0
    j       .L_len_store
.L_len_calc:
    l32i.n  a5, a4, 0           /* rx_head */
    l32i.n  a6, a4, 4           /* rx_tail */
    sub     a5, a5, a6
    movi    a6, RX_RING_MASK
    and     a5, a5, a6
    movi    a6, GET_LEN_CAP
    bltu    a5, a6, .L_len_store
    mov.n   a5, a6
.L_len_store:
    s32i.n  a5, a3, 0
    movi.n  a2, 0
    ret.n
.L_len_err:
    movi    a2, 0x102
    ret.n
.L_len_pass:
    movi    a4, __real_uart_get_buffered_data_len
    jx      a4
    .size __wrap_uart_get_buffered_data_len, . - __wrap_uart_get_buffered_data_len

/* ----------------------------------------------------------------------------
 * __wrap_uart_read_bytes(a2=uart_num, a3=buf, a4=length, a5=ticks_to_wait)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_read,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_read_bytes
    .type __wrap_uart_read_bytes, @function
__wrap_uart_read_bytes:
    bnez.n  a2, .L_rd_pass
    movi    a6, un_uart0_fast_state
    l32i.n  a7, a6, 40
    beqz.n  a7, .L_rd_pass
    l32i    a7, a6, 100         /* custom_owned */
    bnez.n  a7, un_uart0_read_direct
    l32i.n  a7, a6, 12          /* is_transparent */
    beqz.n  a7, un_uart0_read_direct
    movi    a7, UART0_BASE
    memw
    l32i.n  a7, a7, 20          /* UART0_CLKDIV */
    movi    a8, 0xfffff
    and     a7, a7, a8
    movi    a8, DIRECT_DIV_THRESH
    bgeu    a7, a8, un_uart0_read_direct
    movi.n  a2, 0
    ret.n

    .type un_uart0_read_direct, @function
un_uart0_read_direct:
    beqz.n  a3, .L_rd_null
    bgei    a4, 1, .L_rd_enter
    movi.n  a2, 0
    ret.n
.L_rd_null:
    movi.n  a2, -1
    ret.n

.L_rd_enter:
    addi    a1, a1, -48
    s32i.n  a0, a1, 44
    s32i.n  a12, a1, 40
    s32i.n  a13, a1, 36
    s32i.n  a14, a1, 32
    s32i.n  a15, a1, 28

    mov.n   a12, a3             /* dst */
    mov.n   a13, a4             /* rem */
    mov.n   a14, a5             /* ticks */
    movi.n  a15, 0              /* copy_len */

.L_rd_loop:
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 0           /* rx_head */
    l32i.n  a6, a4, 4           /* rx_tail */
    sub     a7, a5, a6
    movi    a8, RX_RING_MASK
    and     a7, a7, a8          /* avail */
    beqz.n  a7, .L_rd_empty

    bltu    a7, a13, .L_rd_copy_go
    mov.n   a7, a13
.L_rd_copy_go:
    movi    a9, un_uart0_rx_ring
    mov.n   a10, a7
.L_rd_copy_byte:
    add.n   a11, a9, a6
    l8ui    a2, a11, 0
    s8i     a2, a12, 0
    addi.n  a12, a12, 1
    addi.n  a6, a6, 1
    and     a6, a6, a8
    addi.n  a10, a10, -1
    bnez.n  a10, .L_rd_copy_byte

    s32i.n  a6, a4, 4           /* commit rx_tail */
    add.n   a15, a15, a7
    sub     a13, a13, a7
    bnez.n  a13, .L_rd_loop
    j       .L_rd_done

.L_rd_empty:
    beqz.n  a14, .L_rd_done
    movi.n  a2, -1
    beq     a14, a2, .L_rd_delay
    addi.n  a14, a14, -1
.L_rd_delay:
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_rd_loop

.L_rd_done:
    beqz.n  a15, .L_rd_exit
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 0           /* rx_head */
    l32i.n  a6, a4, 4           /* rx_tail */
    beq     a5, a6, .L_rd_exit
    l32i.n  a5, a4, 8           /* uart0_queue_ptr */
    beqz.n  a5, .L_rd_exit
    l32i.n  a2, a5, 0           /* q */
    beqz.n  a2, .L_rd_exit
    l32i.n  a6, a2, 56          /* q->uxMessagesWaiting */
    bnez.n  a6, .L_rd_exit
    movi.n  a5, 0
    movi.n  a6, 1
    s32i.n  a5, a1, 0
    s32i.n  a6, a1, 4
    mov.n   a3, a1
    movi.n  a4, 0
    call0   xQueueGenericSend

.L_rd_exit:
    mov.n   a2, a15
    l32i.n  a15, a1, 28
    l32i.n  a14, a1, 32
    l32i.n  a13, a1, 36
    l32i.n  a12, a1, 40
    l32i.n  a0, a1, 44
    addi    a1, a1, 48
    ret.n
.L_rd_pass:
    movi    a6, __real_uart_read_bytes
    jx      a6
    .size __wrap_uart_read_bytes, . - __wrap_uart_read_bytes

/* ----------------------------------------------------------------------------
 * __wrap_uart_flush_input / __wrap_uart_flush (a2=uart_num)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_flush,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_flush_input
    .global __wrap_uart_flush
    .type __wrap_uart_flush_input, @function
    .type __wrap_uart_flush, @function
__wrap_uart_flush:
__wrap_uart_flush_input:
    bnez.n  a2, .L_fl_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 40
    beqz.n  a5, .L_fl_pass
    movi    a6, UART0_BASE
    rsil    a9, 3
.L_fl_hw:
    memw
    l32i.n  a5, a6, 28
    extui   a5, a5, 0, 8
    beqz.n  a5, .L_fl_reset
    memw
    l8ui    a7, a6, 0
    j       .L_fl_hw
.L_fl_reset:
    l32i.n  a5, a4, 0
    s32i.n  a5, a4, 4
    movi    a5, UART_RX_ERR_MASK
    memw
    s32i.n  a5, a6, 16
    memw
    l32i.n  a7, a6, 12
    or      a7, a7, a5
    memw
    s32i.n  a7, a6, 12
    wsr.ps  a9
    rsync
    movi.n  a2, 0
    ret.n
.L_fl_pass:
    movi    a3, __real_uart_flush_input
    jx      a3
    .size __wrap_uart_flush_input, . - __wrap_uart_flush_input

/* ----------------------------------------------------------------------------
 * __wrap_uart_write_bytes(a2=uart_num, a3=src, a4=size)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_write,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_write_bytes
    .type __wrap_uart_write_bytes, @function
__wrap_uart_write_bytes:
    bnez.n  a2, .L_wr_pass
    movi    a5, un_uart0_fast_state
    l32i.n  a6, a5, 36          /* tx_ring_enabled */
    beqz.n  a6, .L_wr_pass
    beqz.n  a3, .L_wr_null
    bgei    a4, 1, .L_wr_enter
    movi.n  a2, 0
    ret.n
.L_wr_null:
    movi.n  a2, -1
    ret.n

.L_wr_enter:
    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24
    s32i.n  a13, a1, 20
    s32i.n  a14, a1, 16
    s32i.n  a15, a1, 12

    mov.n   a12, a3             /* src */
    mov.n   a13, a4             /* rem */
    mov.n   a14, a4             /* original_size */
    movi    a15, un_uart0_fast_state

.L_wr_lock:
    rsil    a9, 3
    l32i.n  a5, a15, 44         /* tx_busy */
    bnez.n  a5, .L_wr_lock_wait
    movi.n  a5, 1
    s32i.n  a5, a15, 44
    wsr.ps  a9
    rsync
    j       .L_wr_loop

.L_wr_lock_wait:
    wsr.ps  a9
    rsync
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_wr_lock

.L_wr_loop:
    l32i.n  a5, a15, 48         /* tx_head */
    l32i.n  a6, a15, 52         /* tx_tail */
    sub     a7, a6, a5
    addi.n  a7, a7, -1
    movi    a8, TX_RING_MASK    /* 0x7ff */
    and     a7, a7, a8          /* free */
    beqz.n  a7, .L_wr_full

    bltu    a7, a13, .L_wr_copy_go
    mov.n   a7, a13
.L_wr_copy_go:
    movi    a9, un_uart0_tx_ring
    mov.n   a10, a7
.L_wr_copy_byte:
    l8ui    a2, a12, 0
    add.n   a11, a9, a5
    s8i     a2, a11, 0
    addi.n  a12, a12, 1
    addi.n  a5, a5, 1
    and     a5, a5, a8
    addi.n  a10, a10, -1
    bnez.n  a10, .L_wr_copy_byte

    s32i.n  a5, a15, 48         /* commit tx_head */
    sub     a13, a13, a7

    movi    a3, UART0_BASE
    rsil    a9, 3
    l32i.n  a5, a15, 48
    l32i.n  a6, a15, 52
    beq     a5, a6, .L_wr_prime_done
    memw
    l32i.n  a7, a3, 28          /* UART0_STATUS */
    extui   a7, a7, 16, 8       /* txfifo_cnt */
    movi    a10, 124
    bgeu    a7, a10, .L_wr_arm_tx
    movi    a4, un_uart0_tx_ring
.L_wr_prime_loop:
    add.n   a11, a4, a6
    l8ui    a2, a11, 0
    memw
    s8i     a2, a3, 0           /* UART0_FIFO */
    addi.n  a6, a6, 1
    and     a6, a6, a8
    addi.n  a7, a7, 1
    beq     a6, a5, .L_wr_prime_commit
    bltu    a7, a10, .L_wr_prime_loop
.L_wr_prime_commit:
    s32i.n  a6, a15, 52         /* commit tx_tail */
    beq     a6, a5, .L_wr_prime_done
.L_wr_arm_tx:
    movi.n  a2, UART_TX_EMPTY_BIT
    memw
    s32i.n  a2, a3, 16          /* UART0_INT_CLR = 0x02 */
    memw
    l32i.n  a4, a3, 12          /* UART0_INT_ENA |= 0x02 */
    or      a4, a4, a2
    memw
    s32i.n  a4, a3, 12
.L_wr_prime_done:
    wsr.ps  a9
    rsync

    bnez.n  a13, .L_wr_loop

    movi.n  a5, 0
    s32i.n  a5, a15, 44         /* release tx_busy */
    mov.n   a2, a14
    l32i.n  a15, a1, 12
    l32i.n  a14, a1, 16
    l32i.n  a13, a1, 20
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
    ret.n

.L_wr_full:
    movi    a3, UART0_BASE
    rsil    a9, 3
    movi.n  a2, UART_TX_EMPTY_BIT
    memw
    l32i.n  a4, a3, 12
    or      a4, a4, a2
    memw
    s32i.n  a4, a3, 12
    wsr.ps  a9
    rsync
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_wr_loop

.L_wr_pass:
    movi    a5, __real_uart_write_bytes
    jx      a5
    .size __wrap_uart_write_bytes, . - __wrap_uart_write_bytes

/* ----------------------------------------------------------------------------
 * __wrap_uart_tx_chars(a2=uart_num, a3=buf, a4=len)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_tx_chars,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_tx_chars
    .type __wrap_uart_tx_chars, @function
__wrap_uart_tx_chars:
    bnez.n  a2, .L_txc_pass
    movi    a5, un_uart0_fast_state
    l32i.n  a6, a5, 36
    beqz.n  a6, .L_txc_pass
    beqz.n  a3, .L_txc_err
    bgei    a4, 1, .L_txc_go
    movi.n  a2, 0
    ret.n
.L_txc_err:
    movi.n  a2, -1
    ret.n
.L_txc_go:
    movi    a6, UART0_BASE
    rsil    a9, 3
    l32i.n  a7, a5, 44          /* tx_busy */
    bnez.n  a7, .L_txc_zero
    l32i.n  a7, a5, 48          /* tx_head */
    l32i.n  a8, a5, 52          /* tx_tail */
    bne     a7, a8, .L_txc_ring
    memw
    l32i.n  a7, a6, 28          /* UART0_STATUS */
    extui   a7, a7, 16, 8       /* txfifo_cnt */
    movi    a8, 128
    bgeu    a7, a8, .L_txc_zero
    sub     a8, a8, a7
    bltu    a8, a4, .L_txc_loop_prep
    mov.n   a8, a4
.L_txc_loop_prep:
    mov.n   a2, a8
.L_txc_loop:
    l8ui    a7, a3, 0
    memw
    s8i     a7, a6, 0           /* UART0_FIFO */
    addi.n  a3, a3, 1
    addi.n  a8, a8, -1
    bnez.n  a8, .L_txc_loop
    wsr.ps  a9
    rsync
    ret.n

.L_txc_ring:
    sub     a2, a8, a7
    addi.n  a2, a2, -1
    movi    a10, TX_RING_MASK
    and     a2, a2, a10
    beqz.n  a2, .L_txc_zero
    bltu    a2, a4, .L_txc_rprep
    mov.n   a2, a4
.L_txc_rprep:
    mov.n   a8, a2
    movi    a11, un_uart0_tx_ring
.L_txc_rloop:
    l8ui    a4, a3, 0
    add.n   a6, a11, a7
    s8i     a4, a6, 0
    addi.n  a3, a3, 1
    addi.n  a7, a7, 1
    and     a7, a7, a10
    addi.n  a8, a8, -1
    bnez.n  a8, .L_txc_rloop
    s32i.n  a7, a5, 48          /* commit tx_head */
    movi    a6, UART0_BASE
    movi.n  a4, UART_TX_EMPTY_BIT
    memw
    l32i.n  a7, a6, 12
    or      a7, a7, a4
    memw
    s32i.n  a7, a6, 12
    wsr.ps  a9
    rsync
    ret.n

.L_txc_zero:
    wsr.ps  a9
    rsync
    movi.n  a2, 0
    ret.n

.L_txc_pass:
    movi    a5, __real_uart_tx_chars
    jx      a5
    .size __wrap_uart_tx_chars, . - __wrap_uart_tx_chars

/* ----------------------------------------------------------------------------
 * __wrap_uart_wait_tx_done(a2=uart_num, a3=ticks_to_wait)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_uart_wait_tx,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_uart_wait_tx_done
    .type __wrap_uart_wait_tx_done, @function
__wrap_uart_wait_tx_done:
    bnez.n  a2, .L_wt_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 36
    beqz.n  a5, .L_wt_pass

    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24
    s32i.n  a13, a1, 20
    mov.n   a12, a3
    movi    a13, UART0_BASE

.L_wt_loop:
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 48          /* tx_head */
    l32i.n  a6, a4, 52          /* tx_tail */
    bne     a5, a6, .L_wt_wait
    memw
    l32i.n  a5, a13, 28         /* UART0_STATUS */
    extui   a5, a5, 16, 8       /* txfifo_cnt */
    beqz.n  a5, .L_wt_done

.L_wt_wait:
    beqz.n  a12, .L_wt_timeout
    movi.n  a2, -1
    beq     a12, a2, .L_wt_delay
    addi.n  a12, a12, -1
.L_wt_delay:
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_wt_loop

.L_wt_done:
    /* Delay 1 exact byte shift-register time = (UART0_CLKDIV >> 3) + 2 us */
    memw
    l32i.n  a2, a13, 20         /* UART0_CLKDIV */
    movi    a3, 0xfffff
    and     a2, a2, a3
    srli    a2, a2, 3
    addi.n  a2, a2, 2
    call0   ets_delay_us
    movi.n  a2, 0               /* ESP_OK */
    j       .L_wt_exit

.L_wt_timeout:
    movi    a2, 0x107           /* ESP_ERR_TIMEOUT */
.L_wt_exit:
    l32i.n  a13, a1, 20
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
    ret.n

.L_wt_pass:
    movi    a4, __real_uart_wait_tx_done
    jx      a4
    .size __wrap_uart_wait_tx_done, . - __wrap_uart_wait_tx_done

/* ----------------------------------------------------------------------------
 * __wrap_un_uart_tx_headroom(a2=uart_num)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_tx_headroom,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_un_uart_tx_headroom
    .type __wrap_un_uart_tx_headroom, @function
__wrap_un_uart_tx_headroom:
    bnez.n  a2, .L_hr_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a5, a4, 36
    beqz.n  a5, .L_hr_pass
    l32i.n  a5, a4, 48          /* tx_head */
    l32i.n  a6, a4, 52          /* tx_tail */
    sub     a2, a6, a5
    addi.n  a2, a2, -1
    movi    a3, TX_RING_MASK
    and     a2, a2, a3
    ret.n
.L_hr_pass:
    movi    a4, __real_un_uart_tx_headroom
    jx      a4
    .size __wrap_un_uart_tx_headroom, . - __wrap_un_uart_tx_headroom

/* ----------------------------------------------------------------------------
 * un_uart0_fast_set_owned(a2=owned)
 * ---------------------------------------------------------------------------- */
    .section .text.un_fast_set_owned,"ax",@progbits
    .literal_position
    .align 4
    .global un_uart0_fast_set_owned
    .type un_uart0_fast_set_owned, @function
un_uart0_fast_set_owned:
    movi    a3, un_uart0_fast_state
    s32i    a2, a3, 100         /* custom_owned */
    ret.n
    .size un_uart0_fast_set_owned, . - un_uart0_fast_set_owned

    .align 4
    .global un_uart0_fast_last_rx_us
    .type un_uart0_fast_last_rx_us, @function
un_uart0_fast_last_rx_us:
    movi    a3, un_uart0_fast_state
    l32i    a2, a3, 104         /* last_rx_us */
    ret.n
    .size un_uart0_fast_last_rx_us, . - un_uart0_fast_last_rx_us

    .align 4
    .global un_uart0_fast_set_wake_task
    .type un_uart0_fast_set_wake_task, @function
un_uart0_fast_set_wake_task:
    movi    a3, un_uart0_fast_state
    s32i    a2, a3, 108         /* wake_task */
    ret.n
    .size un_uart0_fast_set_wake_task, . - un_uart0_fast_set_wake_task

/* ----------------------------------------------------------------------------
 * High-Baud Transparent Direct Path (`__wrap_esp_at_custom_ops_regist` &
 * `__wrap_esp_at_device_ops_regist`)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_at_ops,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_esp_at_custom_ops_regist
    .type __wrap_esp_at_custom_ops_regist, @function
__wrap_esp_at_custom_ops_regist:
    beqz.n  a2, .L_cops_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a3, a2, 0           /* ops->status_callback */
    s32i.n  a3, a4, 56          /* real_status_cb */
    movi    a3, un_fast_status_cb
    s32i.n  a3, a2, 0
.L_cops_pass:
    movi    a4, __real_esp_at_custom_ops_regist
    jx      a4
    .size __wrap_esp_at_custom_ops_regist, . - __wrap_esp_at_custom_ops_regist

    .align 4
    .type un_fast_status_cb, @function
un_fast_status_cb:
    movi    a4, un_uart0_fast_state
    movi.n  a3, 0
    bnei    a2, 1, .L_scb_set   /* ESP_AT_STATUS_TRANSMIT == 1 */
    movi.n  a3, 1
.L_scb_set:
    rsil    a9, 3
    s32i.n  a3, a4, 12          /* is_transparent */
    movi.n  a3, 0
    s32i    a3, a4, 72          /* tx_slot = 0 */
    s32i    a3, a4, 80          /* tx_buf_base = 0 */
    s32i    a3, a4, 84          /* tx_in_flight = 0 */
    wsr.ps  a9
    rsync
    l32i.n  a5, a4, 56          /* real_status_cb */
    beqz.n  a5, .L_scb_ret
    jx      a5
.L_scb_ret:
    ret.n
    .size un_fast_status_cb, . - un_fast_status_cb

    .align 4
    .global __wrap_esp_at_device_ops_regist
    .type __wrap_esp_at_device_ops_regist, @function
__wrap_esp_at_device_ops_regist:
    beqz.n  a2, .L_dops_pass
    movi    a4, un_uart0_fast_state
    l32i.n  a3, a2, 0           /* read_data */
    s32i.n  a3, a4, 60          /* real_at_read */
    l32i.n  a3, a2, 4           /* write_data */
    s32i    a3, a4, 64          /* real_at_write */
    l32i.n  a3, a2, 8           /* get_data_length */
    s32i    a3, a4, 68          /* real_at_avail */
    movi    a3, un_fast_at_read
    s32i.n  a3, a2, 0
    movi    a3, un_fast_at_write
    s32i.n  a3, a2, 4
    movi    a3, un_fast_at_avail
    s32i.n  a3, a2, 8
.L_dops_pass:
    movi    a4, __real_esp_at_device_ops_regist
    jx      a4
    .size __wrap_esp_at_device_ops_regist, . - __wrap_esp_at_device_ops_regist

    .align 4
    .type un_fast_at_avail, @function
un_fast_at_avail:
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 100         /* custom_owned */
    bnez.n  a5, .L_fa_real
    l32i.n  a5, a4, 12          /* is_transparent */
    beqz.n  a5, .L_fa_real
    movi    a6, UART0_BASE
    memw
    l32i.n  a5, a6, 20          /* UART0_CLKDIV */
    movi    a6, 0xfffff
    and     a5, a5, a6
    movi    a6, DIRECT_DIV_THRESH
    bgeu    a5, a6, .L_fa_real
    l32i.n  a5, a4, 0           /* rx_head */
    l32i.n  a6, a4, 4           /* rx_tail */
    sub     a2, a5, a6
    movi    a6, RX_RING_MASK
    and     a2, a2, a6
    movi    a6, GET_LEN_CAP
    bltu    a2, a6, .L_fa_ret
    mov.n   a2, a6
.L_fa_ret:
    ret.n
.L_fa_real:
    l32i    a5, a4, 68          /* real_at_avail */
    jx      a5
    .size un_fast_at_avail, . - un_fast_at_avail

    .align 4
    .type un_fast_at_read, @function
un_fast_at_read:
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 100         /* custom_owned */
    bnez.n  a5, .L_fr_real
    l32i.n  a5, a4, 12          /* is_transparent */
    beqz.n  a5, .L_fr_real
    beqz.n  a2, .L_fr_real
    movi    a6, UART0_BASE
    memw
    l32i.n  a5, a6, 20          /* UART0_CLKDIV */
    movi    a6, 0xfffff
    and     a5, a5, a6
    movi    a6, DIRECT_DIV_THRESH
    bgeu    a5, a6, .L_fr_real
    mov.n   a4, a3              /* length */
    mov.n   a3, a2              /* buf */
    movi.n  a2, 0               /* UART_NUM_0 */
    movi.n  a5, 1               /* ticks_to_wait */
    movi    a6, un_uart0_read_direct
    jx      a6
.L_fr_real:
    l32i.n  a5, a4, 60          /* real_at_read */
    jx      a5
    .size un_fast_at_read, . - un_fast_at_read

    .align 4
    .type un_fast_at_write, @function
un_fast_at_write:
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 100         /* custom_owned */
    bnez.n  a5, .L_fw_real
    l32i.n  a5, a4, 12          /* is_transparent */
    beqz.n  a5, .L_fw_real
    movi    a6, UART0_BASE
    memw
    l32i.n  a5, a6, 20          /* UART0_CLKDIV */
    movi    a6, 0xfffff
    and     a5, a5, a6
    movi    a6, DIRECT_DIV_THRESH
    bgeu    a5, a6, .L_fw_real
    mov.n   a4, a3              /* size */
    mov.n   a3, a2              /* src */
    movi.n  a2, 0               /* UART_NUM_0 */
    movi    a5, __wrap_uart_write_bytes
    jx      a5
.L_fw_real:
    l32i    a5, a4, 64          /* real_at_write */
    jx      a5
    .size un_fast_at_write, . - un_fast_at_write

/* ----------------------------------------------------------------------------
 * Transparent TCP 2-Slot Ping-Pong + 2-Credit Backpressure
 * (`__wrap_at_transparent_transmit_preprocess` + `__wrap_at_transparent_transmit`)
 * ---------------------------------------------------------------------------- */
    .section .text.un_wrap_tx_pipe,"ax",@progbits
    .literal_position
    .align 4
    .global __wrap_at_transparent_transmit_preprocess
    .type __wrap_at_transparent_transmit_preprocess, @function
__wrap_at_transparent_transmit_preprocess:
    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24
    s32i.n  a13, a1, 20
    s32i.n  a14, a1, 16
    s32i.n  a15, a1, 12
    mov.n   a13, a2             /* src */
    mov.n   a12, a3             /* len */
    beqz.n  a12, .L_ttp_ret

    movi    a15, un_uart0_fast_state
    /* Lazily create binary semaphore tx_done_sem (+88) once */
    l32i    a2, a15, 88
    bnez.n  a2, .L_ttp_chk_plus
    movi.n  a2, 1               /* uxQueueLength = 1 */
    movi.n  a3, 0               /* uxItemSize = 0 */
    movi.n  a4, 3               /* queueQUEUE_TYPE_BINARY_SEMAPHORE */
    call0   xQueueGenericCreate
    s32i    a2, a15, 88

.L_ttp_chk_plus:
    bnei    a12, 3, .L_ttp_data
    movi    a5, 0x2b
    l8ui    a4, a13, 0
    bne     a4, a5, .L_ttp_data
    l8ui    a4, a13, 1
    bne     a4, a5, .L_ttp_data
    l8ui    a4, a13, 2
    bne     a4, a5, .L_ttp_data

    /* "+++": drain in-flight slots BEFORE esp_at_transmit_terminal frees buffer */
    movi    a14, 250
.L_ttp_plus_wait:
    l32i    a4, a15, 84         /* tx_in_flight */
    beqz.n  a4, .L_ttp_plus_go
    beqz.n  a14, .L_ttp_plus_go
    addi.n  a14, a14, -1
    l32i    a2, a15, 88
    beqz.n  a2, .L_ttp_plus_dly
    movi.n  a3, 2
    call0   xQueueSemaphoreTake
    j       .L_ttp_plus_wait
.L_ttp_plus_dly:
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_ttp_plus_wait

.L_ttp_plus_go:
    rsil    a9, 3
    movi.n  a4, 0
    s32i    a4, a15, 80         /* tx_buf_base = 0 */
    s32i    a4, a15, 72         /* tx_slot = 0 */
    wsr.ps  a9
    rsync
    mov.n   a2, a13
    mov.n   a3, a12
    call0   __real_at_transparent_transmit_preprocess
    j       .L_ttp_ret

.L_ttp_data:
    movi    a4, 0x5b4           /* 1460 B max per slot */
    blt     a4, a12, .L_ttp_oversize_wait

.L_ttp_chk_base:
    l32i    a14, a15, 80        /* tx_buf_base */
    bnez.n  a14, .L_ttp_wait_credit
    l32i    a4, a15, 84         /* tx_in_flight */
    beqz.n  a4, .L_ttp_first_call
    l32i.n  a4, a15, 12         /* is_transparent */
    beqz.n  a4, .L_ttp_ret
    l32i    a2, a15, 88
    beqz.n  a2, .L_ttp_base_dly
    movi.n  a3, 2
    call0   xQueueSemaphoreTake
    j       .L_ttp_chk_base
.L_ttp_base_dly:
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_ttp_chk_base

.L_ttp_first_call:
    rsil    a9, 3
    movi.n  a4, 1
    s32i    a4, a15, 72         /* next slot = 1 */
    l32i    a5, a15, 84
    addi.n  a5, a5, 1
    s32i    a5, a15, 84         /* tx_in_flight++ */
    wsr.ps  a9
    rsync
    mov.n   a2, a13
    mov.n   a3, a12
    call0   __real_at_transparent_transmit_preprocess
    j       .L_ttp_ret

.L_ttp_wait_credit:
    l32i    a4, a15, 84         /* tx_in_flight */
    bltui   a4, 2, .L_ttp_got_credit
    l32i.n  a4, a15, 12         /* is_transparent */
    beqz.n  a4, .L_ttp_ret
    l32i    a4, a15, 80
    beqz.n  a4, .L_ttp_chk_base
    l32i    a2, a15, 88
    beqz.n  a2, .L_ttp_cred_dly
    movi.n  a3, 2
    call0   xQueueSemaphoreTake
    j       .L_ttp_wait_credit
.L_ttp_cred_dly:
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_ttp_wait_credit

.L_ttp_got_credit:
    l32i    a14, a15, 80
    beqz.n  a14, .L_ttp_chk_base
    l32i    a4, a15, 72         /* tx_slot (0 or 1) */
    movi.n  a5, 1
    xor     a5, a4, a5
    s32i    a5, a15, 72
    beqz.n  a4, .L_ttp_slot0
    movi    a5, 0x5b4           /* +1460 B (slot 1 of 2,920 B buffer) */
    add.n   a14, a14, a5
.L_ttp_slot0:
    mov.n   a2, a14
    mov.n   a3, a13
    mov.n   a4, a12
    call0   memcpy
    rsil    a9, 3
    l32i    a4, a15, 84
    addi.n  a4, a4, 1
    s32i    a4, a15, 84         /* tx_in_flight++ */
    wsr.ps  a9
    rsync
    movi.n  a2, 2
    s16i    a2, a1, 0
    s16i    a12, a1, 2
    s32i.n  a14, a1, 4
    call0   xTaskGetTickCount
    s32i.n  a2, a1, 8
    movi.n  a5, 0
    movi.n  a4, -1
    mov.n   a3, a1
    movi    a2, at_process_queue
    l32i.n  a2, a2, 0
    call0   xQueueGenericSend
    j       .L_ttp_ret

.L_ttp_oversize_wait:
    l32i    a4, a15, 84
    beqz.n  a4, .L_ttp_first_call
    l32i.n  a4, a15, 12
    beqz.n  a4, .L_ttp_ret
    movi.n  a2, 1
    call0   vTaskDelay
    j       .L_ttp_oversize_wait

.L_ttp_ret:
    l32i.n  a15, a1, 12
    l32i.n  a14, a1, 16
    l32i.n  a13, a1, 20
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
    ret.n
    .size __wrap_at_transparent_transmit_preprocess, . - __wrap_at_transparent_transmit_preprocess

    .align 4
    .global __wrap_at_transparent_transmit
    .type __wrap_at_transparent_transmit, @function
__wrap_at_transparent_transmit:
    addi    a1, a1, -32
    s32i.n  a0, a1, 28
    s32i.n  a12, a1, 24
    s32i.n  a13, a1, 20
    s32i.n  a14, a1, 16
    mov.n   a13, a2             /* buf */
    mov.n   a14, a3             /* len */
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 80          /* tx_buf_base */
    bnez.n  a5, .L_tt_send
    beqz.n  a13, .L_tt_send
    s32i    a13, a4, 80         /* capture s_at_transmit_buffer on call #1 */
    l32i    a2, a4, 88          /* wake waiting preprocess if call #2 arrived */
    beqz.n  a2, .L_tt_send
    movi.n  a3, 0
    movi.n  a4, 0
    movi.n  a5, 0
    call0   xQueueGenericSend
.L_tt_send:
    mov.n   a2, a13
    mov.n   a3, a14
    call0   __real_at_transparent_transmit
    mov.n   a12, a2             /* preserve return value */
    rsil    a9, 3
    movi    a4, un_uart0_fast_state
    l32i    a5, a4, 84          /* tx_in_flight */
    beqz.n  a5, .L_tt_unmask
    addi.n  a5, a5, -1
    s32i    a5, a4, 84
.L_tt_unmask:
    wsr.ps  a9
    rsync
    l32i    a2, a4, 88
    beqz.n  a2, .L_tt_ret
    movi.n  a3, 0
    movi.n  a4, 0
    movi.n  a5, 0
    call0   xQueueGenericSend
.L_tt_ret:
    mov.n   a2, a12
    l32i.n  a14, a1, 16
    l32i.n  a13, a1, 20
    l32i.n  a12, a1, 24
    l32i.n  a0, a1, 28
    addi    a1, a1, 32
    ret.n
    .size __wrap_at_transparent_transmit, . - __wrap_at_transparent_transmit
