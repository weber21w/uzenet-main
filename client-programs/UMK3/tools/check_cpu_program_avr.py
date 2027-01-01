"""AVR SPI-backed decision interpreter versus executed original source C."""
import argparse,shutil,ctypes,hashlib,itertools,json,random,re,subprocess,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from source_cpu_program import program
from test_cpu_program import entry_for
from test_source_cpu_attack import Input,NativeAttack
from test_source_cpu_arrival import NativeArrival,PARENTS
from test_source_cpu_random import State

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--game-artifacts',type=Path)
options=parser.parse_args();game=options.game_artifacts.resolve() if options.game_artifacts else None
out=ROOT/('build/native-cpu-program-game' if game else 'build/native-cpu-program');out.mkdir(exist_ok=True)
bin=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin';source=ROOT/'tools/reference'
blob,entries,info=program();base=2912532
(out/'program.dat').write_bytes(blob)
if game:
    for suffix in ('.bin','.elf','.sym','.lss'):shutil.copy2(game/('MK'+suffix),out/('MK'+suffix))
    base=int(re.search(r'#define CPU_PROGRAM_ADDRESS (\d+)UL',(game/'native_cpu_program.h').read_text())[1])
    assert (game/'MK.DAT').read_bytes()[base:base+len(blob)]==blob,'linked game/data source program differs'
else:
    # The optimized C uses exactly the game's SPI-read signature. Read is trapped
    # by the instruction model; bus-service time is measured only in the game ROM.
    driver=out/'driver.c';driver.write_text('''#include <stdint.h>
    void Read(uint32_t address,void *dst,uint16_t bytes);
    #define UMK3_CPU_PROGRAM_READ(data,offset,dst,bytes) Read('''+str(base)+'''UL+(offset),dst,bytes)
    #include "cpu_program.c"
    __attribute__((noinline)) void Read(uint32_t address,void *dst,uint16_t bytes){
        __asm__ __volatile__(""::"r"(address),"r"(dst),"r"(bytes):"memory");
    }
    ''')
    def tool(name,*args):return subprocess.check_output([str(bin/name),*map(str,args)],text=True)
    tool('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-nostartfiles',
         '-DUMK3_NRAND_EXTERNAL','-I'+str(source),'-Wl,--gc-sections,--entry=umk3_cpu_program',
         driver,source/'cpu_random.c',source/'cpu_random_avr.S','-o',out/'MK.elf')
    tool('avr-objcopy','-O','binary',out/'MK.elf',out/'MK.bin')
    for name,suffix,flags in [('avr-objdump','.lss',['-d']),('avr-nm','.sym',['-n'])]:(out/('MK'+suffix)).write_text(tool(name,*flags,out/'MK.elf'))
    assert int(re.search(r'^\.data\s+(\d+)',tool('avr-size','-A',out/'MK.elf'),re.M)[1])==0
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('native-cpu-program');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'MK.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)};cpu.breakpoints={symbols['Read']}
vm_name='umk3_cpu_program.constprop.0' if game else 'umk3_cpu_program'
rng_address=symbols['cpu_native_rng'] if game else 768
assert rng_address>=808 or rng_address+6<=800
NativeAttack.setUpClass();NativeArrival.setUpClass();counts={};cycles=[];reads=[]
def compare(initial,value,parent=None,remaining=0,short=0):
    state=State(*initial)
    expected=NativeAttack.lib.native_source_attack(ctypes.byref(state),ctypes.byref(value)) if parent is None else NativeArrival.lib.native_source_arrive(ctypes.byref(state),ctypes.byref(value),parent,remaining,short)
    entry=entries['attack'] if parent is None else entry_for(parent,entries)
    cpu.mem[256:4352]=bytes(4096);cpu.mem[rng_address:rng_address+6]=bytes(State(*initial));cpu.mem[800:808]=bytes(value)
    cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
    for reg in (*range(2,18),28,29):cpu.r[reg]=(reg*31)&255
    if game:
        # LTO specializes away the global RNG and unused data pointers.
        # Actual caller setup in CpuStep supplies input,entry,left,short.
        cpu.r[24:26]=[32,3];cpu.r[22]=entry
        cpu.r[20:22]=[remaining&255,remaining>>8];cpu.r[18]=short
    else:
        cpu.r[24:26]=[0,3];cpu.r[22:24]=[32,3];cpu.r[20:22]=[0,0];cpu.r[18]=entry
        cpu.r[16:18]=[remaining&255,remaining>>8];cpu.r[14]=short
    saved=cpu.r[:]
    cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.s=cpu.n=cpu.t=0;cpu.cycles=0;pc=symbols[vm_name];bus=[]
    for _ in range(128):
        cpu.run(pc,-1)
        if cpu.pc!=symbols['Read']:break
        offset=read_address(cpu,symbols)-base;dst=cpu.word(20);n=cpu.word(18)
        assert n in (1,2,4) and 0<=offset<=len(blob)-n,(offset,n)
        cpu.mem[dst:dst+n]=blob[offset:offset+n];bus.append(n)
        cpu.pop();cpu.pop();pc=cpu.calls.pop()
    else:raise AssertionError('Interpreter did not finish')
    assert cpu.r[24]==expected and cpu.mem[rng_address:rng_address+6]==bytes(state),(parent,bytes(value),remaining,short,cpu.r[24],expected)
    assert cpu.mem[800:808]==bytes(value) and cpu.sp()==4351 and cpu.r[1]==0
    assert all(cpu.r[reg]==saved[reg] for reg in (*range(2,18),28,29)),'ABI corruption'
    counts[expected]=counts.get(expected,0)+1;cycles.append(cpu.cycles);reads.append(sum(bus))
try:
    r=random.Random(94201)
    for distance,difficulty,flags,clock in itertools.product((0,54,55,56,95,96,97,191,192,193,65535),range(10),itertools.product((0,1),repeat=4),(3,4)):
        for _ in range(2):compare([r.randrange(65536) for _ in range(3)],Input(distance,difficulty,*flags,clock))
    attack_cases=sum(counts.values());r=random.Random(94202)
    for parent,difficulty,flags,remaining in itertools.product(PARENTS,range(10),itertools.product((0,1),repeat=5),(0,1,64,6400)):
        airborne,towards,kano,short,cornered=flags
        compare([r.randrange(65536) for _ in range(3)],Input(r.randrange(260),difficulty,cornered,airborne,towards,kano,r.randrange(10)),parent,remaining,short)
finally:NativeAttack.tearDownClass();NativeArrival.tearDownClass()
report=dict(passed=True,production_ready=False,attack_cases=attack_cases,arrival_cases=sum(counts.values())-attack_cases,actions=counts,
            standalone_flash_bytes=None if game else len(rom),linked_program_bytes=len(rom),game_artifacts=str(game) if game else None,linked_program_sha256=hashlib.sha256(rom).hexdigest(),table_sram_bytes=0,embedded_program_bytes=len(blob),core_cycles_excluding_spi_service=dict(min=min(cycles),max=max(cycles)),
            spi_bytes_per_decision=dict(min=min(reads),max=max(reads)),scope='Actual AVR SPI-bound interpreter instructions, mocked bounded data reads, original extracted C process entries and full RNG state; bus timing/full-game behavior require real game-ROM tests.',
            source_sha256=info['source_sha256'],program_sha256=hashlib.sha256(blob).hexdigest(),
            implementation_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [source/n for n in ('cpu_program.c','cpu_program.h','cpu_attack.h','cpu_random.c','cpu_random.h','cpu_random_avr.S')]},checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
report['actual_game_instructions']=bool(game)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
