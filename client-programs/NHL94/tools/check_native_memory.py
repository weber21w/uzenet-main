#!/usr/bin/env python3
"""Check the captured invalid-index recovery and two long streams under ASan/UBSan."""
import argparse,json,os,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 wrapper=out/'memory-host.c';wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n')
 flags=['cc','-std=c11','-O1','-g','-fwrapv','-fno-omit-frame-pointer','-fsanitize=address,undefined','-I'+str(ROOT/'src/native')];env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0','UBSAN_OPTIONS':'halt_on_error=1'}
 recovery=out/'check_assignment_recovery';subprocess.run([*flags,str(ROOT/'tests/check_assignment_recovery.c'),str(wrapper),'-lm','-o',str(recovery)],check=True)
 r=subprocess.run([str(recovery),str(ROOT/'tests/fixtures/assignment-recovery.bin')],env=env,capture_output=True,text=True);(out/'assignment-recovery-sanitizer.log').write_text(r.stderr);assert not r.returncode and not r.stderr,(r.returncode,r.stderr);cases={'assignment_recovery':json.loads(r.stdout)}
 binary=out/'check_native_memory';subprocess.run([*flags,str(ROOT/'tests/check_native_soak.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 for seed in [122,126]:
  r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(seed),'25000','1'],env=env,capture_output=True,text=True);(out/f'memory-{seed}-sanitizer.log').write_text(r.stderr);assert not r.returncode and not r.stderr,(seed,r.returncode,r.stderr);cases[str(seed)]=json.loads(r.stdout)
 result=dict(passed=True,sanitizers=['address','undefined'],cases=cases,scope='Captured corrupt assignment state plus50000 deployed native input packets, with packet field-accounting assertions. Leak checking excluded; these tests target invalid array access and undefined arithmetic/memory behavior, not original-game equivalence or hardware timing.');(out/'native-memory-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
