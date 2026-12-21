"""Execute wall-neighbor classification against its retained C on AVR."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/wall-present'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.WallPresent,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/wall-present/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/wall_present_test.c',base+'/build/wall-present/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 720896\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=720896,all_coordinate_bytes=True,all_flag_and_bitmap_bytes=True,
 all_object_and_kind_bytes=True,all_bitmap_bit_positions=True,read_addresses_and_order=True,
 permanent_wall_short_circuit=True,permanent_exclusion_still_checks_objects=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
