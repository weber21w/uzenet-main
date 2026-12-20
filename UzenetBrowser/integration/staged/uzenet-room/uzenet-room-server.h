#ifndef UZENET_ROOM_SERVER_H
#define UZENET_ROOM_SERVER_H

#include <stdint.h>

#define MAX_CLIENTS 64
#define MAX_SERVICE_TUNNELS 16

/* ────────────────────────────────────────────── */
/* Client<->room byte stream                      */
/* ────────────────────────────────────────────── */
/*
	Stream is a sequence of:
	- Control bytes (ROOM_CTRL_*)
	- Room commands (ROOM_CMD_*)
	- Tunnel frames: [0xF0|tid][len:u8][payload...]
	  where tid=0..15, len=0..255
*/

/* Flow control (OUTSIDE 0xF0..0xFF so tunnels 14/15 remain usable) */
#define ROOM_CTRL_HOLD_TRANSMISSION    0xE0  /* client: stop sending until further notice */
#define ROOM_CTRL_RESUME_TRANSMISSION  0xE1  /* client: resume automatic sending */

/* Tunnel framing */
#define ROOM_FRAME_TUNNEL_MASK         0xF0
#define ROOM_FRAME_TUNNEL_PREFIX       0xF0  /* upper 4 bits = 0xF */
#define ROOM_FRAME_TUNNEL_ID(b)        ((uint8_t)((b) & 0x0F))
#define ROOM_FRAME_IS_TUNNEL(b)        (((b) & ROOM_FRAME_TUNNEL_MASK) == ROOM_FRAME_TUNNEL_PREFIX)

/* Frame format: [0xFx][len][payload...] */
#define ROOM_MAX_FRAME_PAYLOAD         255

/* Room commands (non-framed legacy commands) */
#define ROOM_CMD_NULL                  0x00
#define ROOM_CMD_PING                  0x01
#define ROOM_CMD_GET_TIME              0x02
/* ... add more room commands as needed */

/* Service tunnel IDs (client/server convention) */
#define TUNNEL_CHAT                    0
#define TUNNEL_AUDIO                   1
#define TUNNEL_GAMEPLAY                2
#define TUNNEL_MATCHMAKING             3
#define TUNNEL_SIDELOAD                4
#define TUNNEL_UPDATER                 5
#define TUNNEL_LICHESS                 6
#define TUNNEL_ELO                     7
#define TUNNEL_FUJINET                 8
#define TUNNEL_UNOS                     9
#define TUNNEL_UNFS                    10
#define TUNNEL_WEB_BROWSER             11
#define ROOM_WEB_BROWSER_MAX_PAYLOAD   80u
/* ... up to 15 total */

/* Implement in other modules if desired */
void dispatch_room_command(int client_index, uint8_t cmd);
void dispatch_tunnel_data(int client_index, int tunnel_id, const uint8_t *data, int len);

/* ────────────────────────────────────────────── */
/* Room <-> sidecar service framing (AF_UNIX)      */
/* ────────────────────────────────────────────── */
/*
	Binary frame format (service <-> room):
		[uid_be16][tunnel_id:u8][len_be16][payload...]

	- uid is the authenticated user_id
	- tunnel_id is 0..15 (logical tunnel)
	- len is payload length (0..65535), but you should cap to something sane per service
*/

#define ROOM_SVC_HDR_LEN               5

int ReadTunnelFramed(int sock,
                     uint16_t *out_uid,
                     uint8_t  *tunnel_id,
                     uint8_t  *buf,
                     uint16_t *inout_len);

int WriteTunnelFramed(int sock,
                      uint16_t uid,
                      uint8_t  tunnel_id,
                      const uint8_t *buf,
                      uint16_t len);

#endif /* UZENET_ROOM_SERVER_H */
