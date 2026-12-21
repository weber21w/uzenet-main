#!/usr/bin/env python3
"""Build private S06/S07 auditions; production patches and releases stay intact."""
from pathlib import Path
import argparse,binascii,copy,hashlib,json,re,struct,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT,ROM_SHA,put_wav
from review_midi_sfx_fit import (reference,render,metrics,mixer_samples,features,
                                fit_effect,events_from_path,budget_path)

OUT=ROOT/'build/midi-bounce-kick-review'
COMMANDS={name:int(value)for name,value in re.findall(r'#define\s+(PC_\w+)\s+(\d+)',(ROOT/'kernel/defines.h').read_text())}

def encode(events,end):
 result=bytearray();previous=0
 for at,cmd,value in sorted(events,key=lambda x:x[0]):
  assert 0<=at-previous<=255
  result+=bytes([at-previous,COMMANDS[cmd],value&255]);previous=at
 result+=bytes([end-previous,COMMANDS['PC_NOTE_CUT'],0,0,255])
 return result

def prepare():
 OUT.mkdir(parents=True,exist_ok=True);fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
 # Search both 15-bit and repeating 7-bit noise. The old fitter restricted
 # bounce to odd (15-bit) settings, excluding its more resonant alternatives.
 templates=[]
 for param in range(256):
  a=mixer_samples(None,0,110,16384,noise_param=param)[0].astype(float)-128
  templates.append(features(a,60)[4:56].mean(axis=0))
 templates=np.array(templates)
 result,ev,source,before,after=fit_effect(fit,'bounce',templates,noise_candidates=np.arange(256))
 variants={'S06_A':{'patch':9,'events':ev,'end':13,'name':'S06 A - refitted noise and decay','fit':result}}
 # A second option retains the noise voice but adds the source's alternating
 # short decay pulses. It can still layer with S07 on the separate tone voice.
 even=templates[::2];target=features(source,13);rms=np.array([np.sqrt(np.mean(source[t*253:(t+1)*253]**2))if len(source[t*253:(t+1)*253])else 0 for t in range(13)])
 costs=((target[:,None,:]-even[None,:,:])**2).sum(axis=2)*(rms[:,None]/max(rms.max(),1e-9))**2
 path=budget_path(costs,4);params=np.arange(0,256,2)[path]
 env=[232,240,144,168,96,128,64,88,48,64,40,24,32]
 ev_a=[e for e in variants['S06_A']['events']if e[1]=='PC_NOISE_PARAMS']+events_from_path(np.array(env),'PC_ENV_VOL')
 ev_a.sort(key=lambda x:x[0]);variants['S06_A']['events']=ev_a
 variants['S06_A']['name']='S06 A - sharper bounce with pulsed decay'
 ev=events_from_path(params,'PC_NOISE_PARAMS')+events_from_path(np.array(env),'PC_ENV_VOL');ev.sort(key=lambda x:x[0])
 variants['S06_B']={'patch':9,'events':ev,'end':13,'name':'S06 B - resonant bounce with pulsed decay'}
 old=fit['patches']['10'][1];prefix=[e for e in old if e[0]<24]
 # Preserve the approved first 24 control fields exactly, including its wave.
 pitch=[e for e in old if e[0]>=24 and e[1]=='PC_PITCH']
 env_a=[[24,'PC_ENV_VOL',48],[28,'PC_ENV_VOL',36],[34,'PC_ENV_VOL',24],[40,'PC_ENV_VOL',16],[45,'PC_ENV_VOL',8]]
 variants['S07_A']={'patch':10,'events':prefix+pitch+env_a,'end':47,'name':'S07 A - clearer existing spring tail'}
 pitch_b=[[24,'PC_PITCH',60],[26,'PC_PITCH',59],[28,'PC_PITCH',60],[30,'PC_PITCH',61],[32,'PC_PITCH',60],[36,'PC_PITCH',62],[38,'PC_PITCH',60],[40,'PC_PITCH',62],[42,'PC_PITCH',63],[44,'PC_PITCH',61],[46,'PC_PITCH',62]]
 env_b=[[24,'PC_ENV_VOL',48],[28,'PC_ENV_VOL',36],[34,'PC_ENV_VOL',26],[40,'PC_ENV_VOL',20],[45,'PC_ENV_VOL',12]]
 variants['S07_B']={'patch':10,'events':prefix+pitch_b+env_b,'end':47,'name':'S07 B - rising spring wobble'}
 for key,v in variants.items():
  v['events'].sort(key=lambda e:e[0]);temporary=copy.deepcopy(fit);temporary['patches'][str(v['patch'])]=[fit['patches'][str(v['patch'])][0],v['events'],v['end']]
  v['metrics']=metrics(reference('bounce'if v['patch']==9 else'kick'),render(temporary,v['patch']),v['end'])
  v['patch_bytes']=len(encode(v['events'],v['end']))
  if v['patch']==10:assert [e for e in v['events']if e[0]<24]==prefix
 blob=bytearray((ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE').read_bytes());assert hashlib.sha256(blob).hexdigest()==ROM_SHA
 report=json.loads((ROOT/'build/resident-midi-network-pipeline/build-report.json').read_text())
 image_at=3*61952+512;image=bytearray(blob[image_at:image_at+61440]);binary=ROOT/'.resident-midi-network-pipeline-map2/resident.bin'
 cursor=(binary.stat().st_size+1)&~1;first=cursor
 for key,v in variants.items():
  data=encode(v['events'],v['end']);v['address']=cursor;assert image[cursor:cursor+len(data)]==b'\xff'*len(data)
  image[cursor:cursor+len(data)]=data;cursor+=len(data)
 assert cursor<61440
 blob[image_at:image_at+61440]=image;struct.pack_into('<I',blob,image_at-512+334,zlib.crc32(image))
 meta_at=(report['metadata_first_sector']+2)*512
 for page in range(240):struct.pack_into('<H',blob,meta_at+16+page*2,binascii.crc_hqx(image[page*256:(page+1)*256],0xffff))
 struct.pack_into('<H',blob,meta_at+510,binascii.crc_hqx(blob[meta_at:meta_at+510],0xffff))
 (OUT/'audition.uze').write_bytes(blob)
 plan={'production_assets_modified':False,'base_ROM_sha256':ROM_SHA,'private_audition_ROM_sha256':hashlib.sha256(blob).hexdigest(),'appended_patch_bytes':cursor-first,'variants':variants,'S07_unchanged_opening_fields':24,'noise_and_tonal_voice_allocation_unchanged':True,'extra_waves':0,'extra_SRAM':0}
 (OUT/'plan.json').write_text(json.dumps(plan,indent=2)+'\n')
 print('Prepared',plan['appended_patch_bytes'],'bytes of private audition commands',flush=True)
 print('S06 A noise params:',[e for e in variants['S06_A']['events']if e[1]=='PC_NOISE_PARAMS'],flush=True)

class Audition(Capture):
 def __init__(self):
  super().__init__(OUT,'native');self.plan=json.loads((OUT/'plan.json').read_text());self.rom=(OUT/'audition.uze').read_bytes();self.variant=None
 def select(self,m):
  if m==2:
   from capture_midi_soundbank import symbols
   self.sy=symbols(ROOT/'.resident-midi-network-pipeline-map2/resident.elf');self.image=self.rom[3*61952+512:4*61952]
   assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
  else:super().select(m)
 def overlay(self,m):
  expected=self.rom[3*61952+512:4*61952]if m==2 else(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
  for _ in range(80):
   self.emu.frames(30)
   if self.emu.block('FLASH',5142,1)==bytes([m])and self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(expected):
    self.select(m)
    if m==29 and self.read('guistate')[0]in(8,9):return
    if m!=29 and self.read('gamestate')[0]&2 and not self.read('gamestate')[0]&16:return
  raise AssertionError(('overlay timeout',m))
 def seed(self,patch,*args,**kwargs):
  channel=super().seed(patch,*args,**kwargs)
  if self.variant and self.variant.startswith('S06'if patch==9 else'S07'if patch==10 else'!'):
   address=self.plan['variants'][self.variant]['address'];at=self.sy['tracks']+channel*self.size
   self.write_at('SRAM',at+self.fields['patchCommandStreamPos'],list((address+1).to_bytes(2,'little')))
   self.write_at('SRAM',at+self.fields['patchNextDeltaTime'],[self.image[address]])
  return channel
 def audition(self):
  self.arena()
  for patch,label in ((9,'S06'),(10,'S07')):
   for suffix in ('current','A','B'):
    ident=label+'_'+suffix;self.variant=None if suffix=='current'else ident
    self.clear();self.effect([patch]);self.record('native',ident,ident,90,patch=patch)
  # Layering matters: these effects are also triggered together on a landing.
  for suffix in('current','A','B'):
   self.clear();self.variant=None if suffix=='current'else'S06_'+suffix;self.seed(9)
   self.variant=None if suffix=='current'else'S07_'+suffix;self.seed(10)
   self.record('native','landing_'+suffix,'Landing '+suffix,90)
  assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
  (OUT/'native-capture.json').write_text(json.dumps({'passed':True,'capture':'native AVR OCR2A writes','base_ROM_sha256':ROM_SHA,'private_audition_ROM_sha256':self.plan['private_audition_ROM_sha256'],'production_assets_modified':False,'recordings':self.rows},indent=2)+'\n')

def main():
 p=argparse.ArgumentParser();p.add_argument('--prepare',action='store_true');p.add_argument('--capture',action='store_true');a=p.parse_args()
 if a.prepare:prepare()
 if a.capture:
  with Audition()as cap:cap.audition()
if __name__=='__main__':main()
