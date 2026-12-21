"""Compare canonical complete CPU simulation traces against preserved Build 17."""
import hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build';source=O/'control18-reference-game.c'
assert source.is_file(),'Preserved pre-change source is required only for this optional comparison'
outputs=[]
for name,extra in [('reference',['-DGAME_SOURCE="../build/control18-reference-game.c"']),('current',[])]:
    exe=O/('control18-cpu-'+name+'.exe')
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-Ififo_display',*extra,
        'tools/test_cpu_control_equivalence.c','-o',str(exe)],cwd=R,check=True)
    outputs.append(subprocess.check_output([str(exe)],cwd=R))
assert outputs[0]==outputs[1],'CPU simulation changed beyond the private input marker'
assert len(outputs[0].splitlines())==54
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,cases=54,simulation_ticks=54*2400,trace_sha256=hashlib.sha256(outputs[0]).hexdigest(),
    source_sha256=sha(R/'fifo_display/game.c'),reference_source_sha256=sha(source),
    scope='All 18 CPU identities / three difficulties; complete simulation and pose digest; only private CPU-marker bit is normalized to its former SELECT representation')
(O/'cpu-control-equivalence-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
