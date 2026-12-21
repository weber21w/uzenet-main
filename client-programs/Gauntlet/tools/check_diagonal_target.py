"""TAS-path AVR diagonal collision results and ordered probe traces.

See check_collision_cull.py for the default build's equivalent-result path.
"""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/diagonal-target'
out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'actor-probes.S').read_text();start=source.index('.section .text.DiagonalTarget,')
end=source.find('.section ',start+1)
(out/'kernel.S').write_text(source[start:end if end>=0 else len(source)])
elf=base+'/build/diagonal-target/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
 '-DGAUNTLET_TAS_COMPAT=1','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/diagonal_target_test.c',base+'/build/diagonal-target/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu %u %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned short)input_dx, (unsigned short)input_dy, (unsigned short)expected, (unsigned short)actual'],
 text=True,capture_output=True,timeout=300)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
count=65536*2+256*8*4*5+8192
assert re.search(rf'RESULT 1 0 {count}\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,tas_compat=True,cases=count,all_player_coordinate_words=True,all_direction_byte_pairs=True,
 all_kind_bytes=True,slot_edges=[0,1,2,63,64,65,126,127],
 actor_and_terrain_order=True,component_and_final_ties=True,wrapped_byte_terrain=True,
 spi_and_callback_traces=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
