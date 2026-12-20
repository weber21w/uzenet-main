#ifndef BA_UZENET_H
#define BA_UZENET_H

#include <uzebox.h>

#ifndef BA_ENABLE_UZENET
#define BA_ENABLE_UZENET 0
#endif

#ifndef BA_UZENET_BAUD
#define BA_UZENET_BAUD 38400UL
#endif

#define BA_UZENET_SYNC0 0x55u
#define BA_UZENET_SYNC1 0xaau
#define BA_UZENET_PROTOCOL_VERSION 4u
#define BA_UZENET_MAX_PAYLOAD 24u
#define BA_UZENET_HEADER_BYTES 4u
#define BA_UZENET_FRAME_OVERHEAD 7u
#define BA_UZENET_MAX_FRAME (BA_UZENET_MAX_PAYLOAD + BA_UZENET_FRAME_OVERHEAD)

#define BA_UZENET_ROLE_HOST 1u
#define BA_UZENET_ROLE_GUEST 2u

/* Game-level packets carried after the UzeNet module has opened a socket. */
typedef enum {
	BA_UZENET_PACKET_HELLO = 1,
	BA_UZENET_PACKET_HELLO_ACK = 2,
	BA_UZENET_PACKET_MATCH_START = 3,
	BA_UZENET_PACKET_INPUT = 4,
	BA_UZENET_PACKET_STATE_HASH = 5,
	BA_UZENET_PACKET_PING = 6,
	BA_UZENET_PACKET_PONG = 7,
	BA_UZENET_PACKET_DISCONNECT = 8,
	BA_UZENET_PACKET_INPUT_HASH = 9
} BA_UzeNetPacketType;

typedef struct {
	u8 type;
	u8 sequence;
	u8 length;
	u8 payload[BA_UZENET_MAX_PAYLOAD];
} BA_UzeNetPacket;

typedef struct {
	u16 crc_errors;
	u16 version_errors;
	u16 length_errors;
	u16 receive_overruns;
	u16 transmit_busy;
} BA_UzeNetStats;

/*
 * Resets the protocol state and, when BA_ENABLE_UZENET=1, configures UART0 for
 * the kernel's HSYNC-serviced receive/transmit ring buffers.
 */
void BA_UzeNetInit(void);
void BA_UzeNetReset(void);

/*
 * Advance RX until one packet is pending, and fill the TX ring without
 * blocking. Remaining burst bytes stay in the kernel ring for the next poll.
 */
void BA_UzeNetPoll(void);

/* One complete packet can wait for the game at a time. */
u8 BA_UzeNetReceivePacket(BA_UzeNetPacket *packet);

/* Queue one framed packet. Returns zero while a previous packet is pending. */
u8 BA_UzeNetQueuePacket(u8 type, const u8 *payload, u8 length);
u8 BA_UzeNetTxBusy(void);

/* Protocol helpers for the future network-match state machine. */
u8 BA_UzeNetQueueHello(u8 role, u8 capabilities);
u8 BA_UzeNetQueueHelloAck(u8 role, u8 capabilities);
u8 BA_UzeNetQueueMatchStart(u32 seed, u8 speed_level, u16 handicap_p1,
		u16 handicap_p2, u8 input_delay_frames);
u8 BA_UzeNetDecodeMatchStart(const BA_UzeNetPacket *packet, u32 *seed,
		u8 *speed_level, u16 *handicap_p1, u16 *handicap_p2,
		u8 *input_delay_frames);
u8 BA_UzeNetQueueInput(u16 frame, u16 buttons);
u8 BA_UzeNetDecodeInput(const BA_UzeNetPacket *packet, u16 *frame, u16 *buttons);
u8 BA_UzeNetQueueInputHash(u16 frame, u16 buttons, u16 hash_frame,
		u16 state_hash);
u8 BA_UzeNetDecodeInputHash(const BA_UzeNetPacket *packet, u16 *frame,
		u16 *buttons, u16 *hash_frame, u16 *state_hash);
u8 BA_UzeNetQueueStateHash(u16 frame, u16 state_hash);
u8 BA_UzeNetDecodeStateHash(const BA_UzeNetPacket *packet, u16 *frame,
		u16 *state_hash);
u8 BA_UzeNetQueuePing(u16 stamp);
u8 BA_UzeNetQueuePong(u16 stamp);

/* Reusable canonical-data checksum for later deterministic-state snapshots. */
u16 BA_UzeNetCrc16(const u8 *data, u16 length);

/*
 * Exposed for deterministic host tests and emulator injection. Normal game
 * code should call BA_UzeNetPoll() instead.
 */
void BA_UzeNetFeedByte(u8 data);
u8 BA_UzeNetEncodePacket(u8 type, u8 sequence, const u8 *payload, u8 length,
		u8 *destination, u8 capacity);

const BA_UzeNetStats *BA_UzeNetGetStats(void);

#endif
