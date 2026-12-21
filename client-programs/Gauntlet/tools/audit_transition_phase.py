"""Audit observed NES $05 changes between gameplay snapshots across levels.

These are modulo-256 changes, not counts of executed INC instructions. A
single observation cannot establish a level-specific constant or a reset.
"""
from collections import Counter
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parents[1]
directory = ROOT / 'build/tas'
rows = [json.loads(line) for line in (directory / 'reference.jsonl').read_text().splitlines()]
ram = (directory / 'reference.ram').read_bytes()
assert len(ram) == len(rows) * 2048
transitions = []
for index in range(1, len(rows)):
    previous, current = rows[index - 1:index + 1]
    if previous['level'] == current['level']:
        continue
    before, after = ram[(index - 1) * 2048 + 5], ram[index * 2048 + 5]
    transitions.append(dict(
        index=index, source=previous['level'] + 1, destination=current['level'] + 1,
        video_frames=current['frame'] - previous['frame'],
        phase_before=before, phase_after=after, modulo_delta=(after - before) & 255))
destinations = Counter(t['destination'] for t in transitions)
report = dict(
    reference_ram_sha256=hashlib.sha256(ram).hexdigest(),
    transition_count=len(transitions),
    delta_histogram=dict(sorted(Counter(t['modulo_delta'] for t in transitions).items())),
    repeated_destinations={k: v for k, v in destinations.items() if v > 1},
    universal_increment_supported=len({t['modulo_delta'] for t in transitions}) == 1,
    per_level_repeatability_established=False,
    scope='Observed gameplay-boundary deltas only; includes departure and arrival logic. '
          'Does not distinguish increments, counter writes, or full 256-count wraps. '
          'The supplied FCM full replay is not certified.',
    transitions=transitions)
(directory / 'transition-phase-audit.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({k: v for k, v in report.items() if k != 'transitions'}, indent=2))
