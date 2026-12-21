"""Two-player projectile update: AVR assembly versus retained C and call order."""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/player-shots-asm';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
reports=[]
for tas in (0,1):
    elf=f'{base}/build/player-shots-asm/check-{tas}.elf'
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',f'-DGAUNTLET_TAS_COMPAT={tas}',f'-DGAUNTLET_DIAGNOSTICS={tas}',base+'/tests/shots_tick_test.c',base+'/shots-tick.S','-o',elf],check=True)
    p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
    (out/f'check-{tas}.log').write_text(p.stdout+p.stderr);p.check_returncode()
    assert re.search(r'RESULT 1 0 32768\b',p.stdout),p.stdout+p.stderr
    reports.append(dict(tas=tas,diagnostics=tas,cases=32768))
report=dict(passed=True,modes=reports,ordered_spi_reads_and_interactions=True)
(out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
