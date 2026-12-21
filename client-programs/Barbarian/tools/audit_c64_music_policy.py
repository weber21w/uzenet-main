"""Inspect and execute the supplied C64 music/effect dispatcher in isolation."""
from pathlib import Path
import hashlib,json,sys
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'build/py65-deps'))
from py65.devices.mpu6502 import MPU
from py65.disassembler import Disassembler
raw=(R/'build/c64/memory-i.bin').read_bytes()
assert len(raw)==65536
assert raw[0x9cc0:0x9cc6]==bytes.fromhex('b5ddc9839009')
def cpu_copy(memory):return MPU(memory=list(memory))
def call(cpu,address):
 cpu.pc=address;cpu.sp=0xfd;cpu.p=0x34
 cpu.memory[0x1fe]=0xff;cpu.memory[0x1ff]=0
 for _ in range(100000):
  if cpu.pc==0x100:return
  assert cpu.disassemble[cpu.memory[cpu.pc]][0]!='???',hex(cpu.pc)
  cpu.step()
 raise RuntimeError('C64 driver did not return')
def state(cpu):
 return bytes(cpu.memory[0x200:0x25a]+cpu.memory[0x31:0x4a]+cpu.memory[0xd400:0xd419])
music=cpu_copy(raw);music.memory[0xb8]=0x80;call(music,0x9d26)
music.memory[0xdd:0xe0]=[0x80,0x81,0x82]
for _ in range(200):call(music,0x97d7)
scenarios=[]
for name,selectors in [('ordinary_round',None),('boss',[0xd4,0xd5,0xd6]),
 ('completion',[0x89,0x8a,0x8b]),('effect',[0xe2,0,0])]:
 baseline=cpu_copy(music.memory);candidate=cpu_copy(music.memory)
 if selectors:candidate.memory[0xdd:0xe0]=selectors
 for _ in range(64):
  call(baseline,0x97d7);call(candidate,0x97d7)
  assert state(baseline)==state(candidate),name
 scenarios.append(dict(name=name,ticks=64,identical_sequence_and_sid=True))
effect=cpu_copy(raw);effect.memory[0xb8]=0;call(effect,0x9d26)
effect.memory[0xdd:0xe0]=[0xd4,0xd5,0xd6]
for channel in range(3):
 effect.x=channel;call(effect,0x9cbd)
assert effect.memory[0x251:0x254]==[0xd4,0xd5,0xd6]
stopped=cpu_copy(music.memory);call(stopped,0x9d26)
assert not any(stopped.memory[0xd400:0xd419])
d=Disassembler(cpu_copy(raw));regions={}
for name,start,end in [('music_toggle',0x92bb,0x92e2),('mute_and_clear',0x9336,0x9348),
 ('normal_track',0x97d7,0x97e2),('music_suppresses_fx_cues',0x9cbd,0x9cfe),
 ('boss_guard',0x9563,0x957e),('completion_guard',0x837c,0x8390)]:
 rows=[]
 while start<end:
  n,asm=d.instruction_at(start);rows.append(dict(address=f'{start:04X}',asm=asm));start+=n
 regions[name]=rows
report=dict(verified=True,source_sha256=hashlib.sha256(raw).hexdigest(),
 disk_sha256=hashlib.sha256((R/'data/Barbarian.d64').read_bytes()).hexdigest(),
 method='Static loaded-game code plus isolated execution of the actual 6502 driver; not a full campaign playthrough',
 music_flag='$B8 bit 7',continuous_music_entry=2,music_mode_cue_requests=scenarios,
 effects_mode_boss_selectors_accepted=True,mute_clears_sid_and_sequencer=True,
 normal_music_restart='Explicit music off/on dispatches $80/$81/$82 again',
 mode_note='Music mode rejects requests >= $83. Boss/completion and ordinary effects are accepted in effects mode.',
 regions=regions)
out=R/'build/c64-music-policy';out.mkdir(exist_ok=True)
(out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='regions'},indent=2))
