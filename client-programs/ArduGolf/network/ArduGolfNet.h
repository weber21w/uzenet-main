#ifndef ARDUGOLF_NET_H
#define ARDUGOLF_NET_H
#include <stdint.h>
#define AG_ROM_BUILD 2026122201UL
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
#endif
