"""Linked AVR post-movement decisions versus extracted original C parents."""
import ctypes,hashlib,itertools,json,random,re,subprocess,sys
from pathlib import Path
from avr_c_stack import CStack
from test_source_cpu_arrival import NativeArrival,PARENTS
from test_source_cpu_attack import Input
from test_source_cpu_random import State
from source_cpu_arrival import extracted

ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/native-arrival';out.mkdir(exist_ok=True)
bin=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin';source=ROOT/'tools/reference'
def tool(name,*args):return subprocess.check_output([str(bin/name),*map(str,args)],text=True)
tool('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-nostartfiles',
     '-DUMK3_NRAND_EXTERNAL','-Wl,--gc-sections,--entry=umk3_cpu_arrive',
     *[source/p for p in ('cpu_arrival.c','cpu_attack.c','cpu_random.c','cpu_random_avr.S')],'-o',out/'MK.elf')
tool('avr-objcopy','-O','binary',out/'MK.elf',out/'MK.bin')
for name,suffix,flags in [('avr-objdump','.lss',['-d']),('avr-nm','.sym',['-n'])]:
    (out/('MK'+suffix)).write_text(tool(name,*flags,out/'MK.elf'))
sections=tool('avr-size','-A',out/'MK.elf')
assert int(re.search(r'^\.data\s+(\d+)',sections,re.M)[1])==0,sections
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('native-arrival');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'MK.sym').read_text().splitlines() if len(v:=line.split())==3}
NativeArrival.setUpClass();oracle=NativeArrival.lib.native_source_arrive
counts={};cycles=[];r=random.Random(94202)
try:
    for parent,difficulty,flags,remaining in itertools.product(PARENTS,range(10),itertools.product((0,1),repeat=5),(0,1,64,6400)):
        airborne,towards,kano,short,cornered=flags
        initial=[r.randrange(65536) for _ in range(3)]
        state=State(*initial);value=Input(r.randrange(260),difficulty,cornered,airborne,towards,kano,r.randrange(10))
        expected=oracle(ctypes.byref(state),ctypes.byref(value),parent,remaining,short)
        cpu.mem[256:4352]=bytes(4096);cpu.mem[768:774]=bytes(State(*initial));cpu.mem[800:800+len(bytes(value))]=bytes(value)
        cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
        for reg in (*range(2,18),28,29):cpu.r[reg]=(reg*31)&255
        cpu.r[24:26]=[0,3];cpu.r[22:24]=[32,3];cpu.r[20]=parent
        cpu.r[18:20]=[remaining&255,remaining>>8];cpu.r[16]=short;saved=cpu.r[:]
        cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.s=cpu.n=cpu.t=0;cpu.cycles=0
        cpu.run(symbols['umk3_cpu_arrive'],-1)
        assert cpu.r[24]==expected and cpu.mem[768:774]==bytes(state),(parent,difficulty,flags,remaining,cpu.r[24],expected)
        assert cpu.mem[800:800+len(bytes(value))]==bytes(value),'input snapshot modified'
        assert cpu.sp()==4351 and cpu.r[1]==0
        assert all(cpu.r[reg]==saved[reg] for reg in (*range(2,18),28,29)),'AVR ABI corruption'
        counts[expected]=counts.get(expected,0)+1;cycles.append(cpu.cycles)
finally:NativeArrival.tearDownClass()
report=dict(passed=True,production_integrated=False,cases=sum(counts.values()),actions=counts,
            scope='Linked native arrival selection versus extracted source parents; runtime short/Kano classifiers, reaction-exit entry and leaf processes remain separate work.',
            standalone_flash_bytes=len(rom),standalone_table_sram_bytes=0,
            cycles=dict(min=min(cycles),max=max(cycles)),source_sha256=extracted()['source_sha256'],
            implementation_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in
                [source/n for n in ('cpu_arrival.c','cpu_arrival.h','cpu_attack.c','cpu_attack.h','cpu_random.c','cpu_random.h','cpu_random_avr.S')]},
            checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
