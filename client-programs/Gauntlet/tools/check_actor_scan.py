"""Differential test: shared C scan core versus original NES instructions.

Original actor routines run on both sides; this isolates scheduler behavior.
No expected actor outcomes are injected. Queue-drain checks execute the actual
NMI drawing loop, including its PPU stores, but don't model PPU rendering.
Build tools/actor_scan_host.c to build/actor_scan_host.exe before running.
"""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'build/python'))
from py65.devices.mpu6502 import MPU

ROM = list((ROOT / 'build/characters/right-game.cpu').read_bytes())
PRG = (ROOT / 'assets/Gauntlet (USA).nes').read_bytes()[16:]
RAM = (ROOT / 'build/tas/reference.ram').read_bytes()
assert bytes(ROM[0x8000:0xa000]) == PRG[8192:16384]
ENTRIES = (0x98cb, 0x8fc0, 0x9aab, 0x9038, 0xa7bd, 0x9a15)
# Scratch registers/stack are implementation details; these are persistent
# scheduler, actor, queue, inventory, health, and spatial-list state.
FIELDS = ([1, 4, 0x65, 0x6e, 0x6f, 0x73, 0x75, 0x81, 0x85, 0x86, 0xdc]
          + list(range(0xa6, 0xc8)) + list(range(0x100, 0x180))
          + list(range(0x300, 0x680)))


def run(mem, entry, slot=0, stop=0x7fff, record=False):
    cpu = MPU(memory=mem)
    cpu.pc, cpu.y, cpu.sp = entry, slot, 0xfd
    mem[0x1fe:0x200] = [0xfe, 0x7f]
    calls = []
    for _ in range(200000):
        if cpu.pc == stop:
            return calls
        if record and cpu.pc in ENTRIES:
            calls.append((cpu.pc, cpu.y if cpu.pc != 0x98cb else 0))
        cpu.step()
    raise AssertionError(('execution limit', hex(entry), hex(cpu.pc)))


def main():
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    proc = subprocess.Popen([str(ROOT / 'build/actor_scan_host.exe')],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            text=True, startupinfo=startup)
    cases = []
    try:
        # Sample throughout the trace, plus previous regressions and the new
        # hit. Pending loads are counterfactual inputs, not TAS corrections.
        updates = sorted(set(range(1, 601, 5)) | {111, 112, 142, 160, 178, 179,
                         193, 212, 287, 311, 329, 347, 365, 383, 401, 419})
        for update in updates:
            initial = ROM.copy()
            initial[:2048] = RAM[(update-1)*2048:update*2048]
            # Run player movement/camera calculation, stopping at dispatch.
            # Some snapshots are exit transitions and bypass actor dispatch.
            cpu = MPU(memory=initial)
            cpu.pc, cpu.x, cpu.sp = 0xc49a, 0, 0xfd
            for _ in range(200000):
                if cpu.pc in (0x98fd, 0xc4d5):
                    break
                cpu.step()
            else:
                raise AssertionError(('player execution limit', update))
            if cpu.pc != 0x98fd:
                continue
            for potion in (False, True):
                for pending in range(4):
                    mem = initial.copy()
                    mem[4] = (mem[4] & ~64) | (64 if potion else 0)
                    mem[0x6e] = (mem[0x6f] + pending) & 15
                    expected = mem.copy()
                    expected_calls = run(expected, 0x98fd, record=True)
                    proc.stdin.write('S ' + bytes(mem[:2048]).hex() + '\n')
                    proc.stdin.flush()
                    calls = []
                    for _ in range(1000):
                        line = proc.stdout.readline().split()
                        assert line, ('host terminated', proc.poll())
                        if line[0] == 'D':
                            actual = bytes.fromhex(line[1])
                            break
                        assert line[0] == 'A'
                        entry, slot = int(line[1], 16), int(line[2], 16)
                        calls.append((entry, slot))
                        mem[:2048] = bytes.fromhex(line[3])
                        run(mem, entry, slot)
                        proc.stdin.write(bytes(mem[:2048]).hex() + '\n')
                        proc.stdin.flush()
                    else:
                        raise AssertionError('Host dispatch did not terminate')
                    diff = [(hex(a), actual[a], expected[a]) for a in FIELDS if actual[a] != expected[a]]
                    assert calls == expected_calls, (update, potion, pending, calls, expected_calls)
                    assert not diff, (update, potion, pending, diff[:20])
                    cases.append(dict(update=update, potion=potion, pending=pending, actions=len(calls)))
        proc.stdin.write('Q\n');proc.stdin.flush()
        drains = bytes.fromhex(proc.stdout.readline())
        assert len(drains) == 4096
        drain_cases = 0
        for clock in range(256):
            for pending in range(16):
                mem = ROM.copy()
                mem[0x8000:0xa000] = PRG[:8192]
                mem[:2048] = [0] * 2048
                mem[9], mem[0x6e] = clock, pending
                run(mem, 0x804a, stop=0x80e1)
                assert mem[0x6f] == drains[clock*16+pending], (clock, pending, mem[0x6f])
                drain_cases += 1
    finally:
        proc.stdin.close()
        proc.wait(timeout=10)
        proc.stdout.close()
    report = dict(passed=True, scan_cases=len(cases), drain_cases=drain_cases,
                  core_sha256=hashlib.sha256((ROOT/'actor_scan.h').read_bytes()).hexdigest(),
                  scope='C scheduler versus original dispatch, original actor callbacks on both sides; '
                        'not native monster behavior, renderer performance, or full TAS equivalence', cases=cases)
    (ROOT/'build/actor-scan-reference.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k != 'cases'}, indent=2))


if __name__ == '__main__':
    main()
