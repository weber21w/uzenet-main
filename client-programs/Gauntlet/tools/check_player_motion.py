"""AVR equivalence of movement orchestration, including ordered probes."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/missing-gameplay/player-motion';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/missing-gameplay/player-motion/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv','-DGAUNTLET_TAS_COMPAT=0',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/player_motion_test.c',base+'/player-motion.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
 '-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 32768\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=32768,exact_call_trace=True,diagonal_sliding=True,all_heroes=True,coordinate_wrap=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
