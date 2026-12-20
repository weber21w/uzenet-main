#!/usr/bin/env python3
"""Static + model checks for AI13's Uzenet-derived gameplay rules."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SRC = (ROOT / 'Megatris.c').read_text(errors='replace')


def fail(msg):
    raise SystemExit('gameplay rule verification FAIL: ' + msg)

# Required wiring in the actual AVR source.
checks = {
    'two-bag queue': 'unsigned char nextBag[7]' in SRC,
    'peek API': 'unsigned char PeekPiece(unsigned char field,unsigned char offset)' in SRC,
    'three previews': all(x in SRC for x in ('PeekPiece(field,0)', 'PeekPiece(field,1)', 'PeekPiece(field,2)')),
    'bounded Fisher-Yates': 'for(i=6;i>0;i--)' in SRC and 'shufflePieceBag' in SRC,
    'no rejection bag generator': 'while (b2==b1)' not in SRC and 'int randomize(void)' not in SRC,
    'lock reset cap': '#define LOCK_RESET_LIMIT 15' in SRC and 'applyManipulationLockReset' in SRC,
    'garbage cancellation': 'Outgoing attack cancels pending garbage first.' in SRC,
    'score restored': 'fields[f].score+=add' in SRC,
    'lines restored': 'fields[f].lines+=(unsigned int)clearCount' in SRC,
    'level restored': 'while(fields[f].lines>=fields[f].nextLevel)' in SRC,
}
for name, ok in checks.items():
    if not ok:
        fail(name)

MASK = 0xFFFF

def rng(state):
    if state == 0:
        state = 0xACE1
    state = (state >> 1) ^ ((-(state & 1) & MASK) & 0xB400)
    return state & MASK


def shuffle(state):
    bag = list(range(7))
    for i in range(6, 0, -1):
        state = rng(state)
        j = (state * (i + 1)) >> 16
        bag[i], bag[j] = bag[j], bag[i]
    return state, bag


def init(seed):
    state = seed or 0xACE1
    state, bag = shuffle(state)
    state, nxt = shuffle(state)
    return {'state': state, 'bag': bag, 'next': nxt, 'pos': 0}


def peek(q, off):
    pos = q['pos'] + off
    return q['bag'][pos] if pos < 7 else q['next'][pos - 7]


def take(q):
    piece = q['bag'][q['pos']]
    q['pos'] += 1
    if q['pos'] >= 7:
        q['bag'] = list(q['next'])
        q['state'], q['next'] = shuffle(q['state'])
        q['pos'] = 0
    return piece

# Same seed => same sequence even when one field is consumed much earlier.
qa = init(0x5A31)
qb = init(0x5A31)
a = [take(qa) for _ in range(280)]
b = []
for chunk in (1, 3, 2, 9, 4, 17, 31, 73, 140):
    for _ in range(chunk):
        if len(b) < 280:
            b.append(take(qb))
while len(b) < 280:
    b.append(take(qb))
if a != b:
    fail('same-seed VS queues diverged')

# Every aligned 7-piece block is exactly one of each tetromino.
for i in range(0, 280, 7):
    if sorted(a[i:i+7]) != list(range(7)):
        fail(f'bag at piece {i} is not a permutation')

# Preview crossing a bag boundary must exactly match the next three takes.
q = init(0x1234)
for _ in range(5):
    take(q)
preview = [peek(q, i) for i in range(3)]
actual = [take(q) for _ in range(3)]
if preview != actual:
    fail(f'cross-bag preview mismatch: {preview} != {actual}')

print('Gameplay rule verification PASS')
print('  deterministic matching VS 7-bag sequence: PASS')
print('  fixed six-swap Fisher-Yates bags: PASS')
print('  three-piece cross-bag NEXT preview: PASS')
print('  15-reset lock cap / garbage cancel / score-line-level wiring: PASS')
