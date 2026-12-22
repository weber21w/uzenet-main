"""An online race: two emulated consoles through a private copy of the real
Uzenet Room server on this machine(no live service, temporary accounts).
Both consoles are stopped at the start of a picture every few frames, where
their game steps are complete; whenever both have been seen at the same step,
the whole race state must have been the same. Each player's car is steered along the racing line.
usage: online.py OUT_DIR PORT [MAX_STEPS]; OUT_DIR/network must not exist"""
import signal, sys, os, re, math, time, hashlib, shutil, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
NETTOOLS = os.environ.get('NETTOOLS', os.path.expanduser('~/dev/cuzebox-ex/tools'))
SERVER = os.environ.get('UZENET_SRC', os.path.expanduser('~/dev/uzenet-main'))
EMU = os.environ.get('NETEMU', os.path.expanduser('~/dev/cuzebox-ex/cuzebox'))
sys.path.insert(1, NETTOOLS); sys.dont_write_bytecode = True
import cuzebox_api  # this one, before emu.py finds an older copy
import emu
from uzenet_local import LocalNetwork
OUT = os.path.abspath(sys.argv[1]); PORT = int(sys.argv[2]); MAX = int(sys.argv[3]) if len(sys.argv) > 3 else 9000
SLOW = float(os.environ.get('SLOW', 0))  # seconds player 2 is held up now and then
t = open(os.path.join(HERE, '..', 'data', 'track.inc')).read()
line = [(int(a), int(b)) for a, b in re.findall(r'\{(-?\d+),(\d+)\}', re.search(r'ai_line\[TRACK_LEN\]\[2\] PROGMEM = \{(.*)\};', t).group(1))]
head = list(map(int, re.search(r'road_head\[TRACK_LEN\] PROGMEM = \{([^}]*)\}', t).group(1).split(',')))
N, CAR = len(line), 24
nm = {f[3]: int(f[1], 16) for f in (l.split() for l in subprocess.check_output(['avr-nm', '-S', emu.D + emu.G + '.elf'], text=True).split('\n')) if len(f) == 4}
STATE = ['cars', 'ais', 'rng', 'frame8', 'race_state', 'race_timer', 'race_clock', 'nfinished', 'finish_place', 'race_time', 'best_lap', 'lap_t0', 'go_at', 'react', 'grid_rev']

class Console(emu.Emu):
    def __init__(s, port, folder, config):
        s.dir = folder; run = folder + '/'
        shutil.copy(emu.D + emu.G + '.uze', run)
        open(run + 'run.cfg', 'w').write(config)
        s.p = subprocess.Popen([EMU, '--headless', '--paused', '--unthrottled', '--config', run + 'run.cfg', '--api-port', str(port), run + emu.G + '.uze'],
                               cwd=run, stdout=open(run + 'emu.log', 'w'), stderr=subprocess.STDOUT)
        s.a = emu.CUzeBoxApi(port=port, timeout=60); s.a.wait_ready()
        s.sym, s.code = {}, {}
        for l in subprocess.check_output(['avr-nm', '-n', emu.D + emu.G + '.elf'], text=True).split('\n'):
            f = l.split()
            if len(f) == 3:
                (s.sym if f[0].startswith('0080') else s.code)[f[2]] = int(f[0], 16) - (0x800000 if f[0].startswith('0080') else 0)
    def close(s):
        try: s.c('QUIT')
        except Exception: pass
        s.p.terminate(); s.p.wait()  # keep the folder: its log

def wait(cs, limit=60):
    end = time.time() + limit
    for c in cs:
        while not c.c('GET_STATE')['paused']:
            if time.time() > end: raise Exception('no picture in %d s' % limit)
