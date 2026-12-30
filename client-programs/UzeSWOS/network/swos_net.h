#ifndef SWOS_NET_H
#define SWOS_NET_H

#include <stdint.h>

enum {
    SWOS_NET_OFF   = 0u,
    SWOS_NET_ENTER = 1u,
    SWOS_NET_MATCH = 2u,
    SWOS_NET_PLAY  = 3u,
    SWOS_NET_ERROR = 4u
};

/* 8-byte compact lockstep gameplay/config packet */
#define SWOS_NET_PKT_LEN   8u
#define SWOS_NET_PKT_TYPE  0x53u /* 'S' for SWOS */

/* Packet kinds (pkt[0]) */
#define SWOS_PKT_CONFIG    0x01u /* Seat 0 -> Seat 1: [1, pitch, home_lo, home_hi, away_lo, away_hi, 0, 0] */
#define SWOS_PKT_INPUT     0x02u /* Lockstep input:   [2, tick_seq, held_lo, held_hi, press_lo, press_hi, 0, 0] */

#define SWOS_NET_COMPAT    0x53573032UL /* "SW02" */

void        swos_net_begin(uint32_t compatibility);
void        swos_net_poll(void);
void        swos_net_close(void);
uint8_t     swos_net_phase(void);
uint8_t     swos_net_seat(void);
uint8_t     swos_net_busy(void);
uint8_t     swos_net_error(void);
const char *swos_net_status_text(void);
uint8_t     swos_net_send(const uint8_t p[SWOS_NET_PKT_LEN]);
uint8_t     swos_net_receive(uint8_t p[SWOS_NET_PKT_LEN]);

/* Coprocessor / Video-ISR interop hooks */
void        swos_net_isr_pause_if_active(void);
void        swos_net_pause_for_coproc(void);
uint8_t     swos_net_coproc_idle(void);
uint16_t    swos_net_active_ubrr(void);

#endif /* SWOS_NET_H */
