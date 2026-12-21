"""Is a race the same every time for the same seed? Repeats a fixed-input
race, logs the seed(GetVsyncCounter() when B is seen) and a digest of the
whole race state every 300 steps. SEED=n forces the drivers' seed"""
import sys, os, hashlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
runs, port = int(sys.argv[1]), int(sys.argv[2])
force = os.environ.get('SEED')
seen = {}
for n in range(runs):
    e = emu.Emu(port=port + n)
    try:
        e.run(300); e.start()
        for _ in range(12):
            e.run(1)
            if e.rd('mode')[0]: break
        if force: e.wr('rng', [int(force) & 255, int(force) >> 8])
        seed = e.w16('rng'); marks = []
        for k in range(10):
            # a state is only comparable at the same step, so stop on exact race_clock values
            e.hold('B', 400)
            want = (k + 1) * 240
            while e.w16('race_clock') < want: e.run(2 if want - e.w16('race_clock') > 4 else 1)
            marks.append((e.w16('race_clock'), hashlib.md5(bytes(e.rd('cars', 92) + e.rd('rng', 2))).hexdigest()[:6]))
        print('run', n, 'seed', seed, 'late', e.w16('overruns'), ' '.join('%d:%s' % m for m in marks), flush=True)
    finally: e.close()
