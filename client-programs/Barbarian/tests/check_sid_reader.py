"""Linked SRAM/SPI SID reader versus the preceding AVR C and independent state.

Exercise every ring tail, page/ring wrap, empty reads and buffered positions.
Bus stubs clobber the complete call-clobbered ABI and check publication order.
Native runs separately exercise real SPI guards, interrupts and queue consumers.
"""
from pathlib import Path
import argparse,collections,hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
if (R/'data/resident-score-layout.json').exists():
    print('SKIP: historical SD-stream producer; use check_resident_music.py and check_resident_music_native.py')
    raise SystemExit(0)
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
# The generated C header supplies the actual allocator constants.
import re
header=(R/'data/platform-layout.h').read_text()
base=int(re.search(r'#define BARB_SID_SPI_A (\d+)',header)[1])
ring=int(re.search(r'#define BARB_SID_RING_BYTES (\d+)',header)[1]);assert ring==1024
data=bytes((i*71+(i>>3)*13+29)&255 for i in range(ring))
class Reader(avr.AVR):
    def io_read(self,p):raise AssertionError('Unexpected IO')
    def io_write(self,p,v):raise AssertionError('Unexpected IO')
    def before_step(self):
        assert self.code[self.pc][1] not in ('cli','sei'),'Reader masked interrupts'
        if self.pc not in (self.sym['AudioBusWait'],self.sym['SpiRamReadInto']):return False
        if self.pc==self.sym['AudioBusWait']:
            assert self.word(24)==self.burst and not self.mem[self.sym['walk_busy']],(self.label,self.case,self.tail,self.burst,self.word(24))
            self.calls_seen.append(('wait',self.burst))
        else:
            address=self.word(22)|(self.r[24]<<16);dest=self.word(20)
            assert address==base+self.tail and self.r[18]==self.burst and self.r[19]==0
            assert dest==self.sym['sidBuffer'] and self.mem[self.sym['walk_busy']]==1
            assert self.mem[self.sym['sidAt']]==0 and self.mem[self.sym['sidCount']]==self.burst
            assert int.from_bytes(self.mem[self.sym['sidTail']:self.sym['sidTail']+2],'little')==self.tail
            self.mem[dest:dest+self.burst]=data[self.tail:self.tail+self.burst]
            self.mem[self.sym['walk_busy']]=0
            self.calls_seen.append(('read',address,self.burst))
        for r in list(range(18,28))+[30,31]:self.r[r]=(r*31+len(self.calls_seen)*17)&255
        self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
        self.pc=self.calls.pop();self.cycles+=4;return False
def load(folder):
    avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
    cpu=Reader('three');cpu.sym=avr.symbols('three');cpu.label=str(folder);return cpu
new=load(R/'default');old=load(a.baseline_dir.resolve());rng=random.Random(0x534944)
groups=collections.defaultdict(lambda:dict(cases=0,before_cycles=0,after_cycles=0));cases=0
def check(tail,ready,count,at):
    global cases
    refill=at==count;n=min(32,ready,ring-tail) if refill else 0
    group='buffered' if not refill else 'empty' if not ready else 'refill'
    registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
    for cpu in (new,old):
        s=cpu.sym;cpu.mem[:]=bytes([165])*65536;cpu.r[:]=registers
        cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.calls_seen=[];cpu.tail=tail;cpu.burst=n;cpu.case=cases
        for name,value,length in (('sidHead',(tail+ready)&1023,2),('sidTail',tail,2),
            ('sidAt',at,1),('sidCount',count,1),('walk_busy',0,1),
            ('sidFault',cases&1,1),('audio_music_underruns',0,1),
            ('spiram_adpcm_music_active',1,1),('spiram_adpcm_music_volume',32,1)):
            cpu.mem[s[name]:s[name]+length]=value.to_bytes(length,'little')
        expected=bytearray(cpu.mem);want_calls=[]
        if not refill:
            result=165;expected[s['sidAt']]=at+1
        elif not ready:
            result=0
            for name,value in (('sidFault',1),('audio_music_underruns',1),
                ('spiram_adpcm_music_active',0),('spiram_adpcm_music_volume',0)):
                expected[s[name]]=value
        else:
            expected[s['sidCount']]=n;expected[s['sidAt']]=1
            expected[s['sidTail']:s['sidTail']+2]=((tail+n)&1023).to_bytes(2,'little')
            expected[s['sidBuffer']:s['sidBuffer']+n]=data[tail:tail+n];result=data[tail]
            want_calls=[('wait',n),('read',base+tail,n)]
        saved=cpu.r[:];cpu.run(s['SidRead'],-1)
        assert cpu.r[24]==result and cpu.mem==expected,('Reader output/state',cases,tail,ready,count,at)
        assert cpu.calls_seen==want_calls and not cpu.stack and not cpu.calls
        assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],('ABI',cases)
        groups[group]['after_cycles' if cpu is new else 'before_cycles']+=cpu.cycles
    groups[group]['cases']+=1;cases+=1
for count in range(1,33):
    for at in range(count):check(rng.randrange(1024),rng.randrange(1024),count,at)
for tail in range(1024):
    for ready in (0,1,2,31,32,33,127,511,1023):
        count=rng.randrange(33);check(tail,ready,count,count)
assert all(g['after_cycles']<=g['before_cycles'] for g in groups.values())
assert groups['refill']['after_cycles']<groups['refill']['before_cycles']
report=dict(passed=True,cases=cases,groups=dict(groups),all_ring_tails=True,all_buffered_positions=True,
    exact_whole_memory=True,exact_spi_bursts=True,publish_tail_after_read=True,maximum_burst=32,
    empty_fault_contract=True,abi_preserved=True,interrupts_unchanged=True,reader_saved_register_bytes=0,
    rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
    baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
(R/'build/sid/reader-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
