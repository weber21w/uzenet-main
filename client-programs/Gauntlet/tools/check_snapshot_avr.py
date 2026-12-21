"""Run the compact snapshot codec's boundary/random fixtures on AVR instructions."""
from pathlib import Path
import subprocess,json,re
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/uzenet/snapshot';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
elf=base+'/build/uzenet/snapshot/codec-avr.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',
 '-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 '-DGAUNTLET_DELTA_ASM=1','-I'+base+'/network',base+'/network/delta.S',base+'/network/snapshot.c',base+'/tests/snapshot_test.c','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
log=p.stdout+p.stderr;(out/'codec-avr.log').write_text(log);p.check_returncode()
assert re.search(r'RESULT 1 0\b',log),log
report=dict(passed=True,round_trips=10128,malformed_buffer_checks=10000,execution='AVR instructions',network_join=False)
(out/'codec-avr.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
