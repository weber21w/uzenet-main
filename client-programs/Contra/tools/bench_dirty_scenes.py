"""Compare renderer work on identical snapshots from the co-op input route.

This is a diagnostic microbenchmark. Full network qualification remains in
check_network_game.py; injecting paused snapshots does not qualify deadlines.
"""
import bisect, ctypes as C, hashlib, json, os, shutil, socket, subprocess, time
from pathlib import Path
from emulator_api import Api
from gameplay_types import Game

R = Path(__file__).resolve().parents[1]
O = R / 'build/jungle'
EMULATOR = Path(os.environ.get('CONTRA_NET_EMULATOR', str(O / 'emulator-net/cuzebox')))


def measure(rom, symbols, states, placement_states, name):
    sym = {p[-1]: int(p[0], 16) for line in symbols.read_text().splitlines()
           if len(p := line.split()) == 3}
    d = O / ('dirty-scenes-' + name)
    d.mkdir(exist_ok=True)
    shutil.copy2(rom, d / 'CONTRA.UZE')
    (d / 'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    with (d / 'log.txt').open('w') as log:
        proc = subprocess.Popen([str(EMULATOR), '--headless',
            '--paused', '--unthrottled', '--api-port', str(port), '--data-dir',
            str(d / 'user-data'), str(d / 'CONTRA.UZE')], cwd=d,
            env={**os.environ, 'SDL_VIDEODRIVER': 'dummy', 'SDL_AUDIODRIVER': 'dummy'},
            stdout=log, stderr=log)
        try:
            for _ in range(200):
                try:
                    a = Api(port)
                    break
                except OSError:
                    assert proc.poll() is None
                    time.sleep(.05)
            else:
                raise TimeoutError('Emulator startup')

            def goto(label):
                a.command('STEP_INTO')
                a.command(f'RUN_TO {sym[label] // 2}')
                a.wait()

            def put(state):
                a.command(f'WRITE_MEM SRAM {sym["jungle_game"] & 4095} ' +
                          ' '.join(map(str, state)))

            a.command('LOAD_ROM WAIT ' + str(d / 'CONTRA.UZE'))
            a.frames(400)
            a.command('SET_INPUT 0 8 65535')
            a.frames(2)
            a.command('SET_INPUT 0 0 65535')
            a.frames(125)
            goto('JunglePresented')
            put(states[0][1])
            a.frames(8)
            a.command('PROFILE CLEAR')
            a.command('PROFILE ON')
            placements=[]
            def snapshot(frame,state):
                goto('JunglePresented')
                put(state)
                goto('JungleComposeStart')
                count=a.memory('SRAM',sym['jungle_object_count'],1)[0]
                placements.append(dict(frame=frame,
                    objects=a.memory('SRAM',sym['objects'],count*5).hex(),
                    offsets=a.memory('SRAM',sym['object_offsets'],count*2).hex(),
                    stride=a.memory('SRAM',sym['object_stride'],count).hex()))
                # Both physical buffers see each state; history is retained.
                goto('JunglePresented')
                goto('JunglePresented')
            for frame,state in states:snapshot(frame,state)
            a.command('PROFILE OFF')
            for frame,state in placement_states:snapshot(frame,state)
            labels = sorted((int(p[0], 16) // 2, p[-1])
                for line in symbols.read_text().splitlines()
                if len(p := line.split()) == 3 and p[1] in ('t', 'T'))
            addresses = [pc for pc, _ in labels]
            buckets = {}
            # The padded program is always exactly 61,440 bytes.
            for pc in range(0, 30720, 48):
                for v in a.command(f'READ_PROFILE {pc} 48')['samples']:
                    if v['cycles']:
                        label = labels[bisect.bisect_right(addresses, v['pc']) - 1][1]
                        buckets[label] = buckets.get(label, 0) + v['cycles']
            prefixes = ('renderer_', 'compose_', 'mark', 'background_restore',
                        'JungleBlit', 'write_stage_row', 'SpiRamWrite', 'spiram_address',
                        'memcpy_P', 'NetworkPoll')
            selected = {k: v for k, v in buckets.items() if k.startswith(prefixes)}
            result = dict(uze_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
                          snapshots=len(states), renderer_cycles=sum(selected.values()),
                          cycles_by_label=selected,placements=placements)
            print(name, result['renderer_cycles'], flush=True)
            return result
        finally:
            if 'a' in locals():
                a.command('QUIT')
                a.close()
            proc.wait(timeout=5)


def main():
    lib = C.CDLL(str(O / 'coop-host.so'))
    lib.JungleGameTickPair.argtypes = [C.c_uint8, C.c_uint8]
    lib.JungleGameStart(2)
    g = Game.in_dll(lib, 'jungle_game')
    g.rng = 0
    inputs = json.loads((O / 'zero-test2-baseline/inputs.json').read_text())[0]
    states = []
    for frame, pads in enumerate(inputs):
        lib.JungleGameTickPair(*pads)
        if frame in range(1210, 1330, 2) or frame in range(1480, 1530, 2):
            state = Game.from_buffer_copy(bytes(g))
            state.paused = 1
            states.append((frame, bytes(state)))
    old = O / 'pre-zero-test2'
    placement_states=[]
    for camera,x,y in [(0,x,y) for x in (0,1,2,8,48)
                      for y in (-20,0,16,20,100,239,280)]+[
                          (188,196,100),(192,200,100),(204,208,100),
                          (3072,3050,100),(3072,3072,100),(3072,3320,100),(3072,3328,100)]:
        for facing in (0,1):
            state=Game.from_buffer_copy(states[0][1]);state.players=1
            state.camera=camera;state.boss_phase=0;state.bridge_age[:]=(0,0)
            state.player.x=x;state.player.y=y;state.player.state=0
            state.player.invincible=0;state.player.facing=facing
            state.player.jump=state.player.moving=state.player.aim=0
            for e in state.enemies:e.state=0
            for b in state.bullets:b.active=0
            placement_states.append((f'clip-{camera}-{x}-{y}-{facing}',bytes(state)))
    report = dict(diagnostic_only=True,
                  snapshot_frames=[f for f, _ in states],
                  baseline=measure(old / 'CONTRA.UZE', old / 'CONTRA.sym', states, placement_states, 'baseline'),
                  current=measure(R / 'default/CONTRA.UZE', O / 'CONTRA.sym', states, placement_states, 'current'))
    assert report['baseline']['placements']==report['current']['placements'],'Actor placement/stride changed'
    report['actor_placement_checks']=len(report['current']['placements'])
    report['renderer_cycle_reduction_percent'] = 100 * (1 -
        report['current']['renderer_cycles'] / report['baseline']['renderer_cycles'])
    (O / 'dirty-scenes-benchmark.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
