"""Recover complete post-hitstop reaction timelines, indexed by game updates."""
import csv,hashlib,json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
sys.path.insert(0,str(ROOT/'tools/vendor/sfa2-nochip/mos65xx-python'))
from mos65xx import opcodes65816 as cpu
rom=ROOT/'assets/Street Fighter Alpha 2 (USA).sfc'
mapping=json.loads((OUT/'reaction-runtime.json').read_text())['mapping']
vectors=[];cases=[];proof={};gates=set()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for char,name in enumerate(('ryu','ken')):
    path=ROOT/f'build/reference-timing/reactions-clean-{name}/impact-steps.csv'
    proof[str(path.relative_to(ROOT))]=sha(path)
    rows=[(int(r[0]),bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in csv.reader(path.open())]
    runs=[];current=[]
    for row in rows:
        tick,a,b=row
        if b[5]==2 and b[6:8]==bytes([0,2]) and not b[0x2e]:current=[row]
        elif current:
            if (tick-2400)//220!=(current[0][0]-2400)//220 or b[0x2e] or (b[5]==2 and b[6]==0):
                current=[];continue # Re-hit or fixture reset: not a complete exit.
            current.append(row)
            if b[5]!=2:
                if any(q[2][7] in (10,12) for q in current):runs.append(current)
                current=[]
    for run in runs:
        case=len(cases);initial=run[0][2];forced=initial[0xb7]
        cases.append(dict(fighter=name,first_field=run[0][0],last_field=run[-1][0],
            updates_after_hitstop=len(run)-1,reaction=initial[0x43],launch=initial[0x45]&63,
            forced=forced))
        for step,(tick,a,b) in enumerate(run):
            height=int.from_bytes(b[0x4c:0x4e],'little')*256-int.from_bytes(b[11:14],'little')
            state=0 if b[5]!=2 else 16 if b[6]==4 and forced or b[6]==2 and b[7]==10 else 15 if b[6]==2 and b[7] in (4,8) else 14
            pose=mapping[name][str(b[0x21])]
            gates.add(a[0x5c])
            vectors.append([case,char,step,initial[0x45]&63,forced,initial[0x43],height,state,pose,a[0x5c]])
assert gates=={0},gates
assert len(cases)==30
(OUT/'reaction-timing-vectors.txt').write_text('\n'.join(' '.join(map(str,r)) for r in vectors)+'\n')
raw=rom.read_bytes();listing=[]
for start,end in [(0xc1e0d1,0xc1e17d),(0xc1e242,0xc1e2b7),(0xc1e307,0xc1e33b)]:
    for ins in cpu.disassemble(raw[start&0x3fffff:end&0x3fffff],0,start,m=True,x=False):
        listing.append(f'{ins.address:06X} {ins.text}')
(OUT/'reaction-timing-disassembly.txt').write_text('\n'.join(listing)+'\n')
proof[str(rom.relative_to(ROOT))]=sha(rom)
report=dict(passed=True,complete_cases=len(cases),timeline_snapshots=len(vectors),cases=cases,
    attacker_gate_values=sorted(gates),source_sha256=proof,
    scope='Ordinary Ryu/Ken reactions, after hitstop through first neutral update. Interrupted reactions and fixture resets excluded.',
    rules=['Ordinary launch animation holds while VY >= 0; advances on descent.',
           'Reaction 19 advances unless attacker +5C is nonzero and VY is negative.',
           'Unforced descent enters selector 24; forced landing uses holds 4/8 and selector 25.',
           'Terminal get-up entry lasts one update, then an exit-handler update retains its pose before neutral.'],
    limitations=['Nonzero attacker +5C branch has ROM evidence but no executed fixture.',
                 'Global hitstop approximation, KO, supers, custom combos and selectable air recovery remain outside this replay.'])
(OUT/'reaction-timing-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
print('Complete reaction timelines:',len(cases),'snapshots:',len(vectors))
