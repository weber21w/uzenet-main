#!/usr/bin/env python3
"""Package native MIDI auditions, original references and an offline review index."""
from pathlib import Path
import argparse,csv,hashlib,html,json,math,subprocess,wave,zipfile
import numpy as np
from capture_midi_soundbank import ROOT,RATE,ROM_SHA,MUSIC,FX
from build_spc_sequences import TRACKS

def wav(path):
 with wave.open(str(path))as f:
  assert (f.getnchannels(),f.getsampwidth(),f.getframerate())==(1,2,RATE)
  return np.frombuffer(f.readframes(f.getnframes()),'<i2')
def write(path,data):
 with wave.open(str(path),'wb')as f:
  f.setparams((1,2,RATE,0,'NONE','not compressed'));f.writeframes(data.astype('<i2').tobytes())
def convert(source,target,raw=False,seconds=None):
 target.parent.mkdir(parents=True,exist_ok=True)
 args=['ffmpeg','-v','error','-y']
 if raw:args+=['-f','s16le','-ar','32000','-ac','2']
 args+=['-i',str(source)]
 if seconds is not None:args+=['-t',str(seconds)]
 subprocess.run(args+['-ac','1','-ar',str(RATE),'-c:a','pcm_s16le',str(target)],check=True)

def references(out):
 rows={};manifest=json.loads((ROOT/'data/music/sequences/manifest.json').read_text());work=out/'reference-work';work.mkdir(exist_ok=True)
 tracer=work/'spc_trace';lib=ROOT/'tools/vendor/snes_spc/snes_spc'
 subprocess.run(['g++','-O2','-DSPC_NO_COPY_STATE_FUNCS=1','-include',ROOT/'tools/spc_trace_hook.h',ROOT/'tools/spc_trace.cpp',lib/'SNES_SPC.cpp',lib/'SNES_SPC_misc.cpp',lib/'SNES_SPC_state.cpp',lib/'SPC_DSP.cpp','-o',tracer],check=True)
 for ident,label,name in MUSIC:
  path=Path('music/original_reference')/(ident+'_'+label.lower()+'.wav')
  if label in TRACKS:
   source=ROOT/'data/music/spc'/(TRACKS[label][0]+'.spc')
   duration=manifest[label].get('source_duration_frames',manifest[label]['duration_frames'])/60+1.5
   raw=work/(ident+'.raw')
   subprocess.run([tracer,source,str(math.ceil(duration)),raw],stdout=subprocess.DEVNULL,check=True)
   convert(raw,out/path,raw=True,seconds=duration);kind='Original SNES SPC playback';raw.unlink()
  else:
   source=ROOT/'tools/audio_reference'/('ready.wav'if label=='PREGAME'else'pause-spc.wav')
   convert(source,out/path);kind='Original source recording'
  rows[ident]={'path':str(path),'source':str(source.relative_to(ROOT)),'kind':kind}
  print('Reference',ident,name,flush=True)
 for ident,key,name,patches in FX:
  if ident.startswith('V'):source=ROOT/'data/voice'/(key+'.wav')
  else:source=ROOT/'data/sfx'/({'landing':'bounce','block_drop':'cartstop'}.get(key,key)+'.wav')
  path=Path('effects/original_reference')/(ident+'_'+key+'.wav');convert(source,out/path)
  rows[ident]={'path':str(path),'source':str(source.relative_to(ROOT)),'kind':'Original source recording'}
  if ident.startswith('X'):rows[ident]['note']='Closest source reference; the MIDI event is a composite/alternate use.'
 (out/'reference-metadata.json').write_text(json.dumps(rows,indent=2)+'\n')

