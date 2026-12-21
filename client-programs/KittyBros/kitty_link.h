/* Two-console, two-pads-per-console cable lockstep. GPL-3.0-or-later.
 * Pipeline/retry design follows RCF1's rcp_link.c; packet format is KittyBros'. */
#ifndef KITTY_LINK_H
#define KITTY_LINK_H
#include <stdint.h>
enum { KL_OFF,KL_CONNECT,KL_RUNNING,KL_FAILED };
enum { KL_WAIT,KL_START,KL_FRAME };
enum { KL_HOST=1,KL_JOIN=2 };
#define KL_DELAY 2
#define KL_SLOTS 8
typedef struct {
    uint16_t session,frame,local_until,reply_frame,last_progress;
    uint8_t local[KL_SLOTS][2],remote[KL_SLOTS][2];
    uint8_t rx[9],tx[9];
    uint8_t role,phase,started,remote_valid,ticks,reply,rx_len,tx_len,tx_pos;
} KittyLink;
void kl_begin(uint8_t role,uint16_t session);
void kl_close(void);
void kl_poll(void);
uint8_t kl_phase(void);
uint8_t kl_seat(void);
uint8_t kl_preview_count(void);
uint8_t kl_preview_input(uint8_t index,uint8_t port);
uint8_t kl_tick(const uint8_t local[2],uint8_t all[4]);
/* Portable protocol entry points used by both the UART adapter and tests. */
void kl_init(KittyLink *s,uint8_t role,uint16_t session);
void kl_feed(KittyLink *s,uint8_t b);
uint8_t kl_tx(KittyLink *s,uint8_t *b);
uint8_t kl_step(KittyLink *s,const uint8_t local[2],uint8_t all[4]);
#endif
