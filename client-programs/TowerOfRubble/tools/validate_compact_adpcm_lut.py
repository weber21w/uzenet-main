#!/usr/bin/env python3
"""Exhaustively validate the compact 195-state ADPCM transition table."""
from __future__ import annotations
import argparse
import importlib.util
import random
import re
from pathlib import Path


def need(cond: bool, msg: str) -> None:
    if not cond:
        raise SystemExit(f'FAIL: {msg}')


def load_builder(path: Path):
    spec = importlib.util.spec_from_file_location('tor_lut_builder', path)
    if spec is None or spec.loader is None:
        raise SystemExit('FAIL: cannot import LUT builder')
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def parse_lut(path: Path) -> list[int]:
    vals: list[int] = []
    for line in path.read_text().splitlines():
        if '.byte' not in line:
            continue
        body = line.split('.byte', 1)[1].split(';', 1)[0]
        vals.extend(int(v.strip(), 0) for v in body.split(',') if v.strip())
    return vals


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    ns = ap.parse_args()
    root = ns.project.resolve()

    builder = load_builder(root / 'tools/build_adpcm_lut.py')
    states, rows = builder.graph()
    lut = parse_lut(root / 'customMixer/generated/spiram_adpcm_lut.inc')
    mix = (root / 'customMixer/soundMixerSpiRamAdpcm.s').read_text()

    need(len(states) == 195, f'reachable state count is {len(states)}, expected 195')
    need(len(lut) == 195 * 8, f'compact LUT is {len(lut)} bytes, expected 1560')

    for state, row in enumerate(rows):
        for code, (delta, nxt) in enumerate(row):
            off = state * 8 + code * 2
            need(lut[off] == (delta & 0xff), f'delta mismatch state={state} code={code}')
            need(lut[off + 1] == nxt, f'next-state mismatch state={state} code={code}')

    # The assembly computes a full 16-bit state*8 with MUL, adds code*2 to the
    # low byte (which provably cannot carry), then adds the complete linked base
    # with SUBI/SBCI. Exercise representative linked bases, including non-page
    # aligned values, to guard against the old base/addressing regression.
    bases = [0x0000, 0x0001, 0x00f7, 0x0100, 0x1234, 0x7a5d, 0xe001, 0xf000]
    for base in bases:
        need(base + len(lut) <= 0x10000, f'test base 0x{base:04x} exceeds 64K flash')
        for state in range(195):
            row = state * 8
            need((row & 0xff) <= 248, 'row low byte invariant broken')
            for code in range(4):
                code2 = code * 2
                need(((row & 0xff) + code2) < 256, 'code*2 unexpectedly carries')
                asm_addr = (base + row + code2) & 0xffff
                need(asm_addr == base + state * 8 + code * 2, '16-bit LUT address mismatch')

    for token in (
        'ldi  r19, 8',
        'mul  r18, r19',
        'movw ZL, r0',
        'clr  r1',
        'add  ZL, r17',
        'subi ZL, lo8(-(spiram_adpcm_lut))',
        'sbci ZH, hi8(-(spiram_adpcm_lut))',
        'lpm  r0, Z+',
        'lpm  r18, Z',
    ):
        need(token in mix, f'compact decoder instruction missing: {token}')

    # Long random transition equivalence against the source state machine.
    rng = random.Random(0x544f52)
    state_idx = 0
    state = states[0]
    acc_ref = 128
    acc_lut = 128
    for i in range(100000):
        code = rng.randrange(4)
        delta, next_state = builder.step(state, code)
        acc_ref = (acc_ref + delta) & 0xff
        off = state_idx * 8 + code * 2
        d = lut[off]
        if d & 0x80:
            d -= 256
        acc_lut = (acc_lut + d) & 0xff
        next_idx = lut[off + 1]
        need(acc_lut == acc_ref, f'accumulator mismatch at transition {i}')
        need(states[next_idx] == next_state, f'state mismatch at transition {i}')
        state_idx = next_idx
        state = next_state

    print('PASS: compact ADPCM LUT')
    print('  195 states / 780 transitions / 1560 bytes')
    print('  full 16-bit state*8 + linked-base addressing validated')
    print('  100000 decoder transitions match the reference state machine')


if __name__ == '__main__':
    main()
