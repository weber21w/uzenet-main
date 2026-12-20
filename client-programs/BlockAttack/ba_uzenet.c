#include "ba_uzenet.h"

#if BA_ENABLE_UZENET
#include <avr/io.h>

#if !defined(UART) || UART == 0
#error "BA_ENABLE_UZENET requires the kernel option -DUART=1"
#endif
#if !defined(UART_RX_BUFFER_SIZE) || UART_RX_BUFFER_SIZE < BA_UZENET_MAX_FRAME
#error "UzeNet RX buffer must hold at least one complete game packet"
#endif
#if !defined(UART_TX_BUFFER_SIZE) || UART_TX_BUFFER_SIZE < BA_UZENET_MAX_FRAME
#error "UzeNet TX buffer must hold at least one complete game packet"
#endif
#endif

enum {
	BA_UN_RX_SYNC0 = 0,
	BA_UN_RX_SYNC1,
	BA_UN_RX_VERSION,
	BA_UN_RX_TYPE,
	BA_UN_RX_SEQUENCE,
	BA_UN_RX_LENGTH,
	BA_UN_RX_PAYLOAD,
	BA_UN_RX_CRC
};

/* Explicit byte storage avoids toolchain-dependent enum width in SRAM. */
static u8 ba_un_rx_state;
static BA_UzeNetPacket ba_un_rx_work;
static BA_UzeNetPacket ba_un_rx_ready;
static u8 ba_un_rx_has_packet;
static u8 ba_un_rx_payload_index;
static u8 ba_un_rx_crc;
static u8 ba_un_rx_version_valid;

static u8 ba_un_tx_frame[BA_UZENET_MAX_FRAME];
static u8 ba_un_tx_length;
static u8 ba_un_tx_position;
static u8 ba_un_tx_sequence;

static BA_UzeNetStats ba_un_stats;

static u8 BA_UzeNetCrc8Update(u8 crc, u8 data)
{
	u8 bit;
	crc ^= data;
	for (bit = 0u; bit < 8u; bit++) {
		if (crc & 0x80u) {
			crc = (u8)(((u16)crc << 1u) ^ 0x07u);
		} else {
			crc = (u8)((u16)crc << 1u);
		}
	}
	return crc;
}

static void BA_UzeNetPutU16(u8 *destination, u16 value)
{
	destination[0] = (u8)value;
	destination[1] = (u8)(value >> 8);
}

static void BA_UzeNetPutU32(u8 *destination, u32 value)
{
	destination[0] = (u8)value;
	destination[1] = (u8)(value >> 8);
	destination[2] = (u8)(value >> 16);
	destination[3] = (u8)(value >> 24);
}

static u16 BA_UzeNetGetU16(const u8 *source)
{
	return (u16)((u16)source[0] | ((u16)source[1] << 8));
}

static u32 BA_UzeNetGetU32(const u8 *source)
{
	return (u32)source[0] |
		((u32)source[1] << 8) |
		((u32)source[2] << 16) |
		((u32)source[3] << 24);
}

void BA_UzeNetReset(void)
{
	ba_un_rx_state = BA_UN_RX_SYNC0;
	ba_un_rx_work.type = 0u;
	ba_un_rx_work.sequence = 0u;
	ba_un_rx_work.length = 0u;
	ba_un_rx_has_packet = 0u;
	ba_un_rx_payload_index = 0u;
	ba_un_rx_crc = 0u;
	ba_un_rx_version_valid = 0u;
	ba_un_tx_length = 0u;
	ba_un_tx_position = 0u;
	ba_un_tx_sequence = 0u;
	ba_un_stats.crc_errors = 0u;
	ba_un_stats.version_errors = 0u;
	ba_un_stats.length_errors = 0u;
	ba_un_stats.receive_overruns = 0u;
	ba_un_stats.transmit_busy = 0u;
}

