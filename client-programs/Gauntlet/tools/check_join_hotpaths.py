"""Run assembly text/CRC/actor lookup fixtures on AVR instructions."""
from pathlib import Path
import subprocess,json,re
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/join-hud';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
elf=base+'/build/join-hud/hotpaths.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',
 '-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/join_hotpaths_test.c',base+'/foreground.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=180)
log=p.stdout+p.stderr;(out/'hotpaths.log').write_text(log);p.check_returncode()
assert re.search(r'RESULT 1 0\b',log),log
report=dict(passed=True,near_target_cases=393216,clearance_cases=1050625,health_cases=1024,direction_cases=2048,camera_cases=655360,crc_blocks=8192,actor_lookups=65536,monochrome_tiles=512,hud_texts=14,execution='AVR instructions')
(out/'hotpaths-report.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
