"""Independent asset/palette oracle for linked actor setup and bounded pose loads."""
from pathlib import Path
import argparse,hashlib,json,random,re
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path);args=p.parse_args()
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
def table(file,name):
    text=re.sub(r'/\*.*?\*/','',file.read_text(),flags=re.S)
    return list(map(int,re.findall(r'\d+',re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1])))
offsets=table(R/'data/sprite-spanfmt.inc','barbSpriteOffsets')
sizes=[v&511 for v in table(R/'data/sprite-spanfmt.inc','barbSpriteBytes')]
colors=table(R/'data/sprite-spanfmt.inc','barbSpriteOraclePalettes')
poses=(R/'data/BARB-SPR.DAT').read_bytes()
layout={x['name']:x for x in json.loads((R/'data/platform-layout.json').read_text())['regions']}
class Actor(avr.AVR):
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei','in','out')
        if self.pc!=self.sym['BarbarianSpiReadBytes']:return False
        address=self.word(22)|(self.r[24]<<16);dest=self.word(20);n=self.r[18]
        assert 1<=n<=80 and self.r[25]==0
        self.mem[dest:dest+n]=self.spi[address:address+n]
        self.reads.append((address,n))
        for r in list(range(18,28))+[30,31]:self.r[r]=(r*41+len(self.reads))&255
        self.r[0]=0xab;self.r[1]=0;self.z=0;self.c=1;self.t=1
        self.pc=self.calls.pop();self.cycles+=4
        return False
cpu=Actor('three');cpu.sym=avr.symbols('three');s=cpu.sym
cpu.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952]
baseline=None;baseline_cycles=0;slower_cases=0
if args.baseline_dir:
    folder=args.baseline_dir.resolve();avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
    baseline=Actor('three');baseline.sym=avr.symbols('three')
    baseline.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
    avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
    for name in ('spr','barbAsmCount','barbAsmSmallSwap','barbAsmCachedPose','barbAsmCachedFlags','barbAsmComposePairs','workBuf','barbAsmPoseB','barbAsmPoseSmall','barbAsmPoseLarge','barbAsmHistory','barbAsmBoundsValid','barbAsmOldBounds','barbAsmRowBounds'):
        assert s[name]==baseline.sym[name],('Baseline SRAM relocation requires explicit mapping',name)
cpu.spi=bytearray(131072)
for name in ('sprites0','sprites1'):
    r=layout[name];off=0 if name=='sprites0' else layout['sprites0']['bytes']
    cpu.spi[r['address']:r['address']+r['bytes']]=poses[off:off+r['bytes']]
