#include <assert.h>
#include <string.h>

#include "../ba_netplay.h"

#define TEST_FRAMES 1200u
#define TEST_QUEUE 32u

typedef struct {
	u16 frame;
	u16 buttons;
	u16 deliver_at;
	u8 valid;
} TestDelivery;

typedef struct {
	u16 prev;
} TestInputState;

static u16 test_buttons(u8 player, u16 frame)
{
	u16 buttons = 0u;
	if ((frame % 37u) == (u16)(player * 3u)) buttons |= BTN_LEFT;
	if ((frame % 41u) == (u16)(player * 5u)) buttons |= BTN_RIGHT;
	if ((frame % 43u) == (u16)(player * 7u)) buttons |= BTN_UP;
	if ((frame % 47u) == (u16)(player * 11u)) buttons |= BTN_DOWN;
	if ((frame % 29u) == (u16)(player * 2u)) buttons |= BTN_A;
	if ((frame % 113u) == (u16)(player * 13u)) buttons |= BTN_B;
	return buttons;
}

static void enqueue(TestDelivery *queue, u16 frame, u16 buttons,
		u16 deliver_at)
{
	u8 i;
	for (i = 0u; i < TEST_QUEUE; i++) {
		if (!queue[i].valid) {
			queue[i].frame = frame;
			queue[i].buttons = buttons;
			queue[i].deliver_at = deliver_at;
			queue[i].valid = 1u;
			return;
		}
	}
	assert(!"test delivery queue overflow");
}

static void deliver(TestDelivery *queue, BA_Netplay *destination, u16 wall)
{
	u8 i;
	for (i = 0u; i < TEST_QUEUE; i++) {
		if (queue[i].valid && queue[i].deliver_at <= wall) {
			assert(BA_NetplayInjectRemoteInput(destination, queue[i].frame,
					queue[i].buttons));
			queue[i].valid = 0u;
		}
	}
}

static void send_one(BA_Netplay *source, TestDelivery *queue, u16 wall,
		u16 latency)
{
	u16 frame;
	u16 buttons;
	if (BA_NetplayGetNextLocalInput(source, &frame, &buttons)) {
		enqueue(queue, frame, buttons, (u16)(wall + latency));
		assert(BA_NetplayMarkLocalInputSent(source, frame));
	}
}

static void apply_input(BA_Game *game, TestInputState *state, u16 buttons)
{
	u16 pressed = (u16)(buttons & (u16)~state->prev);
	if (pressed & BTN_LEFT) BA_GameMoveCursor(game, 'W');
	if (pressed & BTN_RIGHT) BA_GameMoveCursor(game, 'E');
	if (pressed & BTN_UP) BA_GameMoveCursor(game, 'N');
	if (pressed & BTN_DOWN) BA_GameMoveCursor(game, 'S');
	if (pressed & BTN_A) BA_GameSwitchAtCursor(game);
	if (pressed & BTN_B) BA_GamePushLine(game);
	state->prev = buttons;
}

static void advance_tick(u32 *tick, u8 *fraction)
{
	*tick += 16UL;
	*fraction += 2u;
	if (*fraction >= 3u) {
		(*tick)++;
		*fraction -= 3u;
	}
}

static void test_dual_peer_lockstep(void)
{
	BA_Netplay host;
	BA_Netplay guest;
	BA_Versus host_game;
	BA_Versus guest_game;
	TestDelivery host_to_guest[TEST_QUEUE] = {{0}};
	TestDelivery guest_to_host[TEST_QUEUE] = {{0}};
	TestInputState host_inputs[2] = {{0}};
	TestInputState guest_inputs[2] = {{0}};
	u16 wall;
	u16 host_steps = 0u;
	u16 guest_steps = 0u;
	u32 host_tick = 0u;
	u32 guest_tick = 0u;
	u8 host_fraction = 0u;
	u8 guest_fraction = 0u;

	memset(&host_game, 0, sizeof(host_game));
	memset(&guest_game, 0, sizeof(guest_game));
	BA_NewVersus(&host_game, 0x13579bdfUL, 0u, 3u, 0u, 0u, 0u);
	BA_NewVersus(&guest_game, 0x13579bdfUL, 0u, 3u, 0u, 0u, 0u);
	BA_NetplayInit(&host, BA_UZENET_ROLE_HOST);
	BA_NetplayInit(&guest, BA_UZENET_ROLE_GUEST);
	host.input_delay = 3u;
	guest.input_delay = 3u;
	BA_NetplayBeginMatch(&host);
	BA_NetplayBeginMatch(&guest);

	for (wall = 0u; wall < 3000u && (host_steps < TEST_FRAMES ||
			guest_steps < TEST_FRAMES); wall++) {
		u16 p1;
		u16 p2;
		u16 latency = (u16)(1u + (wall % 5u));
		assert(BA_NetplayCaptureLocalInput(&host,
				test_buttons(0u, host.simulation_frame)));
		assert(BA_NetplayCaptureLocalInput(&guest,
				test_buttons(1u, guest.simulation_frame)));
		send_one(&host, host_to_guest, wall, latency);
		send_one(&guest, guest_to_host, wall, latency);
		deliver(host_to_guest, &guest, wall);
		deliver(guest_to_host, &host, wall);

		if (BA_NetplayTakeFrame(&host, &p1, &p2)) {
			apply_input(&host_game.p1, &host_inputs[0], p1);
			apply_input(&host_game.p2, &host_inputs[1], p2);
			BA_VersusUpdate(&host_game, host_tick);
			advance_tick(&host_tick, &host_fraction);
			host_steps++;
		}
		if (BA_NetplayTakeFrame(&guest, &p1, &p2)) {
			apply_input(&guest_game.p1, &guest_inputs[0], p1);
			apply_input(&guest_game.p2, &guest_inputs[1], p2);
			BA_VersusUpdate(&guest_game, guest_tick);
			advance_tick(&guest_tick, &guest_fraction);
			guest_steps++;
		}
		BA_NetplayDisplayTick(&host);
		BA_NetplayDisplayTick(&guest);
		assert(BA_NetplayGetState(&host) != BA_NETPLAY_STATE_TIMED_OUT);
		assert(BA_NetplayGetState(&guest) != BA_NETPLAY_STATE_TIMED_OUT);
		if (host_steps == guest_steps) {
			assert(memcmp(&host_game, &guest_game, sizeof(host_game)) == 0);
			assert(host_tick == guest_tick);
		}
	}
	assert(host_steps == TEST_FRAMES);
	assert(guest_steps == TEST_FRAMES);
	assert(memcmp(&host_game, &guest_game, sizeof(host_game)) == 0);
	assert(BA_NetplayHashVersus(&host_game) ==
			BA_NetplayHashVersus(&guest_game));
}

