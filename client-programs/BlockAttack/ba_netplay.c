#include "ba_netplay.h"

static u16 BA_NetplayBit(u16 frame)
{
	return (u16)(1u << (frame & BA_NETPLAY_INPUT_BUFFER_MASK));
}

static u8 BA_NetplayFrameInWindow(const BA_Netplay *netplay, u16 frame)
{
	s16 difference = (s16)(frame - netplay->simulation_frame);
	return difference >= 0 && difference < (s16)BA_NETPLAY_INPUT_BUFFER_SIZE;
}

static void BA_NetplayResetBuffers(BA_Netplay *netplay)
{
	u8 i;
	netplay->local_valid = 0u;
	netplay->remote_valid = 0u;
	netplay->local_sent = 0u;
	netplay->local_hash_valid = 0u;
	netplay->remote_hash_valid = 0u;
	netplay->pending_hash_valid = 0u;
	for (i = 0u; i < BA_NETPLAY_INPUT_BUFFER_SIZE; i++) {
		netplay->local_buttons[i] = 0u;
		netplay->remote_buttons[i] = 0u;
	}
	for (i = 0u; i < BA_NETPLAY_HASH_HISTORY; i++) {
		netplay->local_hash_frame[i] = 0u;
		netplay->local_hash_value[i] = 0u;
		netplay->remote_hash_frame[i] = 0u;
		netplay->remote_hash_value[i] = 0u;
	}
}

void BA_NetplayInit(BA_Netplay *netplay, u8 role)
{
	u8 *bytes;
	u16 i;
	if (netplay == 0) {
		return;
	}
	bytes = (u8 *)netplay;
	for (i = 0u; i < (u16)sizeof(*netplay); i++) {
		bytes[i] = 0u;
	}
	netplay->role = role;
	netplay->input_delay = BA_NETPLAY_DEFAULT_INPUT_DELAY;
	netplay->capabilities = BA_NETPLAY_CAP_LOCKSTEP | BA_NETPLAY_CAP_INPUT_HASH;
	netplay->state = (role == BA_UZENET_ROLE_HOST || role == BA_UZENET_ROLE_GUEST) ?
		BA_NETPLAY_STATE_CONNECTING : BA_NETPLAY_STATE_DISABLED;
}

void BA_NetplayConfigureHost(BA_Netplay *netplay, u32 seed, u8 speed_level,
		u16 handicap_p1, u16 handicap_p2, u8 input_delay)
{
	if (netplay == 0 || netplay->role != BA_UZENET_ROLE_HOST) {
		return;
	}
	netplay->match_seed = seed;
	netplay->speed_level = speed_level;
	netplay->handicap_p1 = handicap_p1;
	netplay->handicap_p2 = handicap_p2;
	if (input_delay == 0u) {
		input_delay = 1u;
	}
	if (input_delay > BA_NETPLAY_MAX_INPUT_DELAY) {
		input_delay = BA_NETPLAY_MAX_INPUT_DELAY;
	}
	netplay->input_delay = input_delay;
}

static void BA_NetplayStoreHash(u16 *frames, u16 *values, u8 *valid,
		u16 frame, u16 state_hash)
{
	u8 index = (u8)(frame & BA_NETPLAY_HASH_HISTORY_MASK);
	frames[index] = frame;
	values[index] = state_hash;
	*valid |= (u8)(1u << index);
}

static u8 BA_NetplayFindHash(const u16 *frames, const u16 *values, u8 valid,
		u16 frame, u16 *state_hash)
{
	u8 index = (u8)(frame & BA_NETPLAY_HASH_HISTORY_MASK);
	u8 bit = (u8)(1u << index);
	if ((valid & bit) == 0u || frames[index] != frame) {
		return 0u;
	}
	*state_hash = values[index];
	return 1u;
}

static void BA_NetplayCompareHash(BA_Netplay *netplay, u16 frame)
{
	u16 local_hash;
	u16 remote_hash;
	if (!BA_NetplayFindHash(netplay->local_hash_frame,
			netplay->local_hash_value, netplay->local_hash_valid, frame,
			&local_hash) ||
			!BA_NetplayFindHash(netplay->remote_hash_frame,
			netplay->remote_hash_value, netplay->remote_hash_valid, frame,
			&remote_hash)) {
		return;
	}
	if (local_hash != remote_hash) {
		netplay->stats.desyncs++;
		netplay->state = BA_NETPLAY_STATE_DESYNC;
	}
}

