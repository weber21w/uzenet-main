#ifndef UZENET_COMPACT_PROTOCOL_H
#define UZENET_COMPACT_PROTOCOL_H

#include <stdint.h>

#define UN_CMD_ROM_IDENTIFY		0x20
#define UN_CMD_INFO			0x21 /* request one small !I metadata snapshot; never broadcast */
#define UN_CMD_PLAYER_NAME		0x22 /* [slot 0..3][width 1..13] -> !P slot width name */
#define UN_CMD_JOIN_ANY			0x25
#define UN_CMD_SET_AUTO_FILTER		0x26
#define UN_CMD_MATCH_READY		0x27
#define UN_CMD_MATCH_READY_EX		0x28
#define UN_CMD_SET_INPUT_FORMAT	0x29
#define UN_CMD_GAME_HANDOFF		0x2A
#define UN_CMD_STATE_ACK		0x2B
#define UN_CMD_SET_LOCAL_COUNT	0x2C /* optional before ROM identify; default 1 */
#define UN_CMD_LEAVE_ROOM		0x32
#define UN_CMD_MATCH_DONE		0x33
#define UN_CMD_CHECK_RSVP		0x35
#define UN_EVT_RSVP_RESULT		0x36
#define UN_CMD_LINK_PING		0x37
#define UN_EVT_LINK_PONG		0x38
#define UN_CMD_CERT_ID		0x39 /* opt-in nonce[8] -> UZID1 + nonce + peer SPKI SHA256[32] */
#define UN_CMD_TOOL_VER		0x3A /* opt-in target(0=UNTOOL00,1=UNTOOLC3) -> 'U','V' + build_le[4] */
#define UN_CMD_ACCOUNT_TZ	0x3B /* opt-in [op:0=GET,1=SET][zlen][zone] -> UZTZ + status + off_le16 + zlen + zone */

#define UN_CMD_PAD_DATA_SIMPLE		0x3C
#define UN_CMD_PLAYER_DIED		0x3D
#define UN_CMD_PAD_DATA		0x3E
#define UN_CMD_FRAME_INPUT		UN_CMD_PAD_DATA /* legacy name */
#define UN_CMD_GAME_LOADED		0x3F
#define UN_EVT_MATCH_START		0x41
#define UN_EVT_ROOM_RETURN		0x42
#define UN_EVT_STATE			0x43
#define UN_EVT_GAME_GO			0x44 /* legacy alias; Pair8 no longer waits for GO */
#define UN_EVT_FRAME_DATA		0x45
#define UN_CMD_SYNC			0x46
#define UN_EVT_SYNC_DATA		0x47
#define UN_EVT_MATCH_START_EX		UN_EVT_STATE
#define UN_EVT_FRAME_PAIR		UN_EVT_FRAME_DATA
#define UN_EVT_ROOM_LEFT		0x80

/* Connection metadata is deliberately opt-in so a tiny AVR that understands only
 * !M never has to skip a larger unsolicited record.  INFO/names are valid only outside
 * fixed gameplay.  The v1 reply is: ['!', 'I', length, payload...]. */
#define UN_INFO_VERSION		1
#define UN_INFO_V1_PAYLOAD_LEN	10
#define UN_INFO_MAX_PAYLOAD		16

#define UN_INFO_O_VERSION		0
#define UN_INFO_O_CONNECTION_EPOCH	1
#define UN_INFO_O_CAPS_LO		2
#define UN_INFO_O_CAPS_HI		3
#define UN_INFO_O_SEAT			4
#define UN_INFO_O_RSVP_STATE		5
#define UN_INFO_O_CONNECTED_HUMANS	6
#define UN_INFO_O_OPEN_SLOTS		7
#define UN_INFO_O_FLAGS		8
#define UN_INFO_O_RESERVED		9

#define UN_INFO_RSVP_NONE		0
#define UN_INFO_RSVP_OPEN		1
#define UN_INFO_RSVP_ARMED		2
#define UN_INFO_RSVP_RUNNING		3

#define UN_CAP_FIXED_PAD_DATA		(1u<<0)
#define UN_CAP_FIXED_SLOT_FRAME	(1u<<1)
#define UN_CAP_SYNC			(1u<<2)
#define UN_CAP_SYNC_PAYLOAD16		(1u<<3)
#define UN_CAP_PERSISTENT_HANDOFF	(1u<<4)
#define UN_CAP_REJOIN			(1u<<5)
#define UN_CAP_UDP_LOCKSTEP		(1u<<6)
#define UN_CAP_TUNNELS			(1u<<7)
#define UN_CAP_SCORES_ELO		(1u<<8)
#define UN_CAP_MULTI_LOCAL		(1u<<9)

#define UN_INFO_F_PUBLIC		(1u<<0)
#define UN_INFO_F_RESERVED		(1u<<1)
#define UN_INFO_F_ALLOW_LATE_JOIN	(1u<<2)
#define UN_INFO_F_OWNER			(1u<<3)
#define UN_INFO_F_RUNNING		(1u<<4)

/* High scores and per-game Elo use normal Room tunnel framing on tunnel 7.
 * Room supplies authenticated user/ROM identity for score submissions. Elo
 * clients report only their own result; Room derives the opponent from RSVP. */
