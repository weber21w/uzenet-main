#!/usr/bin/env python3
"""Hash-checked signup agreement deployment; no credential/config inspection."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,time,urllib.request,urllib.error

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def target(name):
    part,file=name.split('/',1)
    return Path('/opt/uzenet/uzenet-api' if part=='api' else '/opt/uzenet/uzenet-site')/file
def atomic(source,destination):
    tmp=destination.with_name('.'+destination.name+'.agreement-new')
    shutil.copyfile(source,tmp)
    if destination.exists():
        st=destination.stat();os.chown(tmp,st.st_uid,st.st_gid);tmp.chmod(st.st_mode&0o777)
    else:tmp.chmod(0o644)
    os.replace(tmp,destination)
def get(url):
    with urllib.request.urlopen(url,timeout=10) as response:return response.read()

def main():
    p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,required=True);p.add_argument('--apply',action='store_true');args=p.parse_args()
    stage=args.stage.resolve();manifest=json.loads((stage/'staged/manifest.json').read_text());files=manifest['files']
    for name,item in files.items():
        live=target(name)
        assert sha(stage/'staged'/name)==item['after'],name+' staged hash'
        assert not live.is_symlink(),name+' is a symlink'
        assert (sha(live) if live.exists() else None)==item['before'],name+' live drift'
    env=dict(os.environ,UZENET_API_SOURCE='/opt/uzenet/uzenet-api')
    subprocess.run(['python3',str(stage/'test_agreement.py')],env=env,check=True)
    if not args.apply:print('Signup agreement preflight passed');return
    assert os.geteuid()==0
    backup=stage/'rollback';backup.mkdir(mode=0o700)
    for name,item in files.items():
        if item['before']:
            path=backup/name;path.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(target(name),path)
    installed=[];restarted=False
    try:
        for name in ('api/signup_terms.py','api/account_store.py','api/app.py'):
            assert (sha(target(name)) if target(name).exists() else None)==files[name]['before'],name+' changed'
            atomic(stage/'staged'/name,target(name));installed.append(name)
        restarted=True;subprocess.run(['systemctl','restart','uzenet-api.service'],check=True)
        policy=None
        for _ in range(30):
            try:policy=json.loads(get('https://uzenet.us/api/service-agreement'));break
            except (OSError,ValueError):time.sleep(.5)
        assert policy and policy['version']==manifest['version'] and policy['sha256']==manifest['terms_sha256']
        # Prove rejection without verification, email delivery, or account creation.
        req=urllib.request.Request('https://uzenet.us/api/register',data=json.dumps({'terms_accepted':False,'terms_version':policy['version']}).encode(),headers={'Content-Type':'application/json'})
        try:urllib.request.urlopen(req,timeout=10);raise AssertionError('Missing consent accepted')
        except urllib.error.HTTPError as exc:
            body=json.load(exc);assert exc.code==400 and 'agree' in body['error']
        for name in ('site/service-agreement.html','site/service-agreement-'+manifest['version']+'.html','site/register.js','site/register.html'):
            assert (sha(target(name)) if target(name).exists() else None)==files[name]['before'],name+' changed'
            atomic(stage/'staged'/name,target(name));installed.append(name)
        for name,item in files.items():assert sha(target(name))==item['after'],name
        result=dict(applied=True,version=manifest['version'],terms_sha256=manifest['terms_sha256'],restarted=['uzenet-api.service'],files=files)
        (stage/'applied.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'applied':True,'version':manifest['version'],'api_enforced':True}))
    except BaseException:
        for name in reversed(installed):
            assert sha(target(name))==files[name]['after'],name+' changed during rollback'
            if files[name]['before']:atomic(backup/name,target(name))
            else:target(name).unlink()
        if restarted:subprocess.run(['systemctl','restart','uzenet-api.service'],check=True)
        raise

if __name__=='__main__':main()
