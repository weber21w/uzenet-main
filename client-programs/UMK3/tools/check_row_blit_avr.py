"""Linked clipping/source-address oracle, including empty clipped rows."""
import argparse,hashlib,json,sys
from pathlib import Path
from avr_c_stack import CStack
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--binary-only',action='store_true',help='Allow an unpackaged negative-control binary; no ROM validation claim');a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
 def before_step(self):
  if self.pc not in self.breakpoints and self.code[self.pc][1]=='icall':
   nxt=self.pc+self.code[self.pc][0];self.push((nxt//2)&255);self.push((nxt//2)>>8);self.calls.append(nxt);self.pc=self.word(30)*2;self.cycles+=3
  return super().before_step()
c=CPU('row');c.sym={v[-1].split('.lto_priv.')[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
rom=(out/'MK.bin').read_bytes();uze=None
if not a.binary_only:
 uze=(out/'UMK3.UZE').read_bytes();assert len(rom)<=61440 and uze[512:512+len(rom)]==rom,'ROM does not contain this linked binary'
c.flash[:len(rom)]=rom;c.breakpoints={c.sym['WalkSpiBlit'],c.sym['WalkSpiBlitMirror']};cases=0;max_stack=0
for x in range(-200,202,2):
 for width in (0,2,8,24,48,64,80,128,160):
  for lo,hi in ((0,160),(0,40),(40,100),(100,160),(50,50)):
   for flags in (0,2):
    address=0x12340;c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.r[22:26]=list(address.to_bytes(4,'little'));c.r[20:22]=list((x&65535).to_bytes(2,'little'));c.r[18]=width;c.r[16]=lo;c.r[14]=hi;c.r[12]=flags
    if 'span_left' in c.sym:c.mem[c.sym['span_left']]=lo;c.mem[c.sym['span_right']]=hi;c.r[16]=flags
    c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=c.n=0;c.mem[0x5d:0x5f]=bytes([255,16]);c.run(c.sym['RowBlit'],-1)
    left=max(lo,x);right=min(hi,x+width);seen=None
    if c.pc in c.breakpoints:
     seen=(c.pc==c.sym['WalkSpiBlitMirror'],(c.r[24]<<16)|c.word(22),c.word(20),c.r[18]);max_stack=max(max_stack,4351-c.sp())
    wanted=None if right<=left else (bool(flags&2),address+((x+width-right) if flags&2 else (left-x))//2,c.sym['mk_row_scratch']+(left-lo)//2,(right-left)//2)
    assert seen==wanted,(x,width,lo,hi,flags,seen,wanted)
    cases+=1
r=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest() if uze else None,bin_sha256=hashlib.sha256(rom).hexdigest(),cases=cases,callee_stack_at_blitter_bytes=max_stack,scope='Actual linked clipping and SPI call arguments, empty width/span, both orientations and signed offscreen X. Pixel primitives and IRQ nesting require separate emulator tests.')
(out/'row-blit-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
