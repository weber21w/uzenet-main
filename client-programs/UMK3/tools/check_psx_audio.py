"""Actual PS1 sample bytes through the linked AVR ISR.

Adapted from ../MortalKombat/tools/check_audio_stream.py; reuses its AVR model.
"""
from pathlib import Path
from native_picture import asset_dir
import argparse,hashlib,json,random,re,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'MortalKombat/tools'))
from pathlib import Path
import audio_avr_model as avr
from audio_codec import decode_precedent,decode_adpcm4_fast16
R=Path(__file__).resolve().parents[1];O=asset_dir()
parser=argparse.ArgumentParser();parser.add_argument('--all-sync',action='store_true');parser.add_argument('--sfx',type=int,nargs=2,default=[7,37]);parser.add_argument('--report',type=Path);parser.add_argument('--sfx-bytes',type=int,default=400);options=parser.parse_args()
avr.artifact=lambda profile,suffix:O/('MK'+suffix)
from check_artifact_binding import identify_program
binding=identify_program(O)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rng=random.Random(45)
def reference(data,bits):
 return list(decode_adpcm4_fast16(data,len(data)*2) if bits==4 else decode_precedent(data,2,len(data)*4))
class Mixer(avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):assert p!=0x2e;self.mem[32+p]=v
 def before_step(self):
  if self.pc==sym['audio_mix_three']:
   for i,(lane,slot,_,_) in enumerate(lanes):
    if started[i] and self.mem[sym['spiram_adpcm_'+lane+'_volume']+slot]:actual[i].append(self.r[20+i])
cpu=Mixer('stream');rom=(O/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
lanes=[('music',0,192,4),('sfx',0,96,2),('sfx',1,96,2)]
metadata=json.loads((O/'audio.json').read_text());blob=(O/'AUDIO.DAT').read_bytes()
clips=metadata['clips'];m=clips[0]['disk_offset']
data=[blob[m:m+384]+blob[m+120000:m+120384]]
for index in options.sfx:
 assert 3<=index<len(clips) and clips[index]['kind']=='sfx'
 offset=clips[index]['disk_offset'];data.append(blob[offset:offset+min(options.sfx_bytes,clips[index]['bytes'])])
assert len(data[0])==768 and all(len(x)>0 and len(x)%2==0 for x in data[1:])
expected=[reference(data[0][:384],4)+reference(data[0][384:],4),reference(data[1],2),reference(data[2],2)]
actual=[[],[],[]];pos=[0,0,0];started=[False]*3;marked=False
for lane,slot,_,_ in lanes:
 cpu.mem[sym['spiram_adpcm_'+lane+'_active']+slot]=1 if lane=='music' else 2
 cpu.mem[sym['spiram_adpcm_'+lane+'_accumulator']+slot]=128
 if lane=='sfx':cpu.mem[sym['spiram_adpcm_sfx_pending_volume']+slot]=192
cpu.mem[sym['spiram_adpcm_music_volume']]=192
cpu.mem[sym['audio_music_reset_pending']]=1
for line in range(max(1700,max(map(len,data))*4+100)):
 if line%200==0:
  for i,(lane,slot,size,bits) in enumerate(lanes):
   head=cpu.mem[sym['audio_'+lane+'_head']+slot];tail=cpu.mem[sym['audio_'+lane+'_tail']+slot]
   free=(tail-head-1)%size
   while free and pos[i]<len(data[i]):
    if i==0 and pos[i]==384 and not marked:
     cpu.mem[sym['audio_music_reset_at']]=head;cpu.mem[sym['audio_music_reset_pending']]=1;marked=True
    cpu.mem[sym['audio_'+lane+'_ring']+slot*size+head]=data[i][pos[i]];pos[i]+=1;free-=1;head=(head+1)%size
    cpu.mem[sym['audio_'+lane+'_head']+slot]=head
   if pos[i]==len(data[i]):cpu.mem[sym['audio_'+lane+'_eof']+slot]=1
 cpu.r[30]=(2 if line%262<253 else 1 if line%262<256 or line%262>=259 else 4) if options.all_sync else 2;cpu.run(sym['update_sound'],-1)
 for i,(lane,slot,_,_) in enumerate(lanes):
  if lane=='music':started[i]|=bool(cpu.mem[sym['spiram_adpcm_music_boundary_pending']])
  else:started[i]|=cpu.mem[sym['spiram_adpcm_sfx_active']+slot]==1
for i,(lane,slot,_,_) in enumerate(lanes):
 assert actual[i]==expected[i],(lane,slot,len(actual[i]),len(expected[i]),next(((j,a,b) for j,(a,b) in enumerate(zip(actual[i],expected[i])) if a!=b),None))
 assert cpu.mem[sym['spiram_adpcm_'+lane+'_active']+slot]==0
 assert cpu.mem[sym['audio_'+lane+'_underruns']+slot]==0
report=dict(passed=True,**binding,decoded_samples=list(map(len,actual)),sfx_clips=options.sfx,music_segment_reset=True,ring_wrap=True,independent_start=True,exact_eof=True,spi_accesses=0,all_sync_slots=options.all_sync)
if 'uze_sha256' in binding:report['rom_sha256']=binding['uze_sha256']
(options.report or O/'audio-stream-checks.json').write_text(json.dumps(report,indent=2));print(report)
