"""Install only rush damage rules confirmed by real-input native observations."""
import hashlib,json,re
from pathlib import Path
from capture_reference import EXPECTED

def generate(out):
 out=Path(out);source=out/'native-rush-timing-reference.json';r=json.loads(source.read_text());assert r['source_sha256']==EXPECTED
 names=json.loads((out/'assets.json').read_text())['fighters'];verified=(0,1,4,5,6)
 hit=[23,23,10,21,23,23,19];chip=[6,6,3,0,6,6,5];observations=[]
 for f in verified:
  for mode,expected in (('hit',hit[f]),('block',chip[f]),('miss',0)):
   cases=[c for c in r['cases'] if c['fighter']==names[f] and c['mode']==mode]
   assert len(cases)==6 and {(c['facing'],c['phase']) for c in cases}=={(facing,phase) for facing in (0,1) for phase in range(3)}
   assert all(c['damage']==expected and (c['contact'] is not None)==(mode!='miss') for c in cases),(names[f],mode)
   observations.append(dict(fighter=names[f],mode=mode,native_damage=expected,trials=len(cases)))
 slide=json.loads((out/'native-slide-recovery-reference.json').read_text());block=json.loads((out/'native-slide-block-reference.json').read_text())
 assert slide['source_sha256']==block['source_sha256']==EXPECTED
 assert all(c['damage']==10 for c in slide['cases'] if not c['lethal']) and all(c['damage']==3 for c in block['cases'])
 wave=json.loads((out/'native-sonya-wave-reference.json').read_text());assert wave['source_sha256']==EXPECTED
 assert {c['damage'] for c in wave['cases'] if c['contact'] is not None and c['initial_hp']==120}=={hit[3]}
 header=out/'special_reference.h';text=header.read_text()
 text=re.sub(r'(mk_native_rush_damage\[7\] PROGMEM=)\{[^}]+\}',lambda m:m[1]+'{'+','.join(map(str,hit))+'}',text)
 text=re.sub(r'\nstatic const u8 mk_native_rush_chip\[7\] PROGMEM=\{[^}]+\};\n?', '\n',text)
 text+='static const u8 mk_native_rush_chip[7] PROGMEM={'+','.join(map(str,chip))+'};\n';header.write_text(text)
 meta=out/'special-reference.json';m=json.loads(meta.read_text());m['rush_damage']=hit;m['rush_chip']=chip;m['rush_damage_rule_source']='rush-damage-rules.json';meta.write_text(json.dumps(m,indent=2))
 report=dict(source_sha256=EXPECTED,reference_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),native_hit=hit,native_chip=chip,verified_fighters=[names[f] for f in (*verified,2,3)],unverified_preserved=[],observations=observations,
             scope='Damage only. The square wave reaches only airborne targets, so it has no chip case.')
 (out/'rush-damage-rules.json').write_text(json.dumps(report,indent=2));return report

if __name__=='__main__':print(json.dumps(generate(Path(__file__).resolve().parents[1]/'build/actors'),indent=2))
