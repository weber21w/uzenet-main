"""Run the Samurai Shodown IV checks on one build as a parallel job pool.

Usage: run_samsho4_tests.py [quick|full] [--build DIR] [--jobs N] [--fighters a,b] [--force]

quick (a few minutes, after each change): the 18 native checks, the console special moves of the fighters given (default: Haohmaru)
and a 300-tick lockstep of the C build against the assembly for all 13.
full (before installing a ROM): every console run for all 13 fighters (special
moves with pictures and with the stack, the CPU opponent, weapons, combos), the
six console checks, the 18 native checks and both full lockstep scripts.

Every job runs on its own emulator. Jobs start longest first, up to --jobs at
once (default: every core). A job that passed on the same ROM, program and
check script is skipped unless --force; results go to <build>/test-runs.json.
The lockstep needs the C reference beside the assembly build: --reference DIR
(default build/cut/ref) and --asm DIR (default build/cut/cur), both relinked
from the build with relink.sh.

The console runs use build/fast-emulator/src/cuzebox when it exists: CUzeBox
whose paused loop wakes on API input instead of sleeping 5 ms per command.
"""
import argparse, hashlib, json, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
NAMES = 'haohmaru genjuro kazuki jubei sogetsu kyoshiro ukyo shizumaru charlotte gaira hanzo amakusa zankuro'.split()
FAST = ROOT/'build/fast-emulator/src/cuzebox'
NEW = FAST if FAST.exists() else ROOT.parents[1]/'tools/CUzeboxEX/cuzebox'
OLD = ROOT/'build/gen-cue-pad-emulator/cuzebox'
NATIVE_DIR = 'rage ko_slow arts cpu weapons combos_native push cues collapse'.split()
NATIVE_OUT = 'guard system down_attack leaping healing recovery slash teleport recovery_contact'.split()
# Rough minutes each job took, to start the longest first.
COST = dict(lockstep=40, script=40, guard=13, smoke=9, camk=5, arts_pics=4, cpu_pics=3, arts_stack=3, combo_stack=2,
            cpu_stack=2, weapon_stack=2, load=1, load_sync=1, hit=1, lockstep_quick=3)


def digest(*paths):
    h = hashlib.sha256()
    for p in paths:
        p = Path(p)
        h.update(p.read_bytes() if p.exists() else b'-')
    return h.hexdigest()[:20]


def jobs(tier, build, fighters, reference, asm):
    """(name, script, command, environment) for each job of the tier."""
    out = []
    env = dict(SAMSHO4_TEST_OUT=str(build), SAMSHO4_ROM=str(build/'SAMSHO4.UZE'))
    legacy = dict(env, CUZEBOX=str(OLD), SAMSHO4_LEGACY_EMULATOR='1')
    pics = dict(env, CUZEBOX=str(NEW))
    def console(kind, script, names, extra, timeout=900):
        for n in names:out.append((f'{kind}:{n}', script, ['timeout', str(timeout), sys.executable, script], dict(extra, SAMSHO4_ART_FIGHTERS=n)))
    def native():
        for t in NATIVE_DIR:out.append((f'native:{t}', f'check_samsho4_{t}.py', ['timeout', '3000', sys.executable, f'check_samsho4_{t}.py', str(build)], {}))
        for t in NATIVE_OUT:out.append((f'native:{t}', f'check_samsho4_{t}.py', ['timeout', '3000', sys.executable, f'check_samsho4_{t}.py', '--output', str(build)], {}))
    lock = dict(env, CUZEBOX=str(NEW), SAMSHO4_TEST_OUT=str(reference), SAMSHO4_ASM_OUT=str(asm))
    if tier == 'quick':
        # The smoke test walks the whole frontend and ladder (7 minutes); it is in full.
        native()
        console('arts_pics', 'check_samsho4_arts_avr.py', fighters, pics)
        out.append(('lockstep_quick', 'check_samsho4_asm_lockstep.py', ['timeout', '1800', sys.executable, 'check_samsho4_asm_lockstep.py'],
                    dict(lock, SAMSHO4_LOCKSTEP_TICKS='300', SAMSHO4_LOCKSTEP_TAG='-quick', SAMSHO4_LOCKSTEP_JOBS='4')))
        return out
    console('arts_pics', 'check_samsho4_arts_avr.py', NAMES, pics)
    console('arts_stack', 'check_samsho4_arts_avr.py', NAMES, legacy)
    console('cpu_pics', 'check_samsho4_cpu_avr.py', NAMES, pics)
    console('cpu_stack', 'check_samsho4_cpu_avr.py', NAMES, legacy)
    console('weapon_stack', 'check_samsho4_weapons_avr.py', NAMES, legacy, 600)
    console('combo_stack', 'check_samsho4_combos_avr.py', NAMES, legacy)
    for name, script, extra in (('smoke', 'check_samsho4.py', {}), ('hit', 'check_samsho4_hit_direction.py', {}),
                                ('guard', 'check_samsho4_guard_avr.py', {}), ('camk', 'check_samsho4_camera_knockdown.py', {}),
                                ('load', 'check_samsho4_loading.py', {}),
                                ('load_sync', 'check_samsho4_loading.py', dict(SAMSHO4_LOAD_SYNC='1', SAMSHO4_LOADING_REPORT='loading-sync-checks.json'))):
        out.append((name, script, ['timeout', '1800', sys.executable, script], dict(pics, **extra)))
    native()
    out.append(('lockstep', 'check_samsho4_asm_lockstep.py', ['timeout', '7000', sys.executable, 'check_samsho4_asm_lockstep.py'],
                dict(lock, SAMSHO4_LOCKSTEP_TICKS='1500', SAMSHO4_LOCKSTEP_JOBS='4')))
    out.append(('script', 'check_samsho4_asm_lockstep.py', ['timeout', '7000', sys.executable, 'check_samsho4_asm_lockstep.py'],
                dict(lock, SAMSHO4_LOCKSTEP_SCRIPT='1', SAMSHO4_LOCKSTEP_TAG='-script2', SAMSHO4_LOCKSTEP_TICKS='1440', SAMSHO4_LOCKSTEP_JOBS='4')))
    return out


