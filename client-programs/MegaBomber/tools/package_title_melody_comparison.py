#!/usr/bin/env python3
"""Package complete before/after/native/SNES title listening comparisons."""
import hashlib
import json
import shutil
import wave
import zipfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'build/midi-title-melody'
OUT = WORK / 'listening'
OUT.mkdir(exist_ok=True)
RATE = 44100
sources = {
    'SNES': ROOT / 'build/midi-menu-balance/before/build/midi-menu-envelopes/listening/M01_SNES_full.wav',
    'build27': ROOT / 'build/midi-menu-balance/native-build27/music/current_midi/M01_title_bomberman_is_back.wav',
    'build28': WORK / 'native-build28/music/current_midi/M01_title_bomberman_is_back.wav',
}
audio = {}
for label, path in sources.items():
    target = OUT / f'Title_{label}_full.wav'
    shutil.copy2(path, target)
    with wave.open(str(path)) as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1, 2, RATE)
        audio[label] = np.frombuffer(wav.readframes(wav.getnframes()), '<i2')
gap = np.zeros(round(.6 * RATE), dtype=np.int16)
comparison = np.concatenate([audio['build27'][:12 * RATE], gap, audio['build28'][:12 * RATE]])
with wave.open(str(OUT / 'Title_before_then_restored.wav'), 'wb') as wav:
    wav.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
    wav.writeframes(comparison.astype('<i2').tobytes())
(OUT / 'START_HERE.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Restored title melody</title>
<style>body{max-width:800px;margin:40px auto;padding:0 20px;font:17px/1.5 system-ui;background:#14212b;color:#eef4f7}audio{width:100%}section{padding:20px;margin:20px 0;background:#223746;border-radius:12px}</style>
<h1>Restored title melody — build 28</h1>
<p>The previous reduction dropped almost the entire bell melody and all ten sine fills.
Both melody parts, all sine fills and all bass attacks now survive, with fewer doubled chord voices.
Instrument waves, envelopes, tuning, drum levels and other songs retain build 27's settings.
The bass has a small 6% gain trim for mixer headroom when both melodies and a sine fill overlap.</p>
<section><h2>Before → restored</h2><p>First 12 seconds of each native AVR recording.</p>
<audio controls preload="none" src="Title_before_then_restored.wav"></audio></section>
<section><h2>Full restored title</h2><audio controls preload="none" src="Title_build28_full.wav"></audio></section>
<section><h2>Full previous title</h2><audio controls preload="none" src="Title_build27_full.wav"></audio></section>
<section><h2>Full SNES reference</h2><audio controls preload="none" src="Title_SNES_full.wav"></audio></section>
<p>MIDI recordings use actual AVR OCR2A writes, without normalization or EQ. The SNES reference level is not calibrated to the Uzebox.
Four tonal oscillators plus noise still reduce the eight-voice source; the bell waveform is shared with the trophy patch.</p>
<script>document.addEventListener('play',e=>{if(e.target.tagName==='AUDIO')document.querySelectorAll('audio').forEach(a=>{if(a!==e.target)a.pause()})},true)</script></html>''')
(OUT / 'README.txt').write_text('Extract and open START_HERE.html.\nThe short comparison plays build 27, then restored build 28.\nComplete native AVR tracks and a full SNES reference are included. No normalization or EQ.\nAll 111 bell melody, 116 lower melody, 10 sine fill and 63 bass attacks are retained at the source onsets.\nChord voicing is reduced to fit the four tonal oscillators. Pitch tolerance is for note onsets, not intra-note SNES bends.\n')
shutil.copy2(WORK / 'source-coverage.json', OUT / 'source-coverage.json')
shutil.copy2(WORK / 'native-build28/verification.json', OUT / 'native-verification.json')
shutil.copy2(WORK / 'native-note-trace/verification.json', OUT / 'native-note-playback.json')
archive = ROOT / 'build/MegaBomber-title-restored-melody-build28.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as package:
    for path in sorted(OUT.iterdir()):
        package.write(path, 'MegaBomber-title-restored-melody-build28/' + path.name)
with zipfile.ZipFile(archive) as package:
    assert package.testzip() is None
print('PASS listening ZIP', archive, archive.stat().st_size,
      hashlib.sha256(archive.read_bytes()).hexdigest())
