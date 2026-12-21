"""Verify every banked jump tick against the retained ROM trajectory."""
import argparse,hashlib,json,pickle,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exp,_,_=pickle.loads((out/'fighter-export.checkpoint.pkl').read_bytes())
    exe=out/'test-jump-banks'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_jump_banks.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    cases=[];ticks=0
    for fighter,profile in enumerate(exp.profiles):
        offsets=json.loads(profile[8].replace('{','[').replace('}',']'));lengths=json.loads(profile[9].replace('{','[').replace('}',']'))
        for path in range(3):
            expected=[list(point) for point in exp.jumps[offsets[path]:offsets[path]+lengths[path]]]
            for port in range(2):
                for face in range(2):
                    actual=json.loads(subprocess.check_output([str(exe),*map(str,(fighter,path,port,face))],text=True))
                    assert actual==expected,(fighter,path,port,face,actual,expected)
                    ticks+=len(actual);cases.append(dict(fighter=fighter,path=path,port=port,face=face,ticks=len(actual)))
    (out/('jump-bank-preview.json' if args.preview else 'jump-bank-checks.json')).write_text(json.dumps(dict(passed=True,cases=cases,exact_rom_ticks=ticks,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest()),indent=2)+'\n')
    print('Verified',ticks,'exact ROM jump ticks across',len(cases),'trajectories')
if __name__=='__main__':main()
