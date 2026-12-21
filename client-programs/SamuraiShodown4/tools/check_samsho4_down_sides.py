"""Check face-down transitions and Resshinzan's complete three-hit reaction."""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exe=out/'test-down-sides'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_down_sides.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    reference=json.loads((out/'reaction-repair-reference.json').read_text())['haohmaru'];system=json.loads((out/'system-action-reference.json').read_text())['genjuro']['forward_kick'];cases=[];vectors=0
    for move in range(4):
        for port in range(2):
            for face in range(2):
                for choice in range(4):
                    case=json.loads(subprocess.check_output([str(exe),*map(str,(move,port,face,choice,0,0))],text=True))
                    proof=system if move==3 else reference[move]
                    assert case['damage']==proof['damage'] and case['hits']==(len(system['raw']) if move==3 else 3),(case,proof)
                    cases.append(case)
                if move<3:
                    proof=reference[move]['phases'][-1]
                    expected=[list(row) for d,p,h,x in zip(proof['durations'],proof['poses'],proof['heights'],proof['dx']) for row in [(p,h,x)]*d]
                    actual=json.loads(subprocess.check_output([str(exe),*map(str,(move,port,face,0,1,proof['clip']))],text=True))
                    assert actual==expected,(move,port,face,'Reaction fields differ',len(actual),len(expected));vectors+=len(actual)
    result=dict(passed=True,cases=cases,exact_rom_reaction_fields=vectors,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/('down-sides-preview.json' if args.preview else 'down-sides-checks.json')).write_text(json.dumps(result,indent=2)+'\n');print('Verified',len(cases),'down-side transitions and',vectors,'reaction fields')
if __name__=='__main__':main()
