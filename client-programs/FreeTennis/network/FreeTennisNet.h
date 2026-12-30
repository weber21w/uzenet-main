#ifndef FREETENNIS_NET_H
#define FREETENNIS_NET_H

#include <stdint.h>

enum {
    FT_NET_OFF = 0,
    FT_NET_ENTER,
    FT_NET_MATCH,
    FT_NET_PLAY,
    FT_NET_ERROR
};

void        ft_net_begin(uint32_t compatibility);
void        ft_net_poll(void);
void        ft_net_close(void);
void        ft_net_fail(void);

uint8_t     ft_net_phase(void);
uint8_t     ft_net_seat(void);      /* 0 or 1 once matched */
uint8_t     ft_net_error(void);
const char *ft_net_status_text(void);

/* Deterministic 2-seat lockstep pad exchange (2 bytes per seat).
 * Call ft_net_submit_pad() once per simulation step; poll ft_net_take_step()
 * to obtain both seats' granted 16-bit samples. */
uint8_t     ft_net_step_pending(void);
uint8_t     ft_net_submit_pad(uint16_t my_sample);
uint8_t     ft_net_take_step(uint16_t out_pads[2]);

/* Coprocessor 0x7E / 0xA5 idle-boundary muxing helpers */
uint8_t     ft_net_coproc_idle(void);
uint16_t    ft_net_active_ubrr(void);
uint8_t     ft_net_reusable(void);
void        ft_net_pause_for_coproc(void);
void        ft_net_isr_pause_if_active(void);

#endif /* FREETENNIS_NET_H */
