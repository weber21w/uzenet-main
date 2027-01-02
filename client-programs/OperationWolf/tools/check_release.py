"""Run the complete release regressions against one immutable UZE build.

Separate lanes use independent emulator folders. Normal/endurance/mouse
performance cases stay in one lane because they share cached measurements.
Staging still independently checks every required report and its ROM hash.
"""
import concurrent.futures
import argparse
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
    parser = argparse.ArgumentParser()
    parser.add_argument('--retry-failed', action='store_true',
                        help='Retain passed checks for the identical UZE; rerun failures and missing checks')
    parser.add_argument('--retry-only', help='Rerun one failed command; merge after an active full run finishes')
    args = parser.parse_args()
    selected = args.retry_only
    build = json.loads((ROOT / 'build/port/build.json').read_text())
    digest = build['uze_sha256']
    rom = ROOT / 'default/OPWOLF.UZE'
    assert hashlib.sha256(rom.read_bytes()).hexdigest() == digest
    directory = ROOT / 'build/release-checks' / str(build['official_rom']['build'])
    directory.mkdir(parents=True, exist_ok=True)
    from check import emulator_path
    emulator=emulator_path()
    env = dict(os.environ, OPWOLF_ROM=str(rom), CUZEBOX=str(emulator), PYTHONUNBUFFERED='1')
    emulator_digest=hashlib.sha256(emulator.read_bytes()).hexdigest()
    previous_path=directory/'checks.json'
    try:previous_emulator=json.loads(previous_path.read_text()).get('emulator_sha256')
    except (OSError,json.JSONDecodeError):previous_emulator=None
    if previous_emulator!=emulator_digest:
        for cached in (ROOT/'build/port/performance').rglob('*.json'):
            try:data=json.loads(cached.read_text())
            except (OSError,json.JSONDecodeError):continue
            if data.get('uze_sha256')==digest:cached.unlink()
    functional = [
        'check_input', 'check_game', 'check_game_30', 'check_campaign',
        'check_assembly_input', 'check_assembly_clear', 'check_game_avr',
        'check_assembly_coop', 'check_campaign_avr', 'check_campaign_sprites',
        'check', 'check_hybrid_video', 'check_raster', 'check_cursor',
        'check_sprites', 'check_audio', 'check_audio_timing',
        'check_audio_synthesis', 'check_audio_combat', 'check_death_debug',
        'check_warning_reference', 'check_presentation', 'check_pause_continue',
        'check_controls', 'check_options', 'check_attract', 'check_ambush',
        'check_mode_menu', 'check_retry_graphics', 'check_controller_timing',
        'check_transition_audio', 'check_graphics', 'check_spi_timing', 'check_scanout_flow',
        'check_vertical_uart', 'check_network_lifecycle', 'check_storage',
        'check_coproc_audio', 'check_native_redraw', 'check_scenery', 'check_atlas_address', 'check_scenery_geometry',
    ]
    lanes = {
        'functional': [(name, []) for name in functional]+[
            ('check_transition_audio',['--enhanced']),('check_retry_graphics',['--enhanced']),
            ('check_presentation',['--supplies-only'])],
        'timing': [
            ('check_performance', []), ('check_campaign_performance', []),
            ('check_endurance', ['--jobs', '2']), ('check_mouse_performance', []),
            ('check_ambush_performance', []),
            ('check_frame_intervals', ['--fields', '1200']),
            ('check_frame_intervals', ['--fields', '1200', '--mouse-ports', '2']),
            ('check_frame_intervals', ['--fields', '1200', '--ambush', '0']),
            ('check_frame_intervals', ['--fields', '1200', '--ambush', '1', '--mouse-ports', '2']),
            ('check_coproc_performance', []),
            ('check_frame_intervals', ['--fields', '1200', '--mouse-ports', '2', '--enhanced', '--scenery']),
            ('check_frame_intervals', ['--fields', '1200', '--enhanced']),
            ('check_frame_intervals', ['--fields', '1200', '--mouse-ports', '2', '--enhanced']),
            ('check_frame_intervals', ['--fields', '1200', '--mouse-ports', '3', '--enhanced']),
            ('check_frame_intervals', ['--fields', '1200', '--ambush', '1', '--mouse-ports', '2', '--enhanced']),
        ],
        # These use separate emulator folders, services, ports and reports.
        'network': [('check_network', ['--samples', '512'])],
        'network-mouse': [('check_network_mouse', ['--resume'])],
        'quota-clears': [('check_campaign_clear_avr', ['--jobs', '6'])],
    }
    report = {'status': 'running', 'uze_sha256': digest, 'emulator_sha256':emulator_digest, 'checks': []}
    if (args.retry_failed or selected) and (directory/'checks.json').exists():
        previous = json.loads((directory/'checks.json').read_text())
        assert previous['uze_sha256'] == digest, 'Cannot reuse checks from a different ROM'
        report['checks'] = previous['checks']
    lock = threading.Lock()
    def save_report():
        path=directory/'checks.json';temporary=directory/('checks.tmp-'+str(os.getpid()))
        temporary.write_text(json.dumps(report,indent=2)+'\n')
        os.replace(temporary,path)
    def key(item):
        return item['lane'], item['name'], tuple(item['args'])

    def record(item):
        if selected:
            # A long retry can run independently while the other full-run
            # lanes finish. Merge only after that writer closes its report.
            while True:
                latest = json.loads((directory/'checks.json').read_text())
                assert latest['uze_sha256'] == digest
                if latest['status'] != 'running':
                    report['checks'] = latest['checks']
                    break
                time.sleep(1)
        with lock:
            old = next((c for c in report['checks'] if key(c) == key(item)), None)
            if old is not None:
                item['previous_runs'] = old.get('previous_runs', []) + [
                    {k: old[k] for k in ('status','returncode','log','seconds')}]
                report['checks'].remove(old)
            report['checks'].append(item)
            save_report()
            print(item['status'], item['lane'], item['name'], flush=True)

    def lane(name, cases):
        for index, (check, args) in enumerate(cases):
            if selected and check != selected:
                continue
            assert hashlib.sha256(rom.read_bytes()).hexdigest() == digest, 'ROM changed during checks'
            if any(c['status']=='passed' and key(c)==(name,check,tuple(args)) for c in report['checks']):
                continue
            log = directory / f'{name}-{index:02d}-{check}.log'
            if log.exists():
                log = directory / f'{name}-{index:02d}-{check}-retry-{time.time_ns()}.log'
            started = time.monotonic()
            with log.open('w') as stream:
                result = subprocess.run([sys.executable, str(ROOT / 'tools' / (check + '.py')), *args],
                                        cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT)
            record({'lane': name, 'name': check, 'args': args,
                    'status': 'passed' if result.returncode == 0 else 'failed',
                    'returncode': result.returncode, 'log': str(log),
                    'seconds': round(time.monotonic() - started, 2)})

    # Real-time peer-clock throughput must not contend with unthrottled AVR
    # reference/endurance jobs. Keep all original gates and coverage intact.
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(lanes)-1) as pool:
        futures = [pool.submit(lane, name, cases) for name, cases in lanes.items() if name!='network-mouse']
        for future in futures:
            future.result()
    lane('network-mouse',lanes['network-mouse'])
    complete = len(report['checks']) == sum(len(cases) for cases in lanes.values())
    report['status'] = 'passed' if complete and all(c['status'] == 'passed' for c in report['checks']) else 'failed'
    save_report()
    raise SystemExit(0 if report['status'] == 'passed' else 1)


if __name__ == '__main__':
    main()