#define UN_TUNNEL_ELO			7
#define UN_ELO_CMD_REPORT		0x01
#define UN_ELO_CMD_SELF		0x02
#define UN_ELO_CMD_TOP			0x03
#define UN_ELO_RESULT_LOSS		0
#define UN_ELO_RESULT_DRAW		1
#define UN_ELO_RESULT_WIN		2
#define UN_ELO_R_STATE			0x80
#define UN_ELO_R_RESULT		0x81
#define UN_ELO_R_SELF			0x82
#define UN_ELO_R_TOP			0x83
#define UN_ELO_STATE_SUBMITTED		0
#define UN_ELO_STATE_WAITING		1
#define UN_ELO_STATE_INVALID		2
#define UN_ELO_STATE_NOT_RATABLE	3
#define UN_ELO_STATE_CONFLICT		4
#define UN_ELO_STATUS_OK		0
#define UN_ELO_STATUS_DISABLED		1
#define UN_ELO_STATUS_ERROR		2
#define UN_ELO_STATUS_UNRATED		3

/* Authenticated per-game high scores share tunnel 7 with Elo.  Board 0 is the
 * zero-configuration/default board. Scores are unsigned 32-bit network-order
 * integers; board policy decides whether higher or lower is better. */
#define UN_SCORE_CMD_SUBMIT		0x10
#define UN_SCORE_CMD_SUBMIT_BOARD	0x11
#define UN_SCORE_CMD_TOP		0x12
#define UN_SCORE_R_SUBMIT		0x90
#define UN_SCORE_R_TOP		0x91
#define UN_SCORE_STATUS_OK		0
#define UN_SCORE_STATUS_DUPLICATE	1
#define UN_SCORE_STATUS_DISABLED	2
#define UN_SCORE_STATUS_INVALID	3
#define UN_SCORE_STATUS_ERROR		4

/* Zero-allocation helpers for small clients. The returned length is the tunnel
 * payload length; pass that payload through the normal tunnel-7 sender. */
static inline uint8_t UzenetScoreBuildSubmit(uint8_t out[5], uint32_t score){
	out[0] = UN_SCORE_CMD_SUBMIT;
	out[1] = (uint8_t)(score >> 24);
	out[2] = (uint8_t)(score >> 16);
	out[3] = (uint8_t)(score >> 8);
	out[4] = (uint8_t)score;
	return 5;
}

static inline uint8_t UzenetScoreBuildSubmitBoard(uint8_t out[6], uint8_t board, uint32_t score){
	out[0] = UN_SCORE_CMD_SUBMIT_BOARD;
	out[1] = board;
	out[2] = (uint8_t)(score >> 24);
	out[3] = (uint8_t)(score >> 16);
	out[4] = (uint8_t)(score >> 8);
	out[5] = (uint8_t)score;
	return 6;
}

#define PROBE_MODE_NET_WANTED		0x01
#define PROBE_MODE_MIN_SHIFT		1
#define PROBE_MODE_MIN_MASK		(3u << PROBE_MODE_MIN_SHIFT)
#define PROBE_MODE_SLOTS_SHIFT		3
#define PROBE_MODE_SLOTS_MASK		(3u << PROBE_MODE_SLOTS_SHIFT)
#define PROBE_MODE_TCP_GAMEPLAY		0x20
#define PROBE_MODE_ARM			0x40
#define PROBE_MODE_CREATE_IF_MISSING	0x80

/* Reusable default profile: two humans, start when both are ready. */
#define PROBE_MODE_JOIN_ANY_DEFAULT	(PROBE_MODE_NET_WANTED | \
					 (1u << PROBE_MODE_MIN_SHIFT) | \
					 (1u << PROBE_MODE_SLOTS_SHIFT) | \
					 PROBE_MODE_TCP_GAMEPLAY | \
					 PROBE_MODE_CREATE_IF_MISSING)

/* Fixed-input tiny-client format. PAD_DATA/FRAME_DATA have no per-frame length;
 * the RSVP owns these values.  FIXED_SLOTS returns max_players input records
 * every frame and zero-fills slots that are not network-controlled. */
#define UN_FRAME_MODE_FIXED_SLOTS	0
#define UN_SYNC_ALLOW_JOIN		0x01
#define UN_SYNC_AUTHORITATIVE_STATE	0x02

/* Generic matchmaking CREATE flags. These are part of the Room/UzeSpy wire
 * contract, not MegaBomber-specific policy. */
#define UN_MM_F_START_ON_MIN		0x01
#define UN_MM_F_DROP_SOFT		0x02
#define UN_MM_F_ALLOW_CPU_REPLACE	0x04
#define UN_MM_F_ALLOW_LATE_JOIN	0x08
#define UN_MM_F_PUBLIC			0x10
#define UN_MM_F_ARMED			0x80

/* MegaBomber: one human may start immediately with three deterministic bots;
 * reserve four network seats so later clients can replace bots at sync. */
#define PROBE_MODE_MEGABOMBER		(PROBE_MODE_NET_WANTED | \
					 (0u << PROBE_MODE_MIN_SHIFT) | \
					 (3u << PROBE_MODE_SLOTS_SHIFT) | \
					 PROBE_MODE_TCP_GAMEPLAY | \
					 PROBE_MODE_CREATE_IF_MISSING)

#endif
