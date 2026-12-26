#pragma once
#include <stdint.h>

/* GrubWars deterministic UzeNet PA7 Lockstep Engine (2P rooms via un_minimal).
 * Exchanges 8-byte UM_EXCHANGE packets over the active PA7 0x7E/0xA5 muxed link:
 *   - Handshake packet: syncs 32-bit map seed & biome from Seat 0
 *   - Turn-tick packet: syncs active player's pad/aim/weapon/fire & state hash */

enum {
    GW_NET_OFF = 0,
    GW_NET_START,
    GW_NET_MATCH,
    GW_NET_READY,
    GW_NET_EXCHANGING,
    GW_NET_FAILED
};

typedef struct {
    uint8_t  type;     /* 0=HANDSHAKE, 1=INPUT, 2=TURN_HASH */
    uint8_t  seq;
    uint16_t buttons;  /* SNES pad bitmask (active player) */
    uint8_t  weapon;   /* selected weapon + fuse nibble */
    uint8_t  arg0;     /* aim/cursor/biome */
    uint8_t  arg1;     /* power/seed byte */
    uint8_t  hash8;    /* low 8 bits of state hash */
} GwNetPacket;

void     gw_net_init(void);
void     gw_net_start_match(uint16_t now_ms, uint8_t biome, uint16_t seed16);
void     gw_net_close(uint16_t now_ms);
void     gw_net_pump(uint16_t now_ms);
uint8_t  gw_net_phase(void);
uint8_t  gw_net_seat(void);      /* 0 or 1 once matched; 255 before */
uint8_t  gw_net_error(void);
const char *gw_net_status_str(void);

/* Start a synchronized 8-byte UM_EXCHANGE lockstep step */
uint8_t  gw_net_exchange_begin(const GwNetPacket *tx);
uint8_t  gw_net_exchange_take(GwNetPacket *rx_peer_out);
