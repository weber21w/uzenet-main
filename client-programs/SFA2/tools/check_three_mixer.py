"""Execute linked three-lane mixer across decode, refill and boundary paths."""
import hashlib,json,random,os
from pathlib import Path
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_MIXER_TEST_OUT',R/'build/audio-fifo'))
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'SFA2-walk.bin').read_bytes()
planes={}
for name,bits,start in [('music',4,0x200),('aux',2,0x400)]:
 values=[]
 for line in(R/'fifo_display/mixer/generated'/f'spiram_adpcm4_{name}_lut.inc').read_text().splitlines():
  if '.byte' in line:values.extend(map(int,line.split('.byte')[1].split('/*')[0].strip().split(',')))
 for field,part in enumerate(('delta','next')):
  plane=bytes(v<<(4 if bits==4 else 1)if field else v for v in values[field::2])
  address=sym['audio_'+name+'_'+part]
  assert address==start+field*(256 if bits==4 else 512),(name,part,hex(address))
  assert rom[address:address+len(plane)]==plane,(name,part,'Changed reachable decoder bytes')
  planes[name,part]=plane
class Mixer(avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):assert p!=0x2e,'ISR touched SPI';self.mem[32+p]=v
 def before_step(self):
  if self.pc==sym['audio_mix_three']:
   assert self.r[20:23]==self.decoded,(self.r[20:23],self.decoded)
   for address,value in self.next_states:assert self.mem[address]==value,(address,self.mem[address],value)
   self.expected=max(0,min(255,128+sum((s*v>>8)-(v>>1) for s,v in zip(self.decoded,self.vols))))
cpu=Mixer('three');cpu.flash[:len(rom)]=rom;rng=random.Random(304);durations={};edges=set();cases=0;groups={};aux_states=set()
def put(n,v,i=0):cpu.mem[sym[n]+i]=v
for phase in range(4):
 for status in (0,1,2):
  for empty in (0,1):
   for eof in (0,1):
    for reset in (0,1,2):
     for wrap in (0,1):
      for sample in range(9):
       cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[0]*32;mode=(2,1,4)[sample%3];cpu.r[30]=mode
       cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.outputs=[];cpu.sync_rises=[];cpu.expected=None
       cpu.mem[32+0x2b]=phase;cpu.mem[32+0x1e]=rng.randrange(256);cpu.mem[32+0x2a]=rng.randrange(256);put('audio_sfx_packed1',rng.randrange(256))
       for lane,sz,offset in [('music',192,0),('sfx',96,0),('sfx',96,1)]:
        for suffix,v in [('active',status),('volume',rng.choice((0,96,192,255))),('adpcm_state',rng.randrange(16)*16 if lane=='music' else rng.randrange(90)*2),('accumulator',rng.randrange(256))]:put('spiram_adpcm_'+lane+'_'+suffix,v,offset)
        tail=sz-1 if wrap else 0
        put('audio_'+lane+'_head',tail if empty else (tail+3)%sz,offset);put('audio_'+lane+'_tail',tail,offset);put('audio_'+lane+'_eof',eof,offset)
        for j in range(sz):cpu.mem[sym['audio_'+lane+'_ring']+offset*sz+j]=rng.randrange(256)
        if lane=='sfx':put('spiram_adpcm_sfx_pending_volume',192,offset)
       put('audio_music_reset_pending',reset!=0);put('audio_music_reset_at',(191 if wrap else 0)+(reset==2))
       cpu.decoded=[];cpu.vols=[];cpu.next_states=[]
       for lane,offset,packed,bits,table in [('music',0,cpu.mem[62],4,'music'),('sfx',0,cpu.mem[74],2,'aux'),('sfx',1,cpu.mem[sym['audio_sfx_packed1']],2,'aux')]:
        state=cpu.mem[sym['spiram_adpcm_'+lane+'_adpcm_state']+offset];index=(state if bits==4 else state*2)+(packed&((1<<bits)-1))
        if lane=='sfx':aux_states.add(state//2)
        delta=planes[table,'delta'][index]
        cpu.next_states.append((sym['spiram_adpcm_'+lane+'_adpcm_state']+offset,planes[table,'next'][index]))
        cpu.decoded.append((cpu.mem[sym['spiram_adpcm_'+lane+'_accumulator']+offset]+delta)&255)
        cpu.vols.append(cpu.mem[sym['spiram_adpcm_'+lane+'_volume']+offset])
       cpu.run(sym['update_sound'],-1)
       assert cpu.expected is not None and cpu.mem[0xb3]==cpu.expected
       assert not cpu.calls and not cpu.stack and cpu.r[1]==0
       key=(phase,status,empty,eof,reset,wrap)
       durations.setdefault(cpu.cycles+8,key);edges.add((mode,tuple(cpu.sync_rises)));cases+=1
       groups.setdefault((phase%2,status,empty,eof,reset),set()).add(cpu.cycles+8)
print('Timing paths:',durations,'edges:',edges,flush=True)
if set(durations)!={244}:print({str(k):list(v) for k,v in groups.items() if v!={244}})
assert set(durations)=={244} and edges=={(2,(127,)),(1,(60,)),(4,())},(durations,edges)
assert aux_states==set(range(90))
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,channels=3,hsync_body_cycles=240,hsync_edge_from_entry=127,vsync_edge_from_entry=60,all_90_aux_states=True,saturated_mix=True,spi_accesses=0,all_reachable_decoder_bytes_and_addresses_unchanged=True,next_states_checked=True)
(O/'three-mixer-checks.json').write_text(json.dumps(report,indent=2));print(report)
