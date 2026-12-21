"""Execute assembly corridor guidance against the retained C on AVR."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/player-guide'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.PlayerGuide,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/player-guide/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/player_guide_test.c',base+'/build/player-guide/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=120)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 163840\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=163840,all_signed_axis_bytes=True,all_equipment_bytes=True,
 speeds=[0,1,2,3,4,7,8,255],probe_order=True,alternate_sides=True,callback_side_effects=True,
 coordinate_wrap=True,exact_call_trace=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
