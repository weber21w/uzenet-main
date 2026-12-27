"""Run the complete release regressions against one immutable UZE build.

Separate lanes use independent emulator folders. Normal/endurance/mouse
performance cases stay in one lane because they share cached measurements.
Staging still independently checks every required report and its ROM hash.
"""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]


def main():
    build = json.loads((ROOT / 'build/port/build.json').read_text())
    digest = build['uze_sha256']
    rom = ROOT / 'default/OPWOLF.UZE'
    assert hashlib.sha256(rom.read_bytes()).hexdigest() == digest
    directory = ROOT / 'build/release-checks' / str(build['official_rom']['build'])
    directory.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, OPWOLF_ROM=str(rom), PYTHONUNBUFFERED='1')
    functional = [
        'check_input', 'check_game', 'check_game_30', 'check_campaign',
        'check_assembly_input', 'check_assembly_clear', 'check_game_avr',
        'check_assembly_coop', 'check_campaign_avr', 'check_campaign_sprites',
        'check', 'check_hybrid_video', 'check_raster', 'check_cursor',
        'check_sprites', 'check_audio', 'check_audio_timing',
        'check_audio_synthesis', 'check_audio_combat', 'check_death_debug',
        'check_warning_reference', 'check_presentation', 'check_pause_continue',
        'check_controls', 'check_options', 'check_attract', 'check_ambush',
        'check_transition_audio', 'check_graphics', 'check_spi_timing',
        'check_vertical_uart', 'check_network_lifecycle', 'check_storage',
    ]
    lanes = {
        'functional': [(name, []) for name in functional],
        'timing': [
            ('check_performance', []), ('check_campaign_performance', []),
            ('check_endurance', ['--jobs', '2']), ('check_mouse_performance', []),
            ('check_ambush_performance', []),
            ('check_frame_intervals', ['--fields', '1200']),
            ('check_frame_intervals', ['--fields', '1200', '--mouse-ports', '2']),
            ('check_frame_intervals', ['--fields', '1200', '--ambush', '0']),
            ('check_frame_intervals', ['--fields', '1200', '--ambush', '1', '--mouse-ports', '2']),
        ],
        'network': [('check_network', ['--samples', '512'])],
        'quota-clears': [('check_campaign_clear_avr', ['--jobs', '2'])],
    }
    report = {'status': 'running', 'uze_sha256': digest, 'checks': []}
    lock = threading.Lock()

    def record(item):
        with lock:
            report['checks'].append(item)
            (directory / 'checks.json').write_text(json.dumps(report, indent=2) + '\n')
            print(item['status'], item['lane'], item['name'], flush=True)

    def lane(name, cases):
        for index, (check, args) in enumerate(cases):
            assert hashlib.sha256(rom.read_bytes()).hexdigest() == digest, 'ROM changed during checks'
            log = directory / f'{name}-{index:02d}-{check}.log'
            started = time.monotonic()
            with log.open('w') as stream:
                result = subprocess.run([sys.executable, str(ROOT / 'tools' / (check + '.py')), *args],
                                        cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT)
            record({'lane': name, 'name': check, 'args': args,
                    'status': 'passed' if result.returncode == 0 else 'failed',
                    'returncode': result.returncode, 'log': str(log),
                    'seconds': round(time.monotonic() - started, 2)})

    with concurrent.futures.ThreadPoolExecutor(max_workers=len(lanes)) as pool:
        futures = [pool.submit(lane, name, cases) for name, cases in lanes.items()]
        for future in futures:
            future.result()
    report['status'] = 'passed' if all(c['status'] == 'passed' for c in report['checks']) else 'failed'
    (directory / 'checks.json').write_text(json.dumps(report, indent=2) + '\n')
    raise SystemExit(0 if report['status'] == 'passed' else 1)


if __name__ == '__main__':
    main()
