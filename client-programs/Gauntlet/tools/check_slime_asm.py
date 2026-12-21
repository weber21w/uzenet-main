"""Compare every slime state byte and ordered side effects in both build modes."""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build/slime-asm';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
reports=[]
for tas in (0,1):
    elf=f'{base}/build/slime-asm/check-{tas}.elf'
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',f'-DGAUNTLET_TAS_COMPAT={tas}',f'-DGAUNTLET_DIAGNOSTICS={tas}',base+'/tests/slime_test.c',base+'/slime.S','-o',elf],check=True)
    p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],capture_output=True,text=True,timeout=60)
    (out/f'check-{tas}.log').write_text(p.stdout+p.stderr);p.check_returncode()
    assert re.search(r'RESULT 1 0 16384\b',p.stdout),p.stdout+p.stderr
    reports.append(dict(tas=tas,diagnostics=tas,cases=16384))
report=dict(passed=True,modes=reports,all_state_bytes=True,ordered_call_arguments_and_actor_state=True)
(out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
