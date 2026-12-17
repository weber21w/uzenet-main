"""2-bit dconvert precedent codec, adapted from ../MegaBomber/tools.

The minimized Mealy table has exactly the same transitions as the scalar codec.
All operations use integer wrap, including the original dconvert accumulator.
"""
from collections import deque
from typing import Iterable

def _adjust(accum: int, delta: int, up: bool) -> int:
    return (accum + delta if up else accum - delta) & 0xFF


def encode_precedent(samples: bytes | bytearray | Iterable[int], bits: int) -> bytes:
    data = bytes(samples)
    if bits not in (2, 4):
        raise ValueError("bits must be 2 or 4")
    if not data:
        return b""

    symbols_per_byte = 8 // bits
    pad = (-len(data)) % symbols_per_byte
    if pad:
        data += data[-1:] * pad

    accum = 0x80
    slope = 2 if bits == 2 else 7
    up_count = down_count = neutral_count = 0
    out = bytearray()
    mask_weights = (1, 2) if bits == 2 else (1, 2, 4, 8)

    for base in range(0, len(data), symbols_per_byte):
        packed = 0
        for symbol_index in range(symbols_per_byte):
            target = data[base + symbol_index]
            code = 0
            for decision, divisor in enumerate(mask_weights):
                delta = slope // divisor
                up = accum < target
                if up:
                    code |= 1 << (bits - 1 - decision)
                    up_count += 1
                    down_count = 0
                else:
                    down_count += 1
                    up_count = 0
                accum = _adjust(accum, delta, up)

            neutral_count += 1
            if bits == 2:
                if neutral_count == 4:
                    up_count = down_count = neutral_count = 0
                    if slope > 2:
                        slope -= 1
                if up_count == 2 or down_count == 2:
                    up_count = down_count = neutral_count = 0
                    if slope < 16:
                        slope += 1
            else:
                if neutral_count > 2:
                    up_count = down_count = neutral_count = 0
                    if slope > 4:
                        slope -= 1
                if up_count > 3 or down_count > 3:
                    up_count = down_count = neutral_count = 0
                    if slope < 24:
                        slope += 2

            packed |= code << (symbol_index * bits)
        out.append(packed)
    return bytes(out)



def precedent_transition(state, code):
    slope, up_count, down_count, neutral_count = state
    total = 0
    for decision, divisor in enumerate((1, 2)):
        delta = slope // divisor
        up = bool(code & (1 << (1 - decision)))
        if up:
            up_count += 1; down_count = 0; total += delta
        else:
            down_count += 1; up_count = 0; total -= delta
    neutral_count += 1
    if neutral_count == 4:
        up_count = down_count = neutral_count = 0
        if slope > 2: slope -= 1
    if up_count == 2 or down_count == 2:
        up_count = down_count = neutral_count = 0
        if slope < 16: slope += 1
    return (slope, up_count, down_count, neutral_count), total & 0xff


def quotient_aux():
    init = (2, 0, 0, 0); symbols = 4
    seen = {init}; q = deque([init])
    while q:
        s = q.popleft()
        for c in range(symbols):
            n, _ = precedent_transition(s, c)
            if n not in seen: seen.add(n); q.append(n)
    states = list(seen); index = {s:i for i,s in enumerate(states)}
    part = [0] * len(states)
    while True:
        sig_to_part = {}; new = []
        for s in states:
            sig = tuple((precedent_transition(s,c)[1], part[index[precedent_transition(s,c)[0]]]) for c in range(symbols))
            if sig not in sig_to_part: sig_to_part[sig] = len(sig_to_part)
            new.append(sig_to_part[sig])
        if new == part: break
        part = new
    members = {}
    for s,p in zip(states,part): members.setdefault(p,[]).append(s)
    init_p = part[index[init]]
    ordered=[]; seenp={init_p}; qq=deque([init_p])
    while qq:
        p=qq.popleft(); ordered.append(p); rep=members[p][0]
        for c in range(symbols):
            np=part[index[precedent_transition(rep,c)[0]]]
            if np not in seenp: seenp.add(np); qq.append(np)
    remap={p:i for i,p in enumerate(ordered)}
    table=[]
    for p in ordered:
        rep=members[p][0]; row=[]
        for c in range(symbols):
            n,d=precedent_transition(rep,c)
            row += [d, remap[part[index[n]]]]
        table.append(row)
    return table, len(states)