void BA_NetplayRecordStateHash(BA_Netplay *netplay, u16 frame, u16 state_hash)
{
	if (netplay == 0) {
		return;
	}
	BA_NetplayStoreHash(netplay->local_hash_frame, netplay->local_hash_value,
			&netplay->local_hash_valid, frame, state_hash);
	netplay->pending_hash_frame = frame;
	netplay->pending_hash_value = state_hash;
	netplay->pending_hash_valid = 1u;
	BA_NetplayCompareHash(netplay, frame);
}

void BA_NetplayInjectRemoteHash(BA_Netplay *netplay, u16 frame, u16 state_hash)
{
	if (netplay == 0) {
		return;
	}
	BA_NetplayStoreHash(netplay->remote_hash_frame, netplay->remote_hash_value,
			&netplay->remote_hash_valid, frame, state_hash);
	BA_NetplayCompareHash(netplay, frame);
}

u16 BA_NetplayHashVersus(const BA_Versus *versus)
{
	if (versus == 0) {
		return 0u;
	}
	return BA_UzeNetCrc16((const u8 *)versus, (u16)sizeof(*versus));
}

void BA_NetplayBeginMatch(BA_Netplay *netplay)
{
	u8 i;
	if (netplay == 0) {
		return;
	}
	BA_NetplayResetBuffers(netplay);
	netplay->simulation_frame = 0u;
	netplay->stalled_frames = 0u;
	netplay->last_remote_display_frame = netplay->display_frame;
	for (i = 0u; i < netplay->input_delay; i++) {
		u16 bit = BA_NetplayBit(i);
		netplay->local_valid |= bit;
		netplay->remote_valid |= bit;
		netplay->local_sent |= bit;
	}
	netplay->state = BA_NETPLAY_STATE_RUNNING;
	netplay->match_ready = 0u;
}

u8 BA_NetplayCaptureLocalInput(BA_Netplay *netplay, u16 buttons)
{
	u16 frame;
	u16 bit;
	u8 index;
	if (netplay == 0 || (netplay->state != BA_NETPLAY_STATE_RUNNING &&
			netplay->state != BA_NETPLAY_STATE_STALLED)) {
		return 0u;
	}
	frame = (u16)(netplay->simulation_frame + netplay->input_delay);
	if (!BA_NetplayFrameInWindow(netplay, frame)) {
		return 0u;
	}
	bit = BA_NetplayBit(frame);
	index = (u8)(frame & BA_NETPLAY_INPUT_BUFFER_MASK);
	if ((netplay->local_valid & bit) != 0u) {
		return 1u;
	}
	netplay->local_buttons[index] = buttons;
	netplay->local_valid |= bit;
	return 1u;
}

u8 BA_NetplayInjectRemoteInput(BA_Netplay *netplay, u16 frame, u16 buttons)
{
	s16 difference;
	u16 bit;
	u8 index;
	if (netplay == 0) {
		return 0u;
	}
	difference = (s16)(frame - netplay->simulation_frame);
	if (difference < 0) {
		netplay->stats.old_inputs++;
		return 0u;
	}
	if (difference >= (s16)BA_NETPLAY_INPUT_BUFFER_SIZE) {
		netplay->stats.future_inputs++;
		return 0u;
	}
	bit = BA_NetplayBit(frame);
	index = (u8)(frame & BA_NETPLAY_INPUT_BUFFER_MASK);
	if ((netplay->remote_valid & bit) != 0u) {
		if (netplay->remote_buttons[index] == buttons) {
			netplay->stats.duplicate_inputs++;
			return 1u;
		}
		netplay->stats.input_conflicts++;
		netplay->state = BA_NETPLAY_STATE_DESYNC;
		return 0u;
	}
	netplay->remote_buttons[index] = buttons;
	netplay->remote_valid |= bit;
	netplay->last_remote_display_frame = netplay->display_frame;
	return 1u;
}

u8 BA_NetplayCanAdvance(const BA_Netplay *netplay)
{
	u16 bit;
	if (netplay == 0 || (netplay->state != BA_NETPLAY_STATE_RUNNING &&
			netplay->state != BA_NETPLAY_STATE_STALLED)) {
		return 0u;
	}
	bit = BA_NetplayBit(netplay->simulation_frame);
	return (netplay->local_valid & bit) != 0u &&
		(netplay->remote_valid & bit) != 0u &&
		(netplay->local_sent & bit) != 0u;
}

