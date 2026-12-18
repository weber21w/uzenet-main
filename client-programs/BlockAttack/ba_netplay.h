#ifndef BA_NETPLAY_H
#define BA_NETPLAY_H

#include <uzebox.h>
#include "ba_game.h"
#include "ba_uzenet.h"

#ifndef BA_ENABLE_NETPLAY
#define BA_ENABLE_NETPLAY 0
#endif

#define BA_NETPLAY_INPUT_BUFFER_SIZE 16u
#define BA_NETPLAY_INPUT_BUFFER_MASK (BA_NETPLAY_INPUT_BUFFER_SIZE - 1u)
#define BA_NETPLAY_MAX_INPUT_DELAY 8u
#define BA_NETPLAY_DEFAULT_INPUT_DELAY 3u
#define BA_NETPLAY_TIMEOUT_FRAMES 300u
#define BA_NETPLAY_HELLO_INTERVAL 60u
#define BA_NETPLAY_HASH_INTERVAL 60u
#define BA_NETPLAY_HASH_HISTORY 8u
#define BA_NETPLAY_HASH_HISTORY_MASK (BA_NETPLAY_HASH_HISTORY - 1u)
#define BA_NETPLAY_CAP_LOCKSTEP 0x01u
#define BA_NETPLAY_CAP_INPUT_HASH 0x02u

#if (BA_NETPLAY_INPUT_BUFFER_SIZE & BA_NETPLAY_INPUT_BUFFER_MASK) != 0
#error "BA_NETPLAY_INPUT_BUFFER_SIZE must be a power of two"
#endif
#if (BA_NETPLAY_HASH_HISTORY & BA_NETPLAY_HASH_HISTORY_MASK) != 0
#error "BA_NETPLAY_HASH_HISTORY must be a power of two"
#endif

typedef enum {
	BA_NETPLAY_STATE_DISABLED = 0,
	BA_NETPLAY_STATE_CONNECTING,
	BA_NETPLAY_STATE_READY,
	BA_NETPLAY_STATE_RUNNING,
	BA_NETPLAY_STATE_STALLED,
	BA_NETPLAY_STATE_TIMED_OUT,
	BA_NETPLAY_STATE_DESYNC,
	BA_NETPLAY_STATE_DISCONNECTED
} BA_NetplayState;

typedef struct {
	u16 duplicate_inputs;
	u16 old_inputs;
	u16 future_inputs;
	u16 input_conflicts;
	u16 desyncs;
	u16 malformed_packets;
} BA_NetplayStats;

typedef struct {
	u16 local_buttons[BA_NETPLAY_INPUT_BUFFER_SIZE];
	u16 remote_buttons[BA_NETPLAY_INPUT_BUFFER_SIZE];
	u16 local_valid;
	u16 remote_valid;
	u16 local_sent;

	u16 local_hash_frame[BA_NETPLAY_HASH_HISTORY];
	u16 local_hash_value[BA_NETPLAY_HASH_HISTORY];
	u16 remote_hash_frame[BA_NETPLAY_HASH_HISTORY];
	u16 remote_hash_value[BA_NETPLAY_HASH_HISTORY];
	u8 local_hash_valid;
	u8 remote_hash_valid;
	u8 pending_hash_valid;
	u16 pending_hash_frame;
	u16 pending_hash_value;

	u16 simulation_frame;
	u16 display_frame;
	u16 stalled_frames;
	u16 last_remote_display_frame;

	u32 match_seed;
	u16 handicap_p1;
	u16 handicap_p2;
	u8 speed_level;
	u8 input_delay;
	u8 role;
	u8 state;
	u8 match_ready;
	u8 hello_seen;
	u8 hello_ack_seen;
	u8 hello_ack_pending;
	u8 start_sent;
	u8 capabilities;

	BA_NetplayStats stats;
} BA_Netplay;

void BA_NetplayInit(BA_Netplay *netplay, u8 role);
void BA_NetplayConfigureHost(BA_Netplay *netplay, u32 seed, u8 speed_level,
		u16 handicap_p1, u16 handicap_p2, u8 input_delay);
void BA_NetplayPoll(BA_Netplay *netplay);
void BA_NetplayDisplayTick(BA_Netplay *netplay);

u8 BA_NetplayTakeMatchStart(BA_Netplay *netplay, u32 *seed, u8 *speed_level,
		u16 *handicap_p1, u16 *handicap_p2, u8 *input_delay);
void BA_NetplayBeginMatch(BA_Netplay *netplay);

u8 BA_NetplayCaptureLocalInput(BA_Netplay *netplay, u16 buttons);
u8 BA_NetplayInjectRemoteInput(BA_Netplay *netplay, u16 frame, u16 buttons);
u8 BA_NetplayTakeFrame(BA_Netplay *netplay, u16 *p1_buttons,
		u16 *p2_buttons);

u8 BA_NetplayGetNextLocalInput(const BA_Netplay *netplay, u16 *frame,
		u16 *buttons);
u8 BA_NetplayMarkLocalInputSent(BA_Netplay *netplay, u16 frame);

void BA_NetplayRecordStateHash(BA_Netplay *netplay, u16 frame, u16 state_hash);
void BA_NetplayInjectRemoteHash(BA_Netplay *netplay, u16 frame, u16 state_hash);
u16 BA_NetplayHashVersus(const BA_Versus *versus);

u8 BA_NetplayCanAdvance(const BA_Netplay *netplay);
u8 BA_NetplayGetState(const BA_Netplay *netplay);
const BA_NetplayStats *BA_NetplayGetStats(const BA_Netplay *netplay);

#endif
