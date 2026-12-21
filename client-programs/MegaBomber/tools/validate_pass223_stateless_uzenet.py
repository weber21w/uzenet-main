#!/usr/bin/env python3
"""Validate the stateless/recoverable UzeNet contract introduced in pass223."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
u=(r/'uzenet.h').read_text()
assert ('UnWaitMask' in u) or ('UnWaitSeat' in u)
assert '#define UN_EVT_STATE' in u
assert 'UN_CMD_STATE_ACK' in u
assert 'UzeNetHandoff' in u and 'UzeNetResume' in u
assert 'UzeNetGameLoaded' in u
assert 'UN_CMD_SYNC' in u and 'UN_SYNC_ALLOW_JOIN' in u
assert '#define UN_EVT_GAME_GO' not in u and '#define UN_CMD_GAME_GO' not in u
assert 'history[' not in u and 'frame_fifo' not in u
print('PASS: pass223 stateless STATE/handoff/sync contract preserved')
