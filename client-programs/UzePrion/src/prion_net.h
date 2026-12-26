/*
 * prion_net.h - 2-Player UzeNet UMX1 Co-op & Dogfight netplay via COPROC_CMD_UMX_IO.
 *
 * Uses the UzeNet Emulator Hub (uzenet-emunet, UMX_SVC_EMUNET = 0x09) lockstep
 * room protocol ("prion" platform):
 *   - Host creates room (COOP or VS) and marks ROM_READY immediately (no ROM xfer)
 *   - Client joins first matching room and marks ROM_READY immediately
 *   - Hub emits MATCH_START(seat, seed) -> deterministic lockstep INPUT / STEP_INPUTS
 */
#ifndef UZEPRION_NET_H
#define UZEPRION_NET_H

#include <stdint.h>

#define NET_OFF     0u
#define NET_HOSTING 1u
#define NET_JOINING 2u
#define NET_PLAYING 3u

typedef struct {
    uint8_t  connected;
    uint8_t  state;
    uint8_t  room_id;
    uint8_t  seat;        /* 0 = P1, 1 = P2 */
    uint8_t  mode;        /* 1 = COOP, 2 = VS */
    uint16_t step;
    uint32_t seed;
    uint16_t last_p1;
    uint16_t last_p2;
} PrionNetState;

extern PrionNetState g_net;

/* Connect UMX1 session + open UMX_SVC_EMUNET + HELLO "prion". Returns 1 on success. */
uint8_t prion_net_connect(void);

/* Auto-matchmake: joins existing room of matching mode, or creates one and waits. */
uint8_t prion_net_matchmake(uint8_t want_mode);

/* Poll waiting lobby until MATCH_START arrives. Returns 1 when match begins! */
uint8_t prion_net_poll_lobby(void);

/* Exchange 16-bit local input for synchronized (p1_in, p2_in) on current step.
 * Returns 1 if peer step arrived, 0 if timed out (holds last input smoothly). */
uint8_t prion_net_exchange_input(uint16_t local_in, uint16_t *out_p1, uint16_t *out_p2);

/* Leave active room cleanly. */
void prion_net_leave(void);

#endif /* UZEPRION_NET_H */
