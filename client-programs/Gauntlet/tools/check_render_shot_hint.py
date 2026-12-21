"""Active-shot hint includes high lobbers and grid-intersection early exits."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/render-handoff'
s=(root/'monsters.c').read_text();a=s.index('static void __attribute__((noinline,optimize("tree-ter"))) FireballsTick(');b=s.index('_Static_assert(LEVEL_OCCUPANCY',a)
(out/'fireballs-under-test.inc').write_text(s[a:b])
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/render-handoff/shot-hint.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-DGAUNTLET_DEADLINE_YIELD=1',base+'/tests/render_shot_hint_test.c','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],text=True,capture_output=True,timeout=90)
(out/'shot-hint.log').write_text(p.stdout+p.stderr);p.check_returncode();assert re.search(r'RESULT 1 0 121\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,cases=121,all_ten_slots=True,both_draw_parities=True,empty_reset=True,grid_and_lobber_early_exits_included=True,conservative_after_collision=True,movement_pass_preserves_hint=True)
(out/'shot-hint.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
