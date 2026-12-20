#include <assert.h>

#include "../ba_netplay.h"

static void feed_packet(u8 type, u8 sequence, const u8 *payload, u8 length)
{
	u8 frame[BA_UZENET_MAX_FRAME];
	u8 encoded = BA_UzeNetEncodePacket(type, sequence, payload, length,
			frame, sizeof(frame));
	u8 i;
	assert(encoded != 0u);
	for (i = 0u; i < encoded; i++) {
		BA_UzeNetFeedByte(frame[i]);
	}
}

static void put_u16(u8 *destination, u16 value)
{
	destination[0] = (u8)value;
	destination[1] = (u8)(value >> 8);
}

static void put_u32(u8 *destination, u32 value)
{
	destination[0] = (u8)value;
	destination[1] = (u8)(value >> 8);
	destination[2] = (u8)(value >> 16);
	destination[3] = (u8)(value >> 24);
}

static void test_guest_handshake(void)
{
	BA_Netplay guest;
	u8 hello[2] = {BA_UZENET_ROLE_HOST,
		BA_NETPLAY_CAP_LOCKSTEP | BA_NETPLAY_CAP_INPUT_HASH};
	u8 start[10];
	u32 seed;
	u8 speed;
	u16 handicap1;
	u16 handicap2;
	u8 delay;

	BA_UzeNetInit();
	BA_NetplayInit(&guest, BA_UZENET_ROLE_GUEST);
	feed_packet(BA_UZENET_PACKET_HELLO, 1u, hello, sizeof(hello));
	BA_NetplayPoll(&guest);
	assert(guest.hello_seen);
	assert(!guest.hello_ack_pending);
	assert(BA_UzeNetTxBusy());

	/* Clear the test transport's pending ACK, then inject host start. */
	BA_UzeNetReset();
	put_u32(start, 0x89abcdefUL);
	start[4] = 4u;
	put_u16(start + 5, 2u);
	put_u16(start + 7, 3u);
	start[9] = 5u;
	feed_packet(BA_UZENET_PACKET_MATCH_START, 2u, start, sizeof(start));
	BA_NetplayPoll(&guest);
	assert(BA_NetplayGetState(&guest) == BA_NETPLAY_STATE_READY);
	assert(BA_NetplayTakeMatchStart(&guest, &seed, &speed, &handicap1,
			&handicap2, &delay));
	assert(seed == 0x89abcdefUL);
	assert(speed == 4u);
	assert(handicap1 == 2u);
	assert(handicap2 == 3u);
	assert(delay == 5u);
}

static void test_host_rejects_remote_start(void)
{
	BA_Netplay host;
	u8 start[10] = {0};

	BA_UzeNetInit();
	BA_NetplayInit(&host, BA_UZENET_ROLE_HOST);
	put_u32(start, 123u);
	start[4] = 1u;
	start[9] = 3u;
	feed_packet(BA_UZENET_PACKET_MATCH_START, 3u, start, sizeof(start));
	BA_NetplayPoll(&host);
	assert(!host.match_ready);
	assert(BA_NetplayGetStats(&host)->malformed_packets == 1u);
}

int main(void)
{
	test_guest_handshake();
	test_host_rejects_remote_start();
	return 0;
}