void BA_UzeNetInit(void)
{
	BA_UzeNetReset();
#if BA_ENABLE_UZENET
	/*
	 * The kernel services UART0 during HSYNC. Do not enable the AVR receive
	 * interrupt here; doing so would compete with the kernel ring buffers.
	 */
	{
		const u32 divider = (F_CPU + (BA_UZENET_BAUD * 8UL)) /
			(BA_UZENET_BAUD * 16UL);
		const u16 ubrr = (u16)(divider - 1UL);
		UBRR0H = (u8)(ubrr >> 8);
		UBRR0L = (u8)ubrr;
	}
	UCSR0A = 0u;
	UCSR0C = (1u << UCSZ01) | (1u << UCSZ00); /* asynchronous 8N1 */
	UCSR0B = (1u << RXEN0) | (1u << TXEN0);
	InitUartRxBuffer();
	InitUartTxBuffer();
#endif
}

u8 BA_UzeNetEncodePacket(u8 type, u8 sequence, const u8 *payload, u8 length,
		u8 *destination, u8 capacity)
{
	u8 i;
	u8 crc = 0u;
	u8 total;
	if (length > BA_UZENET_MAX_PAYLOAD || destination == 0) {
		return 0u;
	}
	if (length != 0u && payload == 0) {
		return 0u;
	}
	total = (u8)(length + BA_UZENET_FRAME_OVERHEAD);
	if (capacity < total) {
		return 0u;
	}
	destination[0] = BA_UZENET_SYNC0;
	destination[1] = BA_UZENET_SYNC1;
	destination[2] = BA_UZENET_PROTOCOL_VERSION;
	destination[3] = type;
	destination[4] = sequence;
	destination[5] = length;
	for (i = 0u; i < length; i++) {
		destination[6u + i] = payload[i];
	}
	for (i = 2u; i < (u8)(6u + length); i++) {
		crc = BA_UzeNetCrc8Update(crc, destination[i]);
	}
	destination[6u + length] = crc;
	return total;
}

u8 BA_UzeNetQueuePacket(u8 type, const u8 *payload, u8 length)
{
	u8 encoded;
	if (BA_UzeNetTxBusy()) {
		ba_un_stats.transmit_busy++;
		return 0u;
	}
	encoded = BA_UzeNetEncodePacket(type, ba_un_tx_sequence, payload, length,
			ba_un_tx_frame, sizeof(ba_un_tx_frame));
	if (encoded == 0u) {
		return 0u;
	}
	ba_un_tx_length = encoded;
	ba_un_tx_position = 0u;
	ba_un_tx_sequence++;
	return 1u;
}

u8 BA_UzeNetTxBusy(void)
{
	return ba_un_tx_position < ba_un_tx_length;
}

void BA_UzeNetFeedByte(u8 data)
{
	switch (ba_un_rx_state) {
	case BA_UN_RX_SYNC0:
		if (data == BA_UZENET_SYNC0) {
			ba_un_rx_state = BA_UN_RX_SYNC1;
		}
		break;
	case BA_UN_RX_SYNC1:
		if (data == BA_UZENET_SYNC1) {
			ba_un_rx_state = BA_UN_RX_VERSION;
			ba_un_rx_crc = 0u;
		} else if (data != BA_UZENET_SYNC0) {
			ba_un_rx_state = BA_UN_RX_SYNC0;
		}
		break;
	case BA_UN_RX_VERSION:
		ba_un_rx_version_valid = (data == BA_UZENET_PROTOCOL_VERSION);
		ba_un_rx_crc = BA_UzeNetCrc8Update(ba_un_rx_crc, data);
		ba_un_rx_state = BA_UN_RX_TYPE;
		break;
	case BA_UN_RX_TYPE:
		ba_un_rx_work.type = data;
		ba_un_rx_crc = BA_UzeNetCrc8Update(ba_un_rx_crc, data);
		ba_un_rx_state = BA_UN_RX_SEQUENCE;
		break;
	case BA_UN_RX_SEQUENCE:
		ba_un_rx_work.sequence = data;
		ba_un_rx_crc = BA_UzeNetCrc8Update(ba_un_rx_crc, data);
		ba_un_rx_state = BA_UN_RX_LENGTH;
		break;
	case BA_UN_RX_LENGTH:
		ba_un_rx_work.length = data;
		ba_un_rx_crc = BA_UzeNetCrc8Update(ba_un_rx_crc, data);
		ba_un_rx_payload_index = 0u;
		if (data > BA_UZENET_MAX_PAYLOAD) {
			ba_un_stats.length_errors++;
			ba_un_rx_state = BA_UN_RX_SYNC0;
		} else if (data == 0u) {
			ba_un_rx_state = BA_UN_RX_CRC;
		} else {
			ba_un_rx_state = BA_UN_RX_PAYLOAD;
		}
		break;
	case BA_UN_RX_PAYLOAD:
		ba_un_rx_work.payload[ba_un_rx_payload_index++] = data;
		ba_un_rx_crc = BA_UzeNetCrc8Update(ba_un_rx_crc, data);
		if (ba_un_rx_payload_index >= ba_un_rx_work.length) {
			ba_un_rx_state = BA_UN_RX_CRC;
		}
		break;
	case BA_UN_RX_CRC:
		if (data != ba_un_rx_crc) {
			ba_un_stats.crc_errors++;
		} else if (!ba_un_rx_version_valid) {
			ba_un_stats.version_errors++;
		} else if (ba_un_rx_has_packet) {
			ba_un_stats.receive_overruns++;
		} else {
			ba_un_rx_ready = ba_un_rx_work;
			ba_un_rx_has_packet = 1u;
		}
		ba_un_rx_state = BA_UN_RX_SYNC0;
		break;
	default:
		ba_un_rx_state = BA_UN_RX_SYNC0;
		break;
	}
}

