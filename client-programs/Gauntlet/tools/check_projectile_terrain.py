"""Ordered terrain reads for every byte-coordinate pair versus retained C."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/actor-state';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'actor-probes.S').read_text()
def section(name):
 a=s.index('.section .text.'+name+',');b=s.find('.section ',a+1);return s[a:b if b>=0 else len(s)]
(out/'terrain.S').write_text(''.join(section(n) for n in ['ProjectileTerrainCell','ProjectileTerrain','TerrainAt']))
regs=[0,*range(18,24),26,27,30,31]
(out/'terrain-mock.S').write_text('.global SpiRamReadU8\nSpiRamReadU8:\n'+''.join(f' push r{r}\n' for r in regs)+' call ReadModel\n'+''.join(f' pop r{r}\n' for r in regs[::-1])+' clr r25\n ret\n')
elf=base+'/build/actor-state/terrain.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/projectile_terrain_test.c',base+'/build/actor-state/terrain.S',base+'/build/actor-state/terrain-mock.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned long)breakable_reads'],text=True,capture_output=True,timeout=90)
(out/'terrain.log').write_text(p.stdout+p.stderr);p.check_returncode();m=re.search(r'RESULT 1 0 65536 (\d+)\b',p.stdout);assert m,p.stdout+p.stderr
r=dict(passed=True,cases=65536,ordered_reads=True,all_byte_coordinates=True,real_terrain_helper=True,destructible_wall_reads=int(m[1]))
(out/'terrain.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
