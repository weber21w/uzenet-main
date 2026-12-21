"""A race: the player's car is steered along the racing line from here.
Screenshots, timing, ring, stack, and every car's lap and place"""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
ROW0 = 7  # SPAN_ROW0(videoMode.def.h): rows above it are not shown, span_rows[] starts there
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
FRAMES = int(sys.argv[3]) if len(sys.argv) > 3 else 3000
HERE = os.path.dirname(os.path.abspath(__file__))
t = open(os.path.join(HERE, '..', 'data', 'track.inc')).read()
line = [(int(a), int(b)) for a, b in re.findall(r'\{(-?\d+),(\d+)\}', re.search(r'ai_line\[TRACK_LEN\]\[2\] PROGMEM = \{(.*)\};', t).group(1))]
head = list(map(int, re.search(r'road_head\[TRACK_LEN\] PROGMEM = \{([^}]*)\}', t).group(1).split(',')))
N = len(line)
CAR = 24  # sizeof(Car)

def bad_rows(e):
    """rows span_rows points at that do not add up to 240 pixels or have a run under 2(as rows.py)"""
    ptr, bad = e.rd('span_rows', 176, 0), 0
    for r in range(ROW0, 88):
        v = e.c('READ_MEM SRAM %d 140' % (ptr[2*r] | ptr[2*r+1] << 8))['values']
        runs = [v[2+2*i] + 1 for i in range(min(v[0], 69))]
        bad += v[0] == 0 or sum(runs) != 240 or min(runs) < 2
    return bad

def car(e, k):
    v = e.rd('cars', CAR, k * CAR)
    x = v[2] | v[3] << 8; y = v[4] | v[5] << 8
    return dict(x=x, y=y, heading=v[6], speed=v[8], slip=v[10] - 256 if v[10] > 127 else v[10], lap=v[20])

e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24880)
try:
    e.run(300)
    e.shot(os.path.join(OUT, 'menu.png'))
    e.start()
    if os.environ.get('SEED'):  # other computer drivers' races: their random numbers' seed, set during the countdown
        e.run(20); v = int(os.environ['SEED']); e.wr('rng', [v & 255, v >> 8]); e.run(580)
    else: e.run(600)
    e.shot(os.path.join(OUT, 'grid.png'))
    f0, l0 = e.w16('frames'), e.w16('late_frames')
    shots = 0
    zone = [[0, 0], [0, 0]]
    over_at = {}  # segment: pictures over 2 frames there
    race_on = lambda e: e.rd('race_state')[0] == 1
    # SEGS=78,90,...: also a screenshot as the player passes each of these segments on the first lap
    segs = [int(v) for v in os.environ.get('SEGS', '').split(',') if v]
    for step in range(FRAMES // 4):
        c = car(e, 0)
        seg = (c['y'] >> 3) % N
        look = (seg + 3) % N
        want_x = 512 - line[look][0]           # + x is the driver's left
        dh = (head[look] - head[seg] + 128) % 256 - 128
        import math
        aim = math.atan2(-(want_x - c['x']), 24) * 128 / math.pi + dh / 2  # heading units, + = right
        err = (aim - (c['heading'] - c['slip']) + 128) % 256 - 128
        b = 'B' if c['speed'] < line[look][1] + 4 else ''
        if err > 3: b += '+RIGHT'
        elif err < -3: b += '+LEFT'
        fb, ob = e.w16('frames'), e.w16('overruns')
        e.hold(b.strip('+'), 4); e.run(4)
        if e.w16('overruns') != ob: over_at[seg] = over_at.get(seg, 0) + e.w16('overruns') - ob
        if race_on(e):  # builds per 4 frames, near the tunnel(segments 70-115) and elsewhere
            k = 70 <= seg < 116
            zone[k][0] += (e.w16('frames') - fb) & 0xFFFF; zone[k][1] += 4
        if segs and segs[0] <= seg < segs[0] + 6 and c['lap'] == 1:
            n = segs.pop(0); e.shot(os.path.join(OUT, 'seg%03d.png' % n))
            print('segment', n, 'bad rows', bad_rows(e))
        if step % 150 == 75 and shots < 6:
            e.shot(os.path.join(OUT, 'race%d.png' % shots)); shots += 1
    b = e.w16('frames') - f0
    bss = e.sym['__bss_end']
    ram = []
    for a in range(bss, 0x1000, 128): ram += e.c("READ_MEM SRAM %d %d" % (a, min(128, 0x1000 - a)))['values']
    free = next((i for i, v in enumerate(ram) if v != 0xA5), len(ram))
    print('%d frames: builds %d (%.1f fps), most vsyncs in one build %d, plain rows %d, ring max %d, stack never used %d bytes' % (
        FRAMES, b, b * 60 / FRAMES, e.rd('build_vs_max')[0], e.w16('plain_rows'), e.w16('buf_used_max'), free))
    print('pictures over 2 frames %d, fewest lines to spare %d' % (e.w16('overruns'), e.rd('slack_min')[0]))
    print('cars run into signs and bushes', e.w16('obj_hits'))
    w16s = lambda n, k: (lambda v: v[0] | v[1] << 8)(e.rd(n, 2, 2 * k))
    t = lambda f: '%d:%04.1f' % (f // 3600, f % 3600 / 60)
    print('race times', [t(w16s('race_time', k)) for k in range(4)], 'best laps', [t(w16s('best_lap', k)) for k in range(4)])
    e.shot(os.path.join(OUT, 'end.png'))
    if over_at: print('  by segment', sorted(over_at.items()))
    print('fps elsewhere %.1f, segments 70-115(the tunnel) %.1f' % tuple(z[0] * 60 / max(1, z[1]) for z in zone))
    for k in range(4): print('car', k, car(e, k))
    print('state', e.rd('race_state')[0], 'finished', e.rd('nfinished')[0], 'places', e.rd('finish_place', 4))
finally:
    e.close()
