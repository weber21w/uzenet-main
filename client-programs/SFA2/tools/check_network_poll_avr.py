"""Compare linked C/assembly pollers with scripted caller-clobbering services.

Real UART/SPI, retries and combat are exercised separately by check_network_game.
This fixture isolates branching, receive ownership and retry-time boundaries.
"""
import hashlib,json,os,random
from pathlib import Path
R=Path(__file__).resolve().parents[1]
# Reuse only the existing AVR fixture definitions, without running its suite.
fixture=R/'tools/check_network_core_avr.py'
scope={'__file__':str(fixture)}
exec(compile(fixture.read_text().split('\nreference=Path',1)[0],str(fixture),'exec'),scope)
Base=scope['CPU']

class CPU(Base):
    def __init__(self,folder):
        super().__init__(folder)
        self.poll_hooks={self.sym[n]:n for n in ('ReadJoypad','GetVsyncCounter','um_poll',
            'um_flow','um_request','NetworkNext','NetworkRequest','um_retry','um_uart_read','um_uart_flow')}
    def before_step(self):
        name=self.poll_hooks.get(self.pc)
        if not name:return super().before_step()
        self.peak=max(self.peak,len(self.stack)+2*len(self.calls))
        u=self.sym['un_uart'];net=self.sym['network'];p=self.plan;result=0
        if name=='ReadJoypad':
            assert self.r[24]==0
            result=p['joy'];self.trace.append((name,0))
        elif name=='GetVsyncCounter':
            result=p['clock'];self.trace.append((name,))
        elif name=='um_poll':
            assert self.word(24)==u and self.r[20]==7
            self.trace.append((name,self.word(22),7));self.mem[u+34]=p['after']
        elif name=='um_flow':
            assert self.word(24)==u
            self.trace.append((name,self.r[22]))
        elif name=='um_request':
            assert self.word(24)==u and self.word(22)==0x4000 and self.r[20]==21
            self.trace.append((name,21));result=p['request']
            if result:self.mem[u+39]=1;self.mem[u+40]=25
        elif name=='NetworkRequest':
            self.trace.append((name,self.r[24],self.r[22]));result=p['request']
            if result:
                self.mem[net]=self.r[24];self.mem[u+39]=1;self.mem[u+40]=self.r[22]+4
        elif name=='NetworkNext':
            self.trace.append((name,));self.mem[net]=p['next']
            self.mem[u+39]=1;self.mem[u+40]=6
        elif name=='um_retry':
            assert self.word(24)==u
            self.trace.append((name,));self.mem[u+40]=9
        elif name=='um_uart_read':
            i=self.reads;assert i<p['queued'];self.reads+=1
            tail=(self.mem[u+43]+1)&31;self.mem[u+43]=tail
            # Model an ISR replenishing a nonempty ring, including more than
            # one poll's 32-byte budget. No bytes are lost in this fixture.
            self.mem[u+42]=(tail+int(self.reads<p['queued']))&31
            self.trace.append((name,))
            if i==p['reply_at']:
                data=bytes([0xb1,7,0x80,1,3,2,9])
                self.mem[u:u+len(data)]=data;self.mem[u+39]=0;result=7
        elif name=='um_uart_flow':self.trace.append((name,))
        # Mock every service as freely clobbering all AVR caller registers.
        for i in [0,*range(18,28),30,31]:self.r[i]=(i*19+len(self.trace)*13)&255
        self.r[24]=result&255;self.r[25]=result>>8
        self.c=1;self.z=0;self.s=1;self.t=0
        if not self.calls:return True  # Tail call; invoke accounts for RET.
        self.pc=self.calls.pop();self.cycles+=4
        return False

reference=Path(os.environ.get('SFA2_NETWORK_REFERENCE',R/'build/network-snapshot'))
output=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/network-poll'))
cpus=(CPU(reference),CPU(output));rng=random.Random(39527)
cases=[]
for phase in range(20):
    for serial in range(9):
        for pending in range(3):
            for delta in (0,1,249,250,251,65535):
                for joy in (0,4,8,12):
                    clock=rng.choice((0,1,3855,65535));now=clock*17&65535
                    cases.append(dict(phase=phase,serial=serial,pending=pending,after=serial,
                        clock=clock,since=(now-delta)&65535,joy=joy,hold=128,
                        request=1,next=3,queued=0,reply_at=-1,length=0))
for i in range(4000):
    clock=rng.randrange(65536)
    cases.append(dict(phase=rng.randrange(20),serial=rng.randrange(9),
        pending=rng.randrange(3),after=rng.choice((5,6,6,7)),clock=clock,
        since=rng.randrange(65536),joy=rng.randrange(65536),hold=rng.choice((0,128)),
        request=rng.randrange(2),next=rng.choice((3,6,9,10)),queued=rng.randrange(65),
        reply_at=rng.choice((-1,0,1,4,31,32,40)),length=rng.randrange(9)))
# Explicit receive-budget exhaustion and borrowed-reply ownership checks.
for queued in (0,1,31,32,33,64):
    for reply_at in (-1,0,1,30,31,32):
        cases.append(dict(phase=3,serial=6,pending=1,after=6,clock=3,since=51,
            joy=0,hold=128,request=1,next=3,queued=queued,reply_at=reply_at,length=0))

timing=[0,0];peaks=[0,0];reads=0
for plan in cases:
    observed=[]
    for i,cpu in enumerate(cpus):
        cpu.reset();cpu.plan=plan;cpu.reads=0
        u=cpu.sym['un_uart'];n=cpu.sym['network']
        cpu.mem[u:u+98]=bytes(98);cpu.mem[n:n+6]=bytes([plan['phase'],29,17,1,9,14])
        cpu.mem[cpu.sym['game_net_hold']]=plan['hold'];cpu.mem[0xc1]=0xa5
        cpu.mem[u+28:u+30]=bytes([0,64]);cpu.mem[u+32:u+34]=plan['since'].to_bytes(2,'little')
        cpu.mem[u+34]=plan['serial'];cpu.mem[u+39]=plan['pending'];cpu.mem[u+40]=plan['length']
        cpu.mem[u+42]=int(plan['queued']>0)
        timing[i]+=cpu.invoke('NetworkPoll');peaks[i]=max(peaks[i],cpu.peak)
        assert cpu.reads<=32
        observed.append((cpu.trace,bytes(cpu.mem[u:u+98]),bytes(cpu.mem[n:n+6]),cpu.mem[0xc1]))
    assert observed[0]==observed[1],(plan,observed)
    reads+=cpu.reads
report=dict(passed=True,cases=len(cases),bytes_consumed=reads,reference_build=str(reference),
    cycles=dict(reference_total=timing[0],assembly_total=timing[1]),
    wrapper_stack_bytes=dict(reference=peaks[0],assembly=peaks[1]),hardware_tested=False,
    code_sha256=hashlib.sha256((output/'SFA2-walk.bin').read_bytes()).hexdigest())
(output/'network-poll-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
