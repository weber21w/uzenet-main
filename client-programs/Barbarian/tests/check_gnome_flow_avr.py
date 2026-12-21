"""Compare old/new linked post-display passes, including AVR signed-clock edges."""
from pathlib import Path
import argparse,json,re,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,default=R/'build/restore-cues-20261106/before/editions/original');p.add_argument('--rom-dir',type=Path,default=R/'default');a=p.parse_args()
class Cpu(avr.AVR):
    def before_step(self):
        while self.code[self.pc][1]=='muls':
            size,_,args,_=self.code[self.pc]
            a,b=(int(v.strip()[1:]) for v in args.split(','))
            signed=lambda x:x-256 if x&128 else x
            v=(signed(self.r[a])*signed(self.r[b]))&65535
            self.setword(0,v);self.z=int(v==0);self.c=(v>>15)&1
            self.pc+=size;self.cycles+=2
        return False

def cpu(folder):
    avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
    c=Cpu('three');c.sym=avr.symbols('three');b=(folder/'BARBARIN.UZE').read_bytes()[512:61952];c.flash[:len(b)]=b;return c
before=cpu(a.baseline);after=cpu(a.rom_dir)
text=(R/'Barbarian.h').read_text();state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',text,re.S)[0]
fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):
    n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
rng=random.Random(160611);cases=0
for index in range(2500):
    data=bytearray(size)
    values=dict(temps=rng.choice([-32768,-32750,-1,0,32740,32767,100]),reftemps=rng.choice([-32768,-32750,-1,0,32740,32767,100]),reftempsB=100,
        GOTOU=rng.choice([0,0,0,12,13,14,18,19,31,101]),gnome=rng.choice([0,1,1,2]),xGNOME=rng.randrange(0,44),
        joueurA=rng.choice([0,48,78,79,80,81]),joueurB=rng.choice([0,48,78,79,80,81]),xA=12,xB=25,partie=2,jeu=1,chronometre=45,xSPRt=400)
    if index<1000:values.update(temps=90+index%45,reftemps=100,GOTOU=index%4 and 0 or 31,gnome=1)
    for n,v in values.items():
        at,count=fields[n];data[at:at+count]=(v&((1<<(8*count))-1)).to_bytes(count,'little')
    results=[]
    for c in (before,after):
        c.r[:]=[0]*32;c.mem[:]=bytes(65536);c.mem[0xf000:0xf000+size]=data;c.calls=[];c.stack=[];c.cycles=0;c.setword(24,0xf000)
        c.run(c.sym['BarbarianPostDisplayLogic'],-1)
        assert not c.calls and not c.stack and c.r[1]==0
        results.append(bytes(c.mem[0xf000:0xf000+size]))
    assert results[0]==results[1],(index,values,[(k,x,y) for k,(x,y) in enumerate(zip(*results)) if x!=y])
    cases+=1
print('PASS:',cases,'linked AVR post-display comparisons, including signed-clock boundaries')
