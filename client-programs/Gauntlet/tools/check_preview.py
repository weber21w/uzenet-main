from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/local-preview';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
elf=f'{base}/build/local-preview/check.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues','-DGAUNTLET_LOCAL_PREVIEW=1',base+'/tests/preview_test.c',base+'/preview-motion.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
(out/'component.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 32768\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=32768,ordered_terrain_probes=True)
(out/'component.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
