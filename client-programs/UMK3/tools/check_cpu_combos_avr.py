"""Execute the linked CPU combo branch against native difficulty and sleep.

The expected cutoff and four sleeps are independently checked in MKCOMBO.C.
No input edges should be required by a drone. Geometry, graph data and the
adapted attack planner need their separate full-emulator checks.
"""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from check_model_rules import seed
from native_picture import asset_dir
from source_cpu import LEVELS,policy

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--observe',action='store_true');a=p.parse_args();out=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
c=CPU('cpu-combos');sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
sym.update(mk_command_velocity=sym['walk_cache']+28,mk_object_velocity=sym['walk_cache']+158)
rom=(out/'MK.bin').read_bytes();uze=(out/'UMK3.UZE').read_bytes();assert uze[512:512+len(rom)]==rom;c.flash[:len(rom)]=rom
bank=(out/'MK.DAT').read_bytes();c.breakpoints={sym['Read']};data=json.loads((out/'combos.json').read_text());native=policy();cases=0;failures=[]
# Current builds retain the runtime selector; older builds may fold Normal.
# Never pretend a memory injection changes a removed constant.
levels=(0,1,2,3,255) if 'mk_difficulty' in sym else (1,)
counts={str(n):0 for n in levels}
def put(n,i,v,size=1):
    address=sym[n]+i*size;c.mem[address:address+size]=(v&((1<<(size*8))-1)).to_bytes(size,'little')
def get(n,i=0,size=1):return int.from_bytes(c.mem[sym[n]+i*size:sym[n]+(i+1)*size],'little')
def call():
    pc=sym['PsxComboInput']
    for _ in range(12):
        c.run(pc,-1)
        if c.pc!=sym['Read']:return
        address=read_address(c,sym);dst=c.word(20);n=c.word(18)
        assert 0<n<=32 and address+n<=len(bank),(address,n)
        c.mem[dst:dst+n]=bank[address:address+n];assert c.calls;c.pop();c.pop();pc=c.calls.pop()
    raise AssertionError('CPU combo did not return')

for actor,fighter in zip(data['fighters'],(1,2,3,5,6,4,7,8)):
    for node in actor['nodes']:
        for level in levels:
            for age in (0,1,2,3,4,5):
                for airborne in (False,True):
                    c.mem[256:4352]=bytes(4096);seed(c,sym,out);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.mem[0x5d:0x5f]=bytes([255,16]);guard=sym['__bss_end'];c.mem[guard:guard+16]=bytes([165])*16
                    for q in (0,1):put('mk_fighter',q,fighter)
                    put('mk_game_mode',0,0)
                    if 'mk_difficulty' in sym:put('mk_difficulty',0,level)
                    put('mk_action',1,19);put('mk_combo_phase',1,1);put('mk_action_tick',1,age);put('mk_combo_node',1,node['id']);put('mk_strike_kind',1,8);put('mk_skill_step',1,1);put('mk_skill_tick',1,10)
                    put('mk_native_jump',0,int(airborne));put('mk_combo_outcome',1,2);put('mk_hit_latched',1,1);put('mk_combo_buttons',1,16);put('react_edge',0,12)
                    for n,v in (('mk_command_velocity',0x12345),('mk_object_velocity',-0x23456),('native_velocity',0x34567)):put(n,0,v,4)
                    c.r[24]=1;c.setword(22,0);c.setword(20,0);call()
                    accepted=age>=native['combo_sleep_fields'] and LEVELS[min(level,2)]>=native['combo_min_native_difficulty']
                    expected=(19,2,0,0,0,0,12 if airborne else 13) if accepted else (19,1,age,16,2,1,12)
                    actual=tuple(get(n,i) for n,i in (('mk_action',1),('mk_combo_phase',1),('mk_action_tick',1),('mk_combo_buttons',1),('mk_combo_outcome',1),('mk_hit_latched',1),('react_edge',0)))
                    if actual!=expected:
                        if len(failures)<20:failures.append(dict(fighter=fighter,node=node['id'],port_level=level,native_level=LEVELS[min(level,2)],age=age,airborne=airborne,expected=expected,actual=actual))
                        counts[str(level)]+=1
                    if actual==expected:
                        for n,v in (('mk_command_velocity',0x12345),('mk_object_velocity',-0x23456),('native_velocity',0x34567)):
                            assert get(n,0,4)==((v if airborne or not accepted else 0)&0xffffffff),(fighter,level,age,airborne,n,'stop_him')
                    assert c.sp()==4351 and not c.calls and c.r[1]==0 and c.mem[guard:guard+16]==bytes([165])*16
                    cases+=1
    print('CPU combo difficulty/age/node boundaries checked:',fighter,flush=True)
r=dict(passed=not failures,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,port_levels=list(levels),difficulty_is_constant='mk_difficulty' not in sym,failures_by_port_level=counts,examples=failures,source=native,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked PsxComboInput, all eight supplied graphs/every node, reachable port difficulty, ages0..5, grounded/airborne target, no pad edges, native four-field acceptance and stop_him side effects. The frontend defaults to Normal; this model also exercises all retained internal difficulty profiles. Does not verify the adapted CPU attack planner, original RNG or missing UMK3-expanded graphs.')
(out/'cpu-combos-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print({k:r[k] for k in ('passed','uze_sha256','cases','failures_by_port_level')})
if not a.observe:assert r['passed'],failures[:2]
