"""Current endpoint milestone: logged correctness checks, no hardware actions."""
from pathlib import Path
import subprocess,sys,json,hashlib
root=Path(__file__).resolve().parents[1]
checks=[('host','tools/check.py'),('sanitizers','tools/check_sanitizers.py'),
        ('client','tools/check_minimal.py'),('avr-client','tools/check_minimal_avr.py'),
        ('endpoint-sockets','tests/test_endpoint_e2e.py')]
result={}
for name,script in checks:
    path=root/'build'/('minimal-'+name+'.log')
    with path.open('w') as log:
        p=subprocess.run([sys.executable,script],cwd=root,stdout=log,stderr=subprocess.STDOUT)
    if p.returncode:
        print(path.read_text());raise SystemExit(p.returncode)
    result[name]=dict(status='passed',log=str(path.relative_to(root)),sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    print('PASS:',name,flush=True)
(root/'build/minimal-checks.json').write_text(json.dumps(result,indent=2)+'\n')
