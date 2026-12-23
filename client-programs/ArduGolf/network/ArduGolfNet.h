#ifndef ARDUGOLF_NET_H
#define ARDUGOLF_NET_H
#include <stdint.h>
#ifndef AG_ROM_BUILD
#ifndef AG_ROM_BUILD
#define AG_ROM_BUILD 2026122302UL
#endif
#endif
enum { AG_NET_OFF, AG_NET_ENTER, AG_NET_MATCH, AG_NET_PLAY, AG_NET_ERROR };
void ag_net_begin(uint32_t compatibility);
void ag_net_poll(void);
void ag_net_close(void);
uint8_t ag_net_phase(void);
uint8_t ag_net_seat(void);
uint8_t ag_net_busy(void);
uint8_t ag_net_error(void);
const char *ag_net_status_text(void);
uint8_t ag_net_send(const uint8_t message[17]);
uint8_t ag_net_receive(uint8_t message[17]);
void ag_net_fail(void);
#ifdef AG_COPROC_BUILD
uint8_t  ag_net_coproc_idle(void);
void     ag_net_pause_for_coproc(void);
uint16_t ag_net_active_ubrr(void);
uint8_t  ag_net_reusable(void);
void     ag_net_isr_pause_if_active(void);
#endif
#endif