def package(out):
 refs=json.loads((out/'reference-metadata.json').read_text());rows=[];groups={}
 for group in ('menus','battle','effects','instruments'):
  report=json.loads((out/'capture'/group/'capture.json').read_text())
  assert report['passed']and report['rom_sha256']==ROM_SHA and report['program_flash_unchanged']
  rows+=[row for row in report['recordings']if group=='instruments' or not row['id'].startswith('I')];groups[group]=report
 ids=[row['id']for row in rows];assert len(ids)==len(set(ids))==71
 assert {x[0]for x in MUSIC+FX}.issubset(ids)
 for row in rows:
  path=out/row['path'];assert hashlib.sha256(path.read_bytes()).hexdigest()==row['sha256']
  data=wav(path);assert len(data)>0 and np.max(np.abs(data.astype(np.int32)))>256,('silent recording',row['id'])
  row['peak']=int(np.max(np.abs(data.astype(np.int32))))/32768
  row['rms']=float(np.sqrt(np.mean((data.astype(float)/32768)**2)))
  if row['id'].startswith(('S','V','X','I')):
   tail=data[-RATE//8:];assert np.max(abs(tail.astype(np.int32)))==0,('cut tail',row['id'])
  if row['id']in refs:
   ref=refs[row['id']];row['reference']=ref
   if row['id'].startswith(('S','V','X')):
    ab=Path('effects/ab_reference_then_midi')/(row['id']+'_reference_then_midi.wav');(out/ab.parent).mkdir(parents=True,exist_ok=True)
    write(out/ab,np.concatenate([wav(out/ref['path']),np.zeros(round(.6*RATE),dtype=np.int16),data]))
    row['ab_path']=str(ab)
 def key(row):return ({'S':0,'V':1,'X':2,'M':3,'G':4,'I':5}[row['id'][0]],int(row['id'][1:]))
 rows.sort(key=key)
 names={'S':'Effects','V':'Voice cues','X':'Additional gameplay sounds','M':'Full music tracks and cues','G':'Effects over battle music','I':'Individual instruments and drums'}
 esc=html.escape
 def player(path):return '<audio controls preload="none" src="'+esc(path,quote=True)+'"></audio>'
 sections=[]
 for prefix,title in names.items():
  body=[]
  for row in rows:
   if row['id'][0]!=prefix:continue
   ref=row.get('reference');note=[]
   if ref and ref.get('note'):note.append(ref['note'])
   if row['id']=='M04':note.append('The MIDI trophy intentionally ends earlier than the SNES original.')
   if row['id']=='M06':note.append('Cached music-bank cue. The current pause-menu effect is S09.')
   if prefix=='V':note.append('The MIDI version uses a synthesized cue for this voice event.')
   if prefix=='I':note.append('Program '+str(row['patch'])+', note '+str(row['note'])+', volume '+str(row['note_volume'])+'; isolated at a representative score velocity.')
   if prefix=='G':note.append('; '.join(f'{x["seconds"]:g}s {x["id"]} {x["name"]}'for x in row['events']))
   ab='<br><a href="'+esc(row['ab_path'],quote=True)+'">Reference → MIDI comparison</a>'if 'ab_path'in row else ''
   body.append('<tr><th>'+esc(row['id'])+'<br>'+esc(row['name'])+'</th><td>'+(player(ref['path'])if ref else '—')+'</td><td>'+player(row['path'])+ab+'</td><td>'+esc(' '.join(note))+'</td></tr>')
  sections.append('<h2>'+title+'</h2><table><thead><tr><th>Sound</th><th>Original reference</th><th>Current MIDI build 24</th><th>Notes</th></tr></thead><tbody>'+''.join(body)+'</tbody></table>')
 page='''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>MegaBomber MIDI build 24 sound review</title><style>body{max-width:1400px;margin:32px auto;padding:0 20px;font:16px/1.5 system-ui;color:#e6edf3;background:#101820}h1,h2{line-height:1.2}a{color:#8dd0ff}table{border-collapse:collapse;width:100%;margin:20px 0 50px}th,td{padding:14px;text-align:left;border-bottom:1px solid #344552;vertical-align:top}th:first-child{min-width:170px}audio{max-width:100%;width:270px}p{max-width:1000px}.intro{padding:18px;background:#1d2d3a;border-radius:12px}@media(max-width:850px){table,thead,tbody,tr,th,td{display:block}thead{display:none}tr{margin-bottom:25px}td{padding:8px 14px}}</style><h1>MegaBomber MIDI · Build 24 sound review</h1><div class="intro"><p>71 current recordings: all 17 effects, five voice cues, two extra gameplay combinations, 11 full music tracks/cues, two examples with effects over music, and 34 isolated instruments/drums.</p><p>Compare the original reference with the current MIDI recording. Effect comparison files play <b>reference first, 0.6 seconds silence, then MIDI</b>. The current recordings use the released AVR engine at game master volume 128 with no normalization or EQ. Reference recordings retain their own source levels; their loudness is not calibrated to the console.</p><p>Only one player runs at a time. Please identify a sound by its ID (for example S03, V04, I57, or M07 at 1:02). You can write notes in <a href="review_notes.csv">review_notes.csv</a>. All files are lossless mono WAV at 44.1 kHz. Looping music includes one complete loop and a short wrap; one-shot cues include their release tails.</p></div>'''+''.join(sections)+'''<script>document.addEventListener('play',e=>{if(e.target.tagName==='AUDIO')document.querySelectorAll('audio').forEach(a=>{if(a!==e.target)a.pause()})},true)</script></html>'''
 (out/'START_HERE.html').write_text(page)
 with(out/'review_notes.csv').open('w',newline='')as f:
  writer=csv.writer(f);writer.writerow(['ID','Sound','Timestamp if music','What needs changing','Priority'])
  writer.writerows([r['id'],r['name'],'','','']for r in rows)
 (out/'README.txt').write_text('''MegaBomber MIDI build 24 — complete sound review

Extract the ZIP and open START_HERE.html in a browser. No server is needed.
You can also play the WAV files directly. Use review_notes.csv for feedback.

S01–S17: all mapped sound effects.
V01–V05: all five voice-event replacements (synthesized MIDI cues).
X01–X02: combined bomb landing and sudden-death block drop.
M01–M11: all cached music, including both full battle themes and fast versions.
G01–G02: effects over each normal battle theme; the index lists event times.
I12–I60: the 34 programs used by the music, including individual drums.

effects/ab_reference_then_midi plays the original first, then 0.6 seconds of
silence, then the current MIDI effect. Full music references are separate so
you can compare passages with the index's players.

Current audio is reconstructed from the actual timestamped OCR2A DAC writes
of the released AVR ROM. Game master volume is 128. Song starts and isolated
patch starts are seeded only in private emulator SRAM, with deterministic
oscillator phase and no competing effects/CPUs. In-game synthesis code,
instrument waves, patches and program flash are unchanged. The two game-mix
clips are controlled auditions showing effects over real native music.

All current recordings retain their output levels: no per-file gain,
normalization, limiting or EQ was applied. Instrument auditions use a
representative note/velocity from the actual score; their levels vary.
The export reconstructs the DAC levels, without the physical analog filter.
Original references are SNES SPC playback or the project's original source
recordings; source loudness is not calibrated to in-game MIDI output.

Looping tracks contain one complete loop plus about half a second of wrap.
One-shot cues contain the complete score and 1.5 seconds for release.
The MIDI trophy is intentionally shorter than the SNES trophy.
The cached pause music (M06) and the actual pause-menu effect (S09) are both
included. X01/X02 use the closest source references, identified in the index.

To report a problem, send the ID and what sounds wrong, for example:
V04: too harsh; S03: needs more low-end; M07 at 1:02: backing too quiet.

This ZIP is for listening on your computer. It contains no game or SD update.
''')
 manifest={'build':24,'rom_sha256':ROM_SHA,'native_recordings':len(rows),'reference_recordings':len(refs),'effect_AB_recordings':sum('ab_path'in x for x in rows),'rate':RATE,'lossless':True,'master_volume':128,'no_normalization_or_EQ':True,'capture_method':'Timestamped native AVR OCR2A DAC writes; deterministic SRAM audition fixtures; unchanged program flash','recordings':rows}
 (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
 files=[out/'START_HERE.html',out/'README.txt',out/'review_notes.csv',out/'manifest.json']
 for folder in ('effects','music','instruments','game_mix'):files+=sorted((out/folder).rglob('*.wav'))
 archive=out.parent/'MegaBomber-MIDI-build24-sound-review.zip';top='MegaBomber-MIDI-build24-sound-review'
 with zipfile.ZipFile(archive,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6)as z:
  for path in files:z.write(path,top+'/'+str(path.relative_to(out)))
 with zipfile.ZipFile(archive)as z:
  assert z.testzip()is None
  assert len(z.namelist())==len(files)
  assert not any(name.lower().endswith(('.uze','.c','.h','.py','.spc','.raw'))for name in z.namelist())
 report={'passed':True,'archive':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'files':len(files),'native_recordings':len(rows),'reference_recordings':len(refs),'effect_AB_recordings':sum('ab_path'in x for x in rows),'non_silent_native_clips':True,'effect_and_instrument_tails_complete':True,'all_capture_groups_match_build24':True}
 (out/'package-verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',json.dumps(report),flush=True)

def main():
 p=argparse.ArgumentParser();p.add_argument('--references-only',action='store_true');p.add_argument('--output',type=Path,default=ROOT/'build/midi-sound-review-build24');a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
 if a.references_only:references(out)
 else:package(out)
if __name__=='__main__':main()
