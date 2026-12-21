"""Register the three requested fighters without changing existing identities."""
import hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=R/'assets/fighters.json';roster=json.loads(p.read_text())
for name,key,track in [('Birdie','birdie','09'),('Akuma','akuma','03'),('Zangief','zangief','11')]:
    if not any(f['name']==name for f in roster):
        roster.append(dict(name=name,key=key,engine=1,voice=len(roster),high_shot_height=48,low_shot_height=48,sequence=key,projectile_source='build/ryu/005432',voice_optional=name=='Birdie'))
    mp=R/'assets/music-map.json';music=json.loads(mp.read_text());music['tracks'].setdefault(name,track);mp.write_text(json.dumps(music,indent=2)+'\n')
p.write_text(json.dumps(roster,indent=2)+'\n')
p=R/'assets/sfx/voice_catalog.json';catalog=json.loads(p.read_text());known={(c['fighter'],c['source_sha256']) for c in catalog['clips']}
for name in ['Akuma','Zangief']:
    used={c['number'] for c in catalog['clips'] if c['fighter']==name}
    for path in sorted((R/'assets/sfx'/name).glob('*.wav')):
        digest=hashlib.sha256(path.read_bytes()).hexdigest()
        if (name,digest) in known:continue
        number=100
        while number in used:number+=1
        used.add(number);known.add((name,digest));catalog['clips'].append(dict(fighter=name,number=number,source_sha256=digest,original_file=path.name))
p.write_text(json.dumps(catalog,indent=2)+'\n')
p=R/'assets/portraits.json';portraits=json.loads(p.read_text());portraits['boxes'].update({'Birdie':[98,152,116,173],'Akuma':[98,176,116,197],'Zangief':[141,128,159,149]});p.write_text(json.dumps(portraits,indent=2)+'\n')
