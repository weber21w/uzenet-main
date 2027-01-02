#!/usr/bin/env python3
"""Check both series winners, clinch celebrations, rematches and memory safety."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build',type=Path,required=True)
    p.add_argument('--sanitize',action='store_true')
    a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
    wrapper=out/'series.c'
    wrapper.write_text('#define main nhl_native_main\n#include '+json.dumps(str(ROOT/'src/native/game.c'))+'\n#undef main\n')
    # The test needs the same translation unit to exercise controlled rematches.
    test=(ROOT/'tests/check_series_clinch.c').read_text()
    test=test.replace('#include "game.c"',wrapper.read_text())
    host=out/'host.c';host.write_text(test)
    flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-pie','-no-pie']if a.sanitize else[]
    binary=out/'check_series'
    subprocess.run(['cc','-std=c11','-O1','-g','-fwrapv',*flags,'-I'+str(ROOT/'src/native'),str(host),'-lm','-o',str(binary)],check=True)
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'}if a.sanitize else None
    r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin')],capture_output=True,text=True,env=env)
    if r.stderr:print(r.stderr)
    result=json.loads(r.stdout)if r.stdout else dict(passed=False,exit_code=r.returncode)
    result.update(sanitized=a.sanitize,source_sha256=hashlib.sha256((ROOT/'src/native/game.c').read_bytes()).hexdigest(),scope='Ten controlled native series cases: either winning side at0..3 previous wins, clinch assignment and pad release, win credit, next-game reset, and tied regulation continuing to overtime without a series winner. Original variable cadence, full playoff-tree simulation and hardware are outside this check.')
    (out/'series-clinch-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
    assert r.returncode==0 and result['passed']

if __name__=='__main__':main()
