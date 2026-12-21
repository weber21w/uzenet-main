#!/usr/bin/env python3
"""Private native AVR auditions for the remaining sound-review feedback."""
from pathlib import Path
import argparse,binascii,copy,hashlib,json,math,re,struct,subprocess,sys,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT,ROM_SHA,symbols,F_CPU
from review_bounce_kick import encode
from review_midi_sfx_fit import reference,features,mixer_samples,events_from_path,budget_path,rms_frames,render
from build_midi_audio import periodic,pitch

OUT=ROOT/'build/midi-remaining-sfx-review';OUT.mkdir(exist_ok=True)
TC=Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
GATED_RATE=F_CPU/1820*253/262

def fit_tone(source,fit,limit):
 notes=np.arange(27,85);models=[];ident=[]
 for slot in range(23):
  page=fit['alternate_rhythm_wave']['samples']if slot==22 else fit['waves'][slot]
  for note in notes:
   pcm=mixer_samples(page,fit['steps'][note],111,4096)[0].astype(float)-128
   models.append(features(pcm,12)[3:11].mean(axis=0));ident.append((slot,int(note)))
 models=np.asarray(models);target=features(source,limit);rms=rms_frames(source,limit);weights=(rms/max(rms.max(),1e-9))**2
 costs=((target[:,None,:]-models[None,:,:])**2).sum(axis=2)*weights[:,None]
 best=int(np.argmin(costs.sum(axis=0)));slot=ident[best][0]
 indexes=[i for i,x in enumerate(ident)if x[0]==slot];path=budget_path(costs[:,indexes],min(4,limit),notes)
 keys=notes[path];env=np.clip(np.rint(rms/max(rms.max(),1e-9)*232/8)*8,0,248).astype(int)
 ev=events_from_path(keys,'PC_PITCH')+events_from_path(env,'PC_ENV_VOL');ev.sort(key=lambda x:x[0])
 return slot,ev

