"""Regression for the ghost's turn and the following actor-scan continuation."""
import json,sys
from pathlib import Path
from check_tas_actor_states import compare
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/(sys.argv[1] if len(sys.argv)>1 else 'build/ghost16353/final-replay')
trace=json.loads((out/'actor-trace.json').read_text())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
window=[t for t in trace if 16350<=t['tick']<=16390]
assert len(window)==41,('incomplete regression window',len(window))
spatial=compare(window,ram,16351)
assert spatial['passed'],spatial['first_difference']
for sample in window:
 tick=sample['tick'];native=sample['before_work']['nes_scan'];original=ram[tick*2048:(tick+1)*2048]
 for a in (0x65,0x6e,0x6f,0x75,0x85,0x86):
  assert native[a]==original[a],('scan state',tick+1,hex(a),native[a],original[a])
report=dict(passed=True,updates=len(window),start_update=16351,end_update=16391,scope='Supported actor positions/kinds/HP plus free head, redraw queue, scan cursor, column and remaining columns; independent TAS reference, no state edits.')
(out/'ghost16353-regression.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
