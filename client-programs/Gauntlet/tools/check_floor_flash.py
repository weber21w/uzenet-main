"""AVR floor/object redraw equivalence, clipping and exact helper/SPI traces."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/floor-flash';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.LevelObject,');end=source.index('.section .text.LevelWallRemoved,',start)
(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/floor-flash/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/floor_flash_test.c',base+'/build/floor-flash/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 524288\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=524288,all_coordinate_bytes=True,all_horizontal_camera_pairs=True,
 all_vertical_camera_pairs=True,all_kind_and_mode_pairs=True,level_object_all_coordinate_bytes=True,
 clipped_calls_have_no_side_effects=True,exact_art_probe_backing_and_redraw_traces=True,
 word_sized_vertical_clipping=True,second_row_y256=True,full_byte_masks=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
