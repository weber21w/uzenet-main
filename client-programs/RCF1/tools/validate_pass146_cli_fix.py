#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'RcProAm.c').read_text()
assert '#include <avr/interrupt.h>' in s
assert 'cli();' in s
assert 'uint8_t sreg=SREG;' in s
assert 'SREG=sreg;' in s
print('pass146 cli link fix: PASS')
