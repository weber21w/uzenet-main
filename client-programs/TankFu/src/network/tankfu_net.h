/* Uzenet UART-v4 deterministic 2-player lockstep interface for Tank Fu.
 * Supports both Internet UzeNet (Room/TLS) and SoftAP LAN (AT+UNROOM). */
#ifndef TANKFU_NET_H
#define TANKFU_NET_H

#include <stdint.h>

#define TANKFU_ROM_ID      "TANKFU01"
#define TANKFU_ROM_BUILD   2u
#define TANKFU_NET_COMPAT  0x54463031UL

#define TF_NAME_MAX        13u

enum {
    TF_LAN_OFF  = 0, /* Online UzeNet Room/TLS */
    TF_LAN_HOST = 1, /* AT+UNROOM=1,<slot>: SoftAP host + local UrRoomCore */
    TF_LAN_JOIN = 2, /* AT+UNROOM=2,<slot>: auto-join derived SoftAP */
    TF_LAN_AUTO = 3  /* AT+UNROOM=3,<slot>: join if present, else host */
};

enum {
    TF_NET_OFF = 0,
    TF_NET_AT_UNROOM,
    TF_NET_ENTER,
    TF_NET_MATCH,
    TF_NET_NAMES,
    TF_NET_FENCE,
    TF_NET_PLAY,
    TF_NET_ERROR
};

/* Packed 1-byte lockstep pad bitmask (all 8 Tank Fu gameplay buttons). */
#define TF_PAD_UP     0x01u
#define TF_PAD_DOWN   0x02u
#define TF_PAD_LEFT   0x04u
#define TF_PAD_RIGHT  0x08u
#define TF_PAD_A      0x10u
#define TF_PAD_B      0x20u
#define TF_PAD_X      0x40u
#define TF_PAD_START  0x80u

void tf_net_begin(uint32_t compatibility);
void tf_net_begin_mode(uint32_t compatibility, uint8_t lan_mode, uint8_t lan_slot);
void tf_net_poll(void);
void tf_net_close(void);

uint8_t tf_net_phase(void);
uint8_t tf_net_seat(void);
uint32_t tf_net_seed(void);
uint8_t tf_net_error(void);
uint8_t tf_net_ubrr(void);
uint8_t tf_net_reusable(void);
uint8_t tf_net_lan_mode(void);
const char *tf_net_status_text(void);
uint8_t tf_net_status_rev(void);
const uint8_t *tf_net_handle(uint8_t seat);
const char *tf_net_name(uint8_t seat);

/* Queue local 1-byte pad sample for the next UM_EXCHANGE step. */
uint8_t tf_net_send_input(uint8_t local_pad);

/* Consume granted 2-player 1-byte pads once UM_EXCHANGE returns RUN. */
uint8_t tf_net_take_inputs(uint8_t *p1_pad, uint8_t *p2_pad);

/* Schedule a periodic UM_CHECK state hash for completed frame. */
void tf_net_check(uint32_t frame, uint32_t hash);

/* Pack/unpack Uzebox BTN_* masks to/from 1-byte lockstep wire format. */
#ifdef BTN_UP
static inline uint8_t tf_net_pack_pad(uint16_t buttons) {
    uint8_t out = 0u;
    if (buttons & BTN_UP)    out |= TF_PAD_UP;
    if (buttons & BTN_DOWN)  out |= TF_PAD_DOWN;
    if (buttons & BTN_LEFT)  out |= TF_PAD_LEFT;
    if (buttons & BTN_RIGHT) out |= TF_PAD_RIGHT;
    if (buttons & BTN_A)     out |= TF_PAD_A;
    if (buttons & BTN_B)     out |= TF_PAD_B;
    if (buttons & BTN_X)     out |= TF_PAD_X;
    if (buttons & BTN_START) out |= TF_PAD_START;
    return out;
}

static inline uint16_t tf_net_unpack_pad(uint8_t packed) {
    uint16_t out = 0u;
    if (packed & TF_PAD_UP)    out |= BTN_UP;
    if (packed & TF_PAD_DOWN)  out |= BTN_DOWN;
    if (packed & TF_PAD_LEFT)  out |= BTN_LEFT;
    if (packed & TF_PAD_RIGHT) out |= BTN_RIGHT;
    if (packed & TF_PAD_A)     out |= BTN_A;
    if (packed & TF_PAD_B)     out |= BTN_B;
    if (packed & TF_PAD_X)     out |= BTN_X;
    if (packed & TF_PAD_START) out |= BTN_START;
    return out;
}
#endif

#endif
