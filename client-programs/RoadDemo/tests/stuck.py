"""A car on the grass between the bushes and the barrier(segments 65-77,
bushes every 4 on both sides): does it get back to the road? Prints its
distance out from the road's edge as it drives on, then steering in"""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
e = emu.Emu(port=int(sys.argv[1]) if len(sys.argv) > 1 else 24892)
hw = [int(v) for v in re.search(r'road_hw\[TRACK_LEN\] PROGMEM = \{([^}]*)\}', open(os.path.join(os.path.dirname(emu.D[:-1]), 'data', 'track.inc')).read()).group(1).split(',')]
CAR = 24
try:
    e.run(900); e.start(); e.run(200)
    for k in (1, 2, 3): e.wr('cars', [200 * 8 & 255, 200 * 8 >> 8], CAR * k + 4)
    for btn in ('B', 'B+LEFT'):
        y = 69 * 8 + 2; x = 512 + hw[69] + 16
        e.wr('cars', [0, 0, x & 255, x >> 8, y & 255, y >> 8, 0, 0, 0, 0, 0, 0, 0, 0, 0], 0)
        log = []
        for f in range(240):
            e.hold(btn, 1); e.run(1)
            v = e.rd('cars', 10)
            cx, cy = v[2] | v[3] << 8, v[4] | v[5] << 8
            if f % 20 == 0: log.append((f, cy // 8, cx - 512 - hw[cy // 8 % 243], v[8]))
        print(btn, 'segment, px out from the road edge, speed:', log)
    print('object hits', e.w16('obj_hits'))
finally:
    e.close()
