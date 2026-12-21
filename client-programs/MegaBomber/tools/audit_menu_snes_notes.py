#!/usr/bin/env python3
"""Match played title/menu notes to active SNES voices and audit tuning."""
import argparse,bisect,collections,hashlib,json,math,re,sys
from pathlib import Path
import numpy as np
from analyze_spc import trace
from build_midi_audio import STOCK_STEPS
from music_format import events
from spc_samples import decode,fit as source_wave

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/midi-menu-balance';OUT.mkdir(exist_ok=True)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output',type=Path,default=OUT/'source-audit.json')
args=parser.parse_args()
PROFILE=json.loads((ROOT/'data/music/menu_title_tuning.json').read_text())
# Periods are independently recoverable from the BRR loop spectra: 48/2,
# 1920/8, 480/18, 128/4, 160/1, 576/2 and the shared 32-sample sine.
TRACKS={
 'TITLE':('03 Bomberman is Back!',22,{27:(1,32),31:(0,24),36:(2,240),37:(3,480/18),38:(4,32)}),
 'SETUP':('04 Pre-Battle Preparations',47.952,{28:(2,160),35:(9,288),55:(1,32),61:(0,42)})
}

def bounds(label,header):
 at=int(re.search('#define '+label+r'_SONG_OFFSET (\d+)U',header)[1])
 length=int(re.search('#define '+label+r'_SONG_LENGTH (\d+)U',header)[1])
 return at,length

def audit(label,blob,tuned,header):
 song,duration,mapping=TRACKS[label]
 spc,notes,offs=trace(ROOT/'tools/spc_traces'/f'{song}.csv')
 voices=collections.defaultdict(list)
 for i,note in enumerate(notes):voices[note[1]].append(i)
 ends={}
 for channel,indices in voices.items():
  releases=sorted(t for t,ch in offs if ch==channel)
  for index,i in enumerate(indices):
   at=notes[i][0];off=bisect.bisect_right(releases,at+1e-9)
   ends[i]=min(notes[indices[index+1]][0]if index+1<len(indices)else duration,
               releases[off]if off<len(releases)else duration,duration)
 start,length=bounds(label,header);programs=[0]*5;errors=[];rows=[];unmatched=[]
 for event in events(blob[start:start+length]):
  payload=event.payload;channel=payload[0]&15
  if payload[0]&240==192:programs[channel]=payload[1]
  elif payload[0]&240==144 and payload[2] and channel!=3:
   patch=programs[channel];src,period=mapping[patch]
   scale=PROFILE['patch_scales'][str(patch)]if tuned else 247
   step=STOCK_STEPS[payload[1]]*scale//256
   native_hz=step*PROFILE['cpu_hz']/(PROFILE['scanline_cycles']*65536)
   at=event.frame/60;candidates=[]
   for i,note in enumerate(notes):
    t,ch,sample,pitch,volume=note
    tolerance=1/120+1e-6 # The converter rounds source events to 60-Hz frames.
    if sample!=src or not pitch or not volume or t>at+tolerance or ends[i]<at-tolerance:continue
    source_hz=32000*pitch/(4096*period)
    cents=1200*math.log2(native_hz/source_hz)
    candidates.append((abs(cents),cents,source_hz,note))
   if not candidates:unmatched.append([event.frame,channel,patch,payload[1]]);continue
   absolute,cents,source_hz,note=min(candidates,key=lambda row:row[0])
   errors.append(absolute)
   rows.append({'frame':event.frame,'channel':channel,'patch':patch,'AVR_note':payload[1],
                'source_voice':note[1],'source_sample':src,'source_pitch_register':note[3],
                'source_Hz':source_hz,'native_Hz':native_hz,'error_cents':cents})
 return {'played_notes':len(rows),'unmatched':unmatched,
         'source_game':spc[0x4e:0x6e].split(b'\0')[0].decode('latin1'),
         'median_abs_cents':float(np.median(errors)),
         'max_abs_cents':max(errors),'source_SPC_sha256':hashlib.sha256(spc).hexdigest(),'notes':rows}

