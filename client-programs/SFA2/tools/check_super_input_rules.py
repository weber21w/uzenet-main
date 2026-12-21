"""Verify original controller captures and native motion/level regressions."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
subprocess.run(['C:/mingw32/bin/gcc.exe','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_super_input_rules.c','-o','build/test_super_input_rules.exe'],cwd=R,check=True)
p=subprocess.run([str(R/'build/test_super_input_rules.exe')],cwd=R,check=True,capture_output=True,text=True)
captures=[]
for folder,short in [('super-input-chords',False),('super-input-chords-0-1',True),('super-input-chords-5-0',True)]:
 path=R/'build/reference-timing'/folder/'results.json';results=json.loads(path.read_text());by_name={r['name']:r for r in results}
 assert bool(by_name['diagonal-0']['supers'])==short
 assert by_name['forward-0']['supers'][0][1]==4
 for n in (1,2,4,8):assert by_name[f'forward-{n}']['supers'][0][1]==0
 captures.append(dict(path=str(path.relative_to(R)),sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
paths=['fifo_display/game.c','fifo_display/super_moves.h','tools/test_super_input_rules.c']
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),output=p.stdout.strip(),original_captures=captures,
 sha256={s:hashlib.sha256((R/s).read_bytes()).hexdigest() for s in paths})
(O/'super-input-rules-checks.json').write_text(json.dumps(report,indent=2));print(report)
