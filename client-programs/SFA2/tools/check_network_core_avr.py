"""Execute linked C/assembly networking routines with identical mocked callees.

The instruction model checks dispatch, ABI, transfer bounds and wrapper cycles;
paired real-emulator tests separately exercise SPI, sound and actual game logic.
"""
import hashlib,json,random,os,struct
from pathlib import Path
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1]
class CPU(avr.AVR):
    def __init__(self,folder):
        avr.artifact=lambda p,s:folder/('SFA2-walk'+s)
        super().__init__('network')
        self.sym={p[-1]:int(p[0],16)&65535 for line in (folder/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
        code=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(code)]=code
        self.hooks={self.sym[n]:n for n in ('AudioRead','AudioWrite','AudioRefill','GameTickPair','GameRollbackState','GameRollbackClearEvents')}
    def io_read(self,p):return self.mem[p+32]
    def io_write(self,p,v):self.mem[p+32]=v
    def reset(self):
        self.r=[(i*7+3)&255 for i in range(32)];self.r[1]=0
        self.stack=[];self.calls=[];self.cycles=0;self.peak=0;self.trace=[]
        self.mem[0x5d:0x5f]=bytes([255,16])
    def before_step(self):
        self.peak=max(self.peak,len(self.stack)+2*len(self.calls))
        # The shared scanout model tracks PUSH/POP in a Python list. Mirror
        # them into SRAM/SP too, so GCC's shared LDD-based epilogues execute.
        name=self.hooks.get(self.pc)
        op,arg=self.code[self.pc][1:3]
        sp=self.mem[0x5d]|self.mem[0x5e]<<8
        if not name and op=='push':
            self.mem[sp]=self.r[int(arg[1:])];sp-=1
        elif not name and op=='pop':sp+=1
        self.mem[0x5d]=sp&255;self.mem[0x5e]=sp>>8
        if not name:return False
        if name in ('AudioRead','AudioWrite'):
            address=self.word(22)+(self.r[24]<<16)+(self.r[25]<<24) if name=='AudioRead' else self.word(22)+(self.r[24]<<16)
            pointer=self.word(20);count=self.word(18)
            assert 1<=count<=32
            if name=='AudioRead':
                for j in range(count):self.mem[(pointer+j)&65535]=((address+j)*13+9)&255
                self.trace.append((name,address,pointer,count))
            else:self.trace.append((name,address,pointer,bytes(self.mem[(pointer+j)&65535] for j in range(count))))
        elif name=='GameRollbackState':self.trace.append((name,self.r[24],self.r[22]))
        elif name=='GameTickPair':
            self.trace.append((name,self.word(24),self.word(22)))
            self.mem[self.sym['game']+26]=self.tick_delay
        else:self.trace.append((name,))
        # Prove the wrappers retain nothing in caller-clobbered registers.
        for i in [0,*range(18,28),30,31]:self.r[i]=(i*19+len(self.trace)*13)&255
        self.c=1;self.z=0;self.s=1;self.t=0
        self.pc=self.calls.pop();self.cycles+=4
        return False
    def invoke(self,name):
        saved=self.r[:]
        self.run(self.sym[name],-1)
        assert self.mem[0x5d:0x5f]==bytes([255,16]) and not self.calls,(name,self.mem[0x5d:0x5f].hex(),self.pc,self.calls)
        assert all(self.r[i]==saved[i] for i in [1,*range(2,18),28,29]),name
        return self.cycles+4

reference=Path(os.environ.get('SFA2_NETWORK_REFERENCE',R/'build/network-asm-reference'))
output=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/network-asm'))
baseline=CPU(reference);candidate=CPU(output)
cpus=(baseline,candidate);rng=random.Random(2837);cycles={};peaks={}
def compare(name,initialise,observe):
    outputs=[];timing=[]
    peak=peaks.setdefault(name,[0,0])
    for i,cpu in enumerate(cpus):
        cpu.reset();initialise(cpu);timing.append(cpu.invoke(name));outputs.append(observe(cpu))
        peak[i]=max(peak[i],cpu.peak)
    assert outputs[0]==outputs[1],(name,outputs)
    pair=cycles.setdefault(name,[0,0,0]);pair[0]+=timing[0];pair[1]+=timing[1];pair[2]+=1

# All phase/status combinations, valid shapes, malformed records and suffix wrap.
cases=[]
for phase in range(20):
    for status in range(256):
        for n in (3,4,5,7,9,10,13,17,21,25):
            data=bytearray(rng.randrange(256) for _ in range(26));data[0]=0xb1;data[2]=status
            cases.append((phase,n,bytes(data),rng.randrange(256)))
for frame in (0,1,2,254,255):
    for first in (0,1,2,251,252,253,254,255):
        for count in range(6):
            for phase in (2,3,7,9,12,14,17):
                for n in (3,5,7,10,5+4*count):
                    for status in (0,0x20,0x80,0xc0,0x90):
                        data=bytearray(26);data[:6]=bytes([0xb1,7,status,first,count,2])
                        cases.append((phase,n,bytes(data),frame))
for phase,n,data,frame in cases:
    state=bytes([phase,93,41,1,frame,14])
    def init(c):
        c.mem[c.sym['network']:c.sym['network']+6]=state
        c.mem[c.sym['un_uart']:c.sym['un_uart']+26]=data;c.r[24]=n
    compare('NetworkAccept',init,lambda c:bytes(c.mem[c.sym['network']:c.sym['network']+6]))

for address in (0,15,31,32,511,4095,65520):
    for count in (0,1,2,16,31,32,33,63,64,145,255):
        for restore in (0,1,255):
            if 'GameRollbackTransfer' not in candidate.sym:continue
            def init(c):
                c.mem[0x4000:0x4100]=bytes(range(256));c.setword(24,address);c.setword(22,0x4000);c.r[20]=count;c.r[18]=restore
            compare('GameRollbackTransfer',init,lambda c:(c.trace,bytes(c.mem[0x4000:0x4100])))

for high_a in range(16):
    for high_b in range(16):
        for delay in (0,1,2,255):
            a=rng.randrange(4096)|(high_a<<12);b=rng.randrange(4096)|(high_b<<12);frame=rng.randrange(256)
            pads=bytes([a&255,a>>8,b&255,b>>8])
            def init(c):
                c.mem[c.sym['network']:c.sym['network']+6]=bytes([5,93,41,1,frame,14])
                c.mem[0x4000:0x4004]=pads;c.setword(24,0x4000);c.tick_delay=delay
            compare('NetworkStep',init,lambda c:(c.trace,c.mem[c.sym['network']+4],c.mem[c.sym['game_net_hold']],c.mem[c.sym['game']+26]))

# Execute the actual linked state walker, not a mocked GameRollbackState.
# Range pointers may differ after relinking, so compare logical state order
# and normalize transfer traces to SPI address/count/data. Mock calls clobber
# every caller-saved register, exactly as for the individual wrappers above.
for cpu in cpus:
    cpu.hooks.pop(cpu.sym['GameRollbackState'])
    size=next(int(p[1],16) for line in ((reference if cpu is baseline else output)/'SFA2-walk.sym').read_text().splitlines()
              if len(p:=line.split())==4 and p[-1]=='net_state')
    binary=((reference if cpu is baseline else output)/'SFA2-walk.bin').read_bytes()
    cpu.ranges=[struct.unpack_from('<HB',binary,cpu.sym['net_state']+i) for i in range(0,size,3)]
assert [n for p,n in baseline.ranges]==[n for p,n in candidate.ranges]
snapshot_cases=0
for slot in range(256):
    for restore in (0,1,255):
        def init(c):
            offset=0
            for pointer,count in c.ranges:
                c.mem[pointer:pointer+count]=bytes(((offset+j)*17+slot)&255 for j in range(count));offset+=count
            c.r[24]=slot;c.r[22]=restore
        def observe(c):
            trace=[(v[0],v[1],v[3]) for v in c.trace]
            state=b''.join(bytes(c.mem[p:p+n]) for p,n in c.ranges)
            # Verify the bank, slot mask, contiguous 314-byte layout and
            # the maximum uninterrupted SPI chunk independently of baseline.
            address=0x3f0000+(slot&7)*512
            for kind,actual,value in trace:
                assert actual==address
                count=value if kind=='AudioRead' else len(value)
                assert 0<count<=32
                address+=count
            assert address==0x3f0000+(slot&7)*512+len(state)
            if restore:
                first=0x3f0000+(slot&7)*512
                assert state==bytes(((first+j)*13+9)&255 for j in range(len(state)))
            return trace,state
        compare('GameRollbackState',init,observe);snapshot_cases+=1

report=dict(passed=True,reply_cases=len(cases),transfer_cases=cycles.get('GameRollbackTransfer',[0,0,0])[2],step_cases=1024,snapshot_cases=snapshot_cases,
    reference_build=str(reference),
    cycles={name:dict(reference_total=v[0],assembly_total=v[1],cases=v[2]) for name,v in cycles.items()},
    wrapper_stack_bytes={name:dict(reference=v[0],assembly=v[1]) for name,v in peaks.items()},
    flash_sha256=hashlib.sha256((output/'SFA2-walk.bin').read_bytes()).hexdigest())
(output/'network-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
