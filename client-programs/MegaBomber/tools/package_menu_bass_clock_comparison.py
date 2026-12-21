#!/usr/bin/env python3
"""Package full before/after menu audio from the compiled bass clock fix."""
from pathlib import Path
import hashlib,json,shutil,wave,zipfile
import numpy as np

ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/midi-bass-clock';OUT=WORK/'listening'
OUT.mkdir(exist_ok=True);RATE=44100
def read(path):
    with wave.open(str(path))as wav:
        assert(wav.getnchannels(),wav.getsampwidth(),wav.getframerate())==(1,2,RATE)
        return np.frombuffer(wav.readframes(wav.getnframes()),'<i2').astype(np.int32)
def write(path,samples):
    assert np.max(np.abs(samples))<32768
    with wave.open(str(path),'wb')as wav:
        wav.setparams((1,2,RATE,0,'NONE','not compressed'));wav.writeframes(samples.astype('<i2').tobytes())
before=ROOT/'build/midi-menu-melody/listening/Menu_build29_full.wav'
after=WORK/'native-build30/music/current_midi/M02_pre_battle_preparations.wav'
shutil.copy2(before,OUT/'Menu_build29_full.wav');shutil.copy2(after,OUT/'Menu_build30_full.wav')
gap=np.zeros(round(.6*RATE),dtype=np.int32)
write(OUT/'Opening_before_then_build30.wav',np.concatenate([read(before)[:4*RATE],gap,read(after)[:4*RATE]]))
write(OUT/'Held_bass_before_then_build30_2x.wav',np.concatenate([
    read(ROOT/'build/midi-menu-static/clock/held_original.wav')*2,gap,
    read(WORK/'native-build30/held_compiled.wav')*2]))
verification=json.loads((WORK/'native-build30/verification.json').read_text());assert verification['passed']
shutil.copy2(WORK/'native-build30/verification.json',OUT/'native-verification.json')
(OUT/'START_HERE.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Smoother menu bass — build 30</title><style>body{max-width:800px;margin:40px auto;padding:0 20px;font:17px/1.5 system-ui;background:#14212b;color:#eef4f7}audio{width:100%}section{padding:20px;margin:20px 0;background:#223746;border-radius:12px}</style><h1>Smoother menu bass — build 30</h1><p>The timing correction is now compiled into the AVR game. The bass waveform, notes, envelope and mean pitch retain their previous values. The correction is spread across active samples instead of applied as one large phase jump per field.</p><section><h2>Opening: build 29 → build 30</h2><audio controls src="Opening_before_then_build30.wav"></audio></section><section><h2>Steady held bass: before → compiled fix</h2><p>2× linear audition gain; no clipping. This isolates the timing artifact from note starts.</p><audio controls src="Held_bass_before_then_build30_2x.wav"></audio></section><section><h2>Full improved menu</h2><audio controls src="Menu_build30_full.wav"></audio></section><section><h2>Full previous menu</h2><audio controls src="Menu_build29_full.wav"></audio></section><p>Captured from actual AVR OCR2A writes. No EQ or normalization. The held-note comparison alone has labelled 2× gain; all menu recordings use their native level. The approved title and both battle themes/fast versions retain identical native samples. This addresses a confirmed bass timing artifact, not every possible source of noise.</p><script>document.addEventListener('play',e=>{if(e.target.tagName==='AUDIO')document.querySelectorAll('audio').forEach(a=>{if(a!==e.target)a.pause()})},true)</script></html>''')
(OUT/'README.txt').write_text('Extract and open START_HERE.html.\nComparisons play build 29, then compiled build 30. Full before/after menu tracks included.\nBass notes, waveform, envelope and mean pitch are unchanged. The native AVR timing fix matches the successful diagnostic audition exactly.\nOnly the held-bass comparison is amplified 2x, without clipping; menu tracks retain native level. No EQ or normalization.\n')
archive=ROOT/'build/MegaBomber-menu-bass-clock-build30.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
    for path in sorted(OUT.iterdir()):z.write(path,'MegaBomber-menu-bass-clock-build30/'+path.name)
with zipfile.ZipFile(archive)as z:assert z.testzip()is None
print('PASS',archive,archive.stat().st_size,hashlib.sha256(archive.read_bytes()).hexdigest())