u8 BA_NetplayTakeFrame(BA_Netplay *netplay, u16 *p1_buttons,
		u16 *p2_buttons)
{
	u16 frame;
	u16 bit;
	u8 index;
	u16 local;
	u16 remote;
	if (netplay == 0 || p1_buttons == 0 || p2_buttons == 0 ||
			!BA_NetplayCanAdvance(netplay)) {
		if (netplay != 0 && netplay->state == BA_NETPLAY_STATE_RUNNING) {
			netplay->state = BA_NETPLAY_STATE_STALLED;
		}
		return 0u;
	}
	frame = netplay->simulation_frame;
	bit = BA_NetplayBit(frame);
	index = (u8)(frame & BA_NETPLAY_INPUT_BUFFER_MASK);
	local = netplay->local_buttons[index];
	remote = netplay->remote_buttons[index];
	if (netplay->role == BA_UZENET_ROLE_HOST) {
		*p1_buttons = local;
		*p2_buttons = remote;
	} else {
		*p1_buttons = remote;
		*p2_buttons = local;
	}
	netplay->local_valid &= (u16)~bit;
	netplay->remote_valid &= (u16)~bit;
	netplay->local_sent &= (u16)~bit;
	netplay->simulation_frame++;
	netplay->stalled_frames = 0u;
	netplay->state = BA_NETPLAY_STATE_RUNNING;
	return 1u;
}

u8 BA_NetplayGetNextLocalInput(const BA_Netplay *netplay, u16 *frame,
		u16 *buttons)
{
	u8 offset;
	if (netplay == 0 || frame == 0 || buttons == 0) {
		return 0u;
	}
	for (offset = 0u; offset < BA_NETPLAY_INPUT_BUFFER_SIZE; offset++) {
		u16 candidate = (u16)(netplay->simulation_frame + offset);
		u16 bit = BA_NetplayBit(candidate);
		if ((netplay->local_valid & bit) != 0u &&
				(netplay->local_sent & bit) == 0u) {
			*frame = candidate;
			*buttons = netplay->local_buttons[candidate & BA_NETPLAY_INPUT_BUFFER_MASK];
			return 1u;
		}
	}
	return 0u;
}

u8 BA_NetplayMarkLocalInputSent(BA_Netplay *netplay, u16 frame)
{
	u16 bit;
	if (netplay == 0 || !BA_NetplayFrameInWindow(netplay, frame)) {
		return 0u;
	}
	bit = BA_NetplayBit(frame);
	if ((netplay->local_valid & bit) == 0u) {
		return 0u;
	}
	netplay->local_sent |= bit;
	return 1u;
}

static void BA_NetplayHandlePacket(BA_Netplay *netplay,
		const BA_UzeNetPacket *packet)
{
	u16 frame;
	u16 buttons;
	u16 hash_frame;
	u16 state_hash;
	u32 seed;
	u8 speed;
	u16 handicap1;
	u16 handicap2;
	u8 delay;
	if (packet->type == BA_UZENET_PACKET_HELLO && packet->length == 2u) {
		if (packet->payload[0] == netplay->role ||
				(packet->payload[1] & netplay->capabilities) !=
				netplay->capabilities) {
			netplay->stats.malformed_packets++;
			return;
		}
		netplay->hello_seen = 1u;
		netplay->hello_ack_pending = 1u;
		return;
	}
	if (packet->type == BA_UZENET_PACKET_HELLO_ACK && packet->length == 2u) {
		if (packet->payload[0] == netplay->role ||
				(packet->payload[1] & netplay->capabilities) !=
				netplay->capabilities) {
			netplay->stats.malformed_packets++;
			return;
		}
		netplay->hello_ack_seen = 1u;
		return;
	}
	if (BA_UzeNetDecodeMatchStart(packet, &seed, &speed, &handicap1,
			&handicap2, &delay)) {
		if (netplay->role != BA_UZENET_ROLE_GUEST) {
			netplay->stats.malformed_packets++;
			return;
		}
		if (delay == 0u || delay > BA_NETPLAY_MAX_INPUT_DELAY) {
			netplay->stats.malformed_packets++;
			return;
		}
		netplay->match_seed = seed;
		netplay->speed_level = speed;
		netplay->handicap_p1 = handicap1;
		netplay->handicap_p2 = handicap2;
		netplay->input_delay = delay;
		netplay->match_ready = 1u;
		netplay->state = BA_NETPLAY_STATE_READY;
		return;
	}
	if (BA_UzeNetDecodeInput(packet, &frame, &buttons)) {
		BA_NetplayInjectRemoteInput(netplay, frame, buttons);
		return;
	}
	if (BA_UzeNetDecodeInputHash(packet, &frame, &buttons, &hash_frame,
			&state_hash)) {
		BA_NetplayInjectRemoteInput(netplay, frame, buttons);
		BA_NetplayInjectRemoteHash(netplay, hash_frame, state_hash);
		return;
	}
	if (packet->type == BA_UZENET_PACKET_DISCONNECT) {
		netplay->state = BA_NETPLAY_STATE_DISCONNECTED;
		return;
	}
	if (packet->type != BA_UZENET_PACKET_PING &&
			packet->type != BA_UZENET_PACKET_PONG &&
			packet->type != BA_UZENET_PACKET_STATE_HASH) {
		netplay->stats.malformed_packets++;
	}
}