def failed_output(name, text):
    """Console runs print one dict per case; a case is bad on an error, a missed frame, an underrun or a move not cast."""
    import ast
    bad = []
    for line in text.splitlines():
        if line.startswith('{') and "'fighter'" in line:
            try:c = ast.literal_eval(line)
            except (ValueError, SyntaxError):continue
            if c.get('error') or c.get('missed') or any(c.get('underruns') or []) or c.get('cast') is False:bad.append(line[:200])
        elif 'Traceback' in line or line.startswith('FAILED'):bad.append(line[:200])
    return bad


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('tier', nargs='?', default='quick', choices=('quick', 'full'))
    p.add_argument('--build', type=Path, default=ROOT/'build/samsho4-small')
    p.add_argument('--reference', type=Path, default=ROOT/'build/cut/ref')
    p.add_argument('--asm', type=Path, default=ROOT/'build/cut/cur')
    p.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    p.add_argument('--fighters', default='haohmaru')
    p.add_argument('--force', action='store_true')
    a = p.parse_args()
    build = a.build.resolve(); logs = build/'test-logs'; logs.mkdir(exist_ok=True)
    record_path = build/'test-runs.json'
    record = json.loads(record_path.read_text()) if record_path.exists() else {}
    work = jobs(a.tier, build, a.fighters.split(','), a.reference.resolve(), a.asm.resolve())
    work.sort(key=lambda j:-COST.get(j[0].split(':')[0], 1))
    rom = digest(build/'SAMSHO4.UZE', build/'SFA2-walk.elf')
    lock_inputs = digest(a.reference/'SFA2-walk.elf', a.asm/'SFA2-walk.elf', a.asm/'SAMSHO4.UZE')
    results = {}; start = time.monotonic()

    def run(job):
        name, script, command, extra = job
        key = digest(TOOLS/script, TOOLS/'emulator_api.py')+(lock_inputs if 'lockstep' in name or name == 'script' else rom)
        if not a.force and record.get(name, {}).get('key') == key and record[name].get('passed'):
            return name, dict(record[name], skipped=True)
        began = time.monotonic()
        done = subprocess.run(command, cwd=TOOLS, env={**os.environ, **extra}, capture_output=True, text=True)
        text = done.stdout+done.stderr
        (logs/(name.replace(':', '-')+'.txt')).write_text(text)
        bad = failed_output(name, text)
        if done.returncode and not bad:bad = [f'exit {done.returncode}: '+(text.strip().splitlines() or [''])[-1][:200]]
        # A console run that printed no case at all did not run.
        if ':' in name and not name.startswith('native') and "'fighter'" not in text and '"fighter"' not in text:bad = bad or ['no cases ran']
        seconds = round(time.monotonic()-began, 1)
        print(f'{"ok  " if not bad else "FAIL"} {name:28} {seconds:7.1f} s', flush=True)
        return name, dict(key=key, passed=not bad, seconds=seconds, failures=bad[:8])

    with ThreadPoolExecutor(a.jobs) as pool:
        for name, result in pool.map(run, work):results[name] = result
    # Checks that report through a JSON file rather than their exit status:
    # any written during this run must pass (older files are not this run's).
    began = time.time()-(time.monotonic()-start)
    for report in sorted(build.glob('*checks*.json')):
        if report.stat().st_mtime < began:continue
        try:
            data = json.loads(report.read_text()); passed = data.get('passed', True) if isinstance(data, dict) else True
        except ValueError:passed = False
        if passed is False:results[f'report:{report.name}'] = dict(passed=False, failures=[str(report)])
    for name, result in results.items():
        if not result.get('skipped') and not name.startswith('report:'):record[name] = result
    record_path.write_text(json.dumps(record, indent=1)+'\n')
    failed = {n: r['failures'] for n, r in results.items() if not r['passed']}
    skipped = sum(1 for r in results.values() if r.get('skipped'))
    print(f'{a.tier}: {len(results)} jobs, {skipped} skipped as unchanged, {len(failed)} failed, '
          f'{time.monotonic()-start:.0f} s wall on {a.jobs} workers')
    for n, f in failed.items():print('FAILED', n, *f, sep='\n  ')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
