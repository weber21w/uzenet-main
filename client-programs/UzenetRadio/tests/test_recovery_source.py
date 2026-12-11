#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'UzenetRadio.c').read_text()+(root/'radio_network_task.h').read_text()+(root/'radio_recovery.h').read_text()
required=[
    'send_tunnel_short_P(PSTR("Ping"))',
    'RADIO_STALL_PING_FRAMES',
    'server_pong_received',
    'stall_stage == RADIO_STALL_PING',
    'if(server_pong_received)',
    'if(send_restart()) return;',
    'pending_action = RADIO_ACTION_RECONNECT_NETWORK;',
]
for item in required:
    assert item in s, item
ping=s.index('static uint8_t send_ping(void)')
restart=s.index('static uint8_t send_restart(void)')
assert ping < restart
print('PASS: Radio stall recovery pings sidecar before source restart/network reopen')
# An incomplete link reopen must retain network-task ownership; buffered
# audio alone cannot make an unverified UART/TLS connection ready again.
n=(root/'radio_network_task.h').read_text()
failed=n[n.index('static void network_failed('):n.index('static void network_request_utility(')]
assert 'network_state=NET_READY' not in failed
assert 'network_state=retry?NET_RETRY:NET_ERROR' in failed
print('PASS: failed reconnect retains retry task ownership until the link is verified')
