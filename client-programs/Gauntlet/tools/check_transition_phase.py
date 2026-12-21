"""Validate counter-writer traces and the controlled route-input experiment.

Run capture_transition_phase.lua without settings for the unmodified baseline.
For the two experiments, build/tas/transition-phase-settings.txt contains the
output directory name, frame limit (900), and press delay (0 or 5), on separate
lines. These hooks alter only sampled route inputs; they are not reference TAS
passes. Remove the settings file after capturing both experiments.
"""
from collections import Counter
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'build/tas'


def load(name):
    folder = BASE / name
    assert (folder / 'done.txt').read_text() == 'complete'
    events = [json.loads(line) for line in (folder / 'events.jsonl').read_text().splitlines()]
    updates = [(i, e) for i, e in enumerate(events) if e['event'] == 'update']
    transitions = []
    for (i, before), (j, after) in zip(updates, updates[1:]):
        if before['level'] == after['level']:
            continue
        writes = [e for e in events[i + 1:j] if e['event'] == 'write']
        phase = before['phase']
        for write in writes:
            pc = write['pc']  # FCEUX write callback reports the next PC.
            if pc in (0x80f2, 0x9aa8, 0x9acf):
                phase = (phase + 1) & 255
            elif pc == 0x9a66:
                phase = (phase - 1) & 255
            elif pc == 0x88c6:
                phase = 8
            else:
                raise AssertionError(('unknown transition writer', write))
            assert phase == write['value'], (name, before, write, phase)
        assert phase == after['phase']
        transitions.append(dict(source=before['level'] + 1, destination=after['level'] + 1,
                                before=before, after=after,
                                modulo_delta=(phase - before['phase']) & 255,
                                writers=dict(Counter(f'{w["pc"]:04x}' for w in writes)),
                                writes=writes))
    return updates, transitions


updates, transitions = load('transition-phase')
reference = [json.loads(line) for line in (BASE / 'reference.jsonl').read_text().splitlines()]
ram = (BASE / 'reference.ram').read_bytes()
assert len(updates) == len(reference) == len(ram) // 2048
for index, ((_, actual), expected) in enumerate(zip(updates, reference)):
    assert (actual['frame'], actual['level'], actual['phase']) == (
        expected['frame'], expected['level'], ram[index * 2048 + 5])
experiments = {}
for delay in (0, 5):
    _, result = load(f'transition-phase-delay{delay}')
    assert len(result) == 1
    assert (result[0]['source'], result[0]['destination']) == (1, 5)
    experiments[str(delay)] = result[0]
assert experiments['0']['before'] == experiments['5']['before']
assert experiments['0']['modulo_delta'] == 3
assert experiments['5']['modulo_delta'] == 7

report = dict(
    passed=True, reference_snapshots_verified=len(updates), transitions_verified=len(transitions),
    movie_sha256=hashlib.sha256((BASE / 'reference.fm2').read_bytes()).hexdigest(),
    fixed_per_level_delta_disproved=True,
    rules={
        '80f0': 'Gameplay NMI increments $05, carrying into $06/$07.',
        '9aa6': 'Mode4 route-screen NMI increments $05 while waiting for button press/release.',
        '88c4': 'Treasure result setup assigns $05=8 and $06=7 (1800-frame timer).',
        '9a64': 'Countdown helper decrements $06:$05, saturating at zero or $ffff.',
        '9acd': 'Additional mode6 NMI increments $05.'},
    route_input_loop='Bank3 $8b9f-$8bbf waits for $9d|$9e & $f0 press, then release.',
    experiments=experiments, transitions=transitions,
    limitations=[
        'Writer rules explain observed values; write counts depend on screen duration and input timing.',
        'The five-frame press delay changes total transition duration by four frames in this fixture; release timing also matters.',
        'No native gameplay or loading changes are made by this audit.',
        'The supplied FCM full replay is not certified; this verifies its captured behavior only.'])
(BASE / 'transition-phase/report.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({k: v for k, v in report.items() if k not in ('transitions', 'experiments')}, indent=2))