static void test_frame_wraparound(void)
{
	BA_Netplay netplay;
	u16 frame;
	u16 buttons;

	BA_NetplayInit(&netplay, BA_UZENET_ROLE_HOST);
	netplay.input_delay = 3u;
	BA_NetplayBeginMatch(&netplay);
	netplay.simulation_frame = 65534u;
	netplay.local_valid = 0u;
	netplay.remote_valid = 0u;
	netplay.local_sent = 0u;
	assert(BA_NetplayCaptureLocalInput(&netplay, BTN_A));
	assert(BA_NetplayGetNextLocalInput(&netplay, &frame, &buttons));
	assert(frame == 1u);
	assert(buttons == BTN_A);
	assert(BA_NetplayInjectRemoteInput(&netplay, 1u, BTN_B));
	assert(!BA_NetplayInjectRemoteInput(&netplay, 65533u, 0u));
	assert(!BA_NetplayInjectRemoteInput(&netplay, 15u, 0u));
}

static void test_window_timeout_and_hashes(void)
{
	BA_Netplay netplay;
	BA_Versus a;
	BA_Versus b;
	u16 p1;
	u16 p2;
	u16 i;
	const BA_NetplayStats *stats;

	BA_NetplayInit(&netplay, BA_UZENET_ROLE_HOST);
	netplay.input_delay = 3u;
	BA_NetplayBeginMatch(&netplay);
	assert(BA_NetplayInjectRemoteInput(&netplay, 3u, BTN_A));
	assert(BA_NetplayInjectRemoteInput(&netplay, 3u, BTN_A));
	stats = BA_NetplayGetStats(&netplay);
	assert(stats->duplicate_inputs == 1u);
	assert(!BA_NetplayInjectRemoteInput(&netplay, 20u, 0u));
	assert(stats->future_inputs == 1u);

	/* Consume the neutral prefix, then wait forever for frame 3. */
	for (i = 0u; i < 3u; i++) {
		assert(BA_NetplayTakeFrame(&netplay, &p1, &p2));
	}
	assert(!BA_NetplayTakeFrame(&netplay, &p1, &p2));
	for (i = 0u; i < BA_NETPLAY_TIMEOUT_FRAMES; i++) {
		BA_NetplayDisplayTick(&netplay);
	}
	assert(BA_NetplayGetState(&netplay) == BA_NETPLAY_STATE_TIMED_OUT);

	BA_NetplayInit(&netplay, BA_UZENET_ROLE_HOST);
	BA_NetplayRecordStateHash(&netplay, 60u, 0x1234u);
	BA_NetplayInjectRemoteHash(&netplay, 60u, 0x1234u);
	assert(BA_NetplayGetState(&netplay) != BA_NETPLAY_STATE_DESYNC);
	BA_NetplayRecordStateHash(&netplay, 120u, 0xaaaau);
	BA_NetplayInjectRemoteHash(&netplay, 120u, 0x5555u);
	assert(BA_NetplayGetState(&netplay) == BA_NETPLAY_STATE_DESYNC);
	assert(BA_NetplayGetStats(&netplay)->desyncs == 1u);

	memset(&a, 0xa5, sizeof(a));
	memset(&b, 0x5a, sizeof(b));
	BA_NewVersus(&a, 77u, 0u, 3u, 0u, 0u, 0u);
	BA_NewVersus(&b, 77u, 0u, 3u, 0u, 0u, 0u);
	assert(memcmp(&a, &b, sizeof(a)) == 0);
	assert(BA_NetplayHashVersus(&a) == BA_NetplayHashVersus(&b));
	b.p1.board[0][0] ^= 1u;
	assert(BA_NetplayHashVersus(&a) != BA_NetplayHashVersus(&b));
}

int main(void)
{
	test_dual_peer_lockstep();
	test_frame_wraparound();
	test_window_timeout_and_hashes();
	return 0;
}
