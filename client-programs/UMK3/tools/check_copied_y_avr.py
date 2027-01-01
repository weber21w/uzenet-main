"""Linked copied-velocity integration against independent signed16.16 math."""
import hashlib,json,random,struct,sys
from pathlib import Path
from native_picture import asset_dir
from avr_c_stack import CStack
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('copied-y');rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;cpu.flash[:len(rom)]=rom
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
def put(a,v,n):cpu.mem[a:a+n]=(v&((1<<(n*8))-1)).to_bytes(n,'little')
def get(a,n,signed=False):return int.from_bytes(cpu.mem[a:a+n],'little',signed=signed)
randomizer=random.Random(7194);velocities=[-0x146666,-0x88000,-65537,-65536,-1,0,1,65535,65536,0x19999,0x146666]+[randomizer.randrange(-0x200000,0x200000) for _ in range(19)]
cases=0
for p in (0,1):
 for copied in (False,True):
  for velocity in velocities:
   for fraction in (0,1,11111,32768,63001,65535):
    for integer in (-400,-121,-1,0,1,100):
     for gravity in ((0,0x3666,0x5199,0x5f33,0x6ccc,0x8800,65535) if copied else (63001,)):
        cpu.mem[256:4096]=bytes(3840);cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32;cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.t=cpu.s=0
        put(sym['mk_prop_y']+p*2,integer,2);put(sym['mk_jump_fraction']+p*2,fraction,2)
        put(sym['react_edge']+p,32 if copied else 0,1);put(sym['prop_frame']+p*16+2,velocity,4);put(sym['prop_frame']+p*16+12,gravity,2)
        cpu.r[24]=p;cpu.run(sym['PsxCopiedReactionY'],-1)
        speed=velocity+(gravity if copied else 0);position=integer*65536+fraction+speed
        actual=(get(sym['mk_prop_y']+p*2,2,True),get(sym['mk_jump_fraction']+p*2,2),get(sym['prop_frame']+p*16+2,4,True),get(sym['mk_launch_height']+p,1))
        expected=(position>>16,position&65535,speed,min(255,max(0,-(position>>16)*2//3)))
        assert actual==expected,(p,copied,velocity,fraction,integer,gravity,actual,expected)
        cases+=1
report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,scope='Actual linked copied-Y helper; signed fractions, carry, retained recipient gravity and projected height. Full process interactions require emulator checks.')
(OUT/'copied-y-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
