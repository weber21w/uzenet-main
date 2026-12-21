"""Execute the linked mixer across phase/control paths; budget a third lane.

The extra lane estimates are a design budget, not a three-channel prototype.
"""
import hashlib,json,random,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sys.path.insert(0,str(R.parent/'SpiRamTiles/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'SFA2-walk.bin').read_bytes()
class Mixer(avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):
  assert p!=0x2e,'Mixer touched SPI';self.mem[32+p]=v
 def before_step(self):
  if self.pc==sym['adpcm4_render_output_shared']:
   assert self.r[20:22]==self.decoded,(self.r[20:22],self.decoded)
   vols=[self.mem[sym['spiram_adpcm_'+n+'_volume']] for n in ('music','sfx')]
   self.expected=max(0,min(255,128+sum((s*v>>8)-(v>>1) for s,v in zip(self.decoded,vols))))
cpu=Mixer('mixer');cpu.flash[:len(rom)]=rom;rng=random.Random(144)
def put(n,v):cpu.mem[sym[n]]=v
durations=set();edges=set();checks=0
for phase in range(8):
 for mode in range(64):
  for sample in range(4):
   cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[0]*32;cpu.r[30]=2
   cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.outputs=[];cpu.sync_rises=[];cpu.expected=None
   cpu.mem[32+0x2b]=phase # GPIOR2: scheduler before increment.
   cpu.mem[32+0x1e]=rng.randrange(256);cpu.mem[32+0x2a]=rng.randrange(256)
   for lane in ('music','sfx'):
    for suffix,value in [('active',bool(mode&1)),('volume',rng.choice((0,96,192,255))),('adpcm_state',rng.randrange(16 if lane=='music' else 64)),('accumulator',rng.randrange(256)),('refill_pairs',1 if mode&2 else 64),('fifo_valid',bool(mode&4)),('current_end',bool(mode&8)),('pair_terminal',bool(mode&16))]:put('spiram_adpcm_'+lane+'_'+suffix,value)
    for i in range(4 if lane=='music' else 2):cpu.mem[sym['spiram_adpcm_'+lane+'_fifo']+i]=rng.randrange(256)
    put('audio_'+lane+'_head',126);put('audio_'+lane+'_tail',0)
    cpu.mem[sym['audio_'+lane+'_ring']:sym['audio_'+lane+'_ring']+128]=rng.randbytes(128)
   for suffix,value in [('spi_enabled',1),('spi_transaction_open',bool(mode&32)),('spi_fetch_valid',bool(mode&4)),('music_half_valid',bool(mode&4)),('music_loop',bool(mode&32)),('music_total_pairs',32),('sfx_pending',bool(mode&16)),('sfx_pending_volume',192)]:put('spiram_adpcm_'+suffix,value)
   cpu.decoded=[]
   for lane,port,bits,table in [('music',0x1e,4,'spiram_adpcm4_music_lut'),('sfx',0x2a,2,'spiram_adpcm4_aux_lut')]:
    state=cpu.mem[sym['spiram_adpcm_'+lane+'_adpcm_state']];code=cpu.mem[32+port]&((1<<bits)-1)
    delta=rom[sym[table]+state*(2<<bits)+code*2]
    cpu.decoded.append((cpu.mem[sym['spiram_adpcm_'+lane+'_accumulator']]+delta)&255)
   cpu.run(sym['update_sound'],-1)
   assert cpu.expected is not None and cpu.mem[0xb3]==cpu.expected
   assert not cpu.calls and not cpu.stack and cpu.r[1]==0
   durations.add(cpu.cycles+8) # Include the outer CALL and final RET.
   edges.add(tuple(cpu.sync_rises));checks+=1
assert durations=={228} and edges=={(127,)},(durations,edges)
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),
 cases=checks,normal_hsync_body_cycles=224,normal_hsync_with_caller_call_cycles=sorted(durations),sync_edge_from_entry=sorted(edges),
 exact_decoder_and_saturated_mix=True,spi_accesses=0,
 third_lane=dict(status='Feasibility budget only; not implemented',encoded_sample_rate=15180,
  compressed_bytes_per_second=15180/4,compressed_ring_bytes=128,usable_ring_ms=126*4/15180*1000,
  ring64_usable_ms=62*4/15180*1000,minimum_decode_cycles=32,
  proposed_pcm_lookahead_bytes=8,estimated_extra_sram_bytes=[144,160],
  proposed_scheduler_lines=16,reuses_existing_512_byte_aux_lut=True,
  constraints=['A longer schedule redistributes work; it does not reduce the average decoding cost.',
   '128 compressed bytes retain about two video fields of coverage; a 64-byte ring alone covers less than one field.',
   'Mixing and state handling need cycles in addition to the 32-cycle SRAM-packed decoder estimate.',
   'Preserve the existing HSync edge, complete mixer duration and pixel schedule on every path.',
   'Requires a redesigned SRAM-only scheduler, exact stack watermark and flash-fit validation before shipping.']))
(O/'mixer-budget-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
