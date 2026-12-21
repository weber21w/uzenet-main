"""AVR tagged context swap versus previous inline assembly and array oracle."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/player-swap';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'actor-probes.S').read_text();start=source.index('.section .text.PlayerSwap,')
(out/'kernel.S').write_text(source[start:])
names=[('player_px',0,2),('player_py',2,2),('player_health',4,2),('player_treasure',6,2),
 ('player_moves',8,2),('s240_x',10,2),('s240_y',12,2),('player_x',14,1),('player_y',15,1),
 ('player_direction',16,1),('player_keys',17,1),('player_bombs',18,1),('player_pose',19,1),
 ('player_attack',20,1),('player_invulnerable',21,1),('player_dirty',22,1),('bomb_held',23,1),
 ('player_firing',24,1),('player_rank',25,1),('player_notice',26,1),('player_exit',27,1),
 ('player_class',28,1),('player_upgrades',29,1),('player_teleport',30,1),('player_repellent',31,1),('player_repellent_time',32,1)]
layout=['#define other (*(Context *)(other_raw+1))','asm(".global other\\n.set other,other_raw+1");']
for name,offset,n in names:
    layout += [f'#define {name} (*(volatile u{n*8} *)(primary_raw+{offset+1}))',
               f'asm(".global {name}\\n.set {name},primary_raw+{offset+1}");']
(out/'layout.h').write_text('\n'.join(layout)+'\n')
(out/'fields.json').write_text(json.dumps(names)+'\n')
elf=base+'/build/player-swap/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/player_swap_test.c',base+'/build/player-swap/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65536\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=65536,previous_inline_assembly_and_independent_array_oracle=True,
 all33_context_bytes=True,both_sides_and_guards=True,double_swap_restores_original=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
