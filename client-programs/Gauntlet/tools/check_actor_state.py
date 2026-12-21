"""Ordered actor writes, kind mirrors and cached Y/timers, with TAS byte proof."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/actor-state';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def extract(s):
 a=s.index('.section .text.Put,');b=s.index('.section ',a+1)
 helper=s[s.index('.Lunlink_address:'):s.index('.size ObjectUnlink,')]
 return s[a:b]+'.section .text.UnlinkAddressTest,"ax",@progbits\n'+helper
current=extract((root/'actor-probes.S').read_text());(out/'kernel.S').write_text(current)
(out/'previous.S').write_text(extract((out/'before/actor-probes.S').read_text()))
mock=''
for name,target,regs in [('SpiRamWriteFrom','BulkModel',[0,20,21,22,23,24,30,31]),('SpiRamWriteU8','ByteModel',[0,*range(18,25),26,27,30,31])]:
 mock+=f'.global {name}\n{name}:\n'+''.join(f' push r{r}\n' for r in regs)+f' call {target}\n'
 mock+=''.join(f' pop r{r}\n' for r in regs[::-1])+' ret\n'
(out/'mocks.S').write_text(mock)
reports=[]
for tas in (0,1):
 elf=base+f'/build/actor-state/test-{tas}.elf'
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',f'-DGAUNTLET_TAS_COMPAT={tas}','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/actor_state_test.c',base+'/build/actor-state/kernel.S',base+'/build/actor-state/mocks.S','-o',elf],check=True)
 p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],text=True,capture_output=True,timeout=90)
 (out/f'test-{tas}.log').write_text(p.stdout+p.stderr);p.check_returncode();assert re.search(r'RESULT 1 0 8192\b',p.stdout),p.stdout+p.stderr
 reports.append(dict(tas_compat=tas,cases=8192,passed=True))
# Compare unrelocated Put input-section bytes, including local branch layouts.
for name in ('kernel','previous'):
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-DGAUNTLET_TAS_COMPAT=1','-c',base+f'/build/actor-state/{name}.S','-o',base+f'/build/actor-state/{name}.o'],check=True)
 subprocess.run(['wsl.exe','--exec','avr-objcopy','-O','binary','-j','.text.Put',base+f'/build/actor-state/{name}.o',base+f'/build/actor-state/{name}.bin'],check=True)
assert (out/'kernel.bin').read_bytes()==(out/'previous.bin').read_bytes()
# GAU1 files are single packs; variant bundles have a 512-byte directory.
packs=actors=0
for p in (root/'default').glob('LVL*.DAT'):
 d=p.read_bytes();variants=[d] if d[:4]==b'GAU1' else [d[i:i+108225] for i in range(512,len(d),108225)]
 for variant,b in enumerate(variants):
  assert len(b)==108225 and b[:4]==b'GAU1',(p.name,variant);packs+=1
  for slot in range(128):
   kind=b[96064+slot*8+2]
   if kind:
    assert kind==b[15808+slot]==b[97088+0x400+slot],(p.name,variant,slot);actors+=1
r=dict(passed=True,tests=reports,ordered_effects=True,all_owner_bytes=True,timer_zero_for_empty=True,unchanged_y_suppression=True,tas_put_bytes_identical=len((out/'kernel.bin').read_bytes()),audited_packs=packs,audited_live_actors=actors)
(out/'test.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
