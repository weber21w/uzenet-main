"""Compile src/gameplay.c to src/avr/gameplay.s and record its hashes.

Only the gameplay module may be exported again: runtime.s has hand edits."""
import hashlib,json,subprocess
import build_jungle as B
R=B.ROOT;T=R/'src/avr/gameplay.s';J=R/'src/avr/baseline.json'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
flags=[f for f in B.FLAGS if f!='-g']+['-g0','-Os','-std=gnu99','-fno-tree-forwprop','-fno-move-loop-invariants','-mstrict-X','-mcall-prologues','-fno-tree-loop-optimize','-fno-inline-functions-called-once',
    '-fno-tree-fre','-mbranch-cost=2','-fno-ssa-phiopt','-fno-shrink-wrap','-fno-tree-pre','-fno-if-conversion']  # chosen for size only
header=''.join(T.read_text().splitlines(True)[:2]);assert header.startswith('/* AVR assembly baseline')
text=subprocess.run(['avr-gcc',*flags,'-S','-o','-',str(R/'src/gameplay.c')],check=True,capture_output=True,text=True).stdout
T.write_text(header+text)
j=json.loads(J.read_text());j['origins']['gameplay']['sha256']=sha(R/'src/gameplay.c')
for n in j['assets']:j['assets'][n]=sha(B.OUT/n)
for n in j['abi']:j['abi'][n]=sha(R/n)
J.write_text(json.dumps(j,indent=2)+'\n');print('exported',len(text.splitlines()),'lines')
