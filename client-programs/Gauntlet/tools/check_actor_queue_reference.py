"""Probe the original actor dispatcher with independently varied queue loads.

Executes original player/actor code, without replacement actor routines or
NMI emulation. Queue occupancy is varied immediately before actor dispatch;
this tests its admission rule, not how the NMI drains the drawing queue.
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'build/python'))
from py65.devices.mpu6502 import MPU

ROM = list((ROOT / 'build/characters/right-game.cpu').read_bytes())
RAM = (ROOT / 'build/tas/reference.ram').read_bytes()
PRG = (ROOT / 'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(ROM[0x8000:0xa000]) == PRG[8192:16384]


def probe(update, pending):
    mem = ROM.copy()
    mem[:2048] = RAM[(update - 1) * 2048:update * 2048]
    cpu = MPU(memory=mem)
    cpu.pc, cpu.x, cpu.sp = 0xc49a, 0, 0xfd
    entered = False
    order = []
    enqueues = []
    for _ in range(100000):
        if cpu.pc == 0x98fd:
            assert not entered
            entered = True
            mem[0x6e] = (mem[0x6f] + pending) & 15
        if entered and cpu.pc in (0x8fc0, 0x9aab):
            order.append(dict(slot=cpu.y, kind=mem[0x400 + cpu.y],
                              pending=(mem[0x6e] - mem[0x6f]) & 15))
        if cpu.pc == 0xc4d5:
            assert entered
            return dict(order=order, enqueues=enqueues,
                        final_pending=(mem[0x6e] - mem[0x6f]) & 15,
                        cursor=mem[0x75], column=mem[0x85],
                        columns_remaining=mem[0x86])
        before = mem[0x6e]
        cpu.step()
        if entered and mem[0x6e] != before:
            enqueues.append((mem[0x6e] - mem[0x6f]) & 15)
    raise AssertionError(hex(cpu.pc))


cases = []
for update in (142, 160, 178, 179, 287, 311, 329, 347, 365, 383, 401, 419):
    probes = [probe(update, pending) for pending in range(4)]
    for pending, result in enumerate(probes):
        assert all(actor['pending'] < 3 for actor in result['order']), (update, pending, result)
        if pending == 3:
            assert not result['order'] and not result['enqueues'], (update, result)
            assert result['final_pending'] == 3
    cases.append(dict(update=update, probes=probes))

for update in (311, 419):
    probes = next(case['probes'] for case in cases if case['update'] == update)
    assert [actor['slot'] for actor in probes[0]['order']][:2] == [60, 84]
    assert [actor['slot'] for actor in probes[2]['order']] == [60]

report = dict(passed=True, cases=cases, probe_count=len(cases) * 4,
              scope='Original actor admission under 0..3 pending tile commands; '
                    'no NMI queue-consumption or native equivalence claim')
(ROOT / 'build/actor-queue-reference.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(dict(passed=True, probes=report['probe_count'], scope=report['scope']), indent=2))
