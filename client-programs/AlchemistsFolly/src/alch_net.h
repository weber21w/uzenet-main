/*
 * alch_net.h - Up to 8-Player UzeNet Co-op Dungeon & PvP Crucible Arena over UMX1.
 */
#ifndef ALCH_NET_H
#define ALCH_NET_H

#include <stdint.h>

#define MAX_PLAYERS  8u

#define NET_OFF      0u
#define NET_HOSTING  1u
#define NET_JOINING  2u
#define NET_PLAYING  3u

/* Game modes encoded in UMX1 room rom_size */
#define MODE_SOLO    0u
#define MODE_COOP_MP 1u  /* 2..8 Players Co-op Dungeon Delving */
#define MODE_PVP_MP  2u  /* 2..8 Players PvP Crucible Brawl */

/* Compact 16-bit lockstep network input packet per player per tick:
 *   bits 0..3:  U, D, L, R movement
 *   bit  4:     Primary attack (Y / Left Click / Space)
 *   bit  5:     Active Skill (B / Right Click / K)
 *   bits 6..7:  Selected Skill slot (0..3)
 *   bit  8:     Interact / Loot / Portal (A / G)
 *   bit  9:     Health Salve (X / Q)
 *   bit  10:    Reagent Flask (L+X / E)
 *   bits 11..13: Aim direction (0..7 octant)
 *   bits 14..15: Player Class (0=Alchemist, 1=Artificer, 2=Vanguard) */
/* Voice modes (cycled via N / L+B / Chat Overlay) */
#define VOICE_MODE_PTT  0u
#define VOICE_MODE_OPEN 1u
#define VOICE_MODE_MUTE 2u

typedef struct {
    uint8_t  state;
    uint8_t  connected;
    uint8_t  mode;
    uint8_t  seat;          /* 0..7 */
    uint8_t  room_id;
    uint8_t  room_players;  /* current players in lobby (1..8) */
    uint8_t  num_players;   /* active players in match (2..8) */
    uint16_t step;
    uint32_t seed;
    uint16_t last_in[MAX_PLAYERS];

    /* 8-Player Party Text Chat (2-line color-coded rolling feed) */
    char     chat_log[2][24];
    uint8_t  chat_seat[2];
    uint8_t  chat_ttl;

    /* 8-Player Live Voice Chat (Port 2 UzeMic -> UMX1 -> ADPCM4 mixer) */
    uint8_t  voice_mode;      /* VOICE_MODE_PTT / OPEN / MUTE */
    uint8_t  voice_mic_ok;    /* 1 if Port 2 UzeMic detected */
    uint8_t  voice_tx_active; /* 1 while locally transmitting */
    uint8_t  voice_tx_reset;
    uint8_t  voice_talkers;   /* bitmask of active speakers (bits 0..7) */
    uint8_t  voice_talk_ttl;
} AlchNetState;

extern AlchNetState g_net;

uint8_t alch_net_connect(void);
uint8_t alch_net_matchmake(uint8_t want_mode, uint8_t max_players);
uint8_t alch_net_host_start(void);
uint8_t alch_net_poll_lobby(void);
uint8_t alch_net_exchange_input(uint16_t local_in, uint16_t out_ins[MAX_PLAYERS]);
void    alch_net_leave(void);
void    alch_net_send_chat(uint8_t preset_id, const char *text);
void    alch_net_chat_push_local(uint8_t seat, const char *text);
void    alch_net_service_voice(uint8_t ptt_held);
void    alch_net_cycle_voice_mode(void);

#endif /* ALCH_NET_H */
