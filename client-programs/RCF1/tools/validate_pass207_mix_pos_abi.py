#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
rt=(ROOT/'audio/m18_buffered_audio.c').read_text()

def ok(name, cond):
    print(('PASS: ' if cond else 'FAIL: ')+name)
    if not cond: raise SystemExit(1)

ok('audio module does not redeclare mix_pos', 'extern volatile uint16_t mix_pos' not in rt and 'extern volatile unsigned char *mix_pos' not in rt)
ok('audio module does not redeclare mix ring symbols', 'extern uint8_t mix_buf[]' not in rt and 'extern volatile uint8_t mix_bank' not in rt)
ok('mix_pos initialized as kernel pointer', 'mix_pos=mix_buf;' in rt)
ok('obsolete integer pointer cast removed', '(uint16_t)(uintptr_t)mix_buf' not in rt)
print('PASS: Pass207 mix_pos ABI fix validation')
