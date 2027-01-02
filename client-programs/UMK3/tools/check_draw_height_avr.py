"""Execute every signed16 input through the actual linked height converter."""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_c_stack import CStack
from check_artifact_binding import identify_program
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):pass
c=CPU('draw-height');sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
rom=(out/'MK.bin').read_bytes();c.flash[:len(rom)]=rom;binding=identify_program(out)
minimum=10**9;maximum=0
for n in range(-32768,32768):
    c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.setsp(4351)
    for r in (*range(2,18),28,29):c.r[r]=r*13&255
    saved=c.r[:];c.setword(24,n&65535);c.cycles=0;c.run(sym['PsxDrawHeight'],-1)
    expected=0 if n>=0 else min(255,(-n*2)//3)
    assert c.r[24]==expected,(n,c.r[24],expected)
    assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),n
    minimum=min(minimum,c.cycles);maximum=max(maximum,c.cycles)
r=dict(passed=True,**binding,cases=65536,min_cycles=minimum,max_cycles=maximum,
    checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    scope='Actual linked PsxDrawHeight and arithmetic library, entire signed16 domain, prior wide-expression result and AVR callee-saved/zero-register/stack ABI. Interrupt and renderer behavior require separate emulator checks.')
(out/'draw-height-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print({k:r[k] for k in ('passed','cases','min_cycles','max_cycles')})
