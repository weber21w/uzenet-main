"""All65,536 native IRQ values through linked AVR FIFO-consumer instructions."""
import argparse,hashlib,json,struct,sys
from pathlib import Path
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
from check_artifact_binding import identify
parser=argparse.ArgumentParser();parser.add_argument('--diagnostic',action='store_true');options=parser.parse_args()
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)
class ClockAVR(avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
binding=identify(OUT,diagnostic=True) if options.diagnostic else None
uze=None if options.diagnostic else (OUT/'UMK3.UZE').read_bytes()
cpu=ClockAVR('clock');rom=(OUT/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
if uze is not None:assert uze[512:512+len(rom)]==rom,'ROM and linked instructions differ; rebuild first'
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
q=sym['walk_cache']+192
for irq in range(65536):
    lag=irq&7;cpu.r[:]=[0]*32;cpu.calls=[];cpu.stack=[];cpu.mem[0x5d:0x5f]=bytes([255,16])
    cpu.mem[q:q+36]=bytes(36);cpu.mem[q:q+2]=struct.pack('<H',((irq&15)<<12)|0x123);cpu.mem[q+16]=1
    cpu.mem[sym['input_irq_tick']:sym['input_irq_tick']+2]=struct.pack('<H',(irq+lag)&65535)
    before=((irq-1)&65535)*55//60
    cpu.mem[sym['mk_input_clock']:sym['mk_input_clock']+2]=struct.pack('<H',before)
    cpu.run(sym.get('ConsumeInput',sym['Prepare']),sym['mk_input_ready'])
    def word(n):return struct.unpack_from('<H',cpu.mem,sym[n])[0]
    expected=irq*55//60
    assert word('mk_input_clock')==expected,(irq,lag,word('mk_input_clock'),expected)
    assert word('mk_input_elapsed')==(expected-before)&65535,(irq,'native clock delta')
    assert cpu.mem[sym['mk_input_phase']]==irq%12
    assert cpu.mem[sym['mk_input_tick']]==int(irq%12!=1)
    assert word('mk_input_raw')==0x123 and cpu.mem[q+17]==1
r=dict(passed=True,irq_cases=65536,queued_lag_fields=list(range(8)),native_rollover_delta=5463,oracle='MKSONY floor((WORD)irq*55/60), independent of packed clock reconstruction')
if binding:r.update(binding)
else:r['uze_sha256']=hashlib.sha256(uze).hexdigest()
(OUT/'button-clock-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
