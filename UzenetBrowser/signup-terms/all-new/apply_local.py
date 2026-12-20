#!/usr/bin/env python3
"""Apply checked transforms without replacing unrelated sibling source edits."""
from pathlib import Path
import hashlib,json,os,re
from prepare import ROOT,transform,one

repo=ROOT.parents[2]
candidates=[]
for name in ('api/app.py','api/account_store.py','api/uzenet-enroll-server.py',
             'api/console_accounts.py','api/signup_email.py','site/admin/admin.js',
             'site/admin/index.html','site/register.html','api/signup_terms.py',
             'site/console-agreement.html','site/console-agreement.js'):
    part,file=name.split('/',1)
    target=repo/('uzenet-api' if part=='api' else 'uzenet-site')/file
    old=target.read_bytes() if target.exists() else None
    text=old.decode().replace('\r\n','\n') if old is not None else ''
    if name=='api/signup_terms.py':
        assert old==(ROOT.parent/'staged/api/signup_terms.py').read_bytes(), 'Local agreement module changed'
        new=(ROOT/'staged'/name).read_text()
    elif name.startswith('site/console-agreement.'):
        assert old is None, 'Console agreement page already exists'
        new=(ROOT/'staged'/name).read_text()
    elif name=='site/admin/index.html':
        new,count=re.subn(r'(/admin/admin\.js\?v=)[^"\s]+',r'\g<1>20261215-console-agreement',text)
        assert count==1
    elif name=='site/register.html':
        added=next(line for line in (ROOT/'staged'/name).read_text().splitlines(True) if 'Creating an account with a console invitation?' in line)
        anchor=next(line for line in text.splitlines(True) if '<section aria-labelledby="agreementHeading">' in line)
        new=one(text,anchor,added+anchor)
    else:
        new=transform(name,text)
    raw=new.replace('\n','\r\n').encode() if old is not None and b'\r\n' in old else new.encode()
    if name.endswith('.py'):compile(raw,str(target),'exec')
    candidates.append((name,target,old,raw))

backup=ROOT/'local';backup.mkdir(mode=0o700,exist_ok=False)
manifest={}
for name,target,old,raw in candidates:
    assert (target.read_bytes() if target.exists() else None)==old,name+' changed during preparation'
    if old is not None:
        copy=backup/name;copy.parent.mkdir(parents=True,exist_ok=True);copy.write_bytes(old)
    tmp=target.with_name('.'+target.name+'.consent-new');tmp.write_bytes(raw)
    tmp.chmod(target.stat().st_mode&0o777 if old is not None else 0o644);os.replace(tmp,target)
    manifest[name]={'before':hashlib.sha256(old).hexdigest() if old is not None else None,'after':hashlib.sha256(raw).hexdigest()}
(backup/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Applied consent gates to local API/site source, preserving other work')
