#!/usr/bin/env python3
from pathlib import Path
u=Path(__file__).resolve().parents[1]/'uzenet.h'
s=u.read_text()
assert '#if UART' in s
pre=s.split('#if UART',1)[0]
assert 'static inline u8 UzeNetSlotsFromMask(u8 m)' in pre
assert 'static inline u8 UzeNetPackPad(u16 p)' in pre
assert 'static inline u16 UzeNetUnpackPad(u8 p)' in pre
body=s.split('#if UART',1)[1]
assert body.count('static inline u8 UzeNetSlotsFromMask(u8 m)') == 0
assert body.count('static inline u8 UzeNetPackPad(u16 p)') == 0
assert body.count('static inline u16 UzeNetUnpackPad(u8 p)') == 0
mk=(u.parent/'default/Makefile').read_text()
assert 'UART ?= 1' in mk
print('PASS: UzeNet helpers remain transport-independent; MIDI now defaults UART/UzeNet enabled')
