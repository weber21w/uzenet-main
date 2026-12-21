"""AVR door ordering, duplicate ends and byte-wrapped admission gate."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/door-queue-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static void __attribute__((noinline)) EraseDoor(');b=s.index('\n',a)
ref=s[a:b]+'\n';a=s.index('static void __attribute__((optimize("tree-ter"))) OpenKeyDoors(');b=s.index('/* NES $c7d8',a)
ref+=s[a:b]
for n in ['EraseDoor','OpenKeyDoors','OpenNextDoor']:ref=ref.replace(n+'(',n+'Reference(')
(out/'door-queue-reference.inc').write_text(ref)
regs=[0,*range(18,24),26,27,30,31]
mock='.global SpiRamReadU8\nSpiRamReadU8:\n'+''.join(f'push r{r}\n' for r in regs)+'call ReadModel\n'+''.join(f'pop r{r}\n' for r in reversed(regs))+'ret\n'
s=(root/'video-init.S').read_text();a=s.index('.section .text.SpiReadByte1,');b=s.index('.section ',a+1);mock+=s[a:b]
(out/'mocks.S').write_text(mock);elf=base+'/build/door-queue-asm/test.elf'
# This unit fixture mocks DoorNeighbor to isolate queue ordering. The real
# search has its own oracle; omit that section from this test-only input.
assembly=(root/'door-queue.S').read_text()
a=assembly.index('.section .text.DoorNeighbor,');b=assembly.index('.section .text.EraseDoor,',a)
(out/'queues-only.S').write_text(assembly[:a]+assembly[b:])
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base,'-I'+base+'/build/door-queue-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/door_queue_test.c',base+'/build/door-queue-asm/queues-only.S',base+'/build/door-queue-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 196864\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=196864,all_endpoint_pairs=True,all_head_tail_pairs=True,all_queue_difference_cursor_pairs=True,
    duplicate_after_first_advance=True,ordered_effects=True,door_counter_wrap=True,cursor_reload_after_erase=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