def prepare():
 fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text());variants={}
 for ident,p,name in [('S08',8,'plant'),('S15',20,'cartstop')]:
  source=reference(name);slot,ev=fit_tone(source,fit,6)
  if ident=='S15':
   # The source has two short low pitched knocks, separated by silence.
   rate=GATED_RATE;note=min(range(127),key=lambda n:abs(math.log(max(fit['steps'][n]*rate/65536,1)/97.8)))
   ev=[[0,'PC_PITCH',note],[0,'PC_ENV_VOL',232],[1,'PC_ENV_VOL',64],[2,'PC_ENV_VOL',0],[4,'PC_ENV_VOL',168],[5,'PC_ENV_VOL',40]]
  variants[ident]={'name':ident+' pitched impact','components':[{'patch':p,'type':2,'wave':slot,'events':ev,'end':6}]}
 # Existing voice wave versus one extra vowel wave, with the same vocal rhythm.
 source=OUT/'hurry-source-15180.wav'
 subprocess.run(['ffmpeg','-v','error','-y','-i',ROOT/'data/voice/hurryupvoice.wav','-ac','1','-ar','15180',source],check=True)
 with wave.open(str(source))as f:voice=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(float)/32768
 active=np.flatnonzero(abs(voice)>.005);voice=voice[active[0]:active[-1]+1];count=math.ceil(len(voice)/253)
 rms=rms_frames(voice,count);padded=np.pad(voice,(512,1024));freqs=[];confidence=[];windows=[]
 for t in range(count):
  center=t*253+126;window=padded[center:center+1024];freq,conf=pitch(window,lo=550,hi=1000);freqs.append(freq);confidence.append(conf);windows.append(window)
 keys=np.array([min(range(50,100),key=lambda n:abs(math.log(max(fit['steps'][n]*GATED_RATE/65536,1)/freq)))for freq in freqs])
 for i in range(count):
  if rms[i]<rms.max()*.10:keys[i]=keys[i-1]if i else 78
 env=np.clip(np.rint(rms/rms.max()*232/8)*8,0,240).astype(int);env[env<24]=0
 # Quantized pitch and envelope preserve the pauses between syllable attacks.
 ev=events_from_path(keys,'PC_PITCH')+events_from_path(env,'PC_ENV_VOL');ev.sort(key=lambda x:x[0])
 choice=max(range(count),key=lambda i:rms[i]*max(confidence[i],0));custom=periodic(windows[choice],freqs[choice])
 for suffix,slot in [('A',15),('B','custom')]:
  variants['V02_'+suffix]={'name':'V02 vocal contour '+suffix,'components':[{'patch':7,'type':2,'wave':slot,'events':ev,'end':count+1}]}
 # The source pitch comes directly from its DSP registers, rather than rounded
 # MIDI keys. Private callbacks write the exact step and compensate blanking.
 spc=(ROOT/'data/music/spc/99 Pause.spc').read_bytes();initial=list(spc[0x10100:0x10180]);trace=[tuple(map(int,line.split(',')))for line in(ROOT/'tools/spc_traces/99 Pause.csv').read_text().splitlines()]
 pause=[]
 for patch,src_ch,end in [(16,0,65),(39,2,68)]:
  regs=initial[:];cursor=0;fine=[]
  for t in range(end):
   while cursor<len(trace)and trace[cursor][0]/1024000<=(t+.5)/60:
    _,r,value=trace[cursor];cursor+=1
    if r<128:regs[r]=value
   dsp=regs[src_ch*16+2]+((regs[src_ch*16+3]&63)<<8);freq=32000*dsp/(4096*64)
   step=round(freq*65536/(F_CPU/1820));fine.extend([[t,'PC_NOTE_UP',step&255],[t,'PC_NOTE_DOWN',step>>8]])
  env_events=[x for x in fit['patches'][str(patch)][1]if x[1]not in('PC_PITCH','PC_WAVE')]
  pause.append({'patch':patch,'type':2 if patch==16 else 0,'wave':11,'events':fine+env_events,'end':end})
 variants['S09']={'name':'S09 source pitch','components':pause}
 old=fit['patches']['10'][1];ev=[x for x in old if x[0]<18 or(x[1]=='PC_PITCH'and x[0]<34)]
 ev.extend([[18,'PC_ENV_VOL',64],[18,'PC_ENV_SPEED',-2],[24,'PC_ENV_SPEED',-5],[30,'PC_ENV_SPEED',-10]])
 variants['X01']={'name':'X01 accelerating release','components':[{'patch':9,'type':1,'wave':0,'events':fit['patches']['9'][1],'end':13},{'patch':10,'type':2,'wave':7,'events':ev,'end':34}]}
 blob=bytearray((ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE').read_bytes());assert hashlib.sha256(blob).hexdigest()==ROM_SHA
 report=json.loads((ROOT/'build/resident-midi-network-pipeline/build-report.json').read_text());image_at=report['arena0_sector']*512+512;image=bytearray(blob[image_at:image_at+61440]);sy=symbols(ROOT/'.resident-midi-network-pipeline-map0/resident.elf')
 cursor=(ROOT/'.resident-midi-network-pipeline-map0/resident.bin').stat().st_size;first=cursor
 wave_at=(cursor+255)&~255;assert image[cursor:wave_at+256]==b'\xff'*(wave_at+256-cursor)
 image[wave_at:wave_at+256]=bytes(x&255 for x in custom);cursor=wave_at+256;custom_slot=(wave_at-sy['waves'])//256;assert 0<=custom_slot<256
 # Slots 3/4 were disabled in the deployed dispatcher. They are enabled only in
 # this private audition image, with short native step/phase callbacks.
 asm='''#include <avr/io.h>
.text
.global FineLo,FineHi
FineLo:
 ldi r18,6
 mul r24,r18
 ldi r30,lo8(MIXER+1)
 ldi r31,hi8(MIXER+1)
 add r30,r0
 adc r31,r1
 clr r1
 st Z,r22
 ret
FineHi:
 ldi r18,6
 mul r24,r18
 ldi r30,lo8(MIXER+2)
 ldi r31,hi8(MIXER+2)
 add r30,r0
 adc r31,r1
 clr r1
 st Z,r22
 sbiw r30,1
 ld r18,Z+
 ld r19,Z+
 movw r20,r18
 lsl r18
 rol r19
 lsl r18
 rol r19
 lsl r18
 rol r19
 add r18,r20
 adc r19,r21
 ld r20,Z+
 ld r21,Z
 add r20,r18
 adc r21,r19
 st Z,r21
 st -Z,r20
 ret
'''.replace('MIXER',str(sy['mixer']&65535))
 (OUT/'fine.S').write_text(asm);subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-nostdlib','-Wl,-e,FineLo',OUT/'fine.S','-o',OUT/'fine.elf'],check=True)
 subprocess.run([TC/'avr-objcopy','-O','binary',OUT/'fine.elf',OUT/'fine.bin'],check=True);fs=symbols(OUT/'fine.elf');code=(OUT/'fine.bin').read_bytes()
 cursor=(cursor+1)&~1;helper_at=cursor;image[cursor:cursor+len(code)]=code;cursor+=len(code)
 for index,name in[(3,'FineLo'),(4,'FineHi')]:
  at=sy['patchCommands']+index*2;assert image[at:at+2]==b'\0\0';struct.pack_into('<H',image,at,(helper_at+fs[name])//2)
 for v in variants.values():
  for c in v['components']:
   c['events'].sort(key=lambda x:x[0]);c['address']=cursor
   if c['wave']=='custom':c['wave']=custom_slot
   data=encode(c['events'],c['end']);assert image[cursor:cursor+len(data)]==b'\xff'*len(data);image[cursor:cursor+len(data)]=data;cursor+=len(data)
 assert cursor<61440,(first,cursor)
 blob[image_at:image_at+61440]=image;struct.pack_into('<I',blob,image_at-512+334,zlib.crc32(image));meta=report['metadata_first_sector']*512
 for page in range(240):struct.pack_into('<H',blob,meta+16+page*2,binascii.crc_hqx(image[page*256:(page+1)*256],0xffff))
 struct.pack_into('<H',blob,meta+510,binascii.crc_hqx(blob[meta:meta+510],0xffff));(OUT/'audition.uze').write_bytes(blob)
 plan={'base_ROM_sha256':ROM_SHA,'private_ROM_sha256':hashlib.sha256(blob).hexdigest(),'production_assets_modified':False,'map':0,'image_offset':image_at,'private_flash_bytes':cursor-first,'custom_wave_slot':custom_slot,'variants':variants,'pause_step_and_phase_callbacks':'Private native AVR callbacks; source DSP pitch, nine missing phase updates compensated','allocation_change':'S08 and S15 tonal options use the shared tonal FX voice; runtime contention must be qualified before installation.'}
 (OUT/'plan.json').write_text(json.dumps(plan,indent=2)+'\n');print('Prepared',cursor-first,'private bytes; variants',list(variants),flush=True)

class Audition(Capture):
 def __init__(self):
  super().__init__(OUT,'native');self.plan=json.loads((OUT/'plan.json').read_text());self.rom=(OUT/'audition.uze').read_bytes()
 def image_for(self,m):
  if m==0:return self.rom[self.plan['image_offset']:self.plan['image_offset']+61440]
  return(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
 def select(self,m):
  if m==0:
   self.sy=symbols(ROOT/'.resident-midi-network-pipeline-map0/resident.elf');self.image=self.image_for(m);assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
  else:super().select(m)
 def overlay(self,m):
  expected=self.image_for(m)
  for _ in range(80):
   self.emu.frames(30)
   if self.emu.block('FLASH',5142,1)==bytes([m])and self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(expected):
    self.select(m)
    if m==29 and self.read('guistate')[0]in(8,9):return
    if m!=29 and self.read('gamestate')[0]&2 and not self.read('gamestate')[0]&16:return
  raise AssertionError(('overlay timeout',m))
 def arena(self):
  self.emu.key(8);self.overlay(29);self.emu.key(8);self.emu.key(8);self.overlay(0);self.emu.stop(self.sy,'Logic')
  self.put('bot_mask',[0]);self.put('padstate',[0]*8);self.put('oldpadstate',[0]*8);self.put('roundtime',list((60000).to_bytes(2,'little')))
  for b in range(16):self.write_at('SRAM',self.sy['mb_bm']+b*7+6,[255])
 def component(self,c):
  original=self.image;virtual=bytearray(original);at=self.sy['patches']+c['patch']*4
  virtual[at:at+4]=bytes([c['type'],c['address']&255,c['address']>>8,c['wave']]);self.image=virtual
  try:self.seed(c['patch'])
  finally:self.image=original
 def audition(self):
  self.arena()
  for ident,patches in [('S08',[8]),('S09',[16,39]),('S15',[20]),('V02',[7]),('X01',[9,10])]:
   self.clear();self.effect(patches);self.record('native',ident+'_current',ident+' current',110)
   keys=['V02_A','V02_B']if ident=='V02'else[ident]
   for key in keys:
    self.clear()
    for c in self.plan['variants'][key]['components']:self.component(c)
    self.record('native',key+'_revised',self.plan['variants'][key]['name'],110)
  assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
  (OUT/'native-capture.json').write_text(json.dumps({'passed':True,'native_AVR_DAC':True,'base_ROM_sha256':ROM_SHA,'private_ROM_sha256':self.plan['private_ROM_sha256'],'production_assets_modified':False,'recordings':self.rows},indent=2)+'\n')

def main():
 p=argparse.ArgumentParser();p.add_argument('--prepare',action='store_true');p.add_argument('--capture',action='store_true');a=p.parse_args()
 if a.prepare:prepare()
 if a.capture:
  with Audition()as cap:cap.audition()
if __name__=='__main__':main()
