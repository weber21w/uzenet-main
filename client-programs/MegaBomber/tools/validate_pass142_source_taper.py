#!/usr/bin/env python3
from pathlib import Path
import subprocess, tempfile
R=Path(__file__).resolve().parents[1]
audio=(R/'adpcm_audio.c').read_text()
assert 'rem<32u' not in audio
assert 'rem<64u' not in audio
assert 'rem<96u' not in audio
# Verify the actual shipped Ready source has been tapered to digital silence
# before its original long trailing-silence region.
with tempfile.NamedTemporaryFile(suffix='.raw') as t:
    subprocess.check_call(['ffmpeg','-v','error','-y','-i',str(R/'data/music/ready.flac'),'-ac','1','-ar','15180','-f','u8',t.name])
    raw=Path(t.name).read_bytes()
# 3.78-3.90 s is after the baked 50ms fade and must be centered.
a=int(3.78*15180); b=int(3.90*15180)
assert raw[a:b] and max(abs(x-128) for x in raw[a:b]) <= 1
print('PASS: pregame terminal taper remains baked into ready.flac')
