"""Linked complete contact visits against the pre-reuse program.

Only Read and AudioHit are trapped. Gameplay callbacks execute normally.
Pixel/IRQ/loading lifetime checks remain separate actual-ROM gates.
"""
import argparse,hashlib,itertools,json,re,sys
from pathlib import Path
from avr_spi_address import read_address
from check_reaction_policy_avr import Game
from check_model_rules import seed
from check_artifact_binding import identify_program
from fixed_asm import Elf

class Contact(Game):
    def __init__(self,path):
        super().__init__(path);self.binding=identify_program(path)
        self.cpu.breakpoints={self.sym['Read'],self.sym['AudioHit']}
        self.variables={}
        for line in (path/'MK.sym').read_text().splitlines():
            p=line.split()
            if len(p)==4 and p[2] in ('b','B','d','D') and int(p[1],16):
                self.variables[p[3].split('.lto_priv.')[0]]=(int(p[0],16)&65535,int(p[1],16))
        # GCC renumbers these read-only switch arrays when unrelated code
        # changes. Preserve their full contents in the comparison, initialize
        # them from the ELF, and reject any unreviewed constant-array shape.
        self.constants={};e=Elf(path/'MK.elf');section=next(s for s in e.sections if s['name']=='.data');data=e.content(section)
        for name in list(self.variables):
            if not name.startswith('CSWTCH.'):continue
            at,size=self.variables.pop(name);offset=at-(section['address']&65535);value=data[offset:offset+size]
            assert value.hex() in ('1d80808093800918808080808018','04010203'),(name,size,value.hex())
            key='constant:'+value.hex();assert key not in self.constants
            self.constants[key]=(at,value);self.variables[key]=(at,size)
        self.normal_table=int(re.search(r'#define PSX_NORMAL_TABLE (\d+)UL',(path/'psx_normal_assets.h').read_text())[1])
        self.normal_strikes=int(re.search(r'#define PSX_NORMAL_STRIKES (\d+)UL',(path/'psx_collision_assets.h').read_text())[1])
        self.combos=json.loads((path/'combos.json').read_text())['fighters']
        self.records=[];self.audio=[]
    def invoke(self,name,args,poison=False):
        c=self.cpu;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        for r in (*range(2,18),28,29):c.r[r]=r*13&255
        saved=c.r[:]
        for n,arg in enumerate(args):
            value,width=arg if isinstance(arg,tuple) else (arg,1)
            assert width in (1,2) and 0<=value<1<<(width*8)
            c.r[24-2*n:24-2*n+width]=list(value.to_bytes(width,'little'))
        pc=self.sym[name];reads=[];audio=[]
        if poison:c.breakpoints.add(self.sym['ExtendedContact'])
        for _ in range(300):
            c.run(pc,-1)
            if c.pc==self.sym['Read']:
                at=read_address(c,self.sym);dst=c.word(20);n=c.word(18)
                assert 0<n<=256 and at+n<=len(self.data),(name,at,n)
                c.mem[dst:dst+n]=self.data[at:at+n];reads.append((at,n))
            elif c.pc==self.sym['AudioHit']:audio.append((c.r[24],c.r[22]))
            elif poison and c.pc==self.sym['ExtendedContact']:
                c.breakpoints.remove(self.sym['ExtendedContact']);poison=False
                c.mem[self.sym['mk_row_scratch']+60+18]^=128
                pc=c.pc;continue
            else:break
            c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Contact visit did not return')
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),name
        return c.r[24],reads,audio,c.cycles
    def pair(self,name,seat,a,b):self.put(name,bytes([a if p==seat else b for p in (0,1)]))
    def roots(self,seat,face,gap):
        roots=[300 if p==seat else 300+(-gap if face else gap) for p in (0,1)]
        self.put('mk_x',b''.join(((r-48)//2).to_bytes(2,'little',signed=True) for r in roots))
        self.put('position_fraction',bytes([((r-48)&1)*8 for r in roots]))
    def prepare(self,slot,seat,face,gap,block,damage,air,other=None,mode=1):
        c=self.cpu;c.mem[:]=bytes(len(c.mem));c.r[:]=[0]*32;seed(c,self.sym,self.path)
        for at,value in self.constants.values():c.mem[at:at+len(value)]=value
        fighter=self.meta[slot]['engine_slot'];victim=self.meta[slot if other is None else other]['engine_slot']
        self.put('mk_fighter',bytes([fighter if p==seat else victim for p in (0,1)]));self.put('mk_game_mode',bytes([mode]));self.put('mk_round_winner',bytes([255]));self.put('mk_input_playback',bytes([1]));self.put('mk_psx_fraction',bytes([83,83]));self.put('mk_timer',bytes([99]))
        self.pair('mk_damage',seat,0,damage);self.pair('mk_stamina',seat,48,48);self.pair('mk_button_mode',seat,0,1);self.pair('attack_facing',seat,face,face^1)
        self.pair('mk_native_jump',seat,0,air);self.pair('mk_native_y',seat,0,232 if air else 0);self.pair('mk_jump_fields',seat,40,40)
        pad=(2048|(32 if block==2 else 0)) if block else 0
        self.put('mk_input_raw',b''.join((0 if p==seat else pad).to_bytes(2,'little') for p in (0,1)))
        if not mode:self.pair('mk_stance',seat,0,3 if block==2 else 2 if block else 0)
        self.put('mk_row_scratch',bytes([165])*80);self.put('bounds',bytes([90])*512);self.put('walk_cache',bytes(256));self.roots(seat,face,gap)
    def snapshot(self):
        state={n:bytes(self.cpu.mem[a:a+size]) for n,(a,size) in self.variables.items()}
        state.pop('ground_cache',None) # immutable derived read cache, checked separately
        # Debugger scratch deliberately differs in these borrowed regions.
        for name in ('row','mk_row_scratch'):
            if name in state:state[name]=state[name][:60]
        if 'bounds' in state:state['bounds']=state['bounds'][:494]+state['bounds'][506:]
        return state
    def normal(self,slot,seat,kind,face,gap,block,damage,air=0,mode=1,variant=0,poison=False,rapid=False):
        self.prepare(slot,seat,face,gap,block,damage,air,mode=mode)
        action=(1,1,2,2,5,16,7,7,1,2,6,7,13)[kind]
        self.pair('mk_action',seat,action,0);self.pair('mk_strike_kind',seat,kind,0);self.pair('mk_punch_variant',seat,variant,0)
        self.invoke('PsxNormalRule',[seat]);rule=self.get('mk_row_scratch',80)[60:80]
        self.pair('mk_action_tick',seat,rule[15],0)
        if rapid:
            assert seat==1 and mode==0
            self.put('cpu_native_rapid',bytes([1,7,variant,9]))
        _,reads,audio,cycles=self.invoke('ExtendedContacts',[seat,0],poison)
        return self.snapshot(),reads,audio,cycles,bool(self.get('mk_hit_latched',2)[seat])
    def extended(self,slot,seat,kind,face,gap,block,damage,air,other=None,node=None):
        self.prepare(slot,seat,face,gap,block,damage,air,other)
        action=kind[0];subtype=kind[1];projectile=kind[2]
        self.pair('mk_action',seat,action,0);self.pair('mk_strike_kind',seat,subtype,0)
        if action in (8,9):
            self.pair('jump_dx',seat,kind[3],0);self.pair('mk_native_jump',seat,1,air);self.pair('mk_native_y',seat,240,232 if air else 0);self.pair('mk_action_tick',seat,8,0)
        elif action==12 and not projectile:
            self.invoke('PsxPropStart',[seat]);rule=self.get('prop_rule',16)[seat*8:seat*8+8];at=int.from_bytes(rule[:4],'little')
            ages=[t for t in range(rule[4]) if int.from_bytes(self.data[at+t*16:at+t*16+2],'little')&0x1000]
            self.pair('mk_action_tick',seat,ages[0] if ages else 0,0);self.invoke('PsxPropRead',[seat]);self.roots(seat,face,gap);self.pair('attack_facing',seat,face,face^1)
        elif action==19:
            row=self.combos[slot]['nodes'][node];self.pair('mk_combo_node',seat,node,0);self.pair('mk_combo_phase',seat,2,0);self.pair('mk_action_tick',seat,row['start'],0);self.put('mk_combo_pose',b''.join((row['poses'][0][row['start']] if p==seat else 0).to_bytes(2,'little') for p in (0,1)))
        if projectile==16 and kind[3]==255:
            _,reads,audio,cycles=self.invoke('ExtendedContact',[seat,48])
            return self.snapshot(),reads,audio,cycles,True
        if projectile:
            self.pair('mk_projectile',seat,projectile,0);self.pair('mk_projectile_age',seat,kind[3],0);self.pair('mk_projectile_flip',seat,face,0)
            self.put('mk_projectile_x',b''.join((300 if p==seat else 0).to_bytes(2,'little',signed=True) for p in (0,1)))
            self.put('mk_projectile_y',b''.join((-self.meta[slot]['ground'] if p==seat else 0).to_bytes(2,'little',signed=True) for p in (0,1)))
        _,reads,audio,cycles=self.invoke('ExtendedContacts',[seat,int(bool(projectile))])
        return self.snapshot(),reads,audio,cycles,bool(self.get('walk_cache',256)[149])

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);p.add_argument('--smoke',action='store_true');p.add_argument('--same-reads',action='store_true',help='Require every read to match when baseline already reuses normal contact data');args=p.parse_args()
    old=Contact(args.baseline.resolve());new=Contact(args.artifacts.resolve());counts={};hits={};cycles=[]
    assert old.bank==new.bank,'Equivalence test requires identical source data'
    assert old.variables.keys()==new.variables.keys(),('Mutable symbol set changed',old.variables.keys()-new.variables.keys(),new.variables.keys()-old.variables.keys())
    def check(group,a,b,context,normal=False):
        assert a[0]==b[0],(group,context,'gameplay state differs',[n for n in a[0] if a[0][n]!=b[0][n]])
        assert a[2]==b[2] and a[4]==b[4],(group,context,'audio args/contact result differ')
        if normal and a[4] and not args.same_reads:assert len(a[1])>=2 and a[1][-2][1]==10 and a[1][-1][1]==20 and a[1][:-2]==b[1],(group,context,'unexpected reread removal',a[1],b[1])
        else:assert a[1]==b[1],(group,context,'source read order/address differs',a[1],b[1])
        counts[group]=counts.get(group,0)+1;hits[group]=hits.get(group,0)+a[4];cycles.append(a[3]-b[3])
    slots=range(1) if args.smoke else range(8)
    for slot in slots:
        for v in itertools.product((0,1),range(13),(0,1),(16,31,64,160),(0,1,2),(0,99)):
            seat,kind,*_=v
            if kind==12 and slot:continue
            check('normal',old.normal(slot,*v),new.normal(slot,*v),(slot,*v),True)
        for v in itertools.product((0,1),(0,1),(16,64),(0,1,2),(0,99),(0,1)):
            seat,face,gap,block,damage,air=v
            for action,angle in itertools.product((8,9),(0,1)):
                k=(action,0,0,angle);check('air',old.extended(slot,seat,k,*v[1:]),new.extended(slot,seat,k,*v[1:]),(slot,k,*v))
            for projectile,age in ((2,1),(4,1),(1,3),(5,12),(7,3),(16,12),(18,3)):
                k=(0,0,projectile,age);check('projectile',old.extended(slot,seat,k,*v[1:]),new.extended(slot,seat,k,*v[1:]),(slot,k,*v))
            for node in range(len(new.combos[slot]['nodes'])):
                k=(19,0,0,0);check('combo',old.extended(slot,seat,k,*v[1:],node=node),new.extended(slot,seat,k,*v[1:],node=node),(slot,node,*v))
        for face,block,damage,variant in itertools.product((0,1),(0,1,2),(0,99),range(6)):
            k=variant&1;v=(slot,1,k,face,31,block,damage)
            check('rapid',old.normal(*v,mode=0,variant=variant,rapid=True),new.normal(*v,mode=0,variant=variant,rapid=True),(v,variant),True)
        if slot!=5:
            for seat,face,block,damage,air in itertools.product((0,1),(0,1),(0,1,2),(0,99),(0,1)):
                k=(12,0,0,0);v=(slot,seat,k,face,31,block,damage,air)
                check('rush',old.extended(*v),new.extended(*v),v)
        print('Linked complete contact visits passed slot:',slot,flush=True)
    for slot,subtype in ((2,13),(2,14),(3,15),(6,14)):
        for other,seat,face,block,damage,air in itertools.product(range(8),(0,1),(0,1),(0,1,2),(0,99),(0,1)):
            k=(12,subtype,0,0);v=(slot,seat,k,face,32,block,damage,air)
            check('paired',old.extended(*v,other=other),new.extended(*v,other=other),(v,other))
        for seat,face,block,air in itertools.product((0,1),(0,1),(0,1,2),(0,1)):
            k=(12,subtype,1,3);v=(slot,seat,k,face,16,block,0,air)
            check('independent projectile while paired',old.extended(*v),new.extended(*v),v)
        print('Linked paired contact callbacks passed:',slot,subtype,flush=True)
    for seat,face,block,damage,air in itertools.product((0,1),(0,1),(0,1,2),(0,99),(0,1)):
        k=(0,0,16,255);v=(5,seat,k,face,16,block,damage,air)
        check('bomb child contact',old.extended(*v),new.extended(*v),v)
    good=new.normal(0,0,2,0,16,0,0);bad=new.normal(0,0,2,0,16,0,0,poison=True)
    assert good[4] and good[0]!=bad[0],'Cached normal-rule poison did not affect checked gameplay state'
    result=dict(passed=True,production_ready=False,validation_complete=False,**{k:v for k,v in new.binding.items() if k not in ('production_ready',)},case_counts=counts,contacts=hits,cases=sum(counts.values()),baseline_program_sha256=hashlib.sha256(old.rom).hexdigest(),cycle_savings_min=min(cycles),cycle_savings_max=max(cycles),mutable_symbols_checked=len(new.variables),cached_rule_poison_negative=True,scope='Complete linked ExtendedContacts visits including gameplay callbacks, both seats/facings, normal/air/combo/paired and independent projectile paths, guards/near-KO/airborne victims; all named mutable state except derived cache and documented transient scratch matches, all source read addresses/order match except exactly two removed normal contact rereads. Read mocked, AudioHit arguments recorded; no IRQ/loading/render lifetime or whole-match proof.')
    result['identical_read_sequences_required']=args.same_reads
    result['initialized_switch_constants']=sorted(new.constants)
    result['mutable_symbols_checked']=len(new.variables)-len(new.constants)
    if args.same_reads:result['scope']=result['scope'].replace('except exactly two removed normal contact rereads','with no allowed read removals or relocations')
    args.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
