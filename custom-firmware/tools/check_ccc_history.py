#!/usr/bin/env python3
"""Packet, lifetime and encoder-work checks for adaptive CCC history.

Optional --reference compares against the raw-history run-mode commit;
--upstream compares legacy packets against firmware without mode 0x0c.
"""
from pathlib import Path
import argparse, hashlib, json, os, shlex, subprocess

fw = Path(__file__).resolve().parents[1]
repo = fw.parent
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--reference')
ap.add_argument('--upstream')
ap.add_argument('--sanitize', action='store_true')
a = ap.parse_args()
d = fw / 'build/ccc-history'
d.mkdir(parents=True, exist_ok=True)
cc = shlex.split(os.environ.get('CC', 'cc'))
flags = ['-std=c99', '-O0', '-fwrapv']
if a.sanitize:
    flags += ['-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
env = dict(os.environ)

def run(args, **kwargs):
    return subprocess.check_output(args, env=env, **kwargs)

def compile_to(out, inc, *sources):
    run([*cc, *flags, '-I'+str(inc), '-I'+str(fw/'include'),
         *map(str, sources), '-o', str(out)])

def snapshot(ref, folder):
    folder.mkdir(exist_ok=True)
    for name in ['include/uzenet_coproc.h', 'src/uzenet_coproc.c']:
        (folder/Path(name).name).write_bytes(run(
            ['git', 'show', ref+':custom-firmware/'+name], cwd=repo))
    return folder/'uzenet_coproc.c', folder

cpu = d/'cpu.o'
run([*cc, *flags, '-I'+str(fw/'include'), '-c',
     str(fw/'src/uzenet_coproc_cpu.c'), '-o', str(cpu)])
variants = [('current', fw/'src/uzenet_coproc.c', fw/'include')]
for label, ref in [('reference', a.reference), ('upstream', a.upstream)]:
    if ref:
        src, inc = snapshot(ref, d/label)
        variants.append((label, src, inc))
results = {}
for name, src, inc in variants:
    obj = d/(name+'.o')
    run([*cc, *flags, '-I'+str(inc), '-I'+str(fw/'include'),
         '-c', str(src), '-o', str(obj)])
    exe = d/(name+'-packets')
    compile_to(exe, inc, fw/'tests/ccc_history_packets.c', obj, cpu)
    packet = d/(name+'.bin')
    if name == 'upstream':
        saved = env.get('CCC_LEGACY_ONLY'); env['CCC_LEGACY_ONLY'] = '1'
    run([str(exe), str(packet)])
    if name == 'upstream':
        if saved is None: env.pop('CCC_LEGACY_ONLY')
        else: env['CCC_LEGACY_ONLY'] = saved
    data = packet.read_bytes()
    results[name] = {'packet_bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
    if name == 'reference':
        assert data == (d/'current.bin').read_bytes()
    if name == 'upstream':
        env['CCC_LEGACY_ONLY'] = '1'
        run([str(d/'current-packets'), str(d/'current-legacy.bin')])
        env.pop('CCC_LEGACY_ONLY')
        assert data == (d/'current-legacy.bin').read_bytes()
    if name != 'upstream':
        # Count wrapper calls on a separate instrumented copy, never in firmware.
        instrumented = d/(name+'-work.c')
        text = src.read_text()
        needle = '    btc4_encode_block(fb,ctx->fb_w,ctx->fb_h,x,y,out);'
        assert text.count(needle) == 1
        instrumented.write_text('unsigned long long ccc_encoder_calls;\n'+
                                text.replace(needle, '    ccc_encoder_calls++;\n'+needle))
        work = d/(name+'-work')
        compile_to(work, inc, fw/'tests/ccc_history_work.c', instrumented, cpu)
        results[name]['work'] = json.loads(run([str(work)]))

oracle = d/'oracle'
compile_to(oracle, fw/'include', fw/'tests/ccc_runs_test.c', cpu)
results['oracle'] = json.loads(run([str(oracle)]))
env['CCC_TEST_NO_HISTORY'] = '1'
results['history_allocation_failure'] = json.loads(run([str(oracle)]))
value = {'passed': True, 'widths': 256, 'height': 21,
         'frames_per_width_and_scenario': 24, 'scenarios': 4,
         'sanitizers_enabled': a.sanitize, 'physical_hardware_tested': False,
         'results': results}
(d/'validation.json').write_text(json.dumps(value, indent=2)+'\n')
print(json.dumps(value))
