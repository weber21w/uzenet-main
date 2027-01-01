"""Build and execute source-owned RNG arithmetic for AVR, outside the game ROM.

This is preparation for replacing native AI, not current game integration or a
retail trace. No seeds/call order are invented for the production planner.
"""
import argparse,hashlib,itertools,json,random,subprocess,sys
from pathlib import Path
from avr_c_stack import CStack
from source_cpu_random import evidence
from test_source_cpu_random import next_word,product,signed
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--optimized',action='store_true');p.add_argument('--out',type=Path,default=ROOT/'build/native-random');a=p.parse_args();out=a.out.resolve();out.mkdir(exist_ok=True,parents=True)
bin=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin'
def tool(name,*args):return subprocess.check_output([str(bin/name),*map(str,args)],text=True)
source=ROOT/'tools/reference/cpu_random.c'
tool('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-nostartfiles','-Wl,--entry=umk3_nrand',*(['-DUMK3_NRAND_EXTERNAL',source.with_name('cpu_random_avr.S')] if a.optimized else []),source,'-o',out/'MK.elf')
tool('avr-objcopy','-O','binary',out/'MK.elf',out/'MK.bin')
for name,suffix,flags in [('avr-objdump','.lss',['-d']),('avr-nm','.sym',['-n'])]:(out/('MK'+suffix)).write_text(tool(name,*flags,out/'MK.elf'))
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('native-random');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
symbols={v[-1]:int(v[0],16) for line in (out/'MK.sym').read_text().splitlines() if len(v:=line.split())==3}
counts={};cycles={};rng=random.Random(94201)
def call(name,initial,expected,expected_state,arg=None):
    cpu.mem[256:4352]=bytes(4096);cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
    for r in (*range(2,18),28,29):cpu.r[r]=(r*31)&255
    saved=cpu.r[:];cpu.r[24:26]=[0,3]
    cpu.mem[768:774]=b''.join(v.to_bytes(2,'little') for v in initial)
    if arg is not None:
        start,size=(20,4) if name=='randu' else (22,2)
        cpu.r[start:start+size]=arg.to_bytes(size,'little')
    if name=='random_seed':
        cpu.r[22:24]=expected_state[0].to_bytes(2,'little');cpu.r[20:22]=expected_state[1].to_bytes(2,'little')
    cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.s=cpu.n=cpu.t=0;cpu.cycles=0
    cpu.run(symbols['umk3_'+name],-1)
    actual=[int.from_bytes(cpu.mem[768+i:770+i],'little') for i in (0,2,4)]
    assert actual==expected_state,(name,initial,arg,actual,expected_state)
    if expected is not None:
        start,size=(24,2) if name=='nrand' else (24,1) if name=='randper' else (22,4)
        got=int.from_bytes(bytes(cpu.r[start:start+size]),'little');assert got==expected,(name,initial,arg,got,expected)
    assert cpu.sp()==4351 and cpu.r[1]==0,(name,'ABI stack/zero register')
    assert all(cpu.r[r]==saved[r] for r in (*range(2,18),28,29)),(name,'callee-saved register')
    counts[name]=counts.get(name,0)+1;cycles.setdefault(name,[]).append(cpu.cycles)
values=(0,1,2,3,32767,32768,32769,65534,65535)
for first,second in itertools.product(values,repeat=2):
    value=signed(first)*signed(second);div=(abs(value)//3)*(-1 if value<0 else 1)
    call('random_seed',[0,0,0],None,[first,second,div&65535])
for initial in list(itertools.product(values,repeat=3))+[tuple(rng.randrange(65536) for _ in range(3)) for n in range(512)]:
    words=list(initial);result=next_word(words);call('nrand',initial,result,words)
    words=list(initial);result=product(words);call('random',initial,result,words)
for probability in range(1001):
    initial=[probability,0x8000,0x7fff];words=initial.copy();result=int(((product(words)>>7)%1000)<probability)
    call('randper',initial,result,words,probability)
for initial in itertools.product(values[::2],repeat=3):
    for limit in (0,1,3,1000,65535,0x80000000,0xffffffff):
        words=list(initial);result=product(words)%limit+1 if limit else 0
        call('randu',initial,result,words,limit)
report=dict(passed=True,scope='Standalone linked AVR arithmetic and ABI, not production integration, native AI call-order parity or retail instruction matching',**evidence(),cases=counts,cycles={k:dict(min=min(v),max=max(v)) for k,v in cycles.items()},standalone_flash_bytes=len(rom),optimized_nrand=a.optimized,assembly_sha256=hashlib.sha256(source.with_name('cpu_random_avr.S').read_bytes()).hexdigest() if a.optimized else None,reference_source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),reference_header_sha256=hashlib.sha256(source.with_suffix('.h').read_bytes()).hexdigest(),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),compiler=tool('avr-gcc','--version').splitlines()[0])
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