if baseline:baseline.spi=cpu.spi
small_limit=int(re.search(r'#define BARB_SMALL_SPRITE_CACHE_BYTES (\d+)',(R/'data/sprite-spanfmt.inc').read_text())[1])
large_limit=int(re.search(r'#define BARB_EXTRA_SPRITE_CACHE_BYTES (\d+)',(R/'data/sprite-spanfmt.inc').read_text())[1])
rng=random.Random(0x41435452);calls=reads=cycles=0
for case in range(2400):
    cpu.mem[:]=bytes([0xa5])*65536;cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
    cpu.calls=[];cpu.stack=[];cpu.reads=[];cpu.cycles=0
    current=case%5;previous=case//5%5;count=max(current,previous);buffer=case&1;swap=(case>>1)&1
    cpu.mem[s['barbAsmBoundsValid']+buffer]=(case//2)%4
    cpu.mem[s['nextSprite']]=current;cpu.mem[s['barbAsmCount']+buffer]=previous;cpu.mem[s['barbAsmSmallSwap']]=swap
    actors=[];history=[];cached=[]
    for i in range(4):
        small=i>1 and ((i==3)^swap);limit=502 if i<2 else small_limit if small else large_limit
        choices=[f for f,n in enumerate(sizes) if n<=limit]
        f=choices[(case*13+i*3)%len(choices)];flags=rng.randrange(256)
        x=rng.randrange(-60,240);y=rng.randrange(-60,130)
        row=x.to_bytes(2,'little',signed=True)+y.to_bytes(2,'little',signed=True)+bytes([f,flags])
        actors.append(row);cpu.mem[s['spr']+6*i:s['spr']+6*i+6]=row
        old=bytearray(row)
        if (case+i)%4==0:old[0]^=7
        elif (case+i)%4==1:old[2]^=3
        elif (case+i)%4==2:old[5]^=128
        history.append(old);at=s['barbAsmHistory']+buffer*24+6*i;cpu.mem[at:at+6]=old
        cache=s['workBuf'] if i==0 else s['barbAsmPoseB'] if i==1 else s['barbAsmPoseSmall'] if small else s['barbAsmPoseLarge']
        cf=f if (case+i)%3 else choices[(case*17+i+1)%len(choices)]
        cflags=flags&129 if (case+i)%3 else (flags^1)&129
        cpu.mem[cache:cache+sizes[cf]]=poses[offsets[cf]:offsets[cf]+sizes[cf]]
        cpu.mem[s['barbAsmCachedPose']+i]=cf;cpu.mem[s['barbAsmCachedFlags']+i]=cflags
        cached.append((cache,cf,cflags))
    expected=bytearray(cpu.mem);dirty=[];changed=0;expected_reads=[]
    valid=cpu.mem[s['barbAsmBoundsValid']+buffer]
    for i in range(2):
        address=s['barbAsmRowBounds']+buffer*160+i*80 if valid>>i&1 else 0
        at=s['barbAsmOldBounds']+i*2;expected[at:at+2]=address.to_bytes(2,'little')
    for i in range(count):
        a=actors[i];h=history[i]
        d=3 if i>=current or i>=previous or a[2:5]!=h[2:5] else int(a!=h)
        dirty.append(d);changed|=d
        if i>=current:continue
        f,flags=a[4:];cache,cf,cflags=cached[i]
        if cf==f and cflags==(flags&129):continue
        expected[s['barbAsmCachedFlags']+i]=flags&129
        if cf!=f:
            expected[cache:cache+sizes[f]]=poses[offsets[f]:offsets[f]+sizes[f]]
            expected[s['barbAsmCachedPose']+i]=f
            off=offsets[f];split=layout['sprites0']['bytes']
            address=layout['sprites0']['address']+off if off<split else layout['sprites1']['address']+off-split
            for n in range(0,sizes[f],80):expected_reads.append((address+n,min(80,sizes[f]-n)))
        palette=[0]+colors[f*3:f*3+3]
        if flags&1:palette=[6 if c==1 else 9 if c==2 else c for c in palette]
        expected[s['workBuf']+502:s['workBuf']+506]=bytes(palette)
        for code in range(16):
            a,b=divmod(code,4)
            if flags&128:a,b=b,a
            blend=(((0 if a else 240)|(0 if b else 15))<<8)|(palette[a]<<4)|palette[b]
            at=s['barbAsmComposePairs']+i*32+code*2;expected[at:at+2]=blend.to_bytes(2,'little')
    dest=0x31ff;expected[dest:dest+count]=bytes(dirty)
    cpu.r[24]=buffer;cpu.setword(22,dest);cpu.r[20]=count;saved=cpu.r[:]
    if baseline:
        baseline.mem[:]=cpu.mem;baseline.r[:]=cpu.r
        baseline.calls=[];baseline.stack=[];baseline.reads=[];baseline.cycles=0
    cpu.run(s['BarbComposeActors'],-1)
    assert cpu.r[24]==changed,('Dirty OR',case,cpu.r[24],changed)
    assert cpu.mem==expected,('Actor memory',case,[(hex(i),a,b) for i,(a,b) in enumerate(zip(cpu.mem,expected)) if a!=b][:12])
    assert cpu.reads==expected_reads,('Pose reads',case,cpu.reads,expected_reads)
    assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0
    assert not cpu.calls and not cpu.stack
    if baseline:
        baseline.run(baseline.sym['BarbComposeActors'],-1)
        assert baseline.mem==cpu.mem and baseline.reads==cpu.reads,('Baseline memory/transfers',case)
        assert baseline.r[24]==cpu.r[24] and baseline.r[2:18]==saved[2:18] and baseline.r[28:30]==saved[28:30] and baseline.r[1]==0
        assert not baseline.calls and not baseline.stack
        baseline_cycles+=baseline.cycles;slower_cases+=cpu.cycles>baseline.cycles
    calls+=1;reads+=len(cpu.reads);cycles+=cpu.cycles
report=dict(passed=True,cases=calls,all_poses=True,actors_up_to=4,both_buffers=True,both_small_cache_assignments=True,
    exact_whole_memory=True,independent_asset_and_palette_oracle=True,abi_preserved=True,
    interrupts_unchanged=True,bounded_80_byte_reads=True,pose_spi_transfers=reads,cpu_cycles=cycles,
    rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
if baseline:
    assert cycles<baseline_cycles
    report.update(baseline_sha256=hashlib.sha256(avr.rom_path(args.baseline_dir).read_bytes()).hexdigest(),
        baseline_cpu_cycles=baseline_cycles,slower_cases=slower_cases,exact_baseline_memory_and_transfers=True)
(R/'build/actor-preparation-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
