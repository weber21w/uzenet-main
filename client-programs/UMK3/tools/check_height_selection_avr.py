"""Native image/root height selects reactions and block-return posture.

Exercise every roster entry at both native threshold boundaries, independently
of projected draw elevation. This also detects actor-index/height mixups.
"""
import hashlib,json,struct,sys
from pathlib import Path
from avr_spi_address import read_address
from native_picture import asset_dir
from avr_c_stack import CStack
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)


class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v


cpu=CPU('height');rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'UMK3.UZE').read_bytes()
assert uze[512:512+len(rom)]==rom,'ROM and linked instructions differ'
cpu.flash[:len(rom)]=rom;bank=(OUT/'MK.DAT').read_bytes()
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
meta=json.loads((OUT/'reactions.json').read_text())['fighters'];cpu.breakpoints={sym['Read']}


def put(n,index,value,size=1):
    a=sym[n]+index*size;cpu.mem[a:a+size]=(value&((1<<(size*8))-1)).to_bytes(size,'little')


def prepare(f,p,pose,desired):
    cpu.mem[256:4096]=bytes(3840);
    from check_model_rules import seed
    seed(cpu,sym,OUT)
    cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
    cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.t=cpu.s=0
    put('mk_round_winner',0,255)
    for q in (0,1):put('mk_fighter',q,f['engine_slot'])
    at=sym['walk_cache']+140+p*2;cpu.mem[at:at+2]=struct.pack('<H',pose)
    # A native full root makes height independent of the compositor's
    # quantized elevation: ground_y - (root_y + highest_mpart).
    put('mk_action',p,17)
    lift=3+f['ground']-f['bounds'][pose][1]-desired
    put('mk_prop_y',p,lift,2)


def run(name,p,kind=0,stop=-1):
    cpu.r[24]=p;cpu.r[22]=kind;pc=sym[name]
    for _ in range(20):
        cpu.run(pc,stop)
        if cpu.pc!=sym['Read']:return
        address=read_address(cpu,sym);dst=cpu.word(20);n=cpu.word(18)
        assert 0<n<=32 and address+n<=len(bank),'height lookup left the native data bank'
        cpu.mem[dst:dst+n]=bank[address:address+n];cpu.pop();cpu.pop();pc=cpu.calls.pop()
    raise AssertionError('native height lookup did not finish')


reaction_cases=block_cases=0
for f in meta:
 for p in (0,1):
  for pose in sorted({0,len(f['bounds'])//2,len(f['bounds'])-1}):
   for height in (86,87,107,108,109):
    for kind in (0,1,5,6,7,17):
        prepare(f,p,pose,height)
        run('PsxReactionStart',p,kind,sym['mk_height_recipe_chosen'])
        assert cpu.pc==sym['mk_height_recipe_chosen'],'reaction height marker was not reached'
        short=height<108 if kind==5 else height<=108 if kind in (6,7) else height<87
        offset=f['reaction_directory']+(kind*2+short)*8
        actual=bytes(cpu.mem[sym['react_rule']+p*8:sym['react_rule']+(p+1)*8])
        assert actual==bank[offset:offset+8],('native reaction height selection',f['engine_slot'],p,pose,height,kind,short,actual.hex())
        reaction_cases+=1
    prepare(f,p,pose,height);run('PsxBlockExit',p)
    actual=cpu.mem[sym['mk_stance']+p]
    assert actual==(3 if height<87 else 2),('native block return height',f['engine_slot'],p,pose,height,actual)
    block_cases+=1

report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),reaction_cases=reaction_cases,block_return_cases=block_cases,
    fighters=[f['engine_slot'] for f in meta],height_boundaries=[86,87,107,108,109],oracle='MKUTIL get_my_height/am_i_short and MKREACT short/tall recipes, using native highest-part bounds')
(OUT/'height-selection-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
