"""Differential simulation regression against the pre-audit source snapshot."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';results=[]
for label,source in [('before','../build/flash-audit-baseline/fifo_display/game.c'),('after','../fifo_display/game.c')]:
 exe=R/f'build/flash-equivalence-{label}.exe'
 subprocess.run(['gcc','-std=c99','-O2','-fpack-struct=1',f'-DGAME_SOURCE="{source}"','tools/test_flash_equivalence.c','-o',str(exe)],cwd=R,check=True)
 result=subprocess.check_output([str(exe)],cwd=R,text=True);results.append(result)
 (O/f'flash-equivalence-{label}.txt').write_text(result)
assert results[0]==results[1], 'Combat traces differ; inspect flash-equivalence-before/after.txt'
files=['fifo_display/game.c','fifo_display/air_moves.h','fifo_display/reactions.h','fifo_display/sequence_moves.h','tools/test_flash_equivalence.c']
report=dict(passed=True,matchups=len(results[0].splitlines()),ticks_per_matchup=1800,trace_sha256=hashlib.sha256(results[0].encode()).hexdigest(),sha256={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in files})
(O/'flash-equivalence-checks.json').write_text(json.dumps(report,indent=2));print(report)
