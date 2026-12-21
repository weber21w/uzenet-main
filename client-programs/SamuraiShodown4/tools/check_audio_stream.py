"""Decode complete streams through the linked AVR ISR, not a C approximation."""
import hashlib,json,random,re
from pathlib import Path
import audio_avr_model as avr
from audio_codec import decode_precedent
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rng=random.Random(45)
# Independent existing tables, with untransposed next-state indices.
tables=[]
for name in ('music','aux'):
 values=[]
 for l in (R/f'fifo_display/mixer/generated/spiram_adpcm4_{name}_lut.inc').read_text().splitlines():
  if '.byte' in l:values+=list(map(int,l.split('.byte')[1].split('/*')[0].strip().split(',')))
 tables.append(values)
def reference(data,bits,table):
 state=0;acc=128;result=[]
 for byte in data:
  for _ in range(8//bits):
   index=(state*(1<<bits)+(byte&((1<<bits)-1)))*2
   acc=(acc+table[index])&255;state=table[index+1];result.append(acc);byte>>=bits
 return result
class Mixer(avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):assert p!=0x2e;self.mem[32+p]=v
 def before_step(self):
  if self.pc==sym['audio_mix_three']:
   for i,(lane,slot,_,_) in enumerate(lanes):
    if started[i] and self.mem[sym['spiram_adpcm_'+lane+'_volume']+slot]:actual[i].append(self.r[20+i])
cpu=Mixer('stream');rom=(O/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
lanes=[('music',0,192,4),('sfx',0,96,2),('sfx',1,96,2)]
data=[bytes(rng.randrange(256) for _ in range(768)),bytes(rng.randrange(256) for _ in range(400)),bytes(rng.randrange(256) for _ in range(400))]
expected=[reference(data[0][:384],4,tables[0])+reference(data[0][384:],4,tables[0]),reference(data[1],2,tables[1]),reference(data[2],2,tables[1])]
actual=[[],[],[]];pos=[0,0,0];started=[False]*3;marked=False
for lane,slot,_,_ in lanes:
 cpu.mem[sym['spiram_adpcm_'+lane+'_active']+slot]=1 if lane=='music' else 2
 cpu.mem[sym['spiram_adpcm_'+lane+'_accumulator']+slot]=128
 if lane=='sfx':cpu.mem[sym['spiram_adpcm_sfx_pending_volume']+slot]=192
cpu.mem[sym['spiram_adpcm_music_volume']]=192
cpu.mem[sym['audio_music_reset_pending']]=1
for line in range(1700):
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
 cpu.r[30]=2;cpu.run(sym['update_sound'],-1)
 for i,(lane,slot,_,_) in enumerate(lanes):
  if lane=='music':started[i]|=bool(cpu.mem[sym['spiram_adpcm_music_boundary_pending']])
  else:started[i]|=cpu.mem[sym['spiram_adpcm_sfx_active']+slot]==1
for i,(lane,slot,_,_) in enumerate(lanes):
 assert actual[i]==expected[i],(lane,slot,len(actual[i]),len(expected[i]),next(((j,a,b) for j,(a,b) in enumerate(zip(actual[i],expected[i])) if a!=b),None))
 assert cpu.mem[sym['spiram_adpcm_'+lane+'_active']+slot]==0
 assert cpu.mem[sym['audio_'+lane+'_underruns']+slot]==0
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),decoded_samples=list(map(len,actual)),music_segment_reset=True,ring_wrap=True,independent_start=True,exact_eof=True,spi_accesses=0)
(O/'audio-stream-checks.json').write_text(json.dumps(report,indent=2));print(report)
