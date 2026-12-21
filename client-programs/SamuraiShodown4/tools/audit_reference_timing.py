"""Audit controlled original-ROM captures; visual runs are NOT hitbox frame data."""
import hashlib
import json
from pathlib import Path
from graphics import sprite_canvas

ROOT = Path(__file__).resolve().parents[1]

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    folder = ROOT / 'build/reference-timing/ryu'
    scenarios = []
    names = ['neutral', 'button_1_pulse', 'button_10_pulse',
             'down_30_button_1_at_8', 'up_pulse', 'up_right_pulse']
    for phase, name in enumerate(names):
        runs = [[], []]
        inputs = []
        for age in range(150):
            base = folder / f'{2400 + phase * 150 + age:06d}'
            meta = json.loads(base.with_suffix('.json').read_text())
            ram = base.with_suffix('.wram').read_bytes()
            assert len(ram) == 131072 and meta['reference_capture']
            assert meta['input_p2'] == 0
            inputs.append(meta['input_p1'])
            for player in range(2):
                pic = sprite_canvas(base, [6 + player])
                box = pic.getbbox()
                crop = pic.crop(box) if box else pic
                key = hashlib.sha256(str(crop.size).encode() + crop.tobytes()).hexdigest()
                row = dict(start=age, ticks=1, pose_sha256=key, visible_bbox=box)
                if runs[player] and all(runs[player][-1][k] == row[k]
                                       for k in ('pose_sha256', 'visible_bbox')):
                    runs[player][-1]['ticks'] += 1
                else:
                    runs[player].append(row)
        scenarios.append(dict(name=name, frames=150, input_p1=inputs,
                              player_visual_runs=runs))
    report = dict(rom_sha256=sha(ROOT / 'assets/Street Fighter Alpha 2 (USA).sfc'),
                  harness_sha256=sha(ROOT / 'tools/capture.cpp'),
                  frames_audited=900, wram_bytes_per_frame=131072,
                  player_2_inputs_all_zero=True,
                  limitations=['Palette-filtered visible artwork bounds are not collision boxes.',
                               'Visual runs do not establish startup, active, recovery or hitstop.',
                               'Visible-start capture/input alignment needs calibration before latency claims.',
                               'Only Ryu-controlled fixtures captured; Ken timing work remains.'],
                  scenarios=scenarios)
    path = folder.parent / 'audit.json'
    path.write_text(json.dumps(report, indent=2) + '\n')
    print(path)
    for s in scenarios:
        print(s['name'], 'visual runs:', [len(r) for r in s['player_visual_runs']])

if __name__ == '__main__':
    main()
