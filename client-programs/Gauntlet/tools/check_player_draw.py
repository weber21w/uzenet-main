"""Compare AVR player-draw orchestration with retained C, using mock leaves.

Checks call order/arguments, art scratch, context restoration, clipping,
publication retries, preview, timer, hurt colors, and shot admission.
Leaf compositors and scanline code are not replaced by this test.
"""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/asm-player-draw';OUT.mkdir(exist_ok=True)
source=(ROOT/'Gauntlet.c').read_text()
start=source.index('void __attribute__((optimize("tree-ter"))) PlayerSpritesDraw(void){')
end=source.index('\n#else\nextern void PlayerSpritesDraw(void);',start)
reference=source[start:end].replace('PlayerSpritesDraw(void)','PlayerSpritesDrawReference(void)')
reference=re.sub(r'    asm volatile\([^\n]+\);\n','',reference)
(OUT/'player_draw_reference.inc').write_text(reference)
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
reports=[]
for preview,yields in ((1,1),(0,1),(1,0),(0,0)):
 elf=OUT/f'test-{preview}-{yields}.elf'
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fno-common',
                 '-DGAUNTLET_TAS_COMPAT=0',f'-DGAUNTLET_LOCAL_PREVIEW={preview}',f'-DGAUNTLET_DEADLINE_YIELD={yields}',
                 '-I'+unix(OUT),unix(ROOT/'tests/player_draw_test.c'),unix(ROOT/'player-draw.S'),'-o',unix(elf)],check=True)
 p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',unix(elf),'-ex','target sim','-ex','load',
                   '-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", passed, failure, case_number'],
                  capture_output=True,text=True,timeout=120)
 (OUT/f'test-{preview}-{yields}.log').write_text(p.stdout+p.stderr)
 p.check_returncode();assert 'RESULT 1 0 2048' in p.stdout,p.stdout+p.stderr
 reports.append(dict(preview=preview,deadline_yield=yields,cases=2048))
 print(reports[-1],flush=True)
report=dict(passed=True,cases=sum(c['cases'] for c in reports),configurations=reports,scope=__doc__)
(OUT/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS',report['cases'])
