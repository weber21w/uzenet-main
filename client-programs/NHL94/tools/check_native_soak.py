#!/usr/bin/env python3
"""Run deterministic extended input streams through the native gameplay model."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build',type=Path,required=True)
    p.add_argument('--seeds',type=int,default=128)
    p.add_argument('--passes',type=int,default=25000)
    a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
    wrapper=out/'soak-host.c'
    wrapper.write_text('int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
    binary=out/'check_native_soak'
    subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_native_soak.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
    rows=[]
    # Seeds 4 and 42 reproduce injury-stoppage or faceoff faults before
    # the bank/pointer fixes. The complete sweep also exercises other paths.
    for seed in range(1,a.seeds+1):
        r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(seed),str(a.passes),'1'],capture_output=True,text=True)
        rows.append(dict(seed=seed,returncode=r.returncode,result=json.loads(r.stdout) if r.stdout else None,error=r.stderr.strip()))
        if r.returncode:print(rows[-1],flush=True)
    result=dict(passed=all(r['returncode']==0 for r in rows),model_calls=a.seeds*a.passes,runs=rows,scope='Native C model only; includes calls after match completion. No hardware timing or original-game equivalence claim.')
    (out/'native-soak-check.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(dict(passed=result['passed'],seeds=a.seeds,model_calls=result['model_calls'])))
    assert result['passed']

if __name__=='__main__':main()
