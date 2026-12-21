"""Check ordered projectile integration and tail drawing in the AVR simulator."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/projectile-step';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'actor-probes.S').read_text();a=s.index('.section .text.LobberAdvance,');b=s.index('.section .text.Get,',a)
(out/'kernel.S').write_text(s[a:b])
mock=''
adapters=[('SpiRamReadU8','ReadModel',list(range(18,24))+[0,26,27,30,31]),
 ('SpiRamWriteU8','WriteModel',list(range(18,25))+[0,26,27,30,31]),
 ('ObjectX','XModel',[19]),('NesReadSlow','NesReadModel',[19])]
for name,target,regs in adapters:
 mock+=f'.global {name}\n{name}:\n'+''.join(f' push r{r}\n' for r in regs)+f' call {target}\n'
 mock+=''.join(f' pop r{r}\n' for r in regs[::-1])
 if name=='SpiRamReadU8':mock+=' clr r25\n'
 mock+=' ret\n'
(out/'mocks.S').write_text(mock)
elf=base+'/build/projectile-step/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g','-ffunction-sections',
 '-fdata-sections','-Wl,--gc-sections',base+'/tests/projectile_step_test.c',
 base+'/build/projectile-step/kernel.S',base+'/build/projectile-step/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 49152\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,lobber_cases=32768,tail_cases=16384,ordered_effects=True,
 directions=32,all_fraction_bytes=True,tail_slot_bytes=256,queue_differences=16)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
