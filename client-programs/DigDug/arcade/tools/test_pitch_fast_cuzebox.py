#!/usr/bin/env python3
"""Exhaustively execute exact DDS assembly and check linked routine/ABI."""
from pathlib import Path
import hashlib,json,random,subprocess,tempfile
from cuzebox_session import launch
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k';ELF=BUILD/'DIGDUG-arcade-128k.elf'
ASM=ROOT/'kernel_local/pitch_fast.s';EMULATOR=ROOT/'../../../cuzebox-ex/cuzebox'
def reference(f):return (f*349440000+28636360//2)//28636360
expected=2166136261
for f in range(1<<20):
 value=reference(f)
 assert value==(f*0xc33e2107092+(1<<39))>>40
 for n in range(3):expected=((expected^((value>>(n*8))&255))*16777619)&0xffffffff
source='''#include <stdint.h>
extern uint32_t NamcoFrequencyStep(uint32_t f);
volatile uint32_t checksum;
__attribute__((noinline)) void done_marker(void){for(;;)__asm__ volatile("nop");}
int main(void){
 uint32_t hash=2166136261UL;
 for(uint32_t f=0;f<0x100000UL;f++){
  uint32_t value=NamcoFrequencyStep(f);
  for(uint8_t n=0;n<3;n++){hash=(hash^(uint8_t)value)*16777619UL;value>>=8;}
 }
 checksum=hash;done_marker();
}
'''
def function_bytes(elf):
 entries={p[3]:(int(p[0],16),int(p[1],16)) for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines() if len(p:=line.split())==4}
 at,size=entries['NamcoFrequencyStep']
 with tempfile.TemporaryDirectory() as tmp:
  binary=Path(tmp)/'firmware.bin';subprocess.run(['avr-objcopy','-O','binary',str(elf),str(binary)],check=True)
  return binary.read_bytes()[at:at+size]
with tempfile.TemporaryDirectory() as tmp:
 tmp=Path(tmp);c=tmp/'test.c';c.write_text(source);exe=tmp/'test.elf';rom=tmp/'test.hex'
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-Wall','-Wextra','-Werror',str(c),str(ASM),'-o',str(exe)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(exe),str(rom)],check=True)
 assert function_bytes(exe)==function_bytes(ELF),'Standalone routine differs from linked game'
 with launch(EMULATOR,rom,exe) as s:
  s.run_to('done_marker');actual=int.from_bytes(bytes(s.memory('checksum',4)),'little')
  assert actual==expected,('Exhaustive AVR checksum',hex(actual),hex(expected))
print('Pitch assembly: all1048576 AVR results match integer oracle checksum',hex(expected),flush=True)
rng=random.Random(113);probes=[0,1,0xffff,0x10000,0xfffff,926724]+[rng.randrange(1<<20) for _ in range(96)]
cycles=[]
with launch(EMULATOR,ELF.with_suffix('.uze'),ELF) as s:
 s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
 for f in probes:
  before=s.run_to('NamcoFrequencyStep');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
  natural=sum(before['regs'][22+n]<<(8*n) for n in range(4))
  for n in range(4):s.command(f'WRITE_REG R{22+n} {(f>>(8*n))&255}')
  start=s.command('READ_REGS');after=s.step_out();got=sum(after['regs'][22+n]<<(8*n) for n in range(4))
  assert got==reference(f),(f,got,reference(f))
  assert after['sp']==start['sp']+2 and after['regs'][1]==0
  assert all(start['regs'][n]==after['regs'][n] for n in [*range(2,18),28,29]),'ABI clobber'
  cycles.append((after['cycle']-start['cycle'])&0xffffffff)
  value=reference(natural)
  for n in range(4):s.command(f'WRITE_REG R{22+n} {(value>>(8*n))&255}')
  s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
assert len(set(cycles))==1
result=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),assembly_sha256=hashlib.sha256(ASM.read_bytes()).hexdigest(),linked_routine_sha256=hashlib.sha256(function_bytes(ELF)).hexdigest(),exhaustive_avr_inputs=1<<20,exhaustive_checksum=hex(expected),linked_ABI_cases=len(probes),linked_cycles=cycles[0],stack_frame_bytes=0,scope='Every20-bit pitch executed by identical linked AVR instructions; exhaustive integer/Q40 math and checksum; directed linked ABI/result/cycle checks with natural caller result restored.')
(BUILD/'cuex-pitch-fast.json').write_text(json.dumps(result,indent=2)+'\n')
print('Pitch assembly: PASS',result,flush=True)
