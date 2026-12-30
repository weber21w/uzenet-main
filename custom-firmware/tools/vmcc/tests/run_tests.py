#!/usr/bin/env python3
"""Differential tests for vmcc.

Each tests/t_*.c is built twice: natively with the host C compiler, and with
vmcc (without and with opt.py), run on the firmware's own VM (uzenet_coproc.c) through tools/vmcc/vmrun.c.
Both write results into out[]; the two lists must be identical.

usage: run_tests.py [-k NAME] [--keep DIR]
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
VMCC_DIR = os.path.dirname(HERE)
FW = os.path.abspath(os.path.join(VMCC_DIR, '..', '..'))
sys.path.insert(0, VMCC_DIR)
import vmcc  # noqa: E402


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if r.returncode not in (0,):
        raise RuntimeError('%s failed (%d):\n%s%s' % (cmd[0], r.returncode, r.stdout, r.stderr))
    return r.stdout


def build_vmrun(work, cc):
    exe = os.path.join(work, 'vmrun')
    run([cc, '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(FW, 'include'),
         os.path.join(FW, 'src', 'uzenet_coproc.c'), os.path.join(FW, 'src', 'uzenet_coproc_cpu.c'),
         os.path.join(VMCC_DIR, 'vmrun.c'), '-o', exe])
    return exe


def host_result(src, work, cc):
    exe = os.path.join(work, os.path.basename(src)[:-2] + '.host')
    obj = exe + '.o'
    inc = ['-I', os.path.join(VMCC_DIR, 'include'), '-I', HERE, '-Dmain=vm_main']
    # gcc 11 with -fwrapv has been seen to divide by -1 where the source can't
    # (fuzz seeds 1058 and 1082); retry with the sanitizer build, which agrees
    # with the plain C semantics.
    for flags, link in ((['-O1', '-fwrapv'], []),
                        (['-O0', '-fwrapv', '-fsanitize=undefined'], ['-fsanitize=undefined'])):
        run([cc, '-std=c99', '-w'] + flags + inc + ['-c', src, '-o', obj])
        run([cc, '-std=c99', obj, os.path.join(HERE, 'host_main.c'), '-o', exe] + link)
        r = subprocess.run([exe], capture_output=True, text=True)
        if r.returncode == 0:
            break
    else:
        raise RuntimeError('native build of %s crashed' % src)
    vals = [int(x) for x in r.stdout.split()]
    if vals[0] > 256:
        raise RuntimeError('test writes %d values; out[] holds 256' % vals[0])
    return vals[1:1 + vals[0]]


def vm_result(src, work, vmrun, opts):
    res = vmcc.compile_files([src], include_dirs=[HERE], **opts)
    name = os.path.join(work, os.path.basename(src)[:-2])
    vmcc.write_outputs(res, name, 'T', True)
    syms = res['data_syms']
    out_a, n_a = syms['out'], syms['nout']
    assert n_a == out_a + 1024
    o = run([vmrun, name + '.code.bin', name + '.data.bin',
             '--entry', str(res['entries']['main']), '--out', '%d:%d' % (out_a, 1028)])
    status = o.split('\n')[0]
    if not status.startswith('status=halted'):
        raise RuntimeError('VM did not halt: ' + status)
    raw = bytes.fromhex(o.split('out=')[1].strip())
    n = int.from_bytes(raw[1024:1028], 'little', signed=True)
    vals = [int.from_bytes(raw[4 * i:4 * i + 4], 'little', signed=True) for i in range(n)]
    steps = int(status.split('steps=')[1].split()[0])
    return vals, steps, len(res['words']) * 2


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-k', help='only tests whose name contains this')
    ap.add_argument('--keep', help='keep build files in this directory')
    ap.add_argument('--fuzz', type=int, default=8, help='number of random expression programs (default 8)')
    ap.add_argument('--fuzz-seed', type=int, default=0,
                    help='first fuzz seed (seeds >= 1000 make deeper expressions)')
    a = ap.parse_args()
    cc = os.environ.get('CC', 'cc')
    work = a.keep or tempfile.mkdtemp(prefix='vmcc-test-')
    os.makedirs(work, exist_ok=True)
    vmrun = build_vmrun(work, cc)
    tests = sorted(os.path.join(HERE, f) for f in os.listdir(HERE)
                   if f.startswith('t_') and f.endswith('.c'))
    import fuzz
    for seed in range(a.fuzz_seed, a.fuzz_seed + a.fuzz):
        p = os.path.join(work, 't_fuzz%d.c' % seed)
        with open(p, 'w') as f:
            f.write(fuzz.program(seed))
        tests.append(p)
    if a.k:
        tests = [t for t in tests if a.k in t]
    fails = 0
    for t in tests:
        src = t
        t = os.path.basename(t)
        try:
            want = host_result(src, work, cc)
            for label, opts in ((' -O0', {'optimize': False}), ('', {'optimize': True})):
                got, steps, code = vm_result(src, work, vmrun, opts)
                if got != want:
                    fails += 1
                    first = next((i for i in range(max(len(got), len(want)))
                                  if i >= len(got) or i >= len(want) or got[i] != want[i]), None)
                    print('FAIL %s%s: %d values vs %d expected; first difference at out[%s]: got %s want %s'
                          % (t, label, len(got), len(want), first,
                             got[first] if first is not None and first < len(got) else '-',
                             want[first] if first is not None and first < len(want) else '-'))
                else:
                    print('ok   %-12s%-14s %4d values  %6d steps  %5d code bytes'
                          % (t, label, len(got), steps, code))
        except Exception as e:     # report and keep going
            fails += 1
            print('FAIL %s: %s' % (t, e))
    if not a.keep:
        shutil.rmtree(work, ignore_errors=True)
    print('%d failure(s)' % fails if fails else 'all tests passed')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
