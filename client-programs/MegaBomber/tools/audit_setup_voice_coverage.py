#!/usr/bin/env python3
"""Audit original menu melody attacks, distinguishing delayed source voices."""
import collections
import hashlib
import json
import math
import re
from pathlib import Path

from analyze_spc import trace
from build_midi_audio import STOCK_STEPS
from music_format import events

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/midi-menu-melody'
PARTS = {0: ('pluck', 61, 42, 4), 1: ('sine', 55, 32, 0),
         2: ('bass', 28, 160, 3), 9: ('keyboard', 35, 288, 5)}


def audit(folder):
    blob = (folder / 'MUSIC.DAT').read_bytes()
    header = (folder / 'music_stream.inc').read_text()
    start = int(re.search(r'#define SETUP_SONG_OFFSET (\d+)U', header)[1])
    length = int(re.search(r'#define SETUP_SONG_LENGTH (\d+)U', header)[1])
    profile = json.loads((ROOT / 'data/music/menu_title_tuning.json').read_text())
    programs = [0] * 5
    played = collections.defaultdict(list)
    intervals = []
    sounding = {}
    for event in events(blob[start:start + length]):
        payload = event.payload
        channel = payload[0] & 15
        if payload[0] & 240 == 192:
            programs[channel] = payload[1]
        elif payload[0] & 240 == 144 and channel != 3:
            if channel in sounding:
                begin, patch, hz = sounding.pop(channel)
                intervals.append((begin, event.frame, patch, hz))
            if payload[2]:
                patch = programs[channel]
                step = STOCK_STEPS[payload[1]] * profile['patch_scales'][str(patch)] // 256
                hz = step * profile['cpu_hz'] / (profile['scanline_cycles'] * 65536)
                played[(event.frame, patch)].append(hz)
                sounding[channel] = (event.frame, patch, hz)
    for begin, patch, hz in sounding.values():
        intervals.append((begin, 2877, patch, hz))

    spc, notes, _ = trace(ROOT / 'tools/spc_traces/04 Pre-Battle Preparations.csv')
    rows = {}
    for sample, (name, patch, period, primary) in PARTS.items():
        voices = sorted({n[1] for n in notes if n[2] == sample and n[0] < 47.952})
        for voice in voices:
            source = [n for n in notes if n[0] < 47.952 and n[1] == voice
                      and n[2] == sample and n[3] and n[4]]
            matched = merged = 0
            missing = []
            for at, _, _, pitch, volume in source:
                frame = round(at * 60)
                hz = 32000 * pitch / (4096 * period)
                close = lambda actual: abs(1200 * math.log2(actual / hz)) < 12
                if any(close(actual) for actual in played[(frame, patch)]):
                    matched += 1
                elif any(p == patch and begin <= frame < end and close(actual)
                         for begin, end, p, actual in intervals):
                    merged += 1
                else:
                    missing.append({'seconds': at, 'pitch_register': pitch, 'volume': volume})
            rows[name + '_voice' + str(voice)] = {
                'source_notes': len(source), 'matched_attacks': matched,
                'held_unisons': merged, 'omitted': missing, 'primary': voice == primary}
    return {'music_sha256': hashlib.sha256(blob).hexdigest(),
            'source_SPC_sha256': hashlib.sha256(spc).hexdigest(), 'parts': rows}


def main():
    before = audit(OUT / 'before/data')
    after = audit(ROOT / 'data')
    for name, part in after['parts'].items():
        print(name, 'before', before['parts'][name]['matched_attacks'], 'after',
              part['matched_attacks'], '/', part['source_notes'], 'held unisons', part['held_unisons'])
        if part['primary']:
            assert part['matched_attacks'] == part['source_notes'], (name, part)
        if name == 'sine_voice2':
            assert not part['omitted'], (name, part)
    report = {'passed': True, 'before': before, 'after': after,
              'onset_tolerance_frames': 0, 'pitch_tolerance_cents': 12,
              'limitation': 'The main melody, sine parts, bass and keyboard are checked. Extra pluck delay voices are reduced to fit four tonal channels; intra-note source timbre is approximated.'}
    (OUT / 'source-coverage.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
