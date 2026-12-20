"""Run original-quota mission clears on AVR with differential checks.

Health/ammunition refills and absolute auto-aim are explicit test fixtures.
They do not change production rules or constitute an unassisted playthrough.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
import shutil
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor
from types import SimpleNamespace

from check import Emulator, OUT
from check_campaign import aim, compile_reference, SourceGame
from check_campaign_avr import enter_stage, put
from check_game import Game, Input
from check_game_30 import logical_diffs


class View:
    def __init__(self, game):
        self.sms = SimpleNamespace(ram=game.ram)

    def get(self, address):
        return self.sms.ram[address - 0xc000]


def case(lib, stage, players, limit, directory):
    e = Emulator(OUT / directory / f'{stage}-{players}')
    a = e.api
    started = time.monotonic()
    try:
        sample = enter_stage(e, stage, players)
        disassembly = subprocess.check_output(['avr-objdump', '-d', str(OUT / 'OPWOLF.elf')], text=True)
        returns = set()
        for line in disassembly.splitlines():
            if '<WolfGameSample>' in line and ('\tcall\t' in line or '\trcall\t' in line):
                returns.add((int(line.split(':', 1)[0], 16) + (2 if '\trcall\t' in line else 4)) // 2)
        expected = Game()
        lib.WolfGameInitStage(C.byref(expected), stage)
        source = SourceGame(stage=stage) if players == 1 else None
        if stage == 5:
            expected.ram[0x14d] = 5
            put(e, 0x14d, [5])
            if source:
                source.set(0xc14d, 5)
        phases = set()
        committed = 0
        counter_sizes = {'wolf_late_draws': 2, 'wolf_audio_underruns': 1,
                         'video_misses': 1, 'wolf_lost_inputs': 1, 'wolf_error': 1}
        counter_commands = [f'READ_MEM SRAM {e.sym[name] & 4095} {size}'
                            for name, size in counter_sizes.items()]
        counter_start = counter_previous = None
        counters = dict.fromkeys(counter_sizes, 0)

        def measure_counters():
            nonlocal counter_start, counter_previous
            current = {name: int.from_bytes(bytes(reply['values']), 'little')
                       for name, reply in zip(counter_sizes, a.commands(counter_commands))}
            if counter_start is None:
                counter_start = current.copy()
            else:
                for name, size in counter_sizes.items():
                    counters[name] += (current[name] - counter_previous[name]) & ((1 << (8 * size)) - 1)
            counter_previous = current
            assert not any(current[n] for n in ('video_misses', 'wolf_lost_inputs', 'wolf_error')), current
            if any(counters.values()):
                failure = {'stage': stage, 'players': players, 'sample': tick,
                           'counter_start': counter_start, 'counter_end': current, 'counters': counters}
                (e.folder / 'timing-failure.json').write_text(json.dumps(failure, indent=2) + '\n')
                (e.folder / 'timing-failure-game.bin').write_bytes(a.memory('SRAM', e.sym['wolf_game'], 1449))
                raise AssertionError(('Combat timing regression', failure))

        for tick in range(limit):
            a.command('STEP_INTO')
            a.command(f'RUN_TO {sample // 2}')
            a.wait()
            if tick % 32 == 0:
                measure_counters()
            # Only refill at the start of a complete world interval, in all
            # compared models. Keep original quotas, actors and timers.
            if not expected.first:
                for off, value in ((0x105, 0), (0x116, 0x20), (0x118, 9), (0x119, 9)):
                    expected.ram[off] = value
                    put(e, off, [value])
                    if source:
                        source.set(0xc000 + off, value)
                if players == 3:
                    expected.damage[:] = [0, 0]
                    expected.second_weapon[:3] = [0x20, 9, 9]
                    put(e, Game.damage.offset, [0, 0])
                    put(e, Game.second_weapon.offset, [0x20, 9, 9])
            register_state = a.command('READ_REGS')
            regs = register_state['regs']
            assert regs[20] == players, ('Unexpected player join', stage, players, tick, regs[20])
            inputs = (Input * 2).from_buffer_copy(a.memory('SRAM', regs[22] | regs[23] << 8, 8))
            if source:
                source.tick(inputs[0].x, inputs[0].y, inputs[0].buttons)
            lib.WolfGameSample(C.byref(expected), inputs, players)
            sp = register_state['sp']
            stack = a.memory('SRAM', sp + 1, 2)
            candidates = {int.from_bytes(stack, order) for order in ('big', 'little')} & returns
            assert len(candidates) == 1, (list(stack), returns)
            a.command(f'RUN_TO {candidates.pop()}')
            a.wait()
            actual = a.memory('SRAM', e.sym['wolf_game'], 1449)
            reference = bytes(expected)[:1449]
            diffs = logical_diffs(reference[:0x580], actual[:0x580])
            assert not diffs, ('AVR full clear', stage, players, tick, diffs[:25],
                               'extension', list(reference[0x580:]), list(actual[0x580:]))
            assert actual[0x580:] == reference[0x580:], ('AVR extension state', stage, players, tick)
            assert not expected.fault, (stage, players, tick, expected.fault, hex(expected.fault_address))
            if tick & 1:
                committed += 1
                if source:
                    diffs = logical_diffs(source.sms.ram[:0x580], actual[:0x580])
                    assert not diffs, ('SMS full clear', stage, tick, diffs[:25])
                phase = tuple(expected.ram[p] for p in (0x136, 0x130, 0x135, 0x155))
                if phase not in phases:
                    (e.folder / ('phase-' + '-'.join(map(str, phase)) + '.bin')).write_bytes(actual)
                phases.add(phase)
                if expected.ram[0x40] and expected.ram[0x1f4]:
                    break
            # Drive future sampled input; compare the actual consumed pair,
            # including the foreground/VSYNC pipeline delay, above.
            target = aim(View(expected), tick + 1)
            second = target if players == 3 else Input(160, 72, 0, 0)
            e.write('wolf_test_inputs', bytes(target) + bytes(second))
            if tick and tick % 512 == 0:
                print('AVR quota clear', stage + 1, 'players', players, 'sample', tick,
                      'quotas', [hex(expected.ram[p]) for p in (0x170, 0x172, 0x174)], flush=True)
        else:
            raise AssertionError(('AVR mission did not finish', stage, players, limit,
                                  list(expected.ram[0x170:0x176]), sorted(phases)))
        assert expected.ram[0x40] == 1, ('AVR mission failed', stage, players, tick, expected.ram[0x40])
        measure_counters()
        a.screenshot(e.folder / 'clear.png')
        result = {'stage': stage, 'players': players, 'input_samples': tick + 1,
                  'committed_intervals_compared': committed, 'original_quota_clear': True,
                  'source_rom_compared': source is not None, 'resource_refill_fixture': True,
                  'absolute_auto_aim_fixture': True, 'phases': sorted(phases),
                  'rescued': expected.ram[0x14c], 'escaped': expected.ram[0x14e],
                  'counters': counters, 'counter_start': counter_start, 'counter_end': counter_previous,
                  'timing_scope': 'First combat sample entry through final clear sample return; loading excluded; absolute input override bypasses physical polling',
                  'elapsed_seconds': round(time.monotonic() - started, 2)}
        (e.folder / 'checks.json').write_text(json.dumps(result, indent=2) + '\n')
        print('AVR original quota clear passed:', json.dumps(result), flush=True)
        return result
    finally:
        e.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--stages', type=int, nargs='+', default=list(range(6)))
    parser.add_argument('--players', type=int, nargs='+', choices=(1, 3), default=[1, 3])
    parser.add_argument('--limit', type=int, default=18000)
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--output', default='campaign-clear-avr-checks.json')
    parser.add_argument('--directory', default='campaign-clear-avr-v2')
    args = parser.parse_args()
    assert all(0 <= stage < 6 for stage in args.stages)
    reference_path = compile_reference()._name

    def run(pair):
        stage, players = pair
        path = OUT / f'campaign-clear-reference-{os.getpid()}-{stage}-{players}.so'
        shutil.copy2(reference_path, path)
        lib = C.CDLL(str(path))
        lib.WolfGameInitStage.argtypes = [C.POINTER(Game), C.c_uint8]
        lib.WolfGameSample.argtypes = [C.POINTER(Game), C.POINTER(Input), C.c_uint8]
        return case(lib, stage, players, args.limit, args.directory)

    with ThreadPoolExecutor(max_workers=max(1, min(6, args.jobs))) as pool:
        cases = list(pool.map(run, [(stage, players) for stage in args.stages for players in args.players]))
    report = {'status': 'passed', 'uze_sha256': hashlib.sha256((OUT / 'OPWOLF.UZE').read_bytes()).hexdigest(),
              'scope': 'Actual AVR original-quota clears; every consumed sample compared with C; solo commits also compared with executed SMS instructions',
              'unassisted_playthrough': False, 'hardware_tested': False, 'cases': cases}
    (OUT / args.output).write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
