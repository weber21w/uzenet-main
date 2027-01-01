"""Standalone AVR movement continuation ABI versus the portable C reference."""
import ctypes,hashlib,itertools,json,subprocess,sys,tempfile
from pathlib import Path
from avr_c_stack import CStack
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/native-ai-movement/avr';out.mkdir(parents=True,exist_ok=True)
bin=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin';source=ROOT/'tools/reference/cpu_move.c'
def tool(name,*args):return subprocess.check_output([str(bin/name),*map(str,args)],text=True)
tool('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-nostartfiles','-Wl,--entry=umk3_cpu_move_begin',source,'-o',out/'MK.elf');tool('avr-objcopy','-O','binary',out/'MK.elf',out/'MK.bin')
for name,suffix,flags in [('avr-objdump','.lss',['-d']),('avr-nm','.sym',['-n'])]:(out/('MK'+suffix)).write_text(tool(name,*flags,out/'MK.elf'))
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'));import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
class Move(ctypes.Structure):
    _fields_=[('remaining',ctypes.c_uint16),('threshold',ctypes.c_uint16),('running',ctypes.c_uint8),('event',ctypes.c_uint8)]
cpu=CPU('native-move');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'MK.sym').read_text().splitlines() if len(v:=line.split())==3};counts={};cycles=[]
with tempfile.TemporaryDirectory(prefix='umk3-move-host-') as tmp:
    library=Path(tmp)/'move.so';subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',str(source),'-o',str(library)],check=True,capture_output=True);host=ctypes.CDLL(str(library))
    host.umk3_cpu_move_begin.argtypes=[ctypes.POINTER(Move),ctypes.c_uint16,ctypes.c_uint16,ctypes.c_uint8];host.umk3_cpu_move_begin.restype=ctypes.c_uint8
    host.umk3_cpu_move_next.argtypes=[ctypes.POINTER(Move),ctypes.c_uint8,ctypes.c_uint16];host.umk3_cpu_move_next.restype=ctypes.c_uint8
    def call(name,initial,args):
        state=Move.from_buffer_copy(initial);expected=getattr(host,'umk3_cpu_move_'+name)(ctypes.byref(state),*args)
        cpu.mem[256:4352]=bytes(4096);cpu.mem[768:774]=initial;cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32
        for r in (*range(2,18),28,29):cpu.r[r]=(r*31)&255
        saved=cpu.r[:];cpu.r[24:26]=[0,3]
        for (reg,size),value in zip(((22,2),(20,2),(18,1)) if name=='begin' else ((22,1),(20,2)),args):cpu.r[reg:reg+size]=value.to_bytes(size,'little')
        cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.s=cpu.n=cpu.t=0;cpu.cycles=0;cpu.run(symbols['umk3_cpu_move_'+name],-1)
        assert cpu.r[24]==expected and cpu.mem[768:774]==bytes(state),(name,list(initial),args,cpu.r[24],expected,list(cpu.mem[768:774]),list(bytes(state)))
        assert cpu.sp()==4351 and cpu.r[1]==0 and all(cpu.r[r]==saved[r] for r in (*range(2,18),28,29))
        counts[name]=counts.get(name,0)+1;cycles.append(cpu.cycles)
    for fields,threshold,running in itertools.product((0,1,2,48,64,6400,65535),(0,1,51,59,65535),(0,1,255)):call('begin',bytes(6),(fields,threshold,running))
    for phase,remaining,threshold,distance,running,result in itertools.product(range(15),(1,2,48,64,6400,65535),(0,1,51,59,65535),(0,1,50,51,58,59,65535),(0,1),(0,1)):
        call('next',bytes(Move(remaining,threshold,running,phase)),(result,distance))
report=dict(passed=True,production_integrated=False,scope='Linked AVR movement continuation events/ABI versus C reference; source traces and supplied-retail opcode checks are separate, engine event binding is not yet implemented',cases=counts,standalone_flash_bytes=len(rom),state_bytes=ctypes.sizeof(Move),cycles=dict(min=min(cycles),max=max(cycles)),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),header_sha256=hashlib.sha256(source.with_suffix('.h').read_bytes()).hexdigest(),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
