#!/usr/bin/env python3
"""Export captured emulator samples; no offline replacement synthesis."""
from pathlib import Path
import json,wave
root=Path(__file__).resolve().parents[1]
data=json.loads((root/'default/original-audio-sample.json').read_text(encoding='utf-8-sig'))
samples=bytes(data['samples']);assert len(samples)>8000 and min(samples)<max(samples)
assert len(samples)==data['blocks']*data['frames_per_block']*data['samples_per_frame']
assert min(samples)>0 and max(samples)<255,'captured output hit PWM rails'
with wave.open(str(root/'default/arcade-sound.wav'),'wb') as audio:
    audio.setnchannels(1);audio.setsampwidth(1);audio.setframerate(data['rate']);audio.writeframes(samples)
print(f'Original-driver audio: PASS ({len(samples)} actual emulator samples, {data["rate"]}Hz, range {min(samples)}..{max(samples)}, no output rails)')