def settled_pitches(label):
 song,duration,mapping=TRACKS[label];spc,notes,_=trace(ROOT/'tools/spc_traces'/f'{song}.csv')
 regs=list(spc[0x10100:0x10180]);times=[[]for _ in range(8)];values=[[]for _ in range(8)]
 for line in(ROOT/'tools/spc_traces'/f'{song}.csv').open():
  tick,reg,value=map(int,line.split(','))
  if reg>=128:continue
  regs[reg]=value
  if reg%16 in(2,3):
   channel=reg//16;times[channel].append(tick/1024000)
   values[channel].append(regs[channel*16+2]+((regs[channel*16+3]&63)<<8))
 changes=[];samples={src for src,period in mapping.values()}
 for at,channel,src,pitch,volume in notes:
  if at>=duration or src not in samples or not pitch or not volume:continue
  after=[values[channel][max(0,bisect.bisect_right(times[channel],at+delay)-1)]for delay in(.004,.006,.008)]
  settled=int(np.median(after))
  if settled!=pitch:changes.append({'seconds':at,'voice':channel,'key_on_pitch':pitch,'settled_pitch':settled})
 return changes

old=(OUT/'before/data/MUSIC.DAT').read_bytes();new=(ROOT/'data/MUSIC.DAT').read_bytes();report={'tracks':{}}
old_header=(OUT/'before/data/music_stream.inc').read_text()
new_header=(ROOT/'data/music_stream.inc').read_text()
for label in TRACKS:
 before=audit(label,old,False,old_header);after=audit(label,new,True,new_header)
 assert not after['unmatched'],(label,after['unmatched'])
 assert after['max_abs_cents']<12,(label,after['max_abs_cents'])
 changes=settled_pitches(label)
 report['tracks'][label]={'before':before,'after':after,'post_key_on_pitch_changes':changes}
 print(label,'played notes',after['played_notes'],'median/max cents',round(after['median_abs_cents'],3),round(after['max_abs_cents'],3),'post-KON changes',len(changes))

decoded=[]
for song,src in [('03 Bomberman is Back!',1),('04 Pre-Battle Preparations',1),('06a Bombing Melee',0)]:
 pcm,length,loops=decode((ROOT/'data/music/spc'/f'{song}.spc').read_bytes(),src)
 decoded.append(hashlib.sha256(pcm.astype('<i2').tobytes()).hexdigest())
assert len(set(decoded))==1
fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
assert fit['waves'][1]==source_wave((ROOT/'data/music/spc/04 Pre-Battle Preparations.spc').read_bytes(),1,32,wrap_single_cycle=True)['wave']
assert fit['waves'][2]==source_wave((ROOT/'data/music/spc/04 Pre-Battle Preparations.spc').read_bytes(),2,160)['wave']
assert fit['waves'][23]==source_wave((ROOT/'data/music/spc/03 Bomberman is Back!.spc').read_bytes(),3,480/18)['wave']
report.update(passed=True,music_sha256=hashlib.sha256(new).hexdigest(),
 tuning_profile_sha256=hashlib.sha256((ROOT/'data/music/menu_title_tuning.json').read_bytes()).hexdigest(),
 shared_sine_decoded_samples_identical=True,shared_sine_sha256=decoded[0],
 shared_sine_loop='Final source-sample interval wraps to the first sample; all other fitted cells and peak gain are preserved',
 title_bass_lead_chord='Own TITLE BRR sources 2/3/4; bass/chord also blend source attack cycles',
 menu_bass_keyboard='Own SETUP BRR sources 2/9; keyboard also blends source attack cycles',
 menu_restored_pluck='SETUP source 0 pitch/timing; native patch 61 reuses the existing SNES-derived guitar wave 16 with a separate decaying envelope',
 title_bell='The TITLE bell line reuses the TROPHY BRR bell waveform; source period matches TITLE bell',
 percussion='Uzebox noise-channel synthesis',
 limitations=['This membership audit verifies retained notes, not completeness; audit_title_voice_coverage.py checks melody onsets independently.',
              'Four tonal oscillators plus one noise voice reduce the eight-voice SNES arrangement.',
              'Wavetables approximate the sampled instruments; SNES echo/interpolation and every source voice are not reproduced.'])
args.output.parent.mkdir(parents=True,exist_ok=True)
args.output.write_text(json.dumps(report,indent=2)+'\n')