static void BA_NetplayPumpHandshake(BA_Netplay *netplay)
{
	if (BA_UzeNetTxBusy()) {
		return;
	}
	if (netplay->hello_ack_pending) {
		if (BA_UzeNetQueueHelloAck(netplay->role, netplay->capabilities)) {
			netplay->hello_ack_pending = 0u;
		}
		return;
	}
	if (netplay->role == BA_UZENET_ROLE_HOST && netplay->hello_seen &&
			netplay->hello_ack_seen && !netplay->start_sent) {
		if (BA_UzeNetQueueMatchStart(netplay->match_seed, netplay->speed_level,
				netplay->handicap_p1, netplay->handicap_p2,
				netplay->input_delay)) {
			netplay->start_sent = 1u;
			netplay->match_ready = 1u;
			netplay->state = BA_NETPLAY_STATE_READY;
		}
		return;
	}
	if ((netplay->display_frame % BA_NETPLAY_HELLO_INTERVAL) == 0u) {
		(void)BA_UzeNetQueueHello(netplay->role, netplay->capabilities);
	}
}

static void BA_NetplayPumpInput(BA_Netplay *netplay)
{
	u16 frame;
	u16 buttons;
	if (BA_UzeNetTxBusy() || !BA_NetplayGetNextLocalInput(netplay, &frame,
			&buttons)) {
		return;
	}
	if (netplay->pending_hash_valid) {
		if (BA_UzeNetQueueInputHash(frame, buttons,
				netplay->pending_hash_frame, netplay->pending_hash_value)) {
			netplay->pending_hash_valid = 0u;
			(void)BA_NetplayMarkLocalInputSent(netplay, frame);
		}
	} else if (BA_UzeNetQueueInput(frame, buttons)) {
		(void)BA_NetplayMarkLocalInputSent(netplay, frame);
	}
}

void BA_NetplayPoll(BA_Netplay *netplay)
{
	BA_UzeNetPacket packet;
	if (netplay == 0 || netplay->state == BA_NETPLAY_STATE_DISABLED) {
		return;
	}
	BA_UzeNetPoll();
	if (BA_UzeNetReceivePacket(&packet)) {
		BA_NetplayHandlePacket(netplay, &packet);
	}
	if (netplay->state == BA_NETPLAY_STATE_CONNECTING ||
			netplay->state == BA_NETPLAY_STATE_READY) {
		BA_NetplayPumpHandshake(netplay);
	} else if (netplay->state == BA_NETPLAY_STATE_RUNNING ||
			netplay->state == BA_NETPLAY_STATE_STALLED) {
		BA_NetplayPumpInput(netplay);
	}
	BA_UzeNetPoll();
}

void BA_NetplayDisplayTick(BA_Netplay *netplay)
{
	if (netplay == 0) {
		return;
	}
	netplay->display_frame++;
	if (netplay->state == BA_NETPLAY_STATE_STALLED) {
		if (netplay->stalled_frames < 0xffffu) {
			netplay->stalled_frames++;
		}
		if (netplay->stalled_frames >= BA_NETPLAY_TIMEOUT_FRAMES) {
			netplay->state = BA_NETPLAY_STATE_TIMED_OUT;
		}
	}
}

u8 BA_NetplayTakeMatchStart(BA_Netplay *netplay, u32 *seed, u8 *speed_level,
		u16 *handicap_p1, u16 *handicap_p2, u8 *input_delay)
{
	if (netplay == 0 || !netplay->match_ready || seed == 0 ||
			speed_level == 0 || handicap_p1 == 0 || handicap_p2 == 0 ||
			input_delay == 0) {
		return 0u;
	}
	*seed = netplay->match_seed;
	*speed_level = netplay->speed_level;
	*handicap_p1 = netplay->handicap_p1;
	*handicap_p2 = netplay->handicap_p2;
	*input_delay = netplay->input_delay;
	netplay->match_ready = 0u;
	return 1u;
}

u8 BA_NetplayGetState(const BA_Netplay *netplay)
{
	return netplay == 0 ? BA_NETPLAY_STATE_DISABLED : netplay->state;
}

const BA_NetplayStats *BA_NetplayGetStats(const BA_Netplay *netplay)
{
	return netplay == 0 ? 0 : &netplay->stats;
}
