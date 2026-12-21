"""Independent source-box expectations for the integrated game's hit checks."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
data=json.loads((ROOT/'build/recovered-combat/normals-recovery.json').read_text())
motion=json.loads((ROOT/'build/recovered-combat/motion-profiles.json').read_text())
lift=motion['frames'][motion['profiles'][6][0]+17][1]
rows=[]
for char,name in enumerate(('ryu','ken')):
    c=data['fighters'][name]
    opponent=data['fighters'][('ken','ryu')[char]]
    for move,s in enumerate(c['scenarios']):
        age=1
        for entry in s['entries']:
            attack=c['shapes'][str(entry['descriptor_index'])]
            for posture in range(3):
                hurt=opponent['shapes'][str(posture+1)]
                for face in (0,1):
                    for gap in range(16,81,4):
                        ax=64+(gap if face else 0);bx=64+(0 if face else gap)
                        ax=(ax*32+12)//25;bx=(bx*32+12)//25
                        ay=-(lift*7//5) if move>=12 else 0
                        by=-(lift*7//5) if posture==2 else 0
                        hit=False
                        if attack['mask']&8:
                            dx,dy,w,h=attack['boxes'][3]
                            acx=ax+(dx if face else -dx);acy=ay-dy
                            for slot,box in enumerate(hurt['boxes'][:3]):
                                if not hurt['mask']&(1<<slot):continue
                                ox,oy,rw,rh=box
                                bcx=bx+(-ox if face else ox);bcy=by-oy
                                hit|=abs(acx-bcx)<w+rw and abs(acy-bcy)<h+rh
                        rows.append((char,move,age,posture,gap,face,int(hit)))
            age+=entry['duration']
(ROOT/'build/recovered-combat/normal-hit-vectors.txt').write_text(''.join(' '.join(map(str,r))+'\n' for r in rows))
print('Independent collision integration cases:',len(rows))