u8 BA_UzeNetReceivePacket(BA_UzeNetPacket *packet)
{
	if (!ba_un_rx_has_packet || packet == 0) {
		return 0u;
	}
	*packet = ba_un_rx_ready;
	ba_un_rx_has_packet = 0u;
	return 1u;
}

void BA_UzeNetPoll(void)
{
#if BA_ENABLE_UZENET
	s16 data;
	/*
	 * Leave a burst's remaining bytes in the kernel ring once one packet is
	 * ready.  This avoids discarding a second valid packet before the game
	 * has consumed the first, without allocating another packet buffer.
	 */
	while (!ba_un_rx_has_packet && (data = UartReadChar()) >= 0) {
		BA_UzeNetFeedByte((u8)data);
	}
	while (ba_un_tx_position < ba_un_tx_length) {
		if (UartSendChar(ba_un_tx_frame[ba_un_tx_position]) != 0) {
			break;
		}
		ba_un_tx_position++;
	}
	if (ba_un_tx_position >= ba_un_tx_length) {
		ba_un_tx_position = 0u;
		ba_un_tx_length = 0u;
	}
#endif
}

u8 BA_UzeNetQueueHello(u8 role, u8 capabilities)
{
	u8 payload[2];
	payload[0] = role;
	payload[1] = capabilities;
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_HELLO, payload, sizeof(payload));
}

u8 BA_UzeNetQueueHelloAck(u8 role, u8 capabilities)
{
	u8 payload[2];
	payload[0] = role;
	payload[1] = capabilities;
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_HELLO_ACK, payload, sizeof(payload));
}

u8 BA_UzeNetQueueMatchStart(u32 seed, u8 speed_level, u16 handicap_p1,
		u16 handicap_p2, u8 input_delay_frames)
{
	u8 payload[10];
	BA_UzeNetPutU32(payload, seed);
	payload[4] = speed_level;
	BA_UzeNetPutU16(payload + 5, handicap_p1);
	BA_UzeNetPutU16(payload + 7, handicap_p2);
	payload[9] = input_delay_frames;
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_MATCH_START, payload,
			sizeof(payload));
}

u8 BA_UzeNetDecodeMatchStart(const BA_UzeNetPacket *packet, u32 *seed,
		u8 *speed_level, u16 *handicap_p1, u16 *handicap_p2,
		u8 *input_delay_frames)
{
	if (packet == 0 || packet->type != BA_UZENET_PACKET_MATCH_START ||
			packet->length != 10u || seed == 0 || speed_level == 0 ||
			handicap_p1 == 0 || handicap_p2 == 0 || input_delay_frames == 0) {
		return 0u;
	}
	*seed = BA_UzeNetGetU32(packet->payload);
	*speed_level = packet->payload[4];
	*handicap_p1 = BA_UzeNetGetU16(packet->payload + 5);
	*handicap_p2 = BA_UzeNetGetU16(packet->payload + 7);
	*input_delay_frames = packet->payload[9];
	return 1u;
}

