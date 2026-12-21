"""Check cue emissions and byte-compare gameplay/poses with the saved build-14 object."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
reference=O/'gen-cue-reference-game.o'
if not reference.exists():raise SystemExit('Optional prior native object is missing; normal cue tests do not require it.')
current=O/'gen-cue-native-game.o'
subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','-c','fifo_display/game.c','-o',str(current)],cwd=R,check=True)
for name,obj,baseline in [('current',current,False),('reference',reference,True)]:
    exe=O/f'gen-cue-{name}.exe';trace=O/f'gen-cue-{name}-world.bin'
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','tools/test_gen_voice_cues.c',str(obj),'-o',str(exe)],cwd=R,check=True)
    subprocess.run([str(exe),str(trace),*(['baseline'] if baseline else [])],cwd=R,check=True)
a=(O/'gen-cue-current-world.bin').read_bytes();b=(O/'gen-cue-reference-world.bin').read_bytes()
assert a==b and len(a)>1000000,'Gameplay or pose trace changed'
report=dict(passed=True,cases=84,gameplay_and_pose_bytes=len(a),trace_sha256=hashlib.sha256(a).hexdigest(),
            reference_object_sha256=sha(reference),current_object_sha256=sha(current),
            game_source_sha256=sha(R/'fifo_display/game.c'),test_sha256=sha(R/'tools/test_gen_voice_cues.c'),
            scope='Both Gen super families at three levels, both slots/facings and hit/block/far setups; 12 Guy elbows; voice events differ, gameplay/poses match build 14')
(O/'gen-cue-replay-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
