"""AVR effect-stream decoding and read-order equivalence."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/effect-decode'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.GameEffectDecode,')
end=source.index('.section ',start+1);(out/'kernel.S').write_text(source[start:end])
elf=base+'/build/effect-decode/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/effect_decode_test.c',base+'/build/effect-decode/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=131072,all_data_channel_masks=True,all_cursor_values=True,
 wait_values=True,state_guards=True,read_order=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
