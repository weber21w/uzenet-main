"""RoadDemo's engine sound on a drive through the gears and off the road.
Logs the mixer channels every frame from the emulator, then plays them back
offline the way the kernel's inline mixer does (one sample a scanline), to a
WAV and a spectrogram. The emulator's own audio buffer is too small to read
reliably through the API."""
import sys, os, wave, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
import numpy as np
from PIL import Image
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
RATE, LINES = 15734, 262

# the engine wave from the game's data
inc = open(os.path.join(os.path.dirname(emu.D[:-1]), 'data', 'data.inc')).read()
body = inc[inc.index('engine_wave[256]'):]
body = body[body.index('{') + 1:body.index('}')]
WAVE = [int(v) for v in re.findall(r'-?\d+', body)]
assert len(WAVE) == 256

e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24890)
frames = []
try:
    e.run(900)
    plan = [('', 60), ('B', 420), ('B+RIGHT', 90), ('B', 150), ('', 120)]
    for buttons, n in plan:
        e.hold(buttons, n)
        for _ in range(n):
            e.run(1)
            m = e.rd('mixer', 20)
            frames.append(dict(v0=m[0], s0=m[1] | m[2] << 8, v1=m[6], s1=m[7] | m[8] << 8, nv=m[18], np=m[19],
                               speed=e.w16('speed'), gear=e.rd('gear')[0], b=buttons))
finally:
    e.close()

pcm = []
p0 = p1 = 0  # 8.8 positions in the wave
lfsr, div = 1, 0
for f in frames:
    for _ in range(LINES):
        p0 = (p0 + f['s0']) & 0xFFFF; p1 = (p1 + f['s1']) & 0xFFFF
        mix = (WAVE[p0 >> 8] * f['v0'] >> 8) + (WAVE[p1 >> 8] * f['v1'] >> 8)
        half = f['nv'] >> 1
        mix += -half if lfsr & 1 else half
        div -= 2
        if div < 0:
            bit = (lfsr ^ (lfsr >> 1)) & 1
            lfsr >>= 1
            lfsr |= bit << 14
            if not f['np'] & 1: lfsr = (lfsr & ~(1 << 6)) | (bit << 6)
            div = f['np']
        pcm.append(max(0, min(255, mix + 128)))
with wave.open(os.path.join(OUT, 'engine.wav'), 'wb') as w:
    w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(bytes(pcm))
print('%.1f s of audio, %d frames' % (len(pcm) / RATE, len(frames)))
for i in range(0, len(frames), 30):
    f = frames[i]
    print('%5.1fs %-8s speed %3d gear %d  engine %5.1f Hz (fires %5.1f Hz)  vol %3d  noise %3d' % (
        i / 60, f['b'] or '-', f['speed'], f['gear'] + 1, f['s0'] * RATE / 65536, 2 * f['s0'] * RATE / 65536, f['v0'], f['nv']))
x = np.array(pcm, float) - 128; n = 2048; hop = 512
cols = [np.abs(np.fft.rfft(x[i:i + n] * np.hanning(n)))[:int(1000 * n / RATE)] for i in range(0, len(x) - n, hop)]
sg = np.log1p(np.array(cols).T[::-1]); sg = (255 * sg / sg.max()).astype(np.uint8)
Image.fromarray(sg).resize((len(cols) * 2, 260)).save(os.path.join(OUT, 'engine_spectrogram.png'))
