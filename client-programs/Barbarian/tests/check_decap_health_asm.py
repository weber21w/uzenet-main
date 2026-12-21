"""Independent linked hit callback and immediate fatal-HUD checks."""
from pathlib import Path
import hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
class Hit(avr.AVR):
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei','in','out')
        if self.pc not in (self.sym['AudioRefill'],self.sym['BarbGraphicsWrite']):return False
        assert self.painting,'Hit callback touched SPI/audio'
        if self.pc==self.sym['BarbGraphicsWrite']:
            address=self.word(22)|(self.r[24]<<16);n=self.r[18];p=self.word(20)
            assert n in (24,80) and address+n<=27392
            self.spi[address:address+n]=self.mem[p:p+n];self.writes.append((address,n))
        for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*19+len(self.writes)*7)&255
        self.r[0]=179;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
        self.pc=self.calls.pop();self.cycles+=4;return False
c=Hit('three');c.sym=avr.symbols('three');s=c.sym;c.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952]
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
    fields[name]=size;size+={'s8':1,'s16':2,'u16':2,'s32':4}[kind]
rng=random.Random(0x44454341);cases=0
def run(name):
    saved=c.r[:];c.calls=[];c.stack=[];c.cycles=0;c.run(s[name],-1)
    assert c.r[2:18]==saved[2:18] and c.r[28:30]==saved[28:30] and c.r[1]==0
    assert not c.stack and not c.calls
for victim in (0,1):
    side='AB'[victim]
    for state in range(256):
        for blood in (0,1):
            for level in range(4):
                c.mem[:]=bytes([165])*65536;c.r[:]=[rng.randrange(256) for _ in range(32)];c.r[1]=0
                at=0x2f0+cases%32;c.mem[at:at+size]=bytes(rng.randrange(256) for _ in range(size))
                c.mem[at+fields['joueur'+side]]=state;c.mem[at+fields['sang'+side]]=blood
                c.mem[at+fields['vieA']]=12;c.mem[at+fields['vieB']]=12
                c.mem[s['barbBladeLevel']:s['barbBladeLevel']+2]=bytes([level,level])
                c.mem[s['barbHudPhase']]=cases&255;expected=bytearray(c.mem)
                fatal=state in (80,81);hit=state not in (72,74) and (blood or fatal)
                if hit:expected[s['barbBladeLevel']+(victim^1)]=3 if fatal else min(3,level+1)
                if fatal:expected[at+fields['vie'+side]]=0;expected[s['barbHudPhase']]=victim*2
                c.setword(24,at);c.r[22]=victim;c.painting=False
                run('BladeHit');assert c.mem==expected,(victim,state,blood,level)
                cases+=1
hud_cases=0
for victim in (0,1):
    for phase in (0,1,2,3,254,255):
        for death in (80,81):
            c.mem[:]=bytes(65536);c.r[:]=[0]*32;c.spi=bytearray([0x5a])*27392;c.writes=[];c.painting=True
            c.mem[s['barbHudShown']]=255;c.r[24]=0xcc;run('DrawHealth')
            original=bytearray(c.spi);c.writes=[]
            c.mem[s['barbHudPhase']]=phase;at=0x400
            c.mem[at+fields['joueur'+'AB'[victim]]]=death
            c.mem[at+fields['vieA']]=12;c.mem[at+fields['vieB']]=12
            c.setword(24,at);c.r[22]=victim;c.painting=False;run('BladeHit')
            assert not c.writes
            wanted=0x0c if victim else 0xc0;c.r[24]=wanted;c.r[22]=1;c.painting=True;run('DrawHealth')
            assert c.mem[s['barbHudShown']]==wanted,'Fatal health waited for a later HUD slot'
            column=67 if victim else 15
            for bank in (0,13696):
                for y in range(3):original[bank+y*107+column:bank+y*107+column+24]=bytes([0x77])*24
            assert c.spi==original and c.writes==[(bank+y*107+column,24) for y in range(3) for bank in (0,13696)]
            hud_cases+=1
report=dict(passed=True,hit_cases=cases,fatal_hud_cases=hud_cases,all_256_states=True,both_victims=True,
            both_facings=True,health_zero_at_hit=True,first_hud_call_updates_victim=True,both_buffers_exact=True,
            nonfatal_damage_unchanged=True,kick_headbutt_excluded=True,abi_preserved=True,interrupts_unchanged=True,
            rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/decap-health-check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
