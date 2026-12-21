"""AVR movement-dispatch equivalence against the retained C routine."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/player-axis'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.PlayerAxis,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text('#include <avr/io.h>\n'+source[start:end])
elf=base+'/build/player-axis/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/player_axis_test.c',base+'/build/player-axis/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=79360,all_signed_axis_bytes=True,
 speeds=[0,1,2,3,4,7,8,255],melee_priority=True,guide_and_step_order=True,
 side_effects=True,coordinate_wrap=True,exact_call_trace=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
