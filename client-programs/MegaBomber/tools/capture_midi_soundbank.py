#!/usr/bin/env python3
"""Audition the released MIDI ROM's complete bank through its native AVR mixer.

Only private emulator SRAM is seeded to start songs/patches in isolation.
The released UZE, program flash, patch commands, waves and mixer are unchanged.
Output reconstructs timestamped OCR2A levels, without normalization or EQ.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,socket,statistics,subprocess,sys,time,wave,zlib
from collections import defaultdict
import numpy as np
from music_format import events

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu,TC
F_CPU=28636360
RATE=44100
ROM_SHA='35db822abe30cc2dd7fa1ac46e9c5332eb27d9ec9c61f79a9030c7c09c79d22b'
MUSIC=[
 ('M01','TITLE','Title - Bomberman Is Back'),
 ('M02','SETUP','Pre-Battle Preparations'),
 ('M03','PREGAME','Get Ready'),
 ('M04','TROPHY','Round Trophy'),
 ('M05','DRAW','Draw - Bad Luck'),
 ('M06','PAUSE','Pause - cached music cue'),
 ('M07','STAGE','Bombing Melee'),
 ('M08','STAGE_CRITICAL','Bombing Melee - Fast'),
 ('M09','STAGE_ALT','Extreme Chaos'),
 ('M10','STAGE_ALT_CRITICAL','Extreme Chaos - Fast'),
 ('M11','MATCHWIN','Match Winner'),
]
FX=[
 ('S01','bell','Bell - victory',[6]),('S02','pickup','Power-up pickup',[5]),
 ('S03','explode1','Explosion 1',[3]),('S04','explode2','Explosion 2',[23]),
 ('S05','explode3','Explosion 3',[24]),('S06','bounce','Bounce - noise layer',[9]),
 ('S07','kick','Kick - landing tone',[10]),('S08','plant','Plant bomb',[8]),
 ('S09','pause','Pause - both rising tones',[16,39]),
 ('S10','select','Menu select',[13]),('S11','back','Menu back',[15]),
 ('S12','cursor','Menu cursor',[4]),('S13','teleport','Teleport',[17]),
 ('S14','cartmove','Cart movement',[19]),('S15','cartstop','Cart stop',[20]),
 ('S16','jump','Jump',[21]),('S17','applause','Applause',[25]),
 ('V01','stuckvoice','Stuck - stun cue',[40]),
 ('V02','hurryupvoice','Hurry up cue',[7]),('V03','drawgamevoice','Draw game cue',[41]),
 ('V04','deathvoice','Death cry',[11]),('V05','throwvoice','Throw cry',[26]),
 ('X01','landing','Bomb landing - noise and tone together',[9,10]),
 ('X02','block_drop','Sudden death block drop',[20]),
]
NAMES={12:'Noise accent',14:'Noise accent 2',16:'Pause lower tone',18:'Percussion accent',
 27:'Sine',28:'Bass',29:'Bomb tone',30:'Guitar',31:'Bell',32:'Extreme lead',
 33:'Extreme bass',34:'Winner',35:'Setup',36:'Title bass',37:'Title lead',38:'Title chord',
 39:'Pause upper tone',42:'Alternate answer',43:'Lead upward slide',45:'Lead upward slide fast',
 47:'Kick drum',48:'Snare drum',49:'Closed hi-hat',50:'Cymbal',51:'Kick and snare',
 52:'Bombing Melee bass',53:'Snare and hi-hat',54:'Late Bell Entrance',55:'Supporting sine',
 56:'Backing guitar',57:'Opening bell normal',58:'Opening bell normal reply',
 59:'Opening bell fast',60:'Opening bell fast reply'}

def slug(text):return re.sub('[^a-z0-9]+','_',text.lower()).strip('_')
def symbols(path):
 text=subprocess.check_output([TC/'avr-nm','-n',path],text=True)
 return {n:int(v,16)for v,_,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',text,re.M)}
def put_wav(path,pcm):
 path.parent.mkdir(parents=True,exist_ok=True)
 with wave.open(str(path),'wb')as f:
  f.setparams((1,2,RATE,0,'NONE','not compressed'));f.writeframes(pcm.astype('<i2').tobytes())

class Capture:
 def __init__(self,out,group):
  self.out=out;self.group=group;self.work=out/'capture'/group;self.work.mkdir(parents=True,exist_ok=True)
  self.rom=(ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE').read_bytes()
  self.rom_sha=hashlib.sha256(self.rom).hexdigest()
  assert self.rom_sha==json.loads((ROOT/'build/resident-midi-network-pipeline/build-report.json').read_text())['package_sha256']
  self.header=(ROOT/'data/music_stream.inc').read_text();self.bank=(ROOT/'data/MUSIC.DAT').read_bytes()
  self.bounds={name:(int(at),int(length))for name,at,length in re.findall(r'#define (\w+)_SONG_OFFSET (\d+)U\n#define \w+_SONG_LENGTH (\d+)U',self.header)}
  self.used=defaultdict(list)
  for name,(at,length)in self.bounds.items():
   programs=[0]*5
   for ev in events(self.bank[at:at+length]):
    p=ev.payload;c=p[0]&15
    if p[0]&240==192:programs[c]=p[1]
    elif p[0]&240==144 and p[2]:self.used[p[1]if c==3 else programs[c]].append((name,c,p[1],p[2]*2))
  probe=self.work/'layout.c';fields=['priority','note','tremoloRate','noteVol','envelopeVol','envelopeStep','patchPlaying','patchNo','fxPatchNo','patchNextDeltaTime','patchCurrDeltaTime','patchPlayingTime','patchCommandStreamPos']
  probe.write_text('#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n#include "kernel.h"\nconst uint8_t layout[] __attribute__((section(".probe")))={sizeof(struct TrackStruct),'+','.join('offsetof(struct TrackStruct,'+f+')'for f in fields)+'};\n')
  flags=['NO_CHANNEL_ALLOC','NO_MIDI_EXPRESSION','NO_MIDI_VOLUME','NO_PATCH_WAVE_STATE','NO_PC_NOTE_HOLD','NO_PCM_PATCHES']
  subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-I'+str(ROOT/'kernel'),'-DVIDEO_MODE=3','-DSOUND_MIXER=1','-DSOUND_CHANNEL_5_ENABLE=1',*['-D'+f for f in flags],'-c',probe,'-o',self.work/'layout.o'],check=True)
  subprocess.run([TC/'avr-objcopy','-O','binary','-j','.probe',self.work/'layout.o',self.work/'layout.bin'],check=True)
  size,*offsets=(self.work/'layout.bin').read_bytes();self.size=size;self.fields=dict(zip(fields,offsets));assert size==16
  self.rows=[];self.emu=self.child=None;self.log=None
 def write_at(self,region,at,data):
  for i in range(0,len(data),128):
   address=(at+i)&4095 if region=='SRAM'else at+i
   self.emu.cmd(f'WRITE_MEM {region} {address} '+' '.join(map(str,data[i:i+128])))
 def put(self,name,data):self.write_at('SRAM',self.sy[name],data)
 def read(self,name,n=1):return self.emu.read(self.sy,name,n)
 def select(self,m):
  if m=='title':
   elf=ROOT/'.resident-midi-title/MegaBomberIntro.elf';image=self.rom[512:61952]
  else:
   elf=ROOT/f'.resident-midi-network-pipeline-map{m}/resident.elf';image=(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
  self.sy=symbols(elf);self.image=image
  assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(image)
 def __enter__(self):
  with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  rom=self.work/'MGABMBER.UZE';rom.write_bytes(self.rom)
  cfg=self.work/'guest.cfg';cfg.write_text(f'ResidentBootloader=1\nResidentBootloaderFile={ROOT}/default/Bootloader.hex\nFastFlash=1\nFrameRateLimiter=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
  self.log=(self.work/'emulator.log').open('w')
  self.child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=self.work,stdout=self.log,stderr=subprocess.STDOUT,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
  deadline=time.monotonic()+20
  while self.emu is None:
   try:self.emu=Emu(port)
   except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
  self.emu.cmd('LOAD_ROM WAIT '+str(rom));self.emu.cmd('SD_PRESET NORMAL')
  self.sy=symbols(ROOT/'.resident-midi-title/MegaBomberIntro.elf')
  self.emu.stop(self.sy,'StartSong');self.emu.frames(30);self.select('title')
  assert self.emu.block('SPIRAM',0,len(self.bank))==self.bank
  return self
 def __exit__(self,*args):
  if self.emu:
   try:self.emu.cmd('QUIT')
   finally:self.emu.s.close()
  if self.child:
   try:self.child.wait(timeout=5)
   except subprocess.TimeoutExpired:self.child.kill();self.child.wait()
  if self.log:self.log.close()
 def overlay(self,m):
  image=(ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
  for _ in range(80):
   self.emu.frames(30)
   if self.emu.block('FLASH',5142,1)==bytes([m])and self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(image):
    self.select(m)
    if m==29 and self.read('guistate')[0]in(8,9):return
    if m!=29 and self.read('gamestate')[0]&2 and not self.read('gamestate')[0]&16:return
  raise AssertionError(('overlay timeout',m))
 def arena(self):
  self.emu.key(8);self.overlay(29);self.emu.key(8);self.emu.key(128);self.emu.key(128);self.emu.key(8);self.overlay(2)
  self.emu.stop(self.sy,'Logic');self.put('bot_mask',[0]);self.put('padstate',[0]*8);self.put('oldpadstate',[0]*8)
  for b in range(16):self.write_at('SRAM',self.sy['mb_bm']+b*7+6,[255])
  self.put('roundtime',list((60000).to_bytes(2,'little')))
 def clear(self):
  self.put('playSong',[0]);self.put('music5_volume',[0]);self.put('masterVolume',[128])
  self.put('tracks',[0]*(5*self.size));self.put('mixer',[0]*30)
  for ch in range(5):self.write_at('SRAM',self.sy['tracks']+ch*self.size+self.fields['tremoloRate'],[24])
  if 'midi_slide_delta'in self.sy:self.put('midi_slide_delta',[0,0])
  self.emu.frames(1)
 def song(self,label):
  self.clear();at,length=self.bounds[label]
  for key in ('songPos','loopStart'):self.put(key,list((at+1).to_bytes(2,'little')))
  for key in ('currDeltaTime','nextDeltaTime','lastStatus'):
   if key in self.sy:self.put(key,[0])
  if 'midi_battle_state'in self.sy:self.put('midi_battle_state',[(4 if label.startswith('STAGE_ALT')else 0)|(1 if label.endswith('CRITICAL')else 0)])
  self.put('playSong',[1])
 def seed(self,patch,volume=255,note=80,fx=True,channel=None):
  at=self.sy['patches']+patch*4;typ,lo,hi,slot=self.image[at:at+4];ptr=lo+(hi<<8);assert ptr
  ch=(3 if typ==1 else 4 if typ==2 else 1)if channel is None else channel
  data=bytearray(self.size)
  values={'priority':int(fx),'note':note,'tremoloRate':24,'noteVol':volume,'envelopeVol':255,'patchPlaying':1,'patchNo':0 if fx else patch,'fxPatchNo':patch if fx else 0,'patchNextDeltaTime':self.image[ptr]}
  for name,value in values.items():data[self.fields[name]]=value
  off=self.fields['patchCommandStreamPos'];data[off:off+2]=(ptr+1).to_bytes(2,'little')
  self.write_at('SRAM',self.sy['tracks']+ch*self.size,data)
  if ch==3:mix=bytes([0,1,1,1,0,0])
  else:
   step=int.from_bytes(self.image[self.sy['steptable']+note*2:self.sy['steptable']+note*2+2],'little')
   mix=bytes([0,step&255,step>>8,0,0,(self.sy['waves']>>8)+slot])
  self.write_at('SRAM',self.sy['mixer']+ch*6,mix)
  return ch
 def effect(self,patches,volume=255):
  occupied=set()
  for patch in patches:
   typ=self.image[self.sy['patches']+patch*4]
   channel=3 if typ==1 else 4 if typ==2 else 1 if 1 not in occupied else 2
   occupied.add(self.seed(patch,volume=volume,channel=channel))
 def pcm(self,frames):
  self.emu.cmd('AUDIO_DEBUG ENABLE');cycles=[];values=[]
  for first in range(0,frames,8):
   n=min(8,frames-first);self.emu.cmd('AUDIO_DEBUG CLEAR');self.emu.frames(n)
   status=self.emu.cmd('AUDIO_DEBUG STATUS');assert status['count']==status['event_total']==n*253 and status['count']<status['capacity'],status
   seq=0;count=0
   while count<status['count']:
    page=self.emu.cmd(f'AUDIO_DEBUG READ {seq} 256');block=page['events'];assert block
    cycles.extend(x['cycle']for x in block);values.extend(x['value']for x in block);count+=len(block);seq=page['next_seq']
   assert count==status['count']
  self.emu.cmd('AUDIO_DEBUG DISABLE')
  ticks=np.array(cycles,dtype=np.int64);delta=np.diff(ticks);delta[delta<0]+=1<<32;assert np.all(delta>0)
  ticks=ticks[0]+np.r_[0,np.cumsum(delta)]
  times=ticks[0]+np.arange(round(frames*262*1820*RATE/F_CPU))*F_CPU/RATE
  indices=np.searchsorted(ticks,times,side='right')-1;indices=np.clip(indices,0,len(values)-1)
  samples=(np.array(values,dtype=np.int16)[indices]-128)*256
  return samples,{'DAC_writes':len(values),'video_fields':frames,'rail_samples':sum(v in(0,255)for v in values)}
 def record(self,folder,ident,name,frames,**metadata):
  pcm,stats=self.pcm(frames);path=Path(folder)/(ident+'_'+slug(name)+'.wav');put_wav(self.out/path,pcm)
  row={'id':ident,'name':name,'path':str(path),'seconds':len(pcm)/RATE,'sha256':hashlib.sha256((self.out/path).read_bytes()).hexdigest(),**stats,**metadata}
  self.rows.append(row);(self.work/'progress.json').write_text(json.dumps(self.rows,indent=2)+'\n');print('Recorded',ident,name,round(row['seconds'],2),'seconds',flush=True)
 def music(self,item):
  ident,label,name=item;self.song(label);at,length=self.bounds[label];last=list(events(self.bank[at:at+length]))[-1]
  frames=last.frame+(30 if last.payload==b'\xff\x06\x01E'else 90)
  self.record('music/current_midi',ident,name,frames,label=label,full_loop=last.payload==b'\xff\x06\x01E',score_frames=last.frame)
 def instruments(self,title=False):
  fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
  for patch,notes in sorted(self.used.items()):
   if (patch in(36,37,38))!=title:continue
   sample=notes[len(notes)//2];ch=sample[1];note=sample[2]
   if patch in(57,58,59,60):note=notes[0][2]
   volume=int(statistics.median(x[3]for x in notes));self.clear();self.seed(patch,volume=volume,note=note,fx=False,channel=ch)
   held=max(60,fit['patches'][str(patch)][2]+6)
   a,stats_a=self.pcm(held)
   # The real MIDI note-off sets noteVol to zero. Supply it explicitly for
   # sustained patches, after allowing one-shot bell/drum envelopes to finish.
   self.write_at('SRAM',self.sy['tracks']+ch*self.size+self.fields['noteVol'],[0])
   if ch==4:self.put('music5_volume',[0])
   b,stats_b=self.pcm(60);pcm=np.concatenate([a,b])
   ident='I'+str(patch).zfill(2);name=NAMES.get(patch,'Program '+str(patch));path=Path('instruments')/(ident+'_'+slug(name)+'.wav');put_wav(self.out/path,pcm)
   self.rows.append({'id':ident,'name':name,'path':str(path),'seconds':len(pcm)/RATE,'sha256':hashlib.sha256((self.out/path).read_bytes()).hexdigest(),'DAC_writes':stats_a['DAC_writes']+stats_b['DAC_writes'],'video_fields':held+60,'rail_samples':stats_a['rail_samples']+stats_b['rail_samples'],'patch':patch,'note':note,'note_volume':volume,'channel':ch,'held_fields_before_note_off':held})
   print('Recorded',ident,name,'with native note-off',flush=True)
 def run(self):
  if self.group in('menus','title-menu','instruments'):
   if self.group in('menus','title-menu'):self.music(MUSIC[0])
   if self.group!='title-menu':self.instruments(title=True)
  self.arena()
  if self.group=='battle':
   for item in MUSIC[6:10]:self.music(item)
  elif self.group=='menus':
   for item in MUSIC[1:6]+MUSIC[10:]:self.music(item)
  elif self.group=='title-menu':self.music(MUSIC[1])
  elif self.group=='instruments':self.instruments()
  else:
   fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
   for ident,key,name,patches in FX:
    self.clear();volume=254 if ident=='X02'else 255;self.effect(patches,volume)
    end=max(fit['patches'][str(p)][2]for p in patches)
    self.record('effects/current_midi',ident,name,end+45,key=key,patches=patches,note_volume=volume)
   self.instruments()
   schedule=[(120,'S08'),(300,'S03'),(480,'S07'),(660,'S02'),(840,'V04'),(1020,'V05'),(1200,'V01'),(1380,'S13'),(1560,'V02')]
   for label,ident,name in [('STAGE','G01','Bombing Melee with gameplay effects'),('STAGE_ALT','G02','Extreme Chaos with gameplay effects')]:
    self.song(label);blocks=[];timeline=[];at=0
    for tick,event_id in schedule:
     chunk,_=self.pcm(tick-at);blocks.append(chunk);item=next(x for x in FX if x[0]==event_id);self.effect(item[3]);timeline.append({'seconds':tick/60,'id':event_id,'name':item[2]});at=tick
    chunk,_=self.pcm(1800-at);blocks.append(chunk)
    path=Path('game_mix')/(ident+'_'+slug(name)+'.wav');pcm=np.concatenate(blocks);put_wav(self.out/path,pcm)
    self.rows.append({'id':ident,'name':name,'path':str(path),'seconds':len(pcm)/RATE,'sha256':hashlib.sha256((self.out/path).read_bytes()).hexdigest(),'events':timeline,'label':label})
    print('Recorded',ident,name,flush=True)
  assert self.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(self.image)
  report={'passed':True,'rom_sha256':self.rom_sha,'group':self.group,'capture':'native AVR OCR2A writes','program_flash_unchanged':True,'master_volume':128,'rate':RATE,'no_normalization_or_EQ':True,'fixture':'Private SRAM song/track/mixer initialization; game audio code, waves and patches execute unchanged','recordings':self.rows}
  (self.work/'capture.json').write_text(json.dumps(report,indent=2)+'\n')

def main():
 p=argparse.ArgumentParser();p.add_argument('--group',required=True,choices=['battle','menus','title-menu','effects','instruments']);p.add_argument('--output',type=Path,default=ROOT/'build/midi-sound-review-build24');a=p.parse_args()
 with Capture(a.output.resolve(),a.group)as capture:capture.run()
if __name__=='__main__':main()
