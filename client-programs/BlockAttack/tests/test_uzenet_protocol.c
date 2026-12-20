#include <assert.h>
#include <string.h>

#include "../ba_uzenet.c"

static u8 test_crc8_update(u8 crc, u8 data)
{
	u8 bit;
	crc ^= data;
	for (bit = 0u; bit < 8u; bit++) {
		crc = (crc & 0x80u) ? (u8)((crc << 1) ^ 0x07u) : (u8)(crc << 1);
	}
	return crc;
}

static void feed(const u8 *data, u8 length)
{
	u8 i;
	for (i = 0u; i < length; i++) {
		BA_UzeNetFeedByte(data[i]);
	}
}

int main(void)
{
	u8 frame[BA_UZENET_MAX_FRAME];
	u8 payload[4] = {0x34u, 0x12u, 0xcdu, 0xabu};
	u8 length;
	BA_UzeNetPacket packet;
	const BA_UzeNetStats *stats;
	u16 frame_number;
	u16 buttons;
	u32 seed;
	u8 speed;
	u16 handicap1;
	u16 handicap2;
	u8 delay;
	u8 i;
	u8 crc;

	/* Native-60-Hz timing is a deterministic compatibility break.  Version 3
	 * prevents accidental lockstep with older 10 ms simulation builds. */
	assert(BA_UZENET_PROTOCOL_VERSION == 4u);

	BA_UzeNetInit();
	length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_INPUT, 7u, payload,
			sizeof(payload), frame, sizeof(frame));
	assert(length == 11u);

	/* Noise and a partial sync prefix must not prevent recovery. */
	BA_UzeNetFeedByte(0x19u);
	BA_UzeNetFeedByte(BA_UZENET_SYNC0);
	BA_UzeNetFeedByte(0x18u);
	feed(frame, length);
	assert(BA_UzeNetReceivePacket(&packet));
	assert(packet.type == BA_UZENET_PACKET_INPUT);
	assert(packet.sequence == 7u);
	assert(packet.length == sizeof(payload));
	assert(memcmp(packet.payload, payload, sizeof(payload)) == 0);
	assert(BA_UzeNetDecodeInput(&packet, &frame_number, &buttons));
	assert(frame_number == 0x1234u);
	assert(buttons == 0xabcdu);
	assert(!BA_UzeNetReceivePacket(&packet));

	/* Input and state hash can share one packet without extra TX cadence. */
	length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_INPUT_HASH, 11u, 0, 0u,
			frame, sizeof(frame));
	assert(length == BA_UZENET_FRAME_OVERHEAD);
	{
		u8 combined[8];
		u16 hash_frame;
		u16 state_hash;
		BA_UzeNetPutU16(combined, 0x2345u);
		BA_UzeNetPutU16(combined + 2, 0x4567u);
		BA_UzeNetPutU16(combined + 4, 0x6789u);
		BA_UzeNetPutU16(combined + 6, 0x89abu);
		length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_INPUT_HASH, 12u,
				combined, sizeof(combined), frame, sizeof(frame));
		feed(frame, length);
		assert(BA_UzeNetReceivePacket(&packet));
		assert(BA_UzeNetDecodeInputHash(&packet, &frame_number, &buttons,
				&hash_frame, &state_hash));
		assert(frame_number == 0x2345u);
		assert(buttons == 0x4567u);
		assert(hash_frame == 0x6789u);
		assert(state_hash == 0x89abu);
	}

	/* Corrupt packets are discarded without publishing partial data. */
	BA_UzeNetReset();
	frame[length - 1u] ^= 0x80u;
	feed(frame, length);
	stats = BA_UzeNetGetStats();
	assert(stats->crc_errors == 1u);
	assert(!BA_UzeNetReceivePacket(&packet));
	frame[length - 1u] ^= 0x80u;

	/* Unsupported versions are separately observable after a valid CRC. */
	BA_UzeNetReset();
	frame[2] = (u8)(BA_UZENET_PROTOCOL_VERSION + 1u);
	crc = 0u;
	for (i = 2u; i < length - 1u; i++) {
		crc = test_crc8_update(crc, frame[i]);
	}
	frame[length - 1u] = crc;
	feed(frame, length);
	stats = BA_UzeNetGetStats();
	assert(stats->version_errors == 1u);
	assert(!BA_UzeNetReceivePacket(&packet));

	/* Oversize lengths reset immediately and the next frame can resync. */
	BA_UzeNetReset();
	{
		const u8 bad_length[] = {
			BA_UZENET_SYNC0, BA_UZENET_SYNC1, BA_UZENET_PROTOCOL_VERSION,
			BA_UZENET_PACKET_INPUT, 0u, BA_UZENET_MAX_PAYLOAD + 1u
		};
		feed(bad_length, sizeof(bad_length));
	}
	frame[2] = BA_UZENET_PROTOCOL_VERSION;
	length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_INPUT, 8u, payload,
			sizeof(payload), frame, sizeof(frame));
	feed(frame, length);
	stats = BA_UzeNetGetStats();
	assert(stats->length_errors == 1u);
	assert(BA_UzeNetReceivePacket(&packet));
	assert(packet.sequence == 8u);

	/* A slow consumer cannot have its pending packet silently overwritten. */
	BA_UzeNetReset();
	length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_PING, 9u, payload, 2u,
			frame, sizeof(frame));
	feed(frame, length);
	length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_PONG, 10u, payload, 2u,
			frame, sizeof(frame));
	feed(frame, length);
	stats = BA_UzeNetGetStats();
	assert(stats->receive_overruns == 1u);
	assert(BA_UzeNetReceivePacket(&packet));
	assert(packet.type == BA_UZENET_PACKET_PING);
	assert(packet.sequence == 9u);

	/* Match-start payloads have fixed, endian-independent serialization. */
	memset(&packet, 0, sizeof(packet));
	packet.type = BA_UZENET_PACKET_MATCH_START;
	packet.length = 10u;
	BA_UzeNetPutU32(packet.payload, 0x89abcdefUL);
	packet.payload[4] = 4u;
	BA_UzeNetPutU16(packet.payload + 5, 0x1234u);
	BA_UzeNetPutU16(packet.payload + 7, 0x5678u);
	packet.payload[9] = 3u;
	assert(BA_UzeNetDecodeMatchStart(&packet, &seed, &speed, &handicap1,
			&handicap2, &delay));
	assert(seed == 0x89abcdefUL);
	assert(speed == 4u);
	assert(handicap1 == 0x1234u);
	assert(handicap2 == 0x5678u);
	assert(delay == 3u);

	/* CRC-16/CCITT-FALSE standard check vector. */
	assert(BA_UzeNetCrc16((const u8 *)"123456789", 9u) == 0x29b1u);

	return 0;
}
