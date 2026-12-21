#!/usr/bin/env python3
from pathlib import Path
u=Path(__file__).resolve().parents[1]/'uzenet.h'
s=u.read_text()
assert '#define UN_CMD_INFO' not in s
assert "b=='I'" not in s and "b == 'I'" not in s
assert ('never requests INFO' in s) or ('never requested by MB' in s)
assert 'UN_CMD_PAD_DATA' in s and 'UN_EVT_FRAME_DATA' in s
print('PASS: MegaBomber keeps the tiny mask/STATE client and has no INFO/!I parser')
