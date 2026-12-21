"""Bus/dataflow feasibility check, NOT a cycle-verified AVR renderer.

Model a six-byte (24-pixel) lookahead FIFO. The conservative restart schedule
uses the existing 24-cycle SPI cadence, including command/address/dummy bytes.
Every camera origin is checked, including a seam inside the initial prefetch.
CPU instruction placement, register liveness, audio and sprite dispatch still
need an integrated AVR prototype; this model deliberately does not certify them.
"""
from collections import deque
from pathlib import Path
import json

ROOT = Path(__file__).resolve().parents[1]


def probe(origin):
    first, fine = divmod(origin, 4)
    source = first + 6
    fifo = deque(range(first, source))
    pending = []
    seek = None
    next_ready = None
    margins = []
    # Give every pixel a unique value: accidentally reading the following
    # scanline or skipping/repeating a buffered byte cannot compare equal.
    output = []
    cycle = 0
    group = 0
    while len(output) < 240:
        if source % 128 == 0 and seek is None and source < first + 67:
            # CS high/low = 4 cycles, then five SPI launches 24 cycles apart:
            # READ, bank, high, low, dummy. Read is safe 17 cycles after dummy.
            seek = cycle
            next_ready = cycle + 4 + 4 * 24 + 17
        if next_ready is not None:
            while next_ready <= cycle:
                pending.append((next_ready, source))
                source += 1
                next_ready += 24
        while pending and pending[0][0] <= cycle:
            ready, value = pending.pop(0)
            fifo.append(value)
        assert fifo, (origin, cycle, 'FIFO underrun')
        byte = fifo.popleft()
        assert byte == first + group, (origin, cycle, byte, first + group)
        if seek is not None and byte % 128 == 0:
            margins.append(cycle - (seek + 117))
        skip = fine if group == 0 else 0
        output.extend(((byte % 128) * 4 + p) for p in range(skip, 4))
        if seek is None:
            fifo.append(source)
            source += 1
        cycle += (4 - skip) * 6
        group += 1
    assert output[:240] == [(origin + x) % 512 for x in range(240)]
    initial_crosses = first // 128 != (first + 5) // 128
    return dict(origin=origin, bridge_margins=margins,
                initial_prefetch_crosses_seam=initial_crosses)


def main():
    rows = [probe(x) for x in range(512)]
    margins = [m for r in rows for m in r['bridge_margins']]
    timing_path = ROOT/'build/scanline-investigation/baseline-timing.json'
    timing = json.loads(timing_path.read_text()) if timing_path.exists() else None
    result = dict(
        status='bus/dataflow model passed; AVR instruction scheduling is unproven',
        camera_origins=512, pixels_compared=512*240,
        lookahead_bytes=6, lookahead_pixels=24,
        conservative_spi_restart_cycles=117,
        minimum_first_wrapped_byte_margin_cycles=min(margins),
        initial_prefetch_wrap_origins=sum(r['initial_prefetch_crosses_seam'] for r in rows),
        initial_spi_transfer_budget_cycles=dict(
            ordinary=(4+6)*18+4, crossing_seam=(8+6)*18+8),
        measured_baseline=timing,
        caveats=[
            'Bus transfer time is overlapped with audio and raster work, not added to it.',
            'All CPU paths still require six-cycle pixel output and unchanged HSYNC edges.',
            'RAM overlays still consume background FIFO entries even when those pixels are hidden.',
            'The bridge consumes its lookahead; after it, ordinary short-lookahead streaming suffices.',
            'This model neither assembles nor executes a modified AVR renderer.'])
    target=ROOT/'build/scanline-investigation';target.mkdir(exist_ok=True)
    (target/'pipeline-model.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__ == '__main__':
    main()
