from pathlib import Path
import re,subprocess,sys
root=Path(__file__).resolve().parents[1]
s=(root/'default/Makefile').read_text()
tests=re.findall(r'\$\(PYTHON\) ../tools/(validate\S+\.py)',s)
failed=0
for name in tests:
 p=subprocess.run(['python3',str(root/'tools'/name)],cwd=root/'default',capture_output=True,text=True)
 (root/'default'/('test-'+name+'.log')).write_text(p.stdout+p.stderr)
 print(name,p.returncode,flush=True)
 failed+=p.returncode!=0
 if p.returncode:print('\n'.join((p.stdout+p.stderr).splitlines()[-12:]),flush=True)

sys.exit(bool(failed))
