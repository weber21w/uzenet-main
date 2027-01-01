"""Linked AVR coordinate arithmetic against source math and previous build.

Reuses the sibling's instruction interpreter; includes full signed-word edges,
all subpixel nibbles and all coordinate-controller selection paths.
"""
import argparse,hashlib,json,random,struct,sys
from pathlib import Path
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
parser=argparse.ArgumentParser();parser.add_argument('--reference',type=Path);options=parser.parse_args();PREV=options.reference
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:(PREV if profile=='old' else OUT)/('MK'+suffix)

from avr_c_stack import CStack
class CoordinateAVR(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v

def load(profile):
    p=PREV if profile=='old' else OUT
    symbols={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (p/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
    cpu=CoordinateAVR(profile);cpu.mem[0x5d:0x5f]=bytes([255,16]);rom=(p/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
    from check_model_rules import seed
    seed(cpu,symbols,p)
    return cpu,symbols

old,os=load('old') if PREV else (None,None);new,ns=load('new');cpus=([(old,os)] if old else [])+[(new,ns)];cycles=[0]*len(cpus);store_cycles=[0]*len(cpus);xcount=ycount=0

def put(cpu,sym,name,index,value,size=1):
    pos=sym[name]+index*size;cpu.mem[pos:pos+size]=(value&((1<<(size*8))-1)).to_bytes(size,'little')
def call(cpu,sym,name,p,size=4):
    cpu.r[:]=[0]*32;cpu.r[24]=p;before=cpu.cycles;cpu.run(sym[name],-1)
    value=int.from_bytes(bytes(cpu.r[22:26] if size==4 else cpu.r[24:26]),'little')
    return value,cpu.cycles-before
for p in (0,1):
    for integer in (-32768,-16385,-16384,-4096,-1,0,1,4095,16383,16384,32767):
        for fraction in range(16):
            for remainder in (0,1,4095,4096,8190,8191):
                expected=((integer*16+fraction)*8192+remainder)&0xffffffff
                for n,(cpu,sym) in enumerate(cpus):
                    put(cpu,sym,'mk_x',p,integer,2);put(cpu,sym,'position_fraction',p,fraction);put(cpu,sym,'mk_motion_remainder',p,remainder,2)
                    value,cost=call(cpu,sym,'NativeX',p);assert value==expected,(p,integer,fraction,remainder,value,expected)
                    cycles[n]+=cost
                    cpu.r[:]=[0]*32;cpu.r[24]=p;cpu.r[20:24]=expected.to_bytes(4,'little')
                    before=cpu.cycles;cpu.run(sym['NativeSetX'],-1);store_cycles[n]+=cpu.cycles-before
                    signed=expected if expected<0x80000000 else expected-0x100000000
                    integer_actual=struct.unpack_from('<h',cpu.mem,sym['mk_x']+2*p)[0]
                    fraction_actual=cpu.mem[sym['position_fraction']+p]
                    remainder_actual=struct.unpack_from('<H',cpu.mem,sym['mk_motion_remainder']+2*p)[0]
                    assert (integer_actual,fraction_actual,remainder_actual)==(signed>>17,(expected>>13)&15,expected&8191),(p,expected,'native coordinate store')
                    value,_=call(cpu,sym,'NativeX',p);assert value==expected,'stored coordinate did not round-trip'
                xcount+=1
rng=random.Random(63)
native_fighters=json.loads((OUT/'reactions.json').read_text())['fighters']
for p in (0,1):
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        for case in range(256):
            action=(0,4,8,9,10,11,12,14,17)[case%9];reaction=rng.randrange(2);skill=rng.randrange(2);chain=rng.randrange(2);jump=rng.randrange(2)
            prop=rng.choice((-32768,-190,-87,-1,0,1,5,190,32767));native=rng.choice((-128,-1,0,1,127));launch=rng.choice((0,1,86,87,108,163,190,255));height=rng.choice((0,1,86,87,108,163,190,255))
            ground=native_fighters[slot]['ground']
            copied=rng.randrange(2);strike=rng.choice((0,16))
            controlled=action==12 or action in (8,9) and skill==1 or action==11 and strike==16
            y=prop if action==14 and prop or reaction or controlled or action in (10,17) or chain or copied else native if jump else -( (launch or height)*3//2 )
            expected=(-ground+y)&65535
            values=dict(react_edge=32 if copied else 0,mk_strike_kind=strike,mk_fighter=f,mk_action=action,mk_reaction=reaction,mk_skill_step=skill,mk_air_chain=chain,mk_native_jump=jump,mk_native_y=native,mk_launch_height=launch,mk_jump_height=height)
            for cpu,sym in cpus:
                for n,v in values.items():put(cpu,sym,n,p,v)
                put(cpu,sym,'mk_prop_y',p,prop,2)
                value,cost=call(cpu,sym,'PsxRootY',p,2);assert value==expected,(p,f,case,values,prop,value,expected)
            ycount+=1
r=dict(passed=True,uze_sha256=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest(),reference_uze_sha256=hashlib.sha256((PREV/'UMK3.UZE').read_bytes()).hexdigest() if PREV else None,x_cases=xcount,y_cases=ycount,native_x_cycles=dict(before=cycles[0]//xcount if PREV else None,after=cycles[-1]//xcount),native_set_x_cycles=dict(before=store_cycles[0]//xcount if PREV else None,after=store_cycles[-1]//xcount))
(OUT/'coordinate-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
