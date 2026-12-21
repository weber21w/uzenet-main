#!/usr/bin/env python3
"""Package native-level menu and isolated-instrument comparisons for build 31."""
import hashlib,json,shutil,wave,zipfile
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1];WORK=ROOT/'build/midi-sine-cleanup'
OUT=WORK/'listening';OUT.mkdir(parents=True,exist_ok=True)
NATIVE=WORK/'native-build31';OLD=ROOT/'build/midi-sine-static/listening'
verification=json.loads((NATIVE/'verification.json').read_text());assert verification['passed']
def read(path):
    with wave.open(str(path))as wav:
        assert(wav.getnchannels(),wav.getsampwidth(),wav.getframerate())==(1,2,44100)
        return np.frombuffer(wav.readframes(wav.getnframes()),'<i2').astype(np.int32)
def comparison(path,a,b):
    pcm=np.r_[read(a),np.zeros(26460,dtype=np.int32),read(b)]
    assert max(abs(pcm))<32768
    with wave.open(str(path),'wb')as wav:
        wav.setparams((1,2,44100,0,'NONE','not compressed'));wav.writeframes(pcm.astype('<i2').tobytes())
comparison(OUT/'Menu_before_then_build31.wav',OLD/'Menu_current.wav',NATIVE/'listening/Menu_compiled.wav')
comparison(OUT/'Sine_before_then_build31.wav',OLD/'Sine_solo_current.wav',NATIVE/'listening/Sine_solo_compiled.wav')
for src,dst in [(NATIVE/'music/current_midi/M02_pre_battle_preparations.wav','Menu_build31_full.wav'),
                (ROOT/'build/midi-bass-clock/listening/Menu_build30_full.wav','Menu_build30_full.wav'),
                (NATIVE/'music/current_midi/M01_title_bomberman_is_back.wav','Title_build31_full.wav'),
                (NATIVE/'listening/Sine_solo_compiled.wav','Sine_build31_isolated.wav')]:shutil.copy2(src,OUT/dst)
shutil.copy2(NATIVE/'verification.json',OUT/'native-verification.json')
(OUT/'START_HERE.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Menu sine cleanup — build 31</title><style>body{max-width:800px;margin:40px auto;padding:0 20px;font:17px/1.5 system-ui;background:#14212b;color:#eef4f7}audio{width:100%}section{padding:20px;margin:20px 0;background:#223746;border-radius:12px}</style><h1>Menu sine cleanup — build 31</h1><p>The rapid-note instrument enters around 2.4 and 7.2 seconds. Its notes, envelope and volume settings are unchanged. Seven wavetable cells now connect smoothly across the loop; its frame correction is spread across active samples. These are actual recordings of the compiled AVR game, at native level, without EQ or normalization.</p><section><h2>Menu: before → build 31</h2><audio controls src="Menu_before_then_build31.wav"></audio></section><section><h2>Isolated rapid-note instrument: before → build 31</h2><audio controls src="Sine_before_then_build31.wav"></audio></section><section><h2>Full menu — build 31</h2><audio controls src="Menu_build31_full.wav"></audio></section><section><h2>Full menu — build 30</h2><audio controls src="Menu_build30_full.wav"></audio></section><section><h2>Full title — build 31</h2><p>The title shares the repaired wave; its note data and timing code retain their previous values.</p><audio controls src="Title_build31_full.wav"></audio></section><p>Local preview. The game download is one padded MGABMBER.UZE containing its music and all other asset payloads. The WAV files here are listening comparisons.</p><script>document.addEventListener('play',e=>{if(e.target.tagName==='AUDIO')document.querySelectorAll('audio').forEach(a=>{if(a!==e.target)a.pause()})},true)</script></html>''')
(OUT/'README.txt').write_text('Extract and open START_HERE.html. Comparisons play build 30, then compiled build 31.\nAll recordings retain native volume: no EQ, gain matching or normalization.\nThe sine rapid-note instrument starts around 2.4 and 7.2 seconds. Notes, envelopes and volume settings are unchanged.\nBuild 31 repairs seven wave cells at its loop join and distributes its frame timing correction across active samples.\nOther instruments are sample-identical throughout those two runs (through 8.9 s). A later pluck shares the oscillator, so its starting phase can differ after 8.975 s.\nThe compiled opening matches the independent diagnostic audition exactly.\nLocal preview; not published. For game deployment, use only the separately supplied padded MGABMBER.UZE; it includes all data.\n')
archive=ROOT/'build/MegaBomber-menu-sine-cleanup-build31.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6)as z:
    for path in sorted(OUT.iterdir()):z.write(path,'MegaBomber-menu-sine-cleanup-build31/'+path.name)
with zipfile.ZipFile(archive)as z:assert z.testzip()is None
final=WORK/'final';final.mkdir(exist_ok=True)
rom=ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE'
assert hashlib.sha256(rom.read_bytes()).hexdigest()==verification['rom_sha256']
shutil.copy2(rom,final/'MGABMBER.UZE')
print('PASS',archive,archive.stat().st_size,hashlib.sha256(archive.read_bytes()).hexdigest())
