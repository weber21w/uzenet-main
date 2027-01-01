"""Execute linked loading IRQ paths and reject any SPI register access.

This is an instruction/path check, not a nested-interrupt timing model. All
normal pulses and vertical half-pulses are entered independently. Loader state
is established by Loading(): RAM progress raster, no input capture, stopped
audio streams, only CaptureInput installed as the post-vsync callback.
"""
import argparse, hashlib, json, random, re, sys
from pathlib import Path
from avr_c_stack import CStack

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--artifacts',type=Path,required=True)
parser.add_argument('--report',type=Path,required=True)
args=parser.parse_args();out=args.artifacts.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:out/('MK'+suffix)
symbols={p[-1]:int(p[0],16)&65535 for line in (out/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
SPI={0x4c,0x4d,0x4e}
# DDR/PORT masks for RAM PA4 and SD PD6 chip-select pins.
SELECT={0x21:16,0x22:16,0x2a:64,0x2b:64}
class IRQ(CStack,avr.AVR):
    def check_write(self,address,value):
        assert address not in SPI,('IRQ wrote SPI',self.pc,address)
        assert not ((self.mem[address]^value)&SELECT.get(address,0)),('IRQ changed SPI chip select',self.pc,address)
    def io_read(self,p):
        assert 32+p not in SPI,('IRQ read SPI',self.pc,p)
        return self.mem[32+p]
    def io_write(self,p,v):
        self.check_write(32+p,v);self.mem[32+p]=v
    def before_step(self):
        if CStack.before_step(self):return True
        self.visited.add(self.pc)
        size,op,arg,target=self.code[self.pc];a=[s.strip() for s in arg.split(',')]
        nextpc=self.pc+size
        if op=='lpm' and not arg:
            self.r[0]=self.flash[self.word(30)];self.pc=nextpc;self.cycles+=3
            return self.before_step()
        if op=='icall':
            dest=self.word(30)*2
            assert dest==symbols['CaptureInput'],('Unexpected indirect callback',dest)
            self.push((nextpc//2)&255);self.push((nextpc//2)>>8)
            self.calls.append(nextpc);self.pc=dest;self.cycles+=3
            return self.before_step()
        if op=='reti':
            assert not self.calls,'IRQ returned through a call'
            self.pop();self.pop();self.completed=True;return True
        if op in ('lds','sts'):
            addr=int(a[1] if op=='lds' else a[0],0)
            assert addr not in SPI,('IRQ direct SPI access',self.pc,op,addr)
            if op=='sts':self.check_write(addr,self.r[int(a[1][1:])])
        if op in ('sbic','sbis','sbi','cbi'):
            address=32+int(a[0],0)
            assert address not in SPI
            if op in ('sbi','cbi'):
                assert not SELECT.get(address,0)&(1<<int(a[1],0)),('IRQ writes SPI chip select',self.pc)
        if op in ('ld','st','ldd','std'):
            store=op in ('st','std');pointer=a[0] if store else a[1]
            index={'X':26,'Y':28,'Z':30}[pointer.lstrip('-')[0]]
            addr=self.word(index)
            if pointer.startswith('-'):addr=(addr-1)&65535
            elif op in ('ldd','std'):addr+=int(pointer.split('+')[1],0)
            assert addr not in SPI,('IRQ indirect SPI access',self.pc,op,addr)
            if store:self.check_write(addr,self.r[int(a[1][1:])])
            # The kernel saves/restores the register file via LD/ST.
            if addr<32:
                reg=int((a[1] if store else a[0])[1:])
                if store:self.r[addr]=self.r[reg]
                else:self.r[reg]=self.r[addr]
                if pointer.startswith('-'):self.setword(index,addr)
                elif pointer.endswith('+'):self.setword(index,addr+1)
                self.pc=nextpc;self.cycles+=2;return self.before_step()
        return False
cpu=IRQ('loading');rom=(out/'MK.bin').read_bytes();cpu.flash[:len(rom)]=rom
rng=random.Random(94201);all_visited=set();cases=[]
def put(name,value,n=1):
    at=symbols[name];cpu.mem[at:at+n]=value.to_bytes(n,'little')
for vector,phase,pulses in [('__vector_13',1,range(1,254)),('__vector_13',0,range(1,19)),('__vector_14',0,range(1,19))]:
    for pulse in pulses:
        for jitter in range(6):
            cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[rng.randrange(256) for _ in range(32)]
            for address in (*SELECT,0x20,0x23,0x29):cpu.mem[address]=rng.randrange(256)
            selected={address:cpu.mem[address]&mask for address,mask in SELECT.items()}
            saved=cpu.r[:];cpu.setsp(4351);cpu.push(0);cpu.push(0)
            cpu.mem[0x84]=16+jitter if vector=='__vector_13' else 40+jitter
            put('sync_phase',phase);put('sync_pulse',pulse)
            put('first_render_line',100);put('render_lines_count',1)
            put('walk_error',255);put('walk_ready',1);put('mk_capture_input',0)
            put('post_vsync_user_callback',symbols['CaptureInput']//2,2)
            cpu.calls=[];cpu.stack=[];cpu.visited=set();cpu.completed=False
            cpu.cycles=0;cpu.c=cpu.z=cpu.n=cpu.s=cpu.t=0
            cpu.run(symbols[vector],-1)
            assert cpu.completed and cpu.sp()==4351,(vector,phase,pulse,jitter,'unbalanced IRQ stack')
            assert cpu.r==saved,(vector,phase,pulse,jitter,'IRQ register preservation')
            assert all(cpu.mem[address]&SELECT[address]==value for address,value in selected.items()),'SPI select state changed'
            all_visited.update(cpu.visited)
        cases.append(dict(vector=vector,phase=phase,pulse=pulse,jitter_cases=6))
assert symbols['walk_error_video'] in all_visited,'RAM raster was not exercised'
assert symbols['CaptureInput'] in all_visited,'Vsync callback was not exercised'
assert symbols['ReadControllers'] in all_visited,'Controller read was not exercised'
assert symbols['walk_line'] not in all_visited,'Normal SPI raster entered during loading'
# A normal raster must touch SPI. This negative control detects an inert
# SPI hook or a model path that never enters scanout.
put('sync_phase',1);put('sync_pulse',153);put('walk_error',0)
cpu.setsp(4351);cpu.push(0);cpu.push(0);cpu.calls=[];cpu.completed=False
try:
    cpu.run(symbols['__vector_13'],-1)
except AssertionError as error:
    assert 'SPI' in str(error),('Negative control failed for another reason',error)
else:
    raise AssertionError('Normal-raster negative control did not detect SPI')
report=dict(passed=True,linked_program_sha256=hashlib.sha256(rom).hexdigest(),cases=len(cases)*6,
            visited_instructions=len(all_visited),normal_raster_negative_control=True,spi_accesses=0,registers_and_stack_preserved=True,spi_select_pins_preserved=True,
            callbacks=['ReadControllers','VideoModeVsync','CaptureInput'],
            scope='Independent linked IRQ paths in stopped-audio loading state, all pulse/jitter entries. No nested timing or hardware claim.',
            checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
            model_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (ROOT/'tools/avr_c_stack.py',Path(avr.__file__))})
args.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
