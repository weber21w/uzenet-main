#!/usr/bin/env python3
"""Decode originals for the optional NumPy MIDI fitting/review tools."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1]
out=R/'tools/audio_reference'; out.mkdir(exist_ok=True)
for source in sorted((R/'data/sfx').glob('*.wav'))+[R/'data/voice/deathvoice.wav',R/'data/voice/stuckvoice.wav']:
    subprocess.run(['ffmpeg','-v','error','-y','-i',str(source),'-ac','1','-ar','15180','-acodec','pcm_s16le',str(out/source.name)],check=True)
for name in ['battle0','ready']:
    subprocess.run(['ffmpeg','-v','error','-y','-i',str(R/f'data/music/{name}.flac'),'-t','16','-ac','1','-ar','15180',str(out/f'{name}.wav')],check=True)
print(out)
