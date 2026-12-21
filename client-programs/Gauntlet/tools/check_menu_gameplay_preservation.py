"""Compare gameplay and complete SPI RAM before/after the menu-only changes."""
import argparse
import hashlib
import json
import shutil
from pathlib import Path
import check_saves_emulator as saves
from check_emulator import ROOT


def run(firmware, folder):
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('GAUNT128.UZE', 'Gauntlet.sym'):
        shutil.copy2(firmware/name, folder/name)
    saves.folder = folder
    saves.sym = {v[2]: int(v[0], 16) for line in (firmware/'Gauntlet.sym').read_text().splitlines()
                 if len(v := line.split()) == 3}
    fields = {'game_frame':2, 'monster_tick':2, 'player_px':2, 'player_py':2,
              'player_health':2, 'player_treasure':2, 'player_class':1,
              'player_keys':1, 'player_bombs':1, 'player_enabled':1,
              'player_upgrades':1, 'shots':12, 'other':37}
    s = saves.Session()
    frames = []
    spi = []
    try:
        s.boot_game()
        for step in range(121):
            ram = s.api.memory('SRAM', 0, 4096)
            frames.append({name: bytes(ram[(saves.sym[name]+n)&4095] for n in range(size)).hex()
                           for name, size in fields.items()})
            if step in (0,60,120):
                spi.append(hashlib.sha256(s.api.memory('SPIRAM', 0, 131072)).hexdigest())
            assert not s.get('s240_error')
            if step < 120:
                s.step('gauntlet_frame_ready', (128 if step < 60 else 32) | 256)
        return dict(frames=frames, spi=spi)
    finally:
        s.close()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('baseline', type=Path)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    out = a.out.resolve()
    before = run(a.baseline.resolve(), out/'before')
    after = run(ROOT/'default', out/'after')
    for step, (old, new) in enumerate(zip(before['frames'], after['frames'])):
        assert old == new, (step, {key:(old[key],new[key]) for key in old if old[key] != new[key]})
    assert before['spi'] == after['spi'], (before['spi'], after['spi'])
    report = dict(passed=True, updates=120, gameplay_states_equal=True,
                  complete_spi_snapshots_equal=True, spi_snapshots=3,
                  binary_sha256=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest())
    (out/'result.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2), flush=True)


if __name__ == '__main__':
    main()
