"""TAS-path AVR collision results and ordered callback/SPI traces.

The default build's redundant-read suppression is checked separately by
check_collision_cull.py against the same retained collision rules.
"""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/player-obstruction'
out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'actor-probes.S').read_text();start=source.index('.section .text.PlayerObstruction,')
end=source.find('.section ',start+1)
(out/'kernel.S').write_text(source[start:end if end>=0 else len(source)])
elf=base+'/build/player-obstruction/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
 '-DGAUNTLET_TAS_COMPAT=1','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/player_obstruction_test.c',base+'/build/player-obstruction/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu %u %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned short)input_x, (unsigned short)input_y, (unsigned short)expected, (unsigned short)actual'],
 text=True,capture_output=True,timeout=240)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
expected=65536+512*465+256*4*2+256*8*4*8+4096
assert re.search(rf'RESULT 1 0 {expected}\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,tas_compat=True,cases=expected,all_y_words=True,all_valid_masked_coordinates=True,
 all_kind_bytes=True,slot_edges=[0,1,2,63,64,65,126,127],
 terrain_corner_clipping=True,diagonal_signed_byte_and_unsigned_word_rules=True,
 actor_filter_and_overlap_order=True,multi_actor_column_chains=True,spi_row_and_callback_traces=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