u8 BA_UzeNetQueueInput(u16 frame, u16 buttons)
{
	u8 payload[4];
	BA_UzeNetPutU16(payload, frame);
	BA_UzeNetPutU16(payload + 2, buttons);
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_INPUT, payload, sizeof(payload));
}

u8 BA_UzeNetDecodeInput(const BA_UzeNetPacket *packet, u16 *frame, u16 *buttons)
{
	if (packet == 0 || packet->type != BA_UZENET_PACKET_INPUT ||
			packet->length != 4u || frame == 0 || buttons == 0) {
		return 0u;
	}
	*frame = BA_UzeNetGetU16(packet->payload);
	*buttons = BA_UzeNetGetU16(packet->payload + 2);
	return 1u;
}

u8 BA_UzeNetQueueInputHash(u16 frame, u16 buttons, u16 hash_frame,
		u16 state_hash)
{
	u8 payload[8];
	BA_UzeNetPutU16(payload, frame);
	BA_UzeNetPutU16(payload + 2, buttons);
	BA_UzeNetPutU16(payload + 4, hash_frame);
	BA_UzeNetPutU16(payload + 6, state_hash);
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_INPUT_HASH, payload,
			sizeof(payload));
}

u8 BA_UzeNetDecodeInputHash(const BA_UzeNetPacket *packet, u16 *frame,
		u16 *buttons, u16 *hash_frame, u16 *state_hash)
{
	if (packet == 0 || packet->type != BA_UZENET_PACKET_INPUT_HASH ||
			packet->length != 8u || frame == 0 || buttons == 0 ||
			hash_frame == 0 || state_hash == 0) {
		return 0u;
	}
	*frame = BA_UzeNetGetU16(packet->payload);
	*buttons = BA_UzeNetGetU16(packet->payload + 2);
	*hash_frame = BA_UzeNetGetU16(packet->payload + 4);
	*state_hash = BA_UzeNetGetU16(packet->payload + 6);
	return 1u;
}

u8 BA_UzeNetQueueStateHash(u16 frame, u16 state_hash)
{
	u8 payload[4];
	BA_UzeNetPutU16(payload, frame);
	BA_UzeNetPutU16(payload + 2, state_hash);
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_STATE_HASH, payload,
			sizeof(payload));
}

u8 BA_UzeNetDecodeStateHash(const BA_UzeNetPacket *packet, u16 *frame,
		u16 *state_hash)
{
	if (packet == 0 || packet->type != BA_UZENET_PACKET_STATE_HASH ||
			packet->length != 4u || frame == 0 || state_hash == 0) {
		return 0u;
	}
	*frame = BA_UzeNetGetU16(packet->payload);
	*state_hash = BA_UzeNetGetU16(packet->payload + 2);
	return 1u;
}

u8 BA_UzeNetQueuePing(u16 stamp)
{
	u8 payload[2];
	BA_UzeNetPutU16(payload, stamp);
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_PING, payload, sizeof(payload));
}

u8 BA_UzeNetQueuePong(u16 stamp)
{
	u8 payload[2];
	BA_UzeNetPutU16(payload, stamp);
	return BA_UzeNetQueuePacket(BA_UZENET_PACKET_PONG, payload, sizeof(payload));
}

u16 BA_UzeNetCrc16(const u8 *data, u16 length)
{
	u16 crc = 0xffffu;
	u16 i;
	u8 bit;
	if (data == 0 && length != 0u) {
		return 0u;
	}
	for (i = 0u; i < length; i++) {
		crc ^= (u16)data[i] << 8;
		for (bit = 0u; bit < 8u; bit++) {
			if (crc & 0x8000u) {
				crc = (u16)((crc << 1) ^ 0x1021u);
			} else {
				crc <<= 1;
			}
		}
	}
	return crc;
}

const BA_UzeNetStats *BA_UzeNetGetStats(void)
{
	return &ba_un_stats;
}
