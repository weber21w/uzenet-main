#!/usr/bin/env python3
"""Check a two-sample pump debounce model against captured native 51xx input."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
from capture_mame_inp import STATE_SIZE, decode

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--movie', type=Path, required=True)
p.add_argument('--reference', type=Path, required=True)
p.add_argument('--anchor', type=int, default=1413)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
report, movie = decode(a.movie)
manifest = json.loads((a.reference / 'inspection.json').read_text())
assert manifest['source_sha256'] == report['source_sha256']
assert manifest['reference_playback_verified'] and manifest['deterministic_passes'] >= 2
raw = gzip.decompress((a.reference / 'reference-ram.bin.gz').read_bytes())
assert hashlib.sha256(raw).hexdigest() == manifest['reference_ram_sha256']
assert 1 <= a.anchor < report['frames']
inputs = [run['ports'][7] & 1 for run in movie['runs'] for _ in range(run['frames'])]
previous = stable = 0
held_errors = []
edge_errors = []
edges = compared = 0
for n in range(a.anchor, len(inputs)):
    held = inputs[n - 1]
    edge = held == previous and held != stable and held
    if held == previous:
        stable = held
    previous = held
    m = raw[n * STATE_SIZE + 16:(n + 1) * STATE_SIZE]
    if m[0x400] != 0xf8 or m[0x657] & 2:
        continue
    compared += 1
    request = m[0x5b0]
    edges += bool(edge)
    if bool(held) != (not bool(request & 32)):
        held_errors.append(n)
    if bool(edge) != (not bool(request & 16)):
        edge_errors.append(n)
result = dict(source_sha256=report['source_sha256'], reference_ram_sha256=manifest['reference_ram_sha256'],
              native_first_frame=a.anchor, native_last_frame=len(inputs)-1,
              compared_frames=compared, press_edges=edges, held_errors=held_errors,
              edge_errors=edge_errors, passed=compared > 0 and not held_errors and not edge_errors,
              model='Held follows the sampled level; two consecutive equal levels update the stable state; rising stable state emits one edge')
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result, indent=2))
raise SystemExit(0 if result['passed'] else 1)
