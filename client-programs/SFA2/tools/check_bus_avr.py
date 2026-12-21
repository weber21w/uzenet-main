"""Linked C/assembly SPI guard and wrapper differential tests.

Check every 16-bit transfer count, signed window boundaries, one wait counter
increment, argument/ABI preservation and busy ownership. SPI itself is mocked;
paired emulators separately check real bus/video/audio operation.
"""
import hashlib,json,os,random
from pathlib import Path
R=Path(__file__).resolve().parents[1]
fixture=R/'tools/check_network_core_avr.py';scope={'__file__':str(fixture)}
exec(compile(fixture.read_text().split('\nreference=Path',1)[0],str(fixture),'exec'),scope)
Base=scope['CPU']
class CPU(Base):
    def __init__(self,folder):
        super().__init__(folder);self.hooks={}
        self.spi={self.sym[n]:n for n in ('SpiRamReadInto','SpiRamWriteFrom')}
        if 'WalkSpiBlit' in self.sym:self.spi[self.sym['WalkSpiBlit']]='WalkSpiBlit'
    def before_step(self):
        self.peak=max(self.peak,len(self.stack)+2*len(self.calls))
        name=self.spi.get(self.pc)
        if name:
            assert self.mem[self.sym['walk_busy']]==1
            self.trace.append((name,self.r[24],self.word(22),self.word(20),self.word(18)))
            for i in [0,*range(18,28),30,31]:self.r[i]=(i*17+51)&255
            self.c=1;self.z=0;self.s=1;self.t=0
            self.pc=self.calls.pop();self.cycles+=4;return False
        # Advance only after the guard has counted its wait. Both implementations
        # must then reevaluate volatile phase/geometry and leave the window.
        op,arg=self.code[self.pc][1:3]
        counter=int.from_bytes(self.mem[self.sym['audio_bus_waits']:self.sym['audio_bus_waits']+2],'little')
        if op=='lds' and int(arg.split(',')[1].strip(),0)==self.sym['sync_phase'] and counter!=self.initial_counter:
            self.wait_reads+=1
            if self.wait_reads>=self.release_after:
                if self.release_kind==0:self.mem[self.sym['sync_phase']]=0
                elif self.release_kind==1:self.mem[self.sym['sync_pulse']]=255
                else:
                    self.mem[self.sym['first_render_line']]=0
                    self.mem[self.sym['render_lines_count']]=0
                    self.mem[self.sym['sync_pulse']]=0
        return super().before_step()

reference=Path(os.environ.get('SFA2_NETWORK_REFERENCE',R/'build/network-poll'))
output=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/bus-asm'))
cpus=(CPU(reference),CPU(output));rng=random.Random(74271)
cycles={};peaks={};cases=0
def check(name,n,first,lines,pulse,ready=1,phase=1,kind=0,release=1):
    global cases
    margin=(2+(n>>6))&255
    expect=bool(ready and phase and pulse>=252-first-lines and pulse<=252-first+margin)
    # A pulse of 255 cannot leave every unusual >255 upper window; use phase.
    if kind==1 and 255<=252-first+margin:kind=0
    initial=rng.choice((0,1,65534,65535));outputs=[]
    pair=cycles.setdefault(name,[0,0]);peak=peaks.setdefault(name,[0,0])
    for i,c in enumerate(cpus):
        c.reset();c.initial_counter=initial;c.release_after=release;c.release_kind=kind;c.wait_reads=0
        for symbol,value in [('first_render_line',first),('render_lines_count',lines),
                             ('sync_pulse',pulse),('sync_phase',phase),('walk_ready',ready),('walk_busy',0)]:
            c.mem[c.sym[symbol]]=value
        c.mem[c.sym['audio_bus_waits']:c.sym['audio_bus_waits']+2]=initial.to_bytes(2,'little')
        if name=='AudioBusWait':c.setword(24,n)
        else:
            c.setword(22,65520);c.r[24]=63;c.r[25]=127
            c.setword(20,0x4000);c.setword(18,n)
        pair[i]+=c.invoke(name);peak[i]=max(peak[i],c.peak)
        count=int.from_bytes(c.mem[c.sym['audio_bus_waits']:c.sym['audio_bus_waits']+2],'little')
        assert count==(initial+expect)&65535,(name,n,first,lines,pulse,expect,count,initial)
        assert c.mem[c.sym['walk_busy']]==0
        if name!='AudioBusWait':
            target='SpiRamReadInto' if name=='AudioRead' else 'SpiRamWriteFrom'
            assert c.trace==[(target,63,65520,0x4000,n)],c.trace
        outputs.append((count,c.trace))
    assert outputs[0]==outputs[1]
    cases+=1

for n in range(65536):
    check('AudioBusWait',n,73,118,(n*137+19)&255,kind=n%3,release=1+n%4)
boundary_cases=0
for first in (0,1,73,127,251,252,253,255):
    for lines in (0,1,7,110,118,128,192,255):
        for n in (0,1,63,64,127,128,511,512,16319,16320,32767,65535):
            lower=252-first-lines;upper=252-first+((2+(n>>6))&255)
            for pulse in sorted({0,255,*[v for edge in (lower,upper) for v in (edge-1,edge,edge+1) if 0<=v<256]}):
                check('AudioBusWait',n,first,lines,pulse,release=3);boundary_cases+=1
for name in ('AudioBusWait','AudioRead','AudioWrite'):
    for n in (1,31,32,63,64,128,256,512,4096,16320,65535):
        for ready in (0,1):
            for phase in (0,1,2):
                for pulse in (0,60,61,100,179,180,183,255):
                    check(name,n,73,118,pulse,ready,phase,release=2)
report=dict(passed=True,cases=cases,all_16bit_counts=True,boundary_cases=boundary_cases,
    cycles={name:dict(reference_total=v[0],assembly_total=v[1]) for name,v in cycles.items()},
    wrapper_stack_bytes={name:dict(reference=v[0],assembly=v[1]) for name,v in peaks.items()},
    reference_build=str(reference),hardware_tested=False,
    code_sha256=hashlib.sha256((output/'SFA2-walk.bin').read_bytes()).hexdigest())
(output/'bus-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
