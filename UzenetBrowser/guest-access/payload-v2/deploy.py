#!/usr/bin/env python3
"""Install a narrow gateway/preview change without replacing browser runtime."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess
ROOT=Path('/opt/uzenet/releases/uzebrowser-20261215-guests')
LIVE=Path('/opt/uzenet/uzenet-browser')
FRONT=Path('/opt/uzenet/uzenet-site/try/browser')
SOURCE=Path('/opt/uzenet/uzenet-site/downloads/uzenet-browser-guests-20261215')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(*args,**kw):return subprocess.run(args,check=True,**kw)
def active(unit):return subprocess.run(['systemctl','is-active',unit],capture_output=True,text=True).stdout.strip()=='active'
def atomic(src,dst):
    st=dst.stat();tmp=dst.with_name('.'+dst.name+'.guests-new');shutil.copyfile(src,tmp)
    os.chown(tmp,st.st_uid,st.st_gid);tmp.chmod(st.st_mode&0o777);os.replace(tmp,dst)
def link(target):
    tmp=FRONT.with_name('.browser-guests-new');tmp.symlink_to(target);os.replace(tmp,FRONT)
def main():
    p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,required=True);p.add_argument('--apply',action='store_true');a=p.parse_args();r=a.stage.resolve()
    bridge=json.loads((r/'manifest.json').read_text());old=json.loads((r/'old-frontend.json').read_text());new=json.loads((r/'frontend/manifest.json').read_text())['public_files']
    assert FRONT.is_symlink();previous=os.readlink(FRONT)
    assert set(new)==set(old) and len(new)==8
    for name,item in bridge.items():
        assert not (LIVE/name).is_symlink();assert sha(LIVE/name)==item['before'],name+' live drift'
        assert sha(r/'staged'/name)==item['after'];compile((r/'staged'/name).read_text(),name,'exec')
    for name,digest in old.items():assert sha(FRONT/name)==digest,name+' old frontend drift'
    for name,digest in new.items():assert sha(r/'frontend'/name)==digest,name+' staged frontend drift'
    release=json.loads((r/'source/release.json').read_text())
    for name,digest in release['sha256'].items():assert sha(r/'source'/name)==digest
    run('python3',str(r/'test_guests.py'),env={**os.environ,'UZENET_API_SOURCE':'/opt/uzenet/uzenet-api'})
    if not a.apply:print('Guest gateway and preview preflight passed');return
    assert os.geteuid()==0 and active('uzenet-browser.service')
    assert not ROOT.exists() and not SOURCE.exists()
    ROOT.mkdir(mode=0o755);backup=ROOT/'rollback';backup.mkdir(mode=0o700)
    for name in bridge:shutil.copy2(LIVE/name,backup/name)
    (ROOT/'frontend').mkdir(mode=0o755)
    for name in new:
        shutil.copy2(r/'frontend'/name,ROOT/'frontend'/name);(ROOT/'frontend'/name).chmod(0o644)
    shutil.copy2(r/'frontend/manifest.json',ROOT/'frontend-manifest.json')
    shutil.copytree(r/'source',SOURCE)
    installed=[];switched=False
    try:
        for name,item in bridge.items():
            assert sha(LIVE/name)==item['before'];atomic(r/'staged'/name,LIVE/name);installed.append(name)
        assert os.readlink(FRONT)==previous
        for name,digest in old.items():assert sha(FRONT/name)==digest
        link(ROOT/'frontend');switched=True
        run('systemctl','restart','uzenet-browser.service')
        assert active('uzenet-browser.service') and active('uzenet-web.service')
        for name,item in bridge.items():assert sha(LIVE/name)==item['after']
        result=dict(applied=True,release=str(ROOT),previous_frontend=previous,restarted=['uzenet-browser.service'],bridge=bridge,frontend_sha256=new,source=release)
        (ROOT/'applied.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'applied':True,'restarted':result['restarted']}))
    except BaseException:
        if switched:link(previous)
        for name in reversed(installed):
            assert sha(LIVE/name)==bridge[name]['after'];atomic(backup/name,LIVE/name)
        run('systemctl','restart','uzenet-browser.service');raise
if __name__=='__main__':main()
