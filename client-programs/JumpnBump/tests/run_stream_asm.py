#!/usr/bin/env python3
"""Run the linked line mixer and its UART stream code against the C reference.

usage: run_stream_asm.py <elf>. Random and directed states go through both; all
memory they share must match, and every line must take the same clocks."""
from pathlib import Path
import ctypes, random, subprocess, sys, tempfile
from avr_mini import Avr, IO, OCR2A
root = Path(__file__).resolve().parents[1]
NAMES = 'raw net first frame type len h1 h2 h3 h4 pcm skip'.split()
SMALL = ['DDRA', 'GPIOR0', 'GPIOR2', 'uart_rx_head', 'uart_rx_tail', 'uart_tx_head', 'uart_tx_tail',
         'jnb_audio_write', 'jnb_tx_busy', 'EEARL', 'EEDR', 'jnb_audio_wraps', 'TWBR']


def offline(cpu, rnd, rounds):
    """A build without the UART: the same line, with a delay for each slot."""
    clocks, wr = {}, cpu.sym['jnb_audio_write']
    for _ in range(rounds):
        cpu.mem[cpu.sym['jnb_audio_ring']:cpu.sym['jnb_audio_ring'] + 256] = rnd.randbytes(256)
        rd, dac, under, flags = rnd.randrange(256), rnd.randrange(256), cpu.mem[0x48], rnd.choice((1, 2, 4))
        cpu.mem[IO['GPIOR0'] + 0x20], cpu.mem[0x4a] = rd, dac
        cpu.mem[wr] = rd if rnd.random() < .2 else rnd.randrange(256)
        keep = [rnd.randrange(256) for _ in range(32)]
        cpu.r[:] = keep; cpu.r[30] = flags
        clocks.setdefault(flags, set()).add(cpu.run('update_sound'))
        assert {a: (t, v) for t, a, v in cpu.events}[OCR2A] == (9, dac), 'sample output moved'
        assert [t for t, a, v in cpu.events if a == 0x25] == {1: [60], 2: [127], 4: []}[flags], 'sync edge moved'
        empty = cpu.mem[wr] == rd
        assert cpu.mem[IO['GPIOR0'] + 0x20] == (rd if empty else rd + 1 & 255)
        assert cpu.mem[0x4a] == (dac if empty else cpu.mem[cpu.sym['jnb_audio_ring'] + rd])
        assert cpu.mem[0x48] == under + empty & 255
        assert cpu.r[1:30] == keep[1:30] and cpu.r[30] == flags, 'mixer changed a caller register'
    assert clocks == {1: {136}, 2: {135}, 4: {135}}, f'line mixer timing changed: {clocks}'
    print(f'PASS offline mixer: {rounds} lines, all exactly 135 clocks (136 equalizing), sync edges fixed')


def transmit(cpu, rnd, rounds):
    """um_write and jnb_tx_put: the ring, the result, and the frame-open flag."""
    head, tail, busy, buf = (cpu.sym[n] for n in ('uart_tx_head', 'uart_tx_tail', 'jnb_tx_busy', 'uart_tx_buf'))
    for _ in range(rounds):
        name, b = rnd.choice(('um_write', 'jnb_tx_put')), rnd.choice((0x7e, 0xa6, rnd.randrange(256)))
        h, up = rnd.randrange(64), rnd.choice((0, 1, 128, 129))
        t = h + rnd.choice((0, 1, 2, rnd.randrange(64))) & 63
        cpu.mem[buf:buf + 64] = want = bytearray(rnd.randbytes(64))
        cpu.mem[head], cpu.mem[tail], cpu.mem[busy], cpu.r[24] = h, t, up, b
        cpu.uart, sent = [], (h + 1 & 63) != t
        cpu.run(name)
        if sent: want[h] = b
        assert bool(cpu.r[24]) == sent and cpu.mem[head] == (h + sent & 63) and cpu.mem[tail] == t, name
        assert cpu.mem[buf:buf + 64] == want, name
        assert cpu.mem[busy] == (up ^ sent if name == 'um_write' and b == 0x7e else up), (name, b)
    print(f'PASS transmit ring: {rounds} bytes queued or refused, open frames tracked')


