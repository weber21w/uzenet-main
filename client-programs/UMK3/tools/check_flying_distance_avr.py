"""All reachable Liu flying-kick distance indices through linked AVR instructions."""
import hashlib,json,sys
from pathlib import Path
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)
from avr_c_stack import CStack
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('primitives');rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;cpu.flash[:len(rom)]=rom
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
from check_model_rules import seed
seed(cpu,sym,OUT)
def put(n,p,v,size=1):at=sym[n]+p*size;cpu.mem[at:at+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
def regs(p):
    cpu.r[:]=[0]*32;cpu.r[24]=p;cpu.stack=[];cpu.calls=[];cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.c=cpu.z=cpu.t=cpu.s=0
count=0
for p in (0,1):
    for sign in (-1,1):
        for distance in range(260):
            for q in (0,1):
                x=0 if q==p else sign*distance
                put('mk_x',q,x>>1,2);put('position_fraction',q,(x&1)<<3);put('mk_motion_remainder',q,0,2)
                put('mk_fighter',q,5)
                # Simulation caches each player's behaviour flags before this runs.
                if 'fighter_flags' in sym:put('fighter_flags',q,int.from_bytes(rom[sym['fighter_flag_table']+8:][:2],'little'),2)
                put('mk_action',q,12);put('mk_strike_kind',q,0);put('mk_native_jump',q,0)
            regs(p);cpu.run(sym['PsxPropStart'],sym['PsxPropLoad'])
            # MKPROP: subtract8, divide8, minimum one trip, maximum31.
            trips=max(1,(distance-8)//8);expected=min(31,trips)-1
            assert cpu.r[22]==expected,(p,sign,distance,'native flying-kick distance program',cpu.r[22],expected)
            count+=1
r=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),flying_distance_cases=count,maximum_distance=259)
(OUT/'flying-distance-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
