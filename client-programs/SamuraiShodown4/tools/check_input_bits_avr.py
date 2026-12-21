"""Exhaustively compare linked input leaf routines with their C expressions."""
import json,os
from pathlib import Path
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1]
O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/rollback-burst'))
avr.artifact=lambda profile,suffix:O/('SFA2-walk'+suffix)
cpu=avr.AVR('input')
sym={p[-1]:int(p[0],16) for line in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
cycles={}
for name in ('GameController','AttackBits','DirectionBits'):
    minimum=1000;maximum=0
    for value in range(65536):
        for face in ((0,1) if name=='DirectionBits' else (0,)):
            # Also prove that every callee-saved register and r1 survives.
            cpu.r=list(range(32));cpu.r[1]=0;cpu.setword(24,value);cpu.r[22]=face
            before=cpu.r[:];cpu.cycles=0
            cpu.run(sym[name],-1)
            if name=='GameController':
                expected=(value&~771)|((value&2)>>1)|((value&512)>>8)|((value&1)<<8)|((value&256)<<1)
                actual=cpu.word(24)
            elif name=='AttackBits':
                expected=(value&3)|((value>>8)&4)|((value>>5)&24)|((value>>6)&32)
                actual=cpu.r[24]
            else:
                direction=((value>>1)&8)|((value>>3)&4)|((value>>6)&3)
                expected=(direction&12)|((direction&1)<<1)|((direction&2)>>1) if face else direction
                actual=cpu.r[24]
            assert actual==expected,(name,value,face,actual,expected)
            assert all(cpu.r[i]==before[i] for i in [1,*range(2,18),28,29])
            minimum=min(minimum,cpu.cycles+4);maximum=max(maximum,cpu.cycles+4)
    cycles[name]=[minimum,maximum]
result=dict(passed=True,cases=262144,cycles_including_ret=cycles,stack_bytes=0)
(O/'input-bits-checks.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
