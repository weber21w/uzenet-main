#ifndef PA7_CAPTURE_H
#define PA7_CAPTURE_H

#include <stdint.h>

/* Capture flags passed to pa7_capture_burst() */
#define PA7_FLAG_ACTIVE_HIGH   0x01u  /* 0 = active-LOW (open-drain GPIO0), 1 = active-HIGH */
#define PA7_FLAG_TX_STRESS     0x02u  /* continuously push incrementing seq bytes to UDR0 */
#define PA7_FLAG_RX_DRAIN      0x04u  /* drain UDR0 and count RX bytes + FE0/DOR0 errors */

/*
 * Timer1 runs at F_CPU / 8 = 28,636,363 / 8 = 3,579,545.375 Hz:
 *   1 tick  = 0.279365 us  (1 us = 3.579545 ticks)
 *   1 wrap  = 65,536 ticks = 18.30847 ms
 *   14 wraps ~= 256 ms  |  55 wraps ~= 1.007 s
 */
#define PA7_NUM_BUCKETS        8u
#define PA7_NUM_RECENT_SPIKES  8u

/* Histogram upper bounds in Timer1 (/8) ticks, aligned to ESP8266 high-baud UART0 cliffs:
 *   B0: <   10 us (<   36 ticks) — tiny NMI / rom_i2c_writeReg
 *   B1: 10..25 us (<   90 ticks) — typical single-packet NMI
 *   B2: 25..50 us (<  179 ticks) — multi-packet NMI / lmac_check_ac 34 us
 *   B3: 50..78 us (<  280 ticks) — approaching 3.58 Mbaud thresh=100 cliff (78 us)
 *   B4: 78..156us (<  559 ticks) — EXCEEDS 3.58 Mbaud 28 B headroom!
 *   B5: 156..357u (< 1278 ticks) — EXCEEDS 1.79 Mbaud 28 B headroom!
 *   B6: 357..1000 (< 3580 ticks) — EXCEEDS full 128 B FIFO @ 3.58 Mbaud!
 *   B7: >= 1000us (>=3580 ticks) — bbpll_cal / periodic_cal_top / vTaskSuspendAll
 */
#define PA7_SPIKE_THRESH_TICKS 179u   /* >= 50.0 us logged into recent_spikes[] */

typedef struct {
    uint32_t total_pulses;                         /* +0  */
    uint32_t sum_ticks;                            /* +4  */
    uint16_t min_ticks;                            /* +8  */
    uint16_t max_ticks;                            /* +10 */
    uint16_t buckets[PA7_NUM_BUCKETS];             /* +12 */
    uint16_t recent_spikes[PA7_NUM_RECENT_SPIKES]; /* +28 */
    uint8_t  spike_idx;                            /* +44 */
    uint8_t  tx_seq;                               /* +45 */
    uint32_t tx_bytes;                             /* +46 */
    uint32_t rx_bytes;                             /* +50 */
    uint16_t rx_ferr;                              /* +54 */
    uint16_t rx_dor;                               /* +56 */
    uint16_t stuck_active_wraps;                   /* +58 */
} pa7_stats_t;

/* Hand-tuned AVR assembly capture burst (pa7_capture.S).
 * Runs with interrupts masked (cli), saves/restores Timer1 (Uzebox HSYNC timer),
 * forces PA7 to high-Z input (DDRA7=0, PORTA7=0), captures all PA7 pulses for
 * `wraps` Timer1 overflows (~18.3 ms each), optionally drives line-rate UART0
 * TX/RX stress simultaneously, then restores Timer1 and returns cleanly. */
extern void pa7_capture_burst(pa7_stats_t *st, uint8_t wraps, uint8_t flags);

/* Called from pa7_capture.S on each completed pulse to update stats/histogram. */
extern void pa7_record_pulse(pa7_stats_t *st, uint16_t ticks);

#endif /* PA7_CAPTURE_H */
