#ifndef UN_UART0_FAST_H
#define UN_UART0_FAST_H

#include <stdint.h>

/* Magic stored at un_uart0_fast_stats.magic once __wrap_uart_driver_install runs. */
#define UN_UART0_FAST_MAGIC 0x55464131u /* "UFA1" */

/* Live runtime telemetry maintained in DRAM by custom-firmware/firmware/un_uart0_fast.S.
 * Layout is ABI-fixed to match byte offsets 0..44 in un_uart0_fast.S. */
typedef struct {
    uint32_t magic;            /* +0x00: UN_UART0_FAST_MAGIC ("UFA1") */
    uint32_t rx_bytes;         /* +0x04: total UART0 RX bytes stored into IRAM RX ring */
    uint32_t rx_ring_max;      /* +0x08: peak RX ring occupancy (0..1023) */
    uint32_t rx_ring_drops;    /* +0x0C: RX ring drops on consumer stall */
    uint32_t hw_rxfifo_max;    /* +0x10: peak UART0 HW RX FIFO count at ISR entry (0..128) */
    uint32_t hw_ovf_cnt;       /* +0x14: UART0 HW RXFIFO_OVF interrupt count */
    uint32_t hw_ferr_cnt;      /* +0x18: UART0 HW FRM_ERR interrupt count */
    uint32_t rx_isr_cnt;       /* +0x1C: pure-IRAM RX-only ISR invocations */
    uint32_t tx_isr_cnt;       /* +0x20: pure-IRAM TX-refill ISR invocations */
    uint32_t phy_lock_cnt;     /* +0x24: UART0-preserving PHY/MAC locks entered */
    uint32_t phy_preempt_cnt;  /* +0x28: UART0 ISR preemptions during PHY/MAC lock */
    uint32_t last_clkdiv;      /* +0x2C: last programmed UART0_CLKDIV register value */
} un_uart0_fast_stats_t;

#ifdef CONFIG_UN_UART0_FAST
extern volatile un_uart0_fast_stats_t un_uart0_fast_stats;
/* Mark UART0 owned by a custom firmware mode (BL6, Coproc, PA7 session, LAN
 * terminal) so the high-baud transparent bypass never hides the RX ring or
 * forwards custom binary frames to a SAVETRANSLINK TCP socket. */
extern void un_uart0_fast_set_owned(uint32_t owned);
/* Return hardware WDEV_COUNT_REG (1 MHz monotonic us) timestamp captured in
 * IRAM ISR when the most recent UART0 RX byte(s) were drained (immune to
 * ESP8266 1 kHz FreeRTOS SysTick CCOUNT resets). */
extern uint32_t un_uart0_fast_last_rx_us(void);
/* Register un_worker TaskHandle_t for direct ISR wakeup when custom_owned=1,
 * bypassing prio-1 uTask so BL6 VBlank replies start in <100 us instead of ~3 ms. */
extern void un_uart0_fast_set_wake_task(void *task_handle);
#else
static inline void un_uart0_fast_set_owned(uint32_t owned) { (void)owned; }
static inline uint32_t un_uart0_fast_last_rx_us(void) { return 0u; }
static inline void un_uart0_fast_set_wake_task(void *task_handle) { (void)task_handle; }
#endif

#endif /* UN_UART0_FAST_H */