def main(elf, rounds=30000):
    cpu, rnd = Avr(elf), random.Random(1)
    if 'uart_rx_head' not in cpu.sym:
        return offline(cpu, rnd, rounds)
    tmp = tempfile.TemporaryDirectory(prefix='jnb-stream-')
    so = Path(tmp.name) / 'reference.so'
    subprocess.run(['cc', '-std=gnu99', '-Wall', '-Wextra', '-Werror', '-O2', '-shared', '-fPIC',
                    str(root / 'tests/stream_reference.c'), '-o', str(so)], check=True)
    ref = ctypes.CDLL(str(so))
    where = {n: 0xb8 if n == 'TWBR' else IO[n] + 0x20 if n in IO else cpu.sym[n] for n in SMALL}
    state = {n: (cpu.sym['jnb_rx_' + n] - cpu.sym['jnb_rx_raw']) >> 1 for n in NAMES}
    assert state['net'] == 5 and state['pcm'] < 256, f'receive state offsets: {state}'
    for n in NAMES[1:]:                 # the .equ list must name the real offsets
        assert cpu.sym['JNB_S_' + n.upper()] == state[n], f'wrong JNB_S_{n.upper()}: {state}'
    # The reference numbers raw 0, net 5 and the rest from 6 on.
    number = {v: (0, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)[i] for i, v in enumerate(state.values())}
    blocks = [(cpu.sym[n], k) for n, k in (('uart_rx_buf', 64), ('uart_tx_buf', 64), ('jnb_audio_ring', 256))]
    out = [ctypes.create_string_buffer(k) for k in (len(SMALL), 64, 64, 256)]

    def load():
        s = bytes(number[cpu.mem[where[n]]] if n == 'GPIOR2' else cpu.mem[where[n]] for n in SMALL)
        ref.set_state(s, *(bytes(cpu.mem[a:a + k]) for a, k in blocks))

    def compare(what):
        ref.get_state(*out)
        s = bytes(number.get(cpu.mem[where[n]], 0) if n == 'GPIOR2' else cpu.mem[where[n]] for n in SMALL)
        assert s == out[0].raw, (what, dict(zip(SMALL, zip(s, out[0].raw))))
        for (a, k), o in zip(blocks, out[1:]):
            assert bytes(cpu.mem[a:a + k]) == o.raw, (what, hex(a))

    def randomize():
        for a, k in blocks:
            cpu.mem[a:a + k] = rnd.randbytes(k)
        for n in SMALL:
            v = rnd.randrange(256)
            if n.startswith('uart'): v &= 63
            if n == 'GPIOR2': v = rnd.choice(list(state.values()))
            if n == 'jnb_tx_busy': v = rnd.choice((0, 0, 0, 0, 1, 128))
            if n == 'TWBR' and rnd.random() < .7: v = rnd.choice((0, 1, 2, 3, 4, 5, 6, 7, 254, 255))
            if n == 'EEDR' and rnd.random() < .3: v = rnd.choice((1, 2))
            cpu.mem[where[n]] = v
        near = lambda b: b + rnd.choice((0, 0, 1, 2, 255, 254)) & 255
        if rnd.random() < .4: cpu.mem[where['jnb_audio_write']] = near(cpu.mem[where['GPIOR0']])
        if rnd.random() < .4: cpu.mem[where['EEARL']] = near(cpu.mem[where['jnb_audio_write']])
        if rnd.random() < .4: cpu.mem[where['uart_rx_tail']] = cpu.mem[where['uart_rx_head']] + rnd.choice((0, 1, 2)) & 63
        if rnd.random() < .6: cpu.mem[where['uart_tx_head']] = cpu.mem[where['uart_tx_tail']]

    seen, clocks = set(), {}
    for i in range(rounds):
        randomize(); load()
        nbytes = rnd.choice((0, 0, 1, 2, 2))
        cpu.uart = [rnd.choice((0x7e, 0xa6, 0xf0, 0x7d, rnd.randrange(256))) for _ in range(nbytes)]
        cpu.udre, cpu.sent = rnd.random() < .8, []
        flags = rnd.choice((1, 2, 4))      # equalizing, normal, serration line
        keep = [rnd.randrange(256) for _ in range(32)]
        cpu.r[:] = keep; cpu.r[30] = flags
        given, sent, rd = list(cpu.uart), [], cpu.mem[where['GPIOR0']]
        dac, under = cpu.mem[0x4a], cpu.mem[0x48]
        for k in range(2):
            seen.add((cpu.mem[where['GPIOR2']] if not k else None, given[k] if k < len(given) else None))
            b = ref.slot(given[k] if k < len(given) else -1, cpu.udre)
            if b >= 0: sent.append(b)
        used = cpu.run('update_sound')
        clocks.setdefault(flags, set()).add(used)
        ev = {a: (t, v) for t, a, v in cpu.events}
        assert ev[OCR2A] == (9, dac), ('sample output moved', ev[OCR2A])   # STS starts at 9, lands at 11
        edge = [t for t, a, v in cpu.events if a == 0x25]
        assert edge == {1: [60], 2: [127], 4: []}[flags], ('sync edge moved', flags, edge)
        ref.get_state(*out)
        w = out[0].raw[SMALL.index('jnb_audio_write')]
        if w != rd:
            assert cpu.mem[0x4a] == out[3].raw[rd], 'wrong sample played'
            assert cpu.mem[where['GPIOR0']] == rd + 1 & 255
        else:
            assert cpu.mem[0x4a] == dac and cpu.mem[0x48] == under + 1 & 255
            assert cpu.mem[where['GPIOR0']] == rd
        cpu.mem[where['GPIOR0']] = rd
        assert cpu.sent == sent and not cpu.uart, (cpu.sent, sent)
        compare('line')
        assert cpu.r[1:30] == keep[1:30] and cpu.r[30] == flags, 'mixer changed a caller register'
    transmit(cpu, rnd, rounds // 4)
    assert clocks == {1: {136}, 2: {135}, 4: {135}}, f'line mixer timing changed: {clocks}'
    print(f'PASS stream mixer: {rounds} lines match the C reference, all exactly '
          '135 clocks (136 equalizing), sync edges fixed')


if __name__ == '__main__':
    main(sys.argv[1])
