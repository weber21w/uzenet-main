"""Exhaustively compare linked old/new edge-pixel kernels and their ABI."""
from pathlib import Path
import argparse,hashlib,json,random
import sfa_avr_model as avr

R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,default=R/'build/asm-edge-before');a=p.parse_args()
class Edge(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei','in','out','call','rcall','push','pop')
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Edge('three')
 sym={v[-1]:int(v[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
 # Resolve the local helper from the linked call target and its entry opcode.
 targets={ins[3] for pc,ins in cpu.code.items() if sym['ComposeSpan']<=pc<sym['BarbBladeRow'] and ins[1]=='rcall'}
 entry=[t for t in targets if cpu.code[t][1:3]==('mov','r18, r14')]
 assert len(entry)==1,entry
 cpu.line=sym['barbAsmLineBuf']
 return cpu,entry[0]
old,oe=load(a.baseline_dir.resolve());new,ne=load(R/'default')
rng=random.Random(0x45444745);metrics={str(i):dict(calls=0,before_cycles=0,after_cycles=0) for i in range(4)}
cases=0
for value in range(256):
 for phase in range(4):
  for reverse in (0,1):
   for odd in (0,1):
    # Cross source, table and destination page boundaries; vary the unused bits
    # of the source position, the background, palette and preserved registers.
    sx=4*(cases%58)+phase;dx=2*(cases%90)+odd;start=dx//2
    source=0x3fd;table=0x6f3
    registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
    background=rng.randrange(256);palette=[0]+[rng.randrange(16) for _ in range(3)]
    memory=bytearray(65536);memory[source+sx//4]=value
    for code in range(16):
     lo,hi=code&3,code>>2
     if reverse:lo,hi=hi,lo
     memory[table+code*2:table+code*2+2]=bytes([(palette[hi]<<4)|palette[lo],(0 if hi else 240)|(0 if lo else 15)])
    code=(value>>(6-2*phase))&3
    expected=background if not code else ((background&240)|palette[code] if odd else (background&15)|(palette[code]<<4))
    for cpu,entry in ((old,oe),(new,ne)):
     cpu.mem[:]=memory;cpu.r[:]=registers
     cpu.setword(12,table);cpu.r[14]=sx;cpu.r[15]=dx;cpu.r[17]=128 if reverse else 0
     cpu.r[3]=start;cpu.setword(28,source)
     # Resolve the line-buffer relocation independently in each firmware.
     cpu.mem[cpu.line:cpu.line+107]=bytes([background])*107
     before=cpu.r[:];before_memory=bytes(cpu.mem)
     cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.run(entry,-1)
     assert cpu.mem[cpu.line]==expected,(value,phase,reverse,odd)
     assert cpu.r[2:14]==before[2:14] and cpu.r[16:18]==before[16:18] and cpu.r[28:30]==before[28:30] and cpu.r[1]==0
     assert cpu.r[14]==(sx+(-1 if reverse else 1))&255 and cpu.r[15]==dx+1
     assert not cpu.calls and not cpu.stack
     expected_memory=bytearray(before_memory);expected_memory[cpu.line]=expected
     assert cpu.mem==expected_memory,'Unexpected memory write'
    m=metrics[str(phase)];m['calls']+=1;m['before_cycles']+=old.cycles;m['after_cycles']+=new.cycles
    assert new.cycles<old.cycles,(phase,old.cycles,new.cycles)
    cases+=1
report=dict(passed=True,cases=cases,all_source_bytes=True,both_facings=True,both_destination_nibbles=True,
 exact_pixels=True,exact_memory_writes=True,abi_preserved=True,interrupts_unchanged=True,phase_cycles=metrics,
 baseline_sha256=hashlib.sha256((a.baseline_dir/'BARBARIA.uze').read_bytes()).hexdigest(),
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/edge-pixels-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))
