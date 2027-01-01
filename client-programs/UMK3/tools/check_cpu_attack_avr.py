"""Standalone AVR selector versus execution of extracted MKDRONE source bodies."""
import ctypes,hashlib,itertools,json,random,subprocess,sys
from pathlib import Path
from avr_c_stack import CStack
from test_source_cpu_attack import Input,NativeAttack
from test_source_cpu_random import State
from source_cpu_attack import extracted
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/native-attack';out.mkdir(exist_ok=True)
bin=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin';source=ROOT/'tools/reference'
def tool(name,*args):return subprocess.check_output([str(bin/name),*map(str,args)],text=True)
tool('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-nostartfiles','-DUMK3_NRAND_EXTERNAL','-Wl,--gc-sections,--entry=umk3_cpu_attack',source/'cpu_attack.c',source/'cpu_random.c',source/'cpu_random_avr.S','-o',out/'MK.elf')
tool('avr-objcopy','-O','binary',out/'MK.elf',out/'MK.bin');tool('avr-objcopy','--dump-section','.data='+str(out/'data.bin'),out/'MK.elf')
for name,suffix,flags in [('avr-objdump','.lss',['-d']),('avr-nm','.sym',['-n'])]:(out/('MK'+suffix)).write_text(tool(name,*flags,out/'MK.elf'))
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('native-attack');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'MK.sym').read_text().splitlines() if len(v:=line.split())==3};data=(out/'data.bin').read_bytes()
NativeAttack.setUpClass();oracle=NativeAttack.lib.native_source_attack
counts={};cycles=[];rng=random.Random(94201)
try:
 for distance,difficulty,flags,clock in itertools.product((0,54,55,56,95,96,97,191,192,193,65535),range(10),itertools.product((0,1),repeat=4),(3,4)):
    initial=[rng.randrange(65536) for _ in range(3)];state=State(*initial);input=Input(distance,difficulty,*flags,clock)
    expected=oracle(ctypes.byref(state),ctypes.byref(input))
    cpu.mem[256:4352]=bytes(4096);start=symbols.get('__data_start',256);cpu.mem[start:start+len(data)]=data;cpu.mem[768:774]=bytes(State(*initial));cpu.mem[800:800+len(bytes(input))]=bytes(input)
    cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
    for r in (*range(2,18),28,29):cpu.r[r]=(r*31)&255
    saved=cpu.r[:];cpu.r[24:26]=[0,3];cpu.r[22:24]=[32,3];cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.s=cpu.n=cpu.t=0;cpu.cycles=0
    cpu.run(symbols['umk3_cpu_attack'],-1)
    assert cpu.r[24]==expected and cpu.mem[768:774]==bytes(state),(distance,difficulty,flags,clock,cpu.r[24],expected,list(cpu.mem[768:774]),list(bytes(state)))
    assert cpu.sp()==4351 and cpu.r[1]==0
    assert all(cpu.r[r]==saved[r] for r in (*range(2,18),28,29))
    counts[expected]=counts.get(expected,0)+1;cycles.append(cpu.cycles)
finally:NativeAttack.tearDownClass()
report=dict(passed=True,production_integrated=False,scope='Standalone linked AVR top-level attack selector versus extracted native C control flow; leaf processes, classifiers and game-wide ordering remain unimplemented/unverified',cases=sum(counts.values()),actions=counts,standalone_flash_bytes=len(rom),standalone_table_sram_bytes=len(data),cycles=dict(min=min(cycles),max=max(cycles)),source_sha256=extracted()['source_sha256'],implementation_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (source/'cpu_attack.c',source/'cpu_attack.h',source/'cpu_random.c',source/'cpu_random.h',source/'cpu_random_avr.S')},checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
