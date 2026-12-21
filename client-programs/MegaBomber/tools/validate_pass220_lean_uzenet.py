#!/usr/bin/env python3
"""Compatibility validator for the UzeNet work introduced at pass 220.
Later passes deliberately replaced pair-only commands with fixed-slot STATE/PAD
records; validate the surviving invariants instead of historical byte names.
"""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
u=(r/'uzenet.h').read_text()
m=(r/'default'/'Makefile').read_text()
assert '#define UN_CMD_ROM_IDENTIFY' in u
assert '#define UN_CMD_PAD_DATA' in u
assert ('#define UN_EVT_FRAME_DATA' in u) or ('#define UN_EVT_FRAME_PAIR' in u)
assert 'UzeNetFrameStep' in u and 'UzeNetConnect' in u
assert 'UART_RX_BUFFER_SIZE' in m and 'UART_TX_BUFFER_SIZE' in m
assert 'pad_fifo' not in u and 'frame_fifo' not in u
print('PASS: pass220 UzeNet lineage preserved (lean AVR client, Room-owned buffering)')
