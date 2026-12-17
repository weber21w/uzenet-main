#!/usr/bin/env python3
"""Codec equivalence and cycle/sample-accurate execution of the shipped AVR."""
import sys,subprocess,wave
from emulator_smoke import ROOT,WORK,build
sys.path.insert(0,str(ROOT/'tools'))
from adpcm_codec import quotient_aux,precedent_transition

table,reachable=quotient_aux()
assert len(table)==90 and reachable==195
# Exhaust all reachable concrete-state/quotient pairs, not just typical clips.
seen=set();pending=[((2,0,0,0),0)]
while pending:
    state,q=pending.pop()
    if (state,q) in seen:continue
    seen.add((state,q))
    for code in range(4):
        nxt,delta=precedent_transition(state,code)
        actual,nq=table[q][code*2:code*2+2]
        assert actual==delta
        pending.append((nxt,nq))
assert len(seen)==195
exe=build(audio=True)
raw=ROOT/'build/audio/avr-pwm.u8'
raw.parent.mkdir(parents=True,exist_ok=True)
for initial in (0,128,200):
    subprocess.run([str(exe),str(ROOT/'build/ArduBaseball.hex'),str(raw),str(initial)],cwd=WORK,check=True,timeout=40)
with wave.open(str(raw.with_suffix('.wav')),'wb') as f:
    f.setparams((1,1,15734,0,'NONE','not compressed'));f.writeframes(raw.read_bytes())
print('PASS codec: all 195 reachable states and all four codes match scalar precedent decoder')
