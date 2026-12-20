from pathlib import Path
import hashlib,json
R=Path(__file__).resolve().parent
sources={'api/app.py':'api/app.py','api/account_store.py':'api/account_store.py','api/signup_terms.py':'api/signup_terms.py','api/uzenet-enroll-server.py':'api/uzenet-enroll-server.py','site/admin/admin.js':'site/admin.js','site/admin/index.html':'site/admin.html','site/register.html':'site/register.html','site/console-agreement.html':None,'site/console-agreement.js':None}
files={}
for name,base in sources.items():
 path=R/'staged'/name
 if name.endswith('.py'):compile(path.read_bytes(),str(path),'exec')
 files[name]={'before':hashlib.sha256((R/'baseline'/base).read_bytes()).hexdigest() if base else None,'after':hashlib.sha256(path.read_bytes()).hexdigest()}
(R/'staged/manifest.json').write_text(json.dumps({'version':'2026-12-14-v1','files':files},indent=2)+'\n')
print('Pinned',len(files),'API/enrollment/site files')
