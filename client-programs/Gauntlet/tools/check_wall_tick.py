"""AVR wall dispatcher equivalence, including exact SPI/probe/stamp trace."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/wall-tick'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.LevelWallTick,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/wall-tick/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/wall_tick_test.c',base+'/build/wall-tick/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 177408\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=177408,all_queue_coordinate_bytes=True,queue_lengths=list(range(9)),
 all_neighbor_masks=True,all_object_kind_bytes=True,queue_search_exhaustion=True,
 solid_extra_rows=True,exact_spi_probe_stamp_trace=True,backing_before_visible=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
