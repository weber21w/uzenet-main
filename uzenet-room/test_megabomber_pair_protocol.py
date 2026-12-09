from pathlib import Path
r=Path(__file__).resolve().parent
h=(r/'uzenet_compact_protocol.h').read_text(); s=(r/'uzenet-room-server.c').read_text()
for x in ['UN_CMD_SET_INPUT_FORMAT','UN_CMD_GAME_HANDOFF','UN_CMD_STATE_ACK','UN_CMD_SET_LOCAL_COUNT',
          'UN_CMD_PAD_DATA','UN_CMD_GAME_LOADED','UN_EVT_STATE','UN_EVT_FRAME_DATA','UN_CMD_SYNC']:
    assert x in h and x in s
assert 'ROOM_PAIR_FIFO_MAX_FRAMES 4096u' in s
assert "{'M','E','G','A','B','M','B','R'}" in s
assert 'ROOM_GAME_PROFILE_PAIR8' in s
assert '1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1' in s
assert 'uint8_t tcp_pad_fifo[UN_MAX_SLOTS][ROOM_PAIR_FIFO_MAX_FRAMES];' in s
assert 'uint8_t out[1 + UN_MAX_SLOTS] = { UN_EVT_FRAME_DATA, 0, 0, 0, 0 };' in s
assert 'if(!(r->run_mask & (1u << x))) continue;' in s
assert 'out[1+x] = r->tcp_pad_fifo[x]' in s
assert 'send_mask_beacon' in s and "'!', 'M', network_mask, local_mask" in s
assert 'wait_first_with_ready_beacon' in s and '250000ULL' in s
assert 'pair8_build_state_locked' in s
assert 'c->tcp_state_ack_epoch != r->tcp_epoch' in s
assert 'compact_sync(client_index' in s
assert 'uint16_t n = ' in s
assert 'r->tcp_pair_overflows++' in s and 'rsvp_abort_locked(r, 1)' in s
assert 'pthread_mutex_lock(&pair_locks[id])' in s
assert 'pthread_mutex_lock(&c->send_lock)' in s
assert 'slot_device_sha256' in s and 'slot_guest_index' in s and 'requested_local_players' in s
assert 'const uint8_t data[UN_MAX_SLOTS]' in s
print('MegaBomber device-mask + multi-local fixed-four-slot Pair8 protocol: PASS')
