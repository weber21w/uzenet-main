#!/usr/bin/env python3
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def run(*args,**kwargs):return subprocess.run(args,check=True,**kwargs)
def active(unit):return subprocess.run(['systemctl','is-active',unit],capture_output=True,text=True).stdout.strip()=='active'
def atomic(source,dest):
    stat=dest.stat();tmp=dest.with_name('.'+dest.name+'.console-agreement-new');shutil.copyfile(source,tmp)
    os.chown(tmp,stat.st_uid,stat.st_gid);tmp.chmod(stat.st_mode&0o777);os.replace(tmp,dest)
def main():
    p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,required=True);p.add_argument('--apply',action='store_true');a=p.parse_args();r=a.stage.resolve()
    m=json.loads((r/'manifest.json').read_text());live=Path('/opt/uzenet/uzenet-api')
    for name,item in m.items():
        assert not (live/name).is_symlink();assert sha(live/name)==item['before'],name+' live drift';assert sha(r/'staged/api'/name)==item['after']
    env=dict(os.environ,UZENET_API_SOURCE=str(live));env.pop('UZENET_AGREEMENT_DEPENDENCIES',None)
    run('python3',str(r/'test_console.py'),env=env);run('python3',str(r/'test_tls.py'),env=env)
    if not a.apply:print('On-console agreement preflight passed');return
    assert os.geteuid()==0
    units=['uzenet-enroll.service']+[u for u in ('uzenet-enroll-bridge.service','uzenet-enroll-old.service','uzenet-enroll-next.service') if active(u)]
    assert all(active(u) for u in units)
    backup=r/'rollback';backup.mkdir(mode=0o700,exist_ok=False)
    for name in m:shutil.copy2(live/name,backup/name)
    installed=[];stopped=[]
    try:
        for unit in units:run('systemctl','stop',unit);stopped.append(unit)
        for name,item in m.items():
            assert sha(live/name)==item['before'],name+' changed during apply'
            atomic(r/'staged/api'/name,live/name);installed.append(name)
        for unit in units:run('systemctl','start',unit)
        assert all(active(u) for u in units)
        for name,item in m.items():assert sha(live/name)==item['after']
        result=dict(applied=True,restarted=units,files=m)
        (r/'applied.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
    except BaseException:
        for name in reversed(installed):
            assert sha(live/name)==m[name]['after'];atomic(backup/name,live/name)
        for unit in stopped:run('systemctl','restart',unit)
        raise
if __name__=='__main__':main()
