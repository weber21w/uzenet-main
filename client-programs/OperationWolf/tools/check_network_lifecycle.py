"""Run bounded transport lifecycle fixtures against the portable reference."""
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'build/port'

def main():
    snapshot=json.loads((ROOT/'vendor/uzenet/snapshot.json').read_text())
    for name,digest in snapshot['files'].items():
        assert hashlib.sha256((ROOT/'vendor/uzenet'/name).read_bytes()).hexdigest()==digest,name
    exe=OUT/'network-lifecycle-test'
    subprocess.run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror',
                    '-I'+str(ROOT),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'vendor/uzenet'),
                    str(ROOT/'tools/network_lifecycle_test.c'),
                    str(ROOT/'vendor/uzenet/un_minimal.c'),str(ROOT/'vendor/uzenet/un_pad.c'),
                    str(ROOT/'vendor/uzenet/un_wire.c'),'-o',str(exe)],check=True)
    result=subprocess.check_output([str(exe)],text=True).strip()
    report={'status':'passed','scope':'Portable C reference lifecycle/wire fixtures, not native gameplay or board qualification',
            'uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'upstream_commit':snapshot['commit'],'result':result}
    (OUT/'network-lifecycle-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(result)

if __name__=='__main__':main()
