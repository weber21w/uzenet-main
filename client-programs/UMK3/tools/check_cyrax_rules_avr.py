"""Linked AVR command predicates against the checked MOVES/MKPROP bounds."""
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


cpu=CPU('cyrax');rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'UMK3.UZE').read_bytes()
assert uze[512:512+len(rom)]==rom,'ROM and linked instructions differ'
cpu.flash[:len(rom)]=rom;bank=(OUT/'MK.DAT').read_bytes()
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
sym.update(special_kind=sym['walk_cache']+128,throw_victim_tick=sym['walk_cache']+150)
row=next(r for r in json.loads((OUT/'command-programs.json').read_text())['programs'][5] if r['name']=='cyrax-air-grab')


def put(name,p,value,size=1):
    at=sym[name]+p*size;cpu.mem[at:at+size]=(value&((1<<(size*8))-1)).to_bytes(size,'little')


def base(p,mirror,distance=64,dy=0):
    cpu.mem[256:4096]=bytes(3840);
    from check_model_rules import seed
    seed(cpu,sym,OUT)
    cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
    cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.t=cpu.s=0
    for q in (0,1):
        put('mk_fighter',q,4)
        if 'fighter_flags' in sym:put('fighter_flags',q,int.from_bytes(rom[sym['fighter_flag_table']+6:][:2],'little'),2)
        x=(0 if q==p else -distance if mirror else distance)*65536
        put('mk_x',q,x>>17,2);put('position_fraction',q,(x>>13)&15);put('mk_motion_remainder',q,x&8191,2)
    history=row['history']
    if mirror:history^=(history&0x111)<<1
    put('motion_history',p,history,2);put('mk_prop_y',1-p,dy,2)


def call(p,keys=512,edge=512):
    cpu.r[24]=p;cpu.setword(22,keys);cpu.setword(20,edge)
    pc=sym['SpecialInput']
    for _ in range(16):
        cpu.run(pc,sym['Read'])
        if cpu.pc!=sym['Read']:return cpu.r[24],cpu.mem[sym['special_kind']+p]
        address=read_address(cpu,sym);dst=cpu.word(20);n=cpu.word(18)
        assert 0<n<=32 and address+n<=len(bank),'invalid command table read'
        cpu.mem[dst:dst+n]=bank[address:address+n];cpu.pop();cpu.pop();pc=cpu.calls.pop()
    raise AssertionError('command failed to return')


cases=[]
for p in (0,1):
 for mirror in (False,True):
  for lift in (-40,-39,0,39,40):
   for vertical in (-1,0,1):
    base(p,mirror,dy=lift);t=1-p
    put('mk_action',t,12);put('mk_strike_kind',t,0)
    put('prop_frame',t*8+3,0,2);put('prop_frame',t*8+5,vertical,2)
    put('prop_frame',t*8+7,0x8000 if vertical else 0,2)
    expected=(lift!=0 or vertical!=0) and not(abs(lift)<40 and vertical>0)
    actual=call(p);assert actual==(12,20) if expected else actual[0]==0,(p,mirror,lift,vertical,actual,expected)
    cases.append(dict(kind='controlled',player=p,mirror=mirror,lift=lift,vertical=vertical,accepted=expected))
  for controller,ages,apex in (('jump',(20,21),21),('reaction',(9,10),10),('body',(61,62),62),('air-slam',(33,34),34)):
   for age in ages:
    base(p,mirror,dy=-39);t=1-p
    if controller=='jump':
        put('mk_native_jump',t,1);put('mk_native_y',t,-39);put('mk_movement_step',t,age);put('mk_jump_fields',t,40)
    elif controller=='reaction':
        put('mk_action',t,4);put('mk_reaction',t,14);put('mk_react_age',t,age)
        put('react_rule',t*8+5,100);put('react_rule',t*8+7,10)
    else:
        put('mk_action',t,17);put('mk_throw_owner',0,p+1);put('throw_edge',0,8)
        put('throw_rule',14,21 if controller=='air-slam' else 41);put('throw_rule',12,int(controller=='air-slam'))
        put('throw_victim_tick',0,age)
    accepted=age<apex;actual=call(p)
    assert actual==(12,20) if accepted else actual[0]==0,(p,mirror,controller,age,actual,accepted)
    cases.append(dict(kind=controller,player=p,mirror=mirror,age=age,accepted=accepted))
  for dx in (64,65):
   for dy in (-41,-40,0,40,41):
    for ready in (1,65):
        base(p,mirror,dx,dy);put('mk_action',p,12);put('mk_strike_kind',p,20);put('mk_prop_ready',p,ready);put('mk_action',1-p,14)
        accepted=ready==65 and dx<=64 and abs(dy)<=40;actual=call(p,1024,1024)
        assert actual==(12,17) if accepted else actual[0]==0,(p,mirror,'LP',dx,dy,ready,actual)
        cases.append(dict(kind='LP',player=p,mirror=mirror,dx=dx,dy=dy,ready=ready,accepted=accepted))
  for age in (24,25):
    base(p,mirror,dy=-80);put('mk_action',1-p,14);put('motion_total',p,age)
    actual=call(p);assert actual==(12,20) if age==24 else actual[0]==0,('command timestamp boundary',p,mirror,age,actual)
    cases.append(dict(kind='window',player=p,mirror=mirror,age=age,accepted=age==24))

report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,command_cases=len(cases),authority='Checked MOVES robo2_block_close/robo2_lp_close and native positive-vy clocks')
(OUT/'cyrax-rules-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(dict(passed=True,command_cases=len(cases),uze_sha256=report['uze_sha256']))
