"""The nearest car's engine(channel 3) as one passes the player stopped at
the roadside: its pitch should rise as it comes, fall as it goes. Writes
passby.wav(all channels, mixed as the kernel does) and prints the pitch"""
import sys, os, wave, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
RATE, LINES = 15734, 262
inc = open(os.path.join(os.path.dirname(emu.D[:-1]), 'data', 'data.inc')).read()
body = inc[inc.index('engine_wave[256]'):]
WAVE = [int(v) for v in re.findall(r'-?\d+', body[body.index('{') + 1:body.index('}')])]
e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24891)
CAR = 24
frames = []
try:
    e.run(900); e.start(); e.run(600)  # the race under way
    v = e.rd('cars', 6, CAR)  # car 1: x, y
    y = ((v[4] | v[5] << 8) + 12 * 8) % (int(re.search(r'TRACK_LEN (\d+)', open(os.path.join(os.path.dirname(emu.D[:-1]), 'data', 'track.inc')).read()).group(1)) * 8)
    x = 512 - 52
    for k in (2, 3): e.wr('cars', [(y + 800) % 1944 & 255, (y + 800) % 1944 >> 8], CAR * k + 4)  # the others well away
    e.wr('cars', [0, 0, x & 255, x >> 8, y & 255, y >> 8, 0, 0, 0, 0], 0)
    for f in range(420):
        e.hold('', 1); e.run(1)
        m = e.rd('mixer', 20); c = e.rd('cars', 2 * CAR)
        frames.append(dict(v0=m[0], s0=m[1] | m[2] << 8, v1=m[6], s1=m[7] | m[8] << 8, v2=m[12], s2=m[13] | m[14] << 8,
                           nv=m[18], np=m[19], dy=((c[CAR + 4] | c[CAR + 5] << 8) - (c[4] | c[5] << 8)), sp=c[CAR + 8], me=c[8]))
finally:
    e.close()
pcm = []; p = [0, 0, 0]; lfsr, div = 1, 0
for f in frames:
    for _ in range(LINES):
        mix = 0
        for ch in range(3):
            p[ch] = (p[ch] + f['s%d' % ch]) & 0xFFFF
            mix += WAVE[p[ch] >> 8] * f['v%d' % ch] >> 8
        half = f['nv'] >> 1
        mix += -half if lfsr & 1 else half
        div -= 2
        if div < 0:
            bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr >>= 1; lfsr |= bit << 14
            if not f['np'] & 1: lfsr = (lfsr & ~(1 << 6)) | (bit << 6)
            div = f['np']
        pcm.append(max(0, min(255, mix + 128)))
with wave.open(os.path.join(OUT, 'passby.wav'), 'wb') as w:
    w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(bytes(pcm))
for i in range(0, 240, 12):
    f = frames[i]
    print('%5.2fs car 1 %+5d px away, speed %2d (mine %2d): engine 3 %5.1f Hz vol %3d' % (
        i / 60, f['dy'], f['sp'], f['me'], f['s2'] * RATE / 65536, f['v2']))
