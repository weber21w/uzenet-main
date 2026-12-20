#!/usr/bin/env python3
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,urllib.request,urllib.error,time

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def target(name):
 part,file=name.split('/',1);return Path('/opt/uzenet/uzenet-api' if part=='api' else '/opt/uzenet/uzenet-site')/file
def atomic(source,dest):
 tmp=dest.with_name('.'+dest.name+'.consent-new');shutil.copyfile(source,tmp)
 if dest.exists():st=dest.stat();os.chown(tmp,st.st_uid,st.st_gid);tmp.chmod(st.st_mode&0o777)
 else:tmp.chmod(0o644)
 os.replace(tmp,dest)
def run(*args,**kwargs):return subprocess.run(args,check=True,**kwargs)
def get(url):
 with urllib.request.urlopen(url,timeout=10) as response:return json.load(response)
def active(unit):return subprocess.run(['systemctl','is-active',unit],capture_output=True,text=True).stdout.strip()=='active'

def main():
 p=argparse.ArgumentParser();p.add_argument('--stage',type=Path,required=True);p.add_argument('--apply',action='store_true');a=p.parse_args();r=a.stage.resolve();m=json.loads((r/'staged/manifest.json').read_text());files=m['files']
 for name,item in files.items():
  dest=target(name);assert not dest.is_symlink();assert sha(r/'staged'/name)==item['after'],name+' staged hash'
  assert (sha(dest) if dest.exists() else None)==item['before'],name+' live drift'
 env=dict(os.environ,UZENET_API_SOURCE='/opt/uzenet/uzenet-api');env.pop('UZENET_AGREEMENT_DEPENDENCIES',None)
 run('python3',str(r/'test_accounts.py'),env=env);run('python3',str(r/'test_tls.py'),env=env)
 if not a.apply:print('All-new-account agreement preflight passed');return
 assert os.geteuid()==0
 # Restart only enrollment listeners which were actually running. Renewal
 # timers are unrelated; the live trust material is neither read nor changed.
 units=['uzenet-enroll.service']
 for unit in ('uzenet-enroll-bridge.service','uzenet-enroll-old.service','uzenet-enroll-next.service'):
  if active(unit):units.append(unit)
 assert all(active(unit) for unit in ['uzenet-api.service',*units])
 backup=r/'rollback';backup.mkdir(mode=0o700)
 for name,item in files.items():
  if item['before']:
   copy=backup/name;copy.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(target(name),copy)
 installed=[];stopped=[]
 try:
  for unit in units:run('systemctl','stop',unit);stopped.append(unit)
  order=['site/console-agreement.html','site/console-agreement.js','api/signup_terms.py','api/account_store.py','api/app.py','api/uzenet-enroll-server.py','site/admin/admin.js','site/admin/index.html','site/register.html']
  for name in order:
   assert (sha(target(name)) if target(name).exists() else None)==files[name]['before'],name+' changed during apply'
   atomic(r/'staged'/name,target(name));installed.append(name)
  run('systemctl','restart','uzenet-api.service')
  for unit in units:run('systemctl','start',unit)
  policy=None
  for _ in range(30):
   try:policy=get('https://uzenet.us/api/service-agreement');options=get('https://uzenet.us/api/console-agreement');break
   except (OSError,ValueError):time.sleep(.5)
  assert policy and policy['version']==m['version'];assert isinstance(options.get('console_email_available'),bool)
  req=urllib.request.Request('https://uzenet.us/api/console-agreement',data=json.dumps({'terms_accepted':False,'terms_version':m['version']}).encode(),headers={'Content-Type':'application/json'})
  try:urllib.request.urlopen(req,timeout=10);raise AssertionError('Unaccepted request allowed')
  except urllib.error.HTTPError as exc:assert exc.code==400 and 'agree' in json.load(exc)['error']
  assert all(active(unit) for unit in ['uzenet-api.service',*units])
  for name,item in files.items():assert sha(target(name))==item['after'],name+' changed after apply'
  result={'applied':True,'version':m['version'],'restarted':['uzenet-api.service',*units],'files':files}
  (r/'applied.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'applied':True,'restarted':result['restarted']}))
 except BaseException:
  for name in reversed(installed):
   assert sha(target(name))==files[name]['after'],name+' changed during rollback'
   if files[name]['before']:atomic(backup/name,target(name))
   else:target(name).unlink()
  run('systemctl','restart','uzenet-api.service')
  for unit in stopped:run('systemctl','start',unit)
  raise
if __name__=='__main__':main()
