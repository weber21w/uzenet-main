#!/usr/bin/env python3
"""Check every source title melody/fill/bass onset in the packed music bank.

Unlike the pitch-membership audit, this starts with each original SPC key-on
and requires a corresponding MIDI note at its rounded onset. A held note with
the same pitch is insufficient: the source attack must actually be present.
Chord voicing remains a four-oscillator reduction and is reported separately.
"""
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
OUT = ROOT / 'build/midi-title-melody'
SOURCES = {0: ('bell melody', 31, 24), 1: ('sine fills', 27, 32),
           2: ('bass', 36, 240), 3: ('lower melody', 37, 480 / 18),
           4: ('chord voicing', 38, 32)}


def audit(blob, header):
    start = int(re.search(r'#define TITLE_SONG_OFFSET (\d+)U', header)[1])
    length = int(re.search(r'#define TITLE_SONG_LENGTH (\d+)U', header)[1])
    profile = json.loads((ROOT / 'data/music/menu_title_tuning.json').read_text())
    programs = [0] * 5
    played = collections.defaultdict(list)
    for event in events(blob[start:start + length]):
        payload = event.payload
        channel = payload[0] & 15
        if payload[0] & 240 == 192:
            programs[channel] = payload[1]
        elif payload[0] & 240 == 144 and payload[2] and channel != 3:
            patch = programs[channel]
            step = STOCK_STEPS[payload[1]] * profile['patch_scales'][str(patch)] // 256
            hz = step * profile['cpu_hz'] / (profile['scanline_cycles'] * 65536)
            played[(event.frame, patch)].append(hz)

    spc, notes, _ = trace(ROOT / 'tools/spc_traces/03 Bomberman is Back!.csv')
    rows = {}
    for source, (name, patch, period) in SOURCES.items():
        selected = [n for n in notes if n[0] < 22 and n[2] == source and n[3] and n[4]]
        missing = []
        for at, voice, _, pitch, volume in selected:
            hz = 32000 * pitch / (4096 * period)
            candidates = played[(round(at * 60), patch)]
            if not any(abs(1200 * math.log2(actual / hz)) < 12 for actual in candidates):
                missing.append({'seconds': at, 'source_voice': voice,
                                'pitch_register': pitch, 'volume': volume})
        rows[name] = {'source_notes': len(selected), 'retained_onsets': len(selected) - len(missing),
                      'missing_onsets': missing, 'required_complete': source != 4}
    return {'music_sha256': hashlib.sha256(blob).hexdigest(),
            'source_SPC_sha256': hashlib.sha256(spc).hexdigest(), 'parts': rows}


def main():
    before = OUT / 'before/data'
    old = audit((before / 'MUSIC.DAT').read_bytes(), (before / 'music_stream.inc').read_text())
    new = audit((ROOT / 'data/MUSIC.DAT').read_bytes(), (ROOT / 'data/music_stream.inc').read_text())
    for name, row in new['parts'].items():
        print(name, 'before', old['parts'][name]['retained_onsets'],
              'after', row['retained_onsets'], '/', row['source_notes'])
        if row['required_complete']:
            assert not row['missing_onsets'], (name, row)
    report = {'passed': True, 'before': old, 'after': new,
              'onset_tolerance_frames': 0, 'pitch_tolerance_cents': 12,
              'limitation': 'Chord reduction is reported, not required complete. This checks score attacks; native playback is verified separately.'}
    (OUT / 'source-coverage.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
