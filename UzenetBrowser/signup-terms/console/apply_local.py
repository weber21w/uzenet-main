#!/usr/bin/env python3
from pathlib import Path
import os,json,hashlib
from prepare import ROOT,client,api,one
repo=ROOT.parents[2];pending=[]
for name in ('UNTool.c','uzenet_enroll.h','uzenet_enroll.c','untool_version.h'):
    path=repo/'client-programs/UNTool'/name;old=path.read_bytes()
    new=client(name,old.decode().replace('\r\n','\n'))
    pending.append(('tool/'+name,path,old,new))
for name in ('signup_terms.py','uzenet-enroll-server.py','console_accounts.py'):
    path=repo/'uzenet-api'/name;old=path.read_bytes()
    if name=='signup_terms.py':assert old==(ROOT/'baseline/api'/name).read_bytes()
    new=api(name,old.decode().replace('\r\n','\n'));compile(new,str(path),'exec')
    pending.append(('api/'+name,path,old,new))
path=repo/'uzenet-api/signup_email.py';old=path.read_bytes();text=old.decode().replace('\r\n','\n')
new=one(text,'"Before completing signup, read and accept the service agreement at "',
             '"Before requesting a certificate, read and agree to the notice in UNTool. "\n                "If using an older UNTool, accept at "')
pending.append(('api/signup_email.py',path,old,new))
path=repo/'client-programs/UNTool/ACCOUNT_SIGNUP.md';old=path.read_bytes();text=old.decode()
section=(ROOT/'checkout/client-programs/UNTool/ACCOUNT_SIGNUP.md').read_text().split('## Certificate request agreement\n',1)[1].split('## Server configuration\n',1)[0]
new=one(text,'## Server configuration\n','## Certificate request agreement\n'+section+'## Server configuration\n')
pending.append(('tool/ACCOUNT_SIGNUP.md',path,old,new))
backup=ROOT/'local';backup.mkdir(mode=0o700,exist_ok=False);manifest={}
for name,path,old,new in pending:
    assert path.read_bytes()==old,name+' changed during preparation'
    copy=backup/name;copy.parent.mkdir(parents=True,exist_ok=True);copy.write_bytes(old)
    raw=new.replace('\n','\r\n').encode() if b'\r\n' in old else new.encode()
    tmp=path.with_name('.'+path.name+'.agreement-new');tmp.write_bytes(raw);tmp.chmod(path.stat().st_mode&0o777);os.replace(tmp,path)
    manifest[name]={'before':hashlib.sha256(old).hexdigest(),'after':hashlib.sha256(raw).hexdigest()}
(backup/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('Updated local UNTool and enrollment source using checked transforms')
