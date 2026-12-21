"""AVR art/stamp call equivalence, byte palettes and sprite restore order."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/monster-draw';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.LevelMonster,');end=source.index('.section .text.LevelObject,',start)
(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/monster-draw/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/monster_draw_test.c',base+'/build/monster-draw/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 196864\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=196864,all_coordinate_bytes=True,all_kind_direction_bytes=True,
 all_palette_phase_pairs=True,phase_read_after_art=True,art_and_stamp_call_traces=True,
 sprite_count_bytes=256,sprite_zero_no_call=True,sprite_count_cleared_after_restore=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
