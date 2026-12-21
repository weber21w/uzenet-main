"""Focused AVR C/assembly movement comparisons, preserving ordered effects."""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/move-asm';out.mkdir(exist_ok=True)
source=(ROOT/'monsters.c').read_text();start=source.index('static void MonsterDraw(')
stop=source.index('#else\nextern void Move(u8 slot,Monster *m);',start)
reference=source[start:stop].replace('static void __attribute__((noinline,used,optimize("tree-ter"))) Move(', 'static void MoveReference(')
assert reference==(ROOT/'tests/reference/monster_move.c').read_text(), 'Movement test reference drifted from retained C'
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
reports=[]
for diagnostics in (0,1):
 elf=f'{base}/build/move-asm/check-{diagnostics}.elf'
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',f'-DGAUNTLET_DIAGNOSTICS={diagnostics}',base+'/tests/monster_move_test.c',base+'/monster-move.S','-o',elf],check=True)
 p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
 (out/f'check-{diagnostics}.log').write_text(p.stdout+p.stderr);p.check_returncode()
 assert re.search(r'RESULT 1 0 32768\b',p.stdout),p.stdout+p.stderr
 reports.append(dict(diagnostics=diagnostics,cases=32768))
 (out/'comparison.json').write_text(json.dumps(reports,indent=2)+'\n')
print(reports)
