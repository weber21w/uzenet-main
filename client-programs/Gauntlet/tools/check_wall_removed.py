"""AVR bitmap clear and redraw-queue equivalence with exact SPI traces."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/wall-removed';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.LevelWallRemoved,');end=source.index('.section ',start+1)
(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/wall-removed/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/wall_removed_test.c',base+'/build/wall-removed/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 131072\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=131072,all_coordinate_bytes=True,all_bitmap_bytes_at_every_x=True,
 exact_spi_read_modify_write_then_queue=True,raw_queue_coordinates=True,bitmap_bit_wrap_only=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
