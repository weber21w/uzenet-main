"""Execute linked three-lane mixer across decode, refill and boundary paths."""
import argparse,hashlib,json,random,sys,re
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'MortalKombat/tools'))
import audio_avr_model as avr
from native_picture import asset_dir
from umk3_audio_reference import Reference
R=Path(__file__).resolve().parents[1];O=asset_dir()
parser=argparse.ArgumentParser();parser.add_argument('--diagnostic',action='store_true');options=parser.parse_args()
from check_artifact_binding import identify
binding=identify(O,diagnostic=options.diagnostic)
avr.artifact=lambda profile,suffix:O/('MK'+suffix)
sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',p[-1])[0]:int(p[0],16)&65535 for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MK.bin').read_bytes()
class Mixer(avr.AVR):
 def io_read(self,p):
  assert p!=0x2e,'ISR read SPI'
  return self.mem[32+p]
 def io_write(self,p,v):assert p!=0x2e,'ISR touched SPI';self.mem[32+p]=v
 def before_step(self):
  _,op,arg,_=self.code[self.pc]
  if op=='sts' and int(arg.split(',')[0],0)==0xb3:self.pwm_cycles.append(self.cycles)
  if self.pc==sym['audio_mix_three']:
   assert self.r[20:23]==self.decoded,(self.r[20:23],self.decoded)
   self.expected=max(0,min(255,128+sum((s*v>>8)-(v>>1) for s,v in zip(self.decoded,self.vols))))
cpu=Mixer('three');cpu.flash[:len(rom)]=rom;rng=random.Random(304);durations={};edges=set();cases=0;groups={};aux_states=set()
reference=Reference(rom,sym)
def put(n,v,i=0):cpu.mem[sym[n]+i]=v
pwm=set();mode_counts={1:0,2:0,4:0}
for mode in (1,2,4):
 for phase in range(4):
  for status in (0,1,2):
   for empty in (0,1):
    for eof in (0,1):
     for reset in (0,1,2):
      for wrap in (0,1):
       for sample in range(3):
        cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[0]*32;cpu.r[30]=mode;cpu.r[16:23]=[rng.randrange(256) for _ in range(7)];cpu.r[1]=173
        cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.outputs=[];cpu.sync_rises=[];cpu.expected=None;cpu.pwm_cycles=[];saved=cpu.r[16:23].copy()
        cpu.mem[32+0x2b]=phase;cpu.mem[32+0x1e]=rng.randrange(256);cpu.mem[32+0x2a]=rng.randrange(256);put('audio_sfx_packed1',rng.randrange(256))
        for lane,sz,offset in [('music',192,0),('sfx',96,0),('sfx',96,1)]:
         for suffix,v in [('active',status),('volume',rng.choice((0,96,192,255))),('adpcm_state',rng.randrange(16)*16 if lane=='music' else rng.randrange(90)*2),('accumulator',rng.randrange(256))]:put('spiram_adpcm_'+lane+'_'+suffix,v,offset)
         tail=sz-1 if wrap else 0
         put('audio_'+lane+'_head',tail if empty else (tail+3)%sz,offset);put('audio_'+lane+'_tail',tail,offset);put('audio_'+lane+'_eof',eof,offset)
         for j in range(sz):cpu.mem[sym['audio_'+lane+'_ring']+offset*sz+j]=rng.randrange(256)
         if lane=='sfx':put('spiram_adpcm_sfx_pending_volume',192,offset)
        put('audio_music_reset_pending',reset!=0);put('audio_music_reset_at',(191 if wrap else 0)+(reset==2))
        cpu.decoded=[];cpu.vols=[]
        for lane,offset,packed,bits,table in [('music',0,cpu.mem[62],4,'music'),('sfx',0,cpu.mem[74],2,'aux'),('sfx',1,cpu.mem[sym['audio_sfx_packed1']],2,'aux')]:
         state=cpu.mem[sym['spiram_adpcm_'+lane+'_adpcm_state']+offset];index=(state if bits==4 else state*2)+(packed&((1<<bits)-1))
         if lane=='sfx':aux_states.add(state//2)
         delta=rom[sym['audio_'+table+'_delta']+index]
         cpu.decoded.append((cpu.mem[sym['spiram_adpcm_'+lane+'_accumulator']+offset]+delta)&255)
         cpu.vols.append(cpu.mem[sym['spiram_adpcm_'+lane+'_volume']+offset])
        cstate,cdecoded,csample=reference.prepare(cpu,sym,mode)
        assert cdecoded==cpu.decoded
        cpu.run(sym['update_sound'],-1)
        reference.compare(cstate,cpu,sym)
        assert cpu.mem[0xb3]==csample
        assert cpu.expected is not None and cpu.mem[0xb3]==cpu.expected
        assert not cpu.calls and not cpu.stack and cpu.r[1]==0
        assert cpu.r[16:23]==saved
        assert cpu.sync_rises==([127] if mode==2 else [60] if mode==1 else []),(mode,cpu.sync_rises)
        assert len(cpu.pwm_cycles)==1
        pwm.add(cpu.pwm_cycles[0]);mode_counts[mode]+=1
        key=(mode,phase,status,empty,eof,reset,wrap)
        durations.setdefault(cpu.cycles+8,key);edges.add(tuple(cpu.sync_rises));cases+=1
        groups.setdefault((phase%2,status,empty,eof,reset),set()).add(cpu.cycles+8)
print('Timing paths:',durations,'edges:',edges,flush=True)
if set(durations)!={244}:print({str(k):list(v) for k,v in groups.items() if v!={244}})
assert set(durations)=={244} and len(pwm)==1,(durations,edges,pwm)
assert aux_states==set(range(90))
report=dict(passed=True,**binding,cases=cases,channels=3,hsync_body_cycles=240,hsync_edge_from_entry=127,c_reference_sha256=reference.source_sha256,c_binding_sha256=hashlib.sha256((R/'tools/umk3_audio_reference.py').read_bytes()).hexdigest(),all_90_aux_states=True,saturated_mix=True,spi_accesses=0,modes=mode_counts,pwm_cycle_from_entry=next(iter(pwm)),samples_per_field=262,equalization_edge=60,serration_edges=[],checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
if not options.diagnostic:report['rom_sha256']=binding['uze_sha256']
(O/'hsync-mixer-checks.json').write_text(json.dumps(report,indent=2));print(report)
