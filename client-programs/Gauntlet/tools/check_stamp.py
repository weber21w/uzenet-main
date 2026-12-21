"""AVR stamp equivalence: decoded bytes and exact descriptor/SPI/row traces."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/stamp';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.Stamp,');end=source.index('.section ',start+1)
(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/stamp/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/stamp_test.c',base+'/build/stamp/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=300)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 139264\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=139264,all_coordinate_bytes=True,all_mask_bytes=True,
 seam_recursion=True,phase_sensitive_tile_reuse=True,all_adjacent_reference_equalities=True,
 full_panorama_address=True,decoded_tile_bytes=True,exact_descriptor_spi_row_traces=True,
 tile_counter_wrap=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
