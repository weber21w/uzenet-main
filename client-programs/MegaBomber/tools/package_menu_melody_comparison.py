#!/usr/bin/env python3
"""Package full SNES/previous/restored menu tracks and a focused comparison."""
import hashlib
import json
import shutil
import wave
import zipfile
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'build/midi-menu-melody'
OUT = WORK / 'listening'
OUT.mkdir(exist_ok=True)
RATE = 44100
sources = {
    'SNES': ROOT / 'build/midi-menu-balance/before/build/midi-menu-envelopes/listening/M02_SNES_full.wav',
    'previous': ROOT / 'build/midi-menu-balance/native-build27/music/current_midi/M02_pre_battle_preparations.wav',
    'build29': WORK / 'native-build29/music/current_midi/M02_pre_battle_preparations.wav',
}
audio = {}
for label, source in sources.items():
    target = OUT / f'Menu_{label}_full.wav'
    shutil.copy2(source, target)
    with wave.open(str(source)) as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1, 2, RATE)
        audio[label] = np.frombuffer(wav.readframes(wav.getnframes()), '<i2')
first, last = round(8.3 * RATE), round(20.3 * RATE)
gap = np.zeros(round(.6 * RATE), dtype=np.int16)
comparison = np.concatenate([audio['previous'][first:last], gap, audio['build29'][first:last]])
with wave.open(str(OUT / 'Menu_before_then_restored.wav'), 'wb') as wav:
    wav.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
    wav.writeframes(comparison.astype('<i2').tobytes())
(OUT / 'START_HERE.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Restored menu melody</title>
<style>body{max-width:800px;margin:40px auto;padding:0 20px;font:17px/1.5 system-ui;background:#14212b;color:#eef4f7}audio{width:100%}section{padding:20px;margin:20px 0;background:#223746;border-radius:12px}</style>
<h1>Restored menu melody — build 29</h1>
<p>A pitched, non-looping sample had been treated as percussion. Its main phrase begins around 9 seconds.
All 76 primary pluck notes are restored, with delayed copies where voices are available.
The full primary sine, bass and keyboard lines are preserved; the sine delay's unisons share voices.</p>
<section><h2>Before → restored</h2><p>8.3–20.3 seconds from each native AVR recording.</p>
<audio controls preload="none" src="Menu_before_then_restored.wav"></audio></section>
<section><h2>Full restored menu</h2><audio controls preload="none" src="Menu_build29_full.wav"></audio></section>
<section><h2>Full previous menu</h2><audio controls preload="none" src="Menu_previous_full.wav"></audio></section>
<section><h2>Full SNES reference</h2><audio controls preload="none" src="Menu_SNES_full.wav"></audio></section>
<p>The restored pluck uses the existing SNES-derived guitar wave with its own short envelope and source pitch/timing.
Extra SNES delay layers are reduced to fit four tonal oscillators plus noise. The previous recording is from build 27;
its menu score and instruments were retained in build 28. Native AVR OCR2A recordings, without normalization or EQ.
The SNES reference level is not calibrated to the Uzebox.</p>
<script>document.addEventListener('play',e=>{if(e.target.tagName==='AUDIO')document.querySelectorAll('audio').forEach(a=>{if(a!==e.target)a.pause()})},true)</script></html>''')
(OUT / 'README.txt').write_text('Extract and open START_HERE.html.\nThe comparison plays the previous menu, then restored build 29, 8.3–20.3 seconds each.\nThe formerly missing phrase starts at about 9 seconds in the full track.\nAll 76 primary pluck, 64 primary sine, 110 bass and 40 keyboard attacks match the source onsets.\nThe pluck uses the existing SNES-derived guitar wave with a separate envelope. Additional delay copies are reduced.\nActual AVR OCR2A recordings; no normalization or EQ. The full title is bit-identical to approved build 28.\n')
for source, target in [('source-coverage.json', 'source-coverage.json'),
                       ('native-build29/verification.json', 'native-verification.json'),
                       ('native-note-trace/verification.json', 'native-note-playback.json'),
                       ('pluck-tuning/verification.json', 'native-pluck-tuning.json')]:
    shutil.copy2(WORK / source, OUT / target)
archive = ROOT / 'build/MegaBomber-menu-restored-melody-build29.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as package:
    for path in sorted(OUT.iterdir()):
        package.write(path, 'MegaBomber-menu-restored-melody-build29/' + path.name)
with zipfile.ZipFile(archive) as package:
    assert package.testzip() is None
print('PASS listening ZIP', archive, archive.stat().st_size,
      hashlib.sha256(archive.read_bytes()).hexdigest())