def step(cs, n=3):
    """run every console n frames on, then to its next picture: there its game steps are complete"""
    for c in cs: c.c('RUN_FRAMES %d' % n)
    wait(cs)
    for c in cs: c.c('RUN_TO %d' % (c.code['build_frame'] // 2))
    wait(cs)
    for c in cs:
        if c.c('READ_REGS')['pc'] != c.code['build_frame'] // 2: raise Exception('stopped elsewhere')
def state(c): return {n: c.rd(n, nm[n]) for n in STATE}
def drive(c, me):
    if c.rd('race_state')[0] == 0:  # on the grid: rev, player 1 into the band and player 2 over it, and let go in time
        t = c.rd('race_timer')[0]; c.hold('B' if t < c.rd('go_at')[0] - 12 and c.rd('grid_rev', 2)[me] < (175, 240)[me] else '', 100000); c.go = 0; return
    c.go = getattr(c, 'go', 99) + 1
    if c.go < 8: c.hold('', 100000); return  # not a jump start
    v = c.rd('cars', CAR, me * CAR)
    x = v[2] | v[3] << 8; y = v[4] | v[5] << 8; slip = v[10] - 256 if v[10] > 127 else v[10]
    # presses take effect a step or two(4-8 frames) late online: steer from where the car will be, gently
    h = (v[6] - slip + 128) % 256 - 128
    seg = ((y + v[8] // 4) >> 3) % N; look = (seg + 4) % N
    x -= int(math.sin(h * math.pi / 128) * v[8] / 4)
    dh = (head[look] - head[seg] + 128) % 256 - 128
    aim = math.atan2(-(512 - line[look][0] - x), 32) * 128 / math.pi + dh / 2
    err = aim - h
    b = ['B'] if v[8] < min(line[look][1], 52) * .85 else []
    c.turns = getattr(c, 'turns', 0) + 1
    if abs(err) > 12 or (abs(err) > 4 and c.turns % 3 == 0): b.append('RIGHT' if err > 0 else 'LEFT')
    if v[21] >> 6 & 1:  # a manual gearbox: a tap at a time
        g = v[22] >> 3 & 3; want = 'R' if g < 3 and v[8] >= (24, 42, 61)[g] else 'L' if g and v[8] < (18, 36, 55)[g - 1] else ''
        if want and not getattr(c, 'shifted', 0): b.append(want); c.shifted = 3; c.shifts = getattr(c, 'shifts', 0) + 1
        elif getattr(c, 'shifted', 0): c.shifted -= 1
    c.hold('+'.join(b), 100000)

signal.signal(signal.SIGTERM, lambda *a: sys.exit("stopped"))
net = LocalNetwork(SERVER, os.path.join(OUT, 'network'), baud=int(os.environ.get('NETBAUD', 9600))); cs = []
try:
    net.start()
    for i, who in enumerate(net.identities):
        cs.append(Console(PORT + i, str(who['config'].parent), who['config'].read_text()))
    for c in cs: c.run(900)
    print('menus', [c.rd('mode')[0] for c in cs], flush=True)
    for c in cs: c.hold('A', 3); c.run(12)  # the setup screen
    # player 1: grip 2 -> 1, speed 2 -> 3, manual; player 2: as it comes
    for b in ('LEFT', 'DOWN', 'DOWN', 'RIGHT', 'DOWN', 'RIGHT'): cs[0].hold(b, 3); cs[0].run(8)
    cs[0].shot(os.path.join(OUT, 'setup.png')); print('setups', [c.rd('rec', 11)[7:] for c in cs])
    for c in cs: c.hold('B', 100000)
    step(cs, 6)
    for c in cs: c.hold('', 100000)
    end = time.time() + 120
    while not all(c.rd('mode')[0] == 2 and c.rd('online')[0] and c.rd('nhumans')[0] == 2 for c in cs) or min(c.rd('race_timer')[0] for c in cs) == 0:
        if time.time() > end or any(c.rd('mode')[0] == 0 for c in cs):
            raise Exception('no room: modes %s' % [c.rd('mode')[0] for c in cs])
        # not in the race yet: one frame at a time(a console already in it waits for the other)
        for c in cs:
            if c.rd('race_timer')[0] == 0: c.run(1)
        time.sleep(.004)
    print('in the race: seats', [c.rd('me')[0] for c in cs], 'timers', [c.rd('race_timer')[0] for c in cs], flush=True)
    me = [c.rd('me')[0] for c in cs]
    assert sorted(me) == [0, 1], me
    trail = open(os.path.join(OUT, 'trail.txt'), 'w', buffering=1)
    t0 = time.time(); seen = [{}, {}]; same = 0; last = 0; done_at = None; bad = False; apart = 0
    # the step: the countdown's timer, then the race clock(from 1000 up)
    key = lambda s: s['race_timer'][0] if s['race_state'][0] == 0 else 1000 + (s['race_clock'][0] | s['race_clock'][1] << 8)
    if os.environ.get('SPEED'):  # both at the console's own speed for 10 s: does the race keep up?
        a0 = [key(state(c)) for c in cs]; f0 = [c.w16('overruns') for c in cs]; t1 = time.time(); fr = 0
        while fr < 600:
            for c in cs: c.c('RUN_FRAMES 6')
            wait(cs); fr += 6
            time.sleep(max(0, t1 + fr / 60 - time.time()))
        a1 = [key(state(c)) for c in cs]
        print('600 video frames in %.1f s, race steps' % (time.time() - t1), [(y - 820 if y >= 1000 else y) - (x - 820 if x >= 1000 else x) for x, y in zip(a0, a1)], 'late pictures', [c.w16('overruns') - f for c, f in zip(cs, f0)], flush=True)
    v0 = [c.c('GET_STATE').get('frame', 0) for c in cs]
    for n in range(MAX):
        st = [state(c) for c in cs]; ks = [key(a) for a in st]; a = st[0]
        apart = max(apart, abs(ks[0] - ks[1]))
        for i in (0, 1): seen[i][ks[i]] = st[i]
        for i in (0, 1):
            o = seen[1 - i].get(ks[i])
            if o is None or (i == 1 and ks[0] == ks[1]): continue
            if o != st[i]:
                print('OUT OF STEP at', ks[i], [k for k in o if o[k] != st[i][k]]); bad = True
            else: same += 1; last = ks[i]
        if bad: break
        for c, m in zip(cs, me): drive(c, m)
        if n % 10 == 0:  # each player's track: step, segment, out from the middle(+ left), heading, speed, hits
            v = [a['cars'][m * CAR:m * CAR + CAR] for m in (0, 1)]
            trail.write('%d ' % ks[0] + ' | '.join('%d %d %d %d l%d' % ((q[4] | q[5] << 8) >> 3, (q[2] | q[3] << 8) - 512, q[6] - 256 * (q[6] > 127), q[8], q[20]) for q in v) + '\n')
        if n % 500 == 0:
            for i, c in enumerate(cs): c.shot(os.path.join(OUT, 'online_p%d_%d.png' % (i + 1, n)))
            print('picture', n, 'at step', ks, 'compared', same, 'laps', [a['cars'][k * CAR + 20] for k in range(4)], '%.0f s' % (time.time() - t0), flush=True)
        if min(s['nfinished'][0] for s in st) == 4 and done_at is None: done_at = n
        if done_at is not None and n > done_at + 30: break
        if any(c.rd('mode')[0] != 2 for c in cs): print('LEFT THE RACE', [c.rd('mode')[0] for c in cs]); break
        if SLOW and n % 100 == 50:  # one console stands still while the other goes on
            for _ in range(int(SLOW)): cs[1 - n // 100 % 2].c('RUN_FRAMES 60'); wait(cs); time.sleep(1)
        step(cs, 1)
    v1 = [c.c('GET_STATE').get('frame', 0) for c in cs]
    print('steps compared, all the same' if not bad else 'steps the same before that', same, 'the last at', last, 'most apart', apart, 'finished', a['nfinished'][0], 'places', a['finish_place'], 'times', a['race_time'])
    print('video frames per race step', ['%.3f' % ((y - x) / max(1, k)) for x, y, k in zip(v0, v1, [k - 820 for k in ks])], 'modes', [c.rd('mode')[0] for c in cs])
    print('setups in the race(grip, accel, speed, manual)', [(a['cars'][k * CAR + 21] & 7, a['cars'][k * CAR + 21] >> 3 & 7, a['cars'][k * CAR + 22] & 7, a['cars'][k * CAR + 21] >> 6 & 1) for k in range(4)], 'gear changes', [getattr(c, 'shifts', 0) for c in cs], 'reactions', a['react'], 'revs at the start', a['grid_rev'])
    print('late pictures', [c.w16('overruns') for c in cs], 'pictures', [c.w16('frames') for c in cs])
    for i, c in enumerate(cs): c.shot(os.path.join(OUT, 'online_p%d_end.png' % (i + 1)))
    if os.environ.get('LEAVE', '1') == '1' and not bad:
        # LEAVER(1 or 2) presses START twice, both consoles running evenly at the real speed from here
        who = int(os.environ.get('LEAVER', 1)); c = cs[who - 1]; t1 = time.time(); out = [None, None]
        for f in range(1400):
            c.hold('START' if f < 6 or 18 <= f < 24 else '', 100000)
            for q in cs: q.c('RUN_FRAMES 1')
            wait(cs); time.sleep(max(0, t1 + f / 60 - time.time()))
            for i, q in enumerate(cs):
                if out[i] is None and q.rd('mode')[0] == 0: out[i] = f
            if None not in out: break
        print('player', who, 'left: back at the menu after', out, 'frames(the second press is at 18); modes', [q.rd('mode')[0] for q in cs], 'online', [q.rd('online')[0] for q in cs], '(both 0: at the menu)')
        for i, q in enumerate(cs): q.shot(os.path.join(OUT, 'online_p%d_left.png' % (i + 1)))
finally:
    for c in cs: c.close()
    net.stop()
