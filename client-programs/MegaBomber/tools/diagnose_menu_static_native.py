#!/usr/bin/env python3
"""Audition opening-menu stems through the unmodified AVR mixer.

Only note velocities in private emulator SPI RAM are muted. The delivered
ROM, flash data, original score timing, patches, waves and engine stay intact.
Shared oscillators can retain different phases when their other notes are
muted, so these are diagnostic solos rather than additive multitrack stems.
"""
import hashlib,json,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT,RATE,put_wav
from music_format import events

OUT=ROOT/'build/midi-menu-static';OUT.mkdir(parents=True,exist_ok=True)
with Capture(OUT,'isolation')as cap:
 cap.arena();start,size=cap.bounds['SETUP'];original=cap.bank
 cases=[('full',None),('bass',{28}),('drums',{'noise'}),('keyboard',{35}),('sine',{55}),('without_bass',{'noise',35,55,61})]
 for label,keep in cases:
  cap.clear();bank=bytearray(original);programs=[0]*5
  for event in events(original[start:start+size]):
   p=event.payload;ch=p[0]&15
   if p[0]&240==192:programs[ch]=p[1]
   elif p[0]&240==144 and p[2]:
    part='noise'if ch==3 else programs[ch]
    if keep is not None and part not in keep:bank[start+event.data_offset+1]=0
  cap.write_at('SPIRAM',0,bank)
  cap.put('music_cache_base',[255,255]);cap.song('SETUP')
  samples,stats=cap.pcm(240);target=OUT/'listening'/(label+'.wav');put_wav(target,samples)
  row={'id':label,'path':str(target.relative_to(OUT)),**stats,'seconds':len(samples)/RATE,'sha256':hashlib.sha256(target.read_bytes()).hexdigest()}
  cap.rows.append(row);(OUT/'progress.json').write_text(json.dumps(cap.rows,indent=2)+'\n');print('Recorded',label,row,flush=True)
  if label=='full':
   with wave.open(str(ROOT/'build/midi-menu-melody/listening/Menu_build29_full.wav'))as wav:reference=np.frombuffer(wav.readframes(len(samples)),'<i2')
   assert np.array_equal(reference,samples),'Baseline differs from delivered clip'
 cap.clear();cap.write_at('SPIRAM',0,original);cap.put('music_cache_base',[255,255])
 # A steady held bass distinguishes waveform texture from note-start clicks.
 cap.song('SETUP');cap.emu.frames(1);cap.clear();cap.seed(28,volume=162,note=25,fx=False,channel=2);cap.emu.frames(1)
 base=cap.sy['tracks']+2*cap.size
 for name,value in [('envelopeVol',218),('envelopeStep',0),('patchNextDeltaTime',255),('patchCurrDeltaTime',0)]:cap.write_at('SRAM',base+cap.fields[name],[value])
 samples,stats=cap.pcm(120);target=OUT/'listening/bass_held.wav';put_wav(target,samples)
 cap.rows.append({'id':'bass_held','path':str(target.relative_to(OUT)),**stats,'seconds':len(samples)/RATE,'note':25,'volume':162,'envelopeVol':218})
 assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
 report={'passed':True,'rom_sha256':cap.rom_sha,'native_baseline_matches_delivered_clip':True,'program_flash_unchanged':True,'recordings':cap.rows,'no_normalization_or_EQ':True,'fixture':'Private SPI RAM velocity muting; solo oscillator phases may differ when another instrument sharing that oscillator is muted. Held-bass test freezes its envelope in private SRAM.'}
 (OUT/'isolation.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS native opening instrument isolation',flush=True)
