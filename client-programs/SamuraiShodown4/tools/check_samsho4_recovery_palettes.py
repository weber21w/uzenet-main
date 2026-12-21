"""Verify recovered bodies use their own costume banks and retain native geometry."""
import argparse,hashlib,json,pickle
from pathlib import Path
import numpy as np
from build_samsho4 import ROSTER,ROOT
from samsho4_combat import long,trace

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--reference',type=Path,default=ROOT/'build/samsho4-recovery/fighter-export.checkpoint.pkl');p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exp,_,_=pickle.load(open(out/'fighter-export.checkpoint.pkl','rb'));old,_,_=pickle.load(open(args.reference,'rb'))
    def rgb(p):return np.stack((((p>>7)&30)|((p>>14)&1),((p>>3)&30)|((p>>13)&1),((p<<1)&30)|((p>>12)&1)),axis=-1)*255//31
    cases=[];changed=set();geometry=set();palette_poses=0
    for name,identity in ROSTER:
        source=ROOT/'build/arcade-captures'/name;pointer=long(trace(source)[1][0][2],0x4e)
        banks=[np.fromfile(path,dtype='<u2',count=4096) for path in sorted(source.glob(f'1-{pointer:08x}-*.bin'))]
        bank=next(b for b in banks if np.unique(b[0x801:0x810]).size>4 and np.unique(b[0xa01:0xa10]).size>4)
        allowed=[{tuple(c) for c in rgb(exp.neo.zankuro_palettes[v*32:(v+1)*32] if identity==13 else bank[(0xa00 if v else 0x800):(0xa20 if v else 0x820)])} for v in range(2)]
        poses={pose for side in exp.recovery_report[name] for proof in side for pose in proof['poses']}
        for pose in poses:
            for v,pixels in enumerate(exp.art[pose][3]):
                colors={tuple(c) for c in pixels[:,:,:3][pixels[:,:,3]>0]}
                assert colors<=allowed[v],(name,pose,v,'Foreign costume colors',colors-allowed[v])
            palette_poses+=1
        for side in range(2):
            for kind in range(4):
                a=exp.recovery_report[name][side][kind];b=old.recovery_report[name][side][kind]
                aa=[p for d,p in zip(a['durations'],a['poses']) for _ in range(d)];bb=[p for d,p in zip(b['durations'],b['poses']) for _ in range(d)]
                assert len(aa)==len(bb),(name,side,kind)
                for new_id,old_id in zip(aa,bb):
                    if (new_id,old_id) in geometry:continue
                    new_art,old_art=exp.art[new_id],old.art[old_id]
                    assert new_art[:3]==old_art[:3] and all(np.array_equal(n[:,:,3],o[:,:,3]) for n,o in zip(new_art[3],old_art[3])),(name,side,kind,'Geometry changed')
                    if any(not np.array_equal(n,o) for n,o in zip(new_art[3],old_art[3])):changed.add((name,new_id,old_id))
                    geometry.add((new_id,old_id))
        cases.append(dict(fighter=name,poses=len(poses),costumes=2))
    result=dict(passed=True,cases=cases,verified_palette_poses=palette_poses,verified_geometry_pairs=len(geometry),corrected_palette_pairs=len(changed),rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/('recovery-palette-preview.json' if args.preview else 'recovery-palette-checks.json')).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
