"""Check decoded audio and exhaustively bound the AVR PWM mix arithmetic."""
from pathlib import Path
import re,wave
from build_doom_adpcm import TRACK_COUNT

root=Path(__file__).resolve().parents[1]
source=(root/'audio/DoomAdpcm.c').read_text()
gain=int(re.search(r'music_volume=segment_count\?(\d+)u',source)[1])

def samples(path):
    with wave.open(str(path),'rb') as f:
        assert f.getsampwidth()==1 and f.getnchannels()==1
        return f.readframes(f.getnframes())

music=[samples(root/f'audio/generated/e1m{i}_adpcm_preview.wav') for i in range(1,TRACK_COUNT+1)]
sfx=[samples(root/f'audio/generated/sfx_{i:02}.wav') for i in range(23)]
assert all(max(abs(v-128) for v in raw)<=64 for raw in music)
assert all(max(abs(v-128) for v in raw)<=48 for raw in sfx)
assert gain==176
# The assembly multiplies unsigned PCM, subtracts half the gain, and sums
# both signed contributions around PWM midpoint 128. Bound all possible
# combinations, including silence and every attenuation value for SFX.
def scaled(sample,volume):
    return ((sample*volume)>>8)-(volume>>1)
outputs=[128+scaled(m,gain)+scaled(s,v)
         for m in range(64,193) for s in range(80,177) for v in range(256)]
assert min(outputs)>0 and max(outputs)<255,(min(outputs),max(outputs))
print(f'PASS: {len(music)} decoded tracks, 23 effects; worst-case PWM {min(outputs)}..{max(outputs)}, no clipping')
