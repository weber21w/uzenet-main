"""Apply executed guard-height evidence without re-rendering unchanged art."""
import argparse,hashlib,json,os,pickle,struct
from pathlib import Path
from build_samsho4 import ROOT,ROSTER
from samsho4_combat import trace
from samsho4_special_commands import DIRECT,DIRECT_ALIASES,RISING,direct_capture_options
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--output',type=Path,required=True);out=parser.parse_args().output.resolve()
    checkpoint=out/'fighter-export.checkpoint.pkl';exp,fighters,starts=pickle.loads(checkpoint.read_bytes())
    for fighter,(name,_) in enumerate(ROSTER):
        data=trace(ROOT/'build/arcade-captures/system-actions'/name,12)
        guards=trace(ROOT/'build/arcade-captures/system-guards'/name,6)
        for label,proof in exp.system_report[name].items():
            kind=proof['kind'];crouch=252-(data[3] if not kind else guards[kind*2-1])[-1][1];standing=252-(data[4] if not kind else guards[kind*2])[-1][1]
            assert not(crouch and standing),(name,label,crouch,standing)
            height=1 if crouch else 2 if standing else 0
            index=fighter*4+kind;row=list(exp.system_direct[index]);row[5]=4|(kind<<3)|height;exp.system_direct[index]=tuple(row)
            proof.update(guard_height=height,crouching_guard_damage=crouch,standing_guard_damage=standing)
            first,count=exp.clips[exp.profiles[fighter][0]+proof['clip']]
            records=exp.frames[first*41:(first+count)*41]
            proof.update(poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),41)],durations=list(records[::41]),heights=list(records[3::41]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),41)])
    source=json.loads((out/'graphics-source.json').read_text());old=Path(source['flat_cache'])
    flat=pickle.loads(old.read_bytes());packed=exp.write(out);assert packed==flat[0][5]
    checkpoint.write_bytes(pickle.dumps((exp,fighters,starts)))
    runtime=repr((DIRECT,DIRECT_ALIASES,sorted(RISING),[direct_capture_options(n) for n,_ in ROSTER])).encode()
    sig=hashlib.sha256(runtime+b''.join((ROOT/'tools'/n).read_bytes() for n in ('samsho4_combat.py','samsho4_visuals.py'))).hexdigest()[:16]
    new=old.parent/f'fighter-assets-{sig}-flat.pkl'
    if new!=old and not new.exists():os.link(old,new)
    metadata={p.name:p.read_bytes() for p in out.iterdir() if p.name=='samsho4_combat_data.h' or p.suffix=='.json' and any(s in p.name for s in ('reference','modifiers','impact-packing','combat-packing'))}
    new.with_suffix('.metadata.pkl').write_bytes(pickle.dumps(metadata));(out/'graphics-source.json').write_text(json.dumps(dict(flat_cache=str(new)))+'\n')
    print('Applied 104 stand/crouch guard outcomes; retained exact graphics and combat bytes')
if __name__=='__main__':main()
