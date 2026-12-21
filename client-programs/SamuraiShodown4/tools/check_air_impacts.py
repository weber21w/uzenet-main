"""Compare air-Tatsumaki damage/pause against six naturally captured contacts."""
import ast,csv,hashlib,json
from pathlib import Path
from export_special_impacts import attack,damage,impact,word,KNOCKDOWN
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
source=json.loads((OUT/'special-recovery.json').read_text());records=source['records'];vectors=[];evidence={}
KNOCKDOWN.update({ast.literal_eval(k):v for k,v in source['knockdown_updates'].items()})
for name in ('ryu','ken'):
    folder=ROOT/f'build/reference-timing/air-{name}-late';stages={}
    for row in csv.reader((folder/'impact-code.csv').open()):stages.setdefault(int(row[0]),{})[row[1]]=row
    for p in sorted(folder.glob('*-c0a646.wram')):
        tick=int(p.name[:6]);ram=p.read_bytes();a=word(ram,0x28);b=word(ram,0x14)
        assert a==0x700 and ram[a+6]==14 and ram[a+0xb6]==6
        v=impact(attack(ram));idx=records.index(v);stage=stages[tick]
        r1=int(stage['c0a6d4'][5])&31;r2=int(stage['c0a876'][5])&31 if 'c0a876' in stage else 0
        hp=word(ram,b+62);ahp=word(ram,a+62);combo=ram[b+0x4f];guard=ram[b+0x43]==255
        wanted=hp-int(stage['c0a917'][5]);assert damage(v,ahp,hp,combo,r1,r2,guard)==wanted
        assert ram[a+0x2e]==ram[b+0x2e]==v[3]
        vectors.append([idx,ahp,hp,combo,r1,r2,int(guard),wanted]);evidence[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
assert len(vectors)==6
(OUT/'air-impact-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
report=dict(passed=True,source_contacts=6,evidence_sha256=evidence)
(ROOT/'build/audio-fifo/air-impact-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
