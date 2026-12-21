"""The start lights and the race sounds: screenshots of the lights coming on,
then flat out with a hard swerve(squeal) through the gears. Writes
lights.png(a strip of the lights) and start.wav, and prints each sound event"""
import sys, os, wave, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
from PIL import Image
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
RATE, LINES = 15734, 262
inc = open(os.path.join(os.path.dirname(emu.D[:-1]), 'data', 'data.inc')).read()
body = inc[inc.index('engine_wave[256]'):]
WAVE = [int(v) for v in re.findall(r'-?\d+', body[body.index('{') + 1:body.index('}')])]
e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24893)
frames, shots, taken = [], [], set()
try:
    e.run(900); e.start(); e.run(3)
    plan = [('B', 200)] + [('B', 400), ('B+LEFT', 40), ('B+RIGHT', 40), ('B', 120)]
    for btn, n in plan:
        for _ in range(n):
            e.hold(btn, 1); e.run(1)
            st, t = e.rd('race_state')[0], e.rd('race_timer')[0]
            m = e.rd('mixer', 20)
            frames.append(dict(v0=m[0], s0=m[1] | m[2] << 8, v1=m[6], s1=m[7] | m[8] << 8, v2=m[12], s2=m[13] | m[14] << 8,
                               nv=m[18], np=m[19], st=st, t=t, lights=e.rd('lights')[0], gear=e.rd('gear')[0],
                               skid=0, b=btn))
            key = (st, next((w for w in ((40, 70, 100, 130, 170) if st == 0 else (4,)) if t >= w and (st, w) not in taken), None))
            if key[1] is not None:
                taken.add(key); p = os.path.join(OUT, 'lights_%d_%d.png' % key); e.shot(p); shots.append(p)
finally:
    e.close()
ims = [Image.open(p).convert('RGB').crop((240, 140, 1200, 420)).resize((480, 140)) for p in shots]
W = Image.new('RGB', (480, 140 * len(ims)))
for i, im in enumerate(ims): W.paste(im, (0, i * 140))
W.save(os.path.join(OUT, 'lights.png'))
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
with wave.open(os.path.join(OUT, 'start.wav'), 'wb') as w:
    w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(bytes(pcm))
hz = lambda s: s * RATE / 65536
last = None
for i, f in enumerate(frames):
    ev = []
    if f['v2'] and f['s2'] in (1833, 3666): ev.append('beep %.0f Hz' % hz(f['s2']))
    if last and f['gear'] != last['gear']: ev.append('gear %d->%d, engine vol %d' % (last['gear'] + 1, f['gear'] + 1, f['v0']))
    if f['s1'] >= 4400: ev.append('squeal %.0f Hz vol %d' % (hz(f['s1']), f['v1']))
    if last and f['lights'] != last['lights']: ev.append('lights %d' % f['lights'])
    if ev and (not last or ev != last.get('ev')): print('%5.2fs %s' % (i / 60, '; '.join(ev)))
    f['ev'] = ev; last = f
