"""AVR view preparation versus retained C across every horizontal camera pixel."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/prepare-view';OUT.mkdir(exist_ok=True)
source=(ROOT/'Gauntlet.c').read_text();start=source.index('static void __attribute__((optimize("tree-ter"))) Prepare(void){')
end=source.index('\n#else\nextern void Prepare',start)
(OUT/'prepare_reference.inc').write_text(source[start:end].replace('Prepare(void)','PrepareReference(void)'))
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
for wrap in (1,0):
 elf=OUT/f'test-{wrap}.elf'
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fno-common',
 f'-DGAUNTLET_WRAP_RENDERER={wrap}','-DGAUNTLET_DEADLINE_YIELD=1','-I'+unix(OUT),
 unix(ROOT/'tests/prepare_view_test.c'),unix(ROOT/'prepare-view.S'),'-o',unix(elf)],check=True)
 p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',unix(elf),'-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
 '-ex','printf "RESULT %u %u %u\\n", passed, failure, case_number'],capture_output=True,text=True,timeout=120)
 (OUT/f'test-{wrap}.log').write_text(p.stdout+p.stderr);p.check_returncode();assert 'RESULT 1 0 4096' in p.stdout,p.stdout+p.stderr
 print('wrap',wrap,'passed',flush=True)
(OUT/'checks.json').write_text(json.dumps(dict(passed=True,cases=8192,scope=__doc__),indent=2)+'\n')
