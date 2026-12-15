#!/usr/bin/env python3
"""Exercise production game code, adapter and shared firmware on the host."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT.parents[1] / 'custom-firmware'
OUT = ROOT / 'default/tests'
OUT.mkdir(exist_ok=True)
common = ['cc', '-std=c99', '-O1', '-g', '-Wall', '-Wextra', '-Wno-misleading-indentation', '-Wno-array-parameter', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie', '-I'+str(ROOT/'tests/include'), '-I'+str(FW/'client'), '-I'+str(FW/'include')]
for name, extra in [('sound', []), ('controls', [ROOT/'Controls.c']), ('flight', [ROOT/'Flight.c']), ('game', [ROOT/'Controls.c', ROOT/'Flight.c', ROOT/'Sound.c']), ('authority', [ROOT/'Controls.c', ROOT/'Flight.c', ROOT/'Sound.c']), ('network', [ROOT/'Controls.c', FW/'client/un_minimal.c', FW/'src/un_wire.c'])]:
    exe = OUT / name
    subprocess.run([*common, '-DQP_HOST_TEST', '-Wno-unused-function', ROOT/f'tests/test_{name}.c', ROOT/'tests/support.c', *extra, '-o', exe], check=True)
    subprocess.run([exe], check=True)
# Also exercise the installed firmware's actual four-seat reconciliation,
# pacing, deferred replies, delayed input, CRC and retained serial transactions.
backend = [FW/('src/un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob','scores')]
exe = OUT/'transport'
subprocess.run([*common, '-DQP_HOST_TEST', ROOT/'tests/test_transport.c', ROOT/'tests/support.c', ROOT/'Controls.c', FW/'client/un_minimal.c', *backend, FW/'tests/relay_crypto.c', '-lcrypto', '-o', exe], check=True)
subprocess.run([exe], check=True)
for name in ('endpoint', 'minimal_protocol'):
    exe = OUT / name
    sources = backend + [FW/'tests/relay_crypto.c', FW/f'tests/test_{name}.c']
    if name == 'minimal_protocol':
        sources += [FW/'client/un_minimal.c', FW/'src/un_session.c']
    subprocess.run([*common, *sources, '-lcrypto', '-o', exe], check=True)
    subprocess.run([exe], check=True)
# Cold 9600 link/current-baud handoff and cooperative cancellation helpers.
BOOT = ROOT.parents[1] / 'uzenet-uzebox-client'
for name in ('boot_client', 'boot_cancel'):
    exe = OUT / name
    subprocess.run([*common, '-D_GNU_SOURCE', '-I'+str(BOOT), BOOT/'uzenet_boot_client.c', BOOT/f'tests/test_{name}.c', '-o', exe], check=True)
    subprocess.run([exe], check=True)
