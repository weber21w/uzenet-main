"""Play a consecutive campaign on the actual AVR ROM, then restart via results.

All course finishes, menu choices and continues use controller inputs. Every
gameplay update checks the complete native state, deadline/capacity/error flags
and stack guard. Composite/raster pixels are sampled every120 updates. Actual
Bootloader5 SD reprogramming and checked carry records connect the six courses.
No canonical, RNG, terminal, GPIO or UART state is injected.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path

os.environ.update(MM_WORLD_BLACK='1', MM_WORLD_HAZARD40='1', MM_TERRAIN_READY='1',
                  MM_CAMPAIGN_BANNERS='1', MM_ACTOR_PAIR_ART='1', MM_HAZARD40_ART='1')
from marble_effects_reference_v1 import reference
from marble_test_console_v1 import Console, symbols
from marble_emulation_picture_v1 import Picture

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / os.environ.get('MM_ONLINE_PROJECT', 'build/marble-emulation-v1-candidate1/rebuild/MarbleMadness')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--routes', required=True)
    p.add_argument('--out', required=True)
    p.add_argument('--players', type=int, choices=(1, 2), default=1)
    a = p.parse_args()
    out = ROOT / a.out
    assert not out.exists()
    out.mkdir(parents=True)
    game = json.loads((ROOT / os.environ.get('MM_ONLINE_GAME', 'build/marble-emulation-v1-candidate1/results.json')).read_text())
    names = json.loads((ROOT / a.routes).read_text())
    assert len(names) == 6
    w = reference()
    w.SOURCES.append('build/marble-viewport192-v4-silly600/confirmed_stage.c')
    lib = w.load()
    lib.SimAdvanceCourse.argtypes = [C.POINTER(w.Simulation), C.c_uint8]
    lib.SimAdvanceCourse.restype = C.c_uint8
    s = w.Simulation()
    assert lib.CampaignHostLoad(str(ROOT / 'build/campaign-terrain/course-0.mht4').encode())
    assert lib.SimInitCourse(C.byref(s), 0, a.players)
    bindings = [*w.SOURCES, str(Path(__file__).relative_to(ROOT)),
        'tools/marble_test_console_v1.py', 'tools/marble_emulation_picture_v1.py',
        'tools/marble_online_picture_v1.py', a.routes, *names]
    source_bindings = {n: hashlib.sha256((ROOT / n).read_bytes()).hexdigest() for n in bindings}
    (out / 'test-source').mkdir()
    for n in bindings:
        if n.startswith('tools/'):
            (out / 'test-source' / Path(n).name).write_bytes((ROOT / n).read_bytes())
    c, error, rows, courses, transitions, pictures = None, None, [], [], [], []
    minimum, restart, ending = 4096, False, False
    def canonical(mem=None):
        if mem is None:
            mem = c.memory(0, 4096)
        return mem[c.sym['game']:c.sym['game'] + 131] + c.read(
            'SPIRAM', 0xc9c0 + 224 * mem[c.sym['mm_world_live']], 221)
    def load(target):
        c.sym['request'] = 0xf030
        c.run('request')
        c.sym = symbols(PROJECT, 'manager')
        c.cmd('SET_INPUT 0 0 100000')
        c.run('main')
        c.run('mm_manager_ready')
        assert c.number('direct_campaign_target') == target
        assert c.number('direct_players') == a.players and not c.number('direct_online')
        c.sym['request'] = 0xf030
        c.run('request')
        c.sym = symbols(PROJECT, f'course-{target}')
    def continue_results(target):
        for seat in (0, 1):
            c.cmd(f'SET_INPUT {seat} 0 100000')
        for _ in range(2):
            c.run('mm_direct_field_end')
            c.run('mm_direct_field_begin')
        c.cmd('SET_INPUT 0 8 100000')
        c.run('MmCampaignLeave')
        load(target)
    try:
        c = Console(out, game)
        from check_marble_online_race_v5 import boot
        first = json.loads((ROOT / names[0]).read_text())[0]
        boot(c, 0, a.players, first)
        for course, name in enumerate(names):
            inputs = json.loads((ROOT / name).read_text())
            if course:
                c.cmd(f'SET_INPUT 0 {inputs[0][0]} 100000')
                c.cmd(f'SET_INPUT 1 {inputs[0][1]} 100000')
                c.run('main')
                c.run('mm_direct_boot_end')
            assert not c.number('direct_load_status') and canonical() == bytes(s), ('carried course entry', course)
            beginning = c.run('mm_direct_field_begin')
            sp = c.cmd('READ_REGS')['sp']
            c.poison_stack(sp)
            height = game['courses'][course]['height']
            picture = Picture(c, PROJECT, game, course, height, a.players, lib)
            needed = [('game',131),('mm_world_live',1),('direct_missed',2),
                ('direct_overflow',1),('direct_scene_error',1),('mm_terrain_status',1),
                ('driver_fault',1),('direct_used',1),('_end',sp-c.sym['_end'])]
            pages = sorted({((c.sym[n]+k)&4095)//256 for n,size in needed for k in range(size)})
            actual_inputs = []
            course_rows = []
            for tick, pads in enumerate(inputs):
                future = inputs[tick + 1] if tick + 1 < len(inputs) else [0, 0]
                for seat in (0, 1):
                    c.cmd(f'SET_INPUT {seat} {future[seat]} 100000')
                finish = c.run('mm_direct_field_end')
                if tick%120==0:
                    mem=c.memory(0,4096)
                else:
                    mem=bytearray(4096)
                    for page in pages:mem[page*256:(page+1)*256]=c.memory(page*256,256)
                lib.SimCampaignStep(C.byref(s), (C.c_uint16 * 2)(*pads))
                actual_inputs.append(pads)
                body = canonical(mem)
                assert body == bytes(s), ('campaign state', course, tick,
                    next((i for i, (x, y) in enumerate(zip(body, bytes(s))) if x != y), None))
                number = lambda n, size=1: int.from_bytes(mem[c.sym[n]:c.sym[n] + size], 'little')
                status = {n: number(n, 2 if n == 'direct_missed' else 1) for n in
                    ('direct_missed', 'direct_overflow', 'direct_scene_error', 'mm_terrain_status', 'driver_fault')}
                assert not any(status.values()), ('campaign status', course, tick, status)
                free = bytes(mem[at&4095] for at in range(c.sym['_end'],sp))
                room = next((i for i, value in enumerate(free) if value != 165), len(free))
                minimum = min(minimum, room)
                assert room >= 64, ('stack headroom', course, tick, room)
                row = dict(course=course, update=tick + 1, frame=s.frame, tiles=number('direct_used'),
                    cycles=(finish['cycle'] - beginning['cycle']) & 0xffffffff,
                    unused_stack=room, canonical_sha256=hashlib.sha256(body).hexdigest())
                rows.append(row)
                course_rows.append(row)
                complete = all(m.falling & 192 for m in s.player[:a.players])
                sample = tick % 120 == 0 and not complete
                display = picture.pixels(s, mem) if sample else None
                beginning = c.run('mm_direct_field_begin')
                if sample:
                    path = out / f'course-{course}-update-{tick + 1}.bmp'
                    picture.screenshot(path, display)
                    pictures.append(dict(course=course, update=tick + 1, pixel_errors=0))
                if (tick + 1) % 240 == 0:
                    print('CAMPAIGN RACE', course, tick + 1, '/', len(inputs), 'stack', minimum, flush=True)
                if complete:
                    break
            assert all(m.falling & 192 for m in s.player[:a.players])
            assert any(m.falling & 128 for m in s.player[:a.players]) and c.number('direct_results')
            (out / f'course-{course}-inputs.json').write_text(json.dumps(actual_inputs) + '\n')
            c.cmd('SCREENSHOT ' + str(out / f'course-{course}-results.bmp'))
            courses.append(dict(course=course, height=height, updates=len(course_rows),
                peak_tiles=max(r['tiles'] for r in course_rows),
                minimum_unused_stack=min(r['unused_stack'] for r in course_rows),
                outcome=[dict(finished=bool(m.falling & 128), timed_out=bool(m.falling & 64),
                    deaths=m.deaths, time=m.previous >> 9) for m in s.player[:a.players]],
                scores=list(s.score_units), state_sha256=hashlib.sha256(bytes(s)).hexdigest()))
            print('PASS carried course', courses[-1], flush=True)
            if course < 5:
                old = bytes(s)
                continue_results(course + 1)
                s.player[0].previous = (s.player[0].previous & ~511) | 8
                s.player[1].previous &= ~511
                assert lib.CampaignHostLoad(str(ROOT / f'build/campaign-terrain/course-{course + 1}.mht4').encode())
                assert lib.SimAdvanceCourse(C.byref(s), course + 1)
                transitions.append(dict(source=course, target=course + 1,
                    before_sha256=hashlib.sha256(old).hexdigest(), carry_expected_sha256=hashlib.sha256(bytes(s)).hexdigest()))
        # Results music advances while canonical gameplay stays frozen.
        terminal = canonical()
        for _ in range(50):
            c.frames(8)
            c.run('mm_direct_field_begin')
            if c.number('tag')==56:break
        assert canonical() == terminal and c.number('tag') == 56 and not c.number('driver_fault')
        ending = True
        continue_results(0)
        c.cmd('SET_INPUT 0 0 100000')
        c.cmd('SET_INPUT 1 0 100000')
        c.run('main')
        c.run('mm_direct_boot_end')
        assert lib.CampaignHostLoad(str(ROOT / 'build/campaign-terrain/course-0.mht4').encode())
        fresh = w.Simulation()
        assert lib.SimInitCourse(C.byref(fresh), 0, a.players)
        assert canonical() == bytes(fresh) and not c.number('direct_load_status')
        restart = True
        assert sorted(p.name for p in c.card.iterdir()) == ['MarbleMadness.uze']
        c.cmd('SCREENSHOT ' + str(out / 'restarted-practice.bmp'))
        print('PASS consecutive controller campaign', len(rows), 'updates; ending and restart', flush=True)
    except BaseException as e:
        error = repr(e)
        if c:
            (out / 'failed-sram.bin').write_bytes(c.memory(0, 4096))
            (out / 'failed-state.bin').write_bytes(canonical())
            c.cmd('SCREENSHOT ' + str(out / 'failure.bmp'))
        raise
    finally:
        assert all(hashlib.sha256((ROOT / n).read_bytes()).hexdigest() == h for n, h in source_bindings.items()), 'Test source changed during replay'
        report = dict(passed=error is None, error=error, scope=__doc__, rom_sha256=game['sha256'],
            emulator_sha256=c.emulator_sha256 if c else None, actual_controller_input=True,
            state_injected=False, terminal_state_injected=False, uart_injected=False,
            stack_poisoned=True, single_uze=True, players=a.players, total_updates=len(rows),
            minimum_unused_stack=minimum, ending_music=ending, final_restart=restart,
            consecutive_campaign_finished=len(courses) == 6, courses=courses,
            transitions=transitions, pictures=pictures, rows=rows,
            source_sha256=source_bindings)
        (out / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
        if c:
            c.close()


if __name__ == '__main__':
    main()
