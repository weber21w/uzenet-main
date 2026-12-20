#!/usr/bin/env python3
"""Apply the reviewed anchors to sibling source without replacing other edits."""
from pathlib import Path
import hashlib,json,os,shutil
from prepare import transform,ROOT

repo=ROOT.parents[1]
candidates=[];before={}
for name in ('api/app.py','api/account_store.py','site/register.html','site/register.js'):
    part,file=name.split('/',1);target=repo/('uzenet-api' if part=='api' else 'uzenet-site')/file
    old=target.read_bytes();text=old.decode().replace('\r\n','\n');new=transform(name,text)
    raw=new.replace('\n','\r\n').encode() if b'\r\n' in old else new.encode()
    if name.endswith('.py'):compile(raw,str(target),'exec')
    candidates.append((name,target,old,raw))
for name in ('api/signup_terms.py','site/service-agreement.html','site/service-agreement-2026-12-14-v1.html'):
    part,file=name.split('/',1);target=repo/('uzenet-api' if part=='api' else 'uzenet-site')/file
    raw=(ROOT/'staged'/name).read_bytes()
    assert not target.exists() or target.read_bytes()==raw,name+' already contains other work'
    candidates.append((name,target,target.read_bytes() if target.exists() else None,raw))
backup=ROOT/'local';backup.mkdir(mode=0o700,exist_ok=True)
for name,target,old,raw in candidates:
    assert (target.read_bytes() if target.exists() else None)==old,name+' changed during local preparation'
    if old is not None:
        copy=backup/name;copy.parent.mkdir(parents=True,exist_ok=True);copy.write_bytes(old)
    temporary=target.with_name('.'+target.name+'.agreement-new');temporary.write_bytes(raw)
    temporary.chmod(target.stat().st_mode&0o777 if target.exists() else 0o644);os.replace(temporary,target)
    before[name]={'before':hashlib.sha256(old).hexdigest() if old is not None else None,'after':hashlib.sha256(raw).hexdigest()}
(backup/'manifest.json').write_text(json.dumps(before,indent=2)+'\n')
print('Applied signup agreement to local API/site, preserving unrelated source changes')
