"""Independent whole-memory oracles for assembly presentation and frame setup."""
from pathlib import Path
import hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
class Setup(avr.AVR):
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei','in','out')
        if self.pc not in (self.sym['AudioRefill'],self.sym['AudioBusWait']):return False
        assert self.mem[self.sym['walk_busy']]==0
        if self.pc==self.sym['AudioBusWait']:assert self.word(24)==3
        self.audio_calls.append(self.pc)
        for r in list(range(18,28))+[30,31]:self.r[r]=(r*29+len(self.audio_calls))&255
        self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1
        self.pc=self.calls.pop();self.cycles+=4
        return False
cpu=Setup('three');cpu.sym=avr.symbols('three');s=cpu.sym
cpu.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952]
rng=random.Random(0x4652414d)
def run(name):
    cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;saved=cpu.r[:]
    cpu.calls=[];cpu.stack=[];cpu.audio_calls=[];cpu.cycles=0;cpu.run(s[name],-1)
    assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
    assert not cpu.calls and not cpu.stack
    return cpu.r[24]
def put(name,value,size=1):cpu.mem[s[name]:s[name]+size]=value.to_bytes(size,'little')
present=blade=retain=0
for front in (0,13696):
    for camera in range(28):
        cpu.mem[:]=bytes([165])*65536
        put('barbAsmFront',front,2);put('barbAsmBack',13696-front,2);put('barbAsmCamera',camera)
        counter=65535 if camera&1 else camera*7;put('barbPresentations',counter,2);put('walk_busy',0)
        expected=bytearray(cpu.mem)
        for name,v,n in (('barbAsmFront',13696-front,2),('barbAsmBack',front,2),('barbScanBase',13696-front+13,2),
                         ('barbScanCamera',camera,1),('barbPresentations',(counter+1)&65535,2)):
            expected[s[name]:s[name]+n]=v.to_bytes(n,'little')
        run('Present');assert cpu.mem==expected and cpu.audio_calls==[s['AudioRefill'],s['AudioBusWait']]
        present+=1
text=re.sub(r'/\*.*?\*/','',(R/'data/sprite-spanfmt.inc').read_text(),flags=re.S)
def table(name):return list(map(int,re.findall(r'\d+',re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1])))
offsets=table('barbSpriteOffsets');sizes=[v&511 for v in table('barbSpriteBytes')];poses=(R/'data/BARB-SPR.DAT').read_bytes()
for f in range(76):
    for count in range(5):
        cpu.mem[:]=bytes([165])*65536;put('nextSprite',count)
        expected=bytearray(cpu.mem)
        for i in range(2):
            pose=(f+i*17)%76;cache=s['workBuf'] if not i else s['barbAsmPoseB'];n=sizes[pose]
            data=poses[offsets[pose]:offsets[pose]+n]
            cpu.mem[cache:cache+n]=data;expected[cache:cache+n]=data
            cpu.mem[s['spr']+i*6+4]=pose;expected[s['spr']+i*6+4]=pose
            if i<count:
                at=s['workBuf']+502+i*5
                expected[at:at+5]=(cache+n-data[-1]-3).to_bytes(2,'little')+bytes([data[-1],data[-3],0])
        run('BladeBegin');assert cpu.mem==expected,('Blade cursors',f,count)
        assert not cpu.audio_calls;blade+=1
for case in range(2400):
    cpu.mem[:]=bytes([165])*65536;shown=case&1;n=case%5
    put('barbAsmFront',13696 if shown else 0,2);put('nextSprite',n)
    put('barbAsmCamera',case%28);put('barbAsmBloodVersion',case&255);put('barbAsmEndingWanted',case%3)
    for name,v in (('barbAsmComposeCamera',case%28),('barbAsmBloodDrawn',case&255),('barbAsmComposeEnding',case%3),('barbAsmCount',n)):
        cpu.mem[s[name]+shown]=v
    actors=bytes(rng.randrange(256) for _ in range(n*6));cpu.mem[s['spr']:s['spr']+len(actors)]=actors
    at=s['barbAsmHistory']+shown*24;cpu.mem[at:at+len(actors)]=actors
    mismatch=case%7
    if mismatch in (1,2,3,4):
        name=('barbAsmComposeCamera','barbAsmBloodDrawn','barbAsmComposeEnding','barbAsmCount')[mismatch-1]
        cpu.mem[s[name]+shown]^=1
    elif mismatch in (5,6) and n:cpu.mem[at+(case//7)%(n*6)]^=128
    yes=(mismatch==0 or mismatch in (5,6) and not n)
    counter=case*73&65535;put('barbRetained',counter,2);expected=bytearray(cpu.mem)
    expected[s['barbRetained']:s['barbRetained']+2]=((counter+int(yes))&65535).to_bytes(2,'little')
    result=run('BarbRetainFront');assert result==int(yes) and cpu.mem==expected,('Retained',case,result,yes)
    assert not cpu.audio_calls;retain+=1
report=dict(passed=True,present_cases=present,blade_cases=blade,retain_cases=retain,exact_whole_memory=True,
    both_buffers=True,all_camera_offsets=True,all_poses=True,abi_preserved=True,interrupts_unchanged=True,
    rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/frame-setup-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
