"""Linked inherited blood origin follows the victim's projected height.

The normal flight cache uses jump_height; native airborne reactions use
launch_height. This preserves the compositor's existing launch-first order
and every unrelated blood field. Original spray art/physics remain adapted.
"""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_c_stack import CStack
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
c=CPU('blood-origin');sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
rom=(out/'MK.bin').read_bytes();uze=(out/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom
cases=0
for player in (0,1):
 for launch in range(256):
  for jump in range(256):
   c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.mem[0x5d:0x5f]=bytes([255,16]);guard=sym['__bss_end'];c.mem[guard:guard+16]=bytes([165])*16
   flip=(jump+launch)&1;heavy=((jump+launch)>>1)&1;x=-81 if player else 91
   c.mem[sym['mk_launch_height']+player]=launch;c.mem[sym['mk_jump_height']+player]=jump;c.mem[sym['mk_x']+player*2:sym['mk_x']+player*2+2]=x.to_bytes(2,'little',signed=True)
   c.r[24]=player;c.r[22]=flip;c.r[20]=heavy;c.run(sym['BloodHit'],-1)
   expected=(36-(launch if launch else jump))&255
   assert c.mem[sym['mk_blood_y']+player]==expected,('victim height',player,launch,jump,c.mem[sym['mk_blood_y']+player],expected)
   assert [c.mem[sym[n]+player] for n in ('mk_blood_age','mk_blood_heavy','mk_blood_flip')]==[1,heavy,flip]
   assert int.from_bytes(c.mem[sym['mk_blood_x']+player*2:sym['mk_blood_x']+player*2+2],'little',signed=True)==x
   assert c.mem[sym['mk_launch_height']+player]==launch and c.mem[sym['mk_jump_height']+player]==jump
   assert c.sp()==4351 and c.r[1]==0 and c.mem[guard:guard+16]==bytes([165])*16
   cases+=1
 print('Blood origin byte-height combinations passed:',player,flush=True)
r=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,players=[0,1],launch_heights=[0,255],jump_heights=[0,255],checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked BloodHit, launch-first height precedence, both players, every byte pair, alternating light/heavy-shape and facing flags, unrounded signed world X and stack guard. Values outside visible native flight range retain the existing signed-byte storage contract; spray art/trajectory and full pixel composition are separate checks.')
(out/'blood-origin-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
