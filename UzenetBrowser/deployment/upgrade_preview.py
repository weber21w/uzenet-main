#!/usr/bin/env python3
"""Stage/activate the preview without changing core services or dependencies."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,time

STATE='preview-upgrade-state.json'
UNITS=('uzenet-web.service','uzenet-browser.service')
PROJECT_LINK=Path('/opt/uzenet/UzenetBrowser')
BRIDGE_ROOT=Path('/opt/uzenet/uzenet-browser')
FRONTEND_LINK=Path('/opt/uzenet/uzenet-site/try/browser')
NODE_BIN=Path('/opt/uzenet/runtimes/node-v24.24.0/bin')
BROWSERS=Path('/opt/uzenet/runtimes/playwright-1.64.1/browsers')
PUBLIC_ASSETS=frozenset(('index.html','app.js','uzenet.js','cuzebox.js','cuzebox.wasm','build.json','source.tar.gz','frontend-source.tar.gz'))

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def run(command,**kwargs):
    print('+ '+' '.join(map(str,command)),flush=True)
    return subprocess.run(list(map(str,command)),check=True,**kwargs)
def status(unit):return subprocess.run(['systemctl','is-active',unit],capture_output=True,text=True).stdout.strip()
def save(release,state):
    path=release/STATE;temporary=path.with_suffix('.tmp')
    temporary.write_text(json.dumps(state,indent=2)+'\n');temporary.chmod(0o600);os.replace(temporary,path)
def atomic(source,target):
    source,target=Path(source),Path(target);temporary=target.with_name('.'+target.name+'.preview-new')
    shutil.copy2(source,temporary)
    if target.exists():
        metadata=target.stat();os.chown(temporary,metadata.st_uid,metadata.st_gid)
    os.replace(temporary,target)
def link_state(path):
    if path.is_symlink():return {'kind':'symlink','target':os.readlink(path)}
    if path.exists():raise RuntimeError('Unexpected existing deployment path: '+str(path))
    return {'kind':'absent'}
def switch_link(path,target):
    temporary=path.with_name('.'+path.name+'.preview-new');temporary.unlink(missing_ok=True)
    temporary.symlink_to(target);os.replace(temporary,path)
def restore_link(path,previous):
    if path.is_symlink():path.unlink()
    if previous['kind']=='symlink':path.symlink_to(previous['target'])

def verify_frontend(directory,manifest):
    metadata=json.loads(manifest.read_text());hashes=metadata.get('public_files')
    if (metadata.get('protocol'),metadata.get('room_rom_id'))!=('uzeweb-v1','UZWEB001'):raise RuntimeError('Unexpected frontend protocol manifest')
    if not isinstance(hashes,dict) or set(hashes)!=PUBLIC_ASSETS:raise RuntimeError('Manifest must pin exactly the eight allowed public assets')
    for name,digest in hashes.items():
        path=directory/name
        if path.is_symlink() or not path.is_file():raise RuntimeError('Frontend asset is not a regular file: '+name)
        if not isinstance(digest,str) or not re.fullmatch('[0-9a-f]{64}',digest) or sha(path)!=digest:raise RuntimeError('Frontend asset checksum mismatch: '+name)
    return hashes

def stage_public(directory,hashes,target):
    target.mkdir(mode=0o755)
    for name in hashes:shutil.copy2(directory/name,target/name);(target/name).chmod(0o644)

def verify_dependencies(project,previous):
    new,old=project/'server',previous/'UzenetBrowser/server'
    if (new/'requirements.txt').read_text().strip()!=(old/'requirements.txt').read_text().strip():raise RuntimeError('Python requirements changed')
    wanted=json.loads((new/'package.json').read_text());existing=json.loads((old/'package.json').read_text())
    if wanted['dependencies']!=existing['dependencies'] or wanted['engines']!=existing['engines']:raise RuntimeError('Node dependency requirements changed')
    for package in ('playwright','playwright-core'):
        if json.loads((old/'node_modules'/package/'package.json').read_text())['version']!=wanted['dependencies']['playwright']:raise RuntimeError('Installed Playwright version mismatch')
    pillow=subprocess.check_output([old/'.venv/bin/python','-c','from importlib.metadata import version; print(version("Pillow"))'],text=True).strip()
    if 'Pillow=='+pillow not in (new/'requirements.txt').read_text().splitlines():raise RuntimeError('Installed Pillow version mismatch')
    if subprocess.check_output([NODE_BIN/'node','--version'],text=True).strip()!='v24.24.0':raise RuntimeError('Unexpected isolated Node version')

def runtime_canary(release):
    server=release/'UzenetBrowser/server'
    run(['systemd-run','--quiet','--wait','--collect','--pipe','--unit=uzeweb-preview-check-'+release.name,
         '--property=User=uzenet-web','--property=Group=uzenet','--property=NoNewPrivileges=true',
         '--property=PrivateTmp=true','--property=ProtectHome=true','--property=ProtectSystem=strict',
         '--property=StateDirectory=uzenet-web','--property=StateDirectoryMode=0700',
         '--property=CacheDirectory=uzenet-web','--property=CacheDirectoryMode=0700',
         '--property=MemoryHigh=384M','--property=MemoryMax=512M','--property=TasksMax=512',
         '--setenv=PLAYWRIGHT_BROWSERS_PATH='+str(BROWSERS),
         '--setenv=PATH='+str(NODE_BIN)+':/usr/local/bin:/usr/bin:/bin','--working-directory='+str(server),
         server/'.venv/bin/python',release/'UzenetBrowser/deployment/runtime_health.py','--server',server,
         '--room-socket','/run/uzenet/room.sock','--public-url','https://example.com'])

def prepare(args):
    release,previous=args.release,args.previous
    if release.exists() or not str(release).startswith('/opt/uzenet/releases/'):raise RuntimeError('Use a fresh /opt/uzenet/releases directory')
    if not re.fullmatch('[A-Za-z0-9_.-]+',release.name):raise RuntimeError('Use a simple release name')
    if not PROJECT_LINK.is_symlink() or PROJECT_LINK.resolve()!=previous/'UzenetBrowser':raise RuntimeError('Canonical project differs from reviewed previous release')
    if not all(status(unit)=='active' for unit in UNITS):raise RuntimeError('Expected both browser services to be active')
    old_frontend=link_state(FRONTEND_LINK)
    if getattr(args,'update_existing',False):
        previous_frontend=getattr(args,'previous_frontend',None) or previous/'frontend'
        if not FRONTEND_LINK.is_symlink() or FRONTEND_LINK.resolve()!=previous_frontend:raise RuntimeError('Preview link differs from reviewed previous release')
    elif old_frontend['kind']!='absent':raise RuntimeError('Initial preview path must not already exist')
    baseline=json.loads((args.bridge/'baseline.json').read_text())
    if (baseline.get('protocol'),baseline.get('permission'),baseline.get('tunnel'))!=('uzeweb-v1','browser.use',11):raise RuntimeError('Unexpected bridge protocol contract')
    if (BRIDGE_ROOT/'bridge.py').is_symlink() or sha(BRIDGE_ROOT/'bridge.py')!=baseline['before_sha256'] or sha(args.bridge/'bridge.py')!=baseline['after_sha256']:raise RuntimeError('Bridge differs from reviewed baseline')
    gateway=BRIDGE_ROOT/'uzeweb_gateway.py'
    if getattr(args,'update_existing',False):
        if not gateway.is_file() or sha(gateway)!=baseline.get('gateway_before_sha256'):raise RuntimeError('Gateway differs from reviewed previous release')
    elif gateway.exists() or gateway.is_symlink():raise RuntimeError('Unexpected preexisting gateway module')
    for name in ('bridge.py','uzeweb_gateway.py'):compile((args.bridge/name).read_text(),name,'exec')
    manifest=args.frontend_manifest or args.frontend/'manifest.json'
    hashes=verify_frontend(args.frontend,manifest);verify_dependencies(args.project,previous)
    release.mkdir(parents=True,mode=0o755)
    state={'kind':'browser-preview','phase':'preparing','release':str(release),'previous':str(previous),
           'services':{unit:status(unit) for unit in UNITS},'project_link':link_state(PROJECT_LINK),'frontend_link':old_frontend,
           'bridge_baseline':baseline,'frontend_sha256':hashes,'changes':[]}
    save(release,state)
    ignore=shutil.ignore_patterns('.git','.agents','.codex','.venv','node_modules','__pycache__','backups','obj-*','proof','*.elf','*.hex','*.map','*.log','packrom','test_client')
    project=release/'UzenetBrowser';shutil.copytree(args.project,project,ignore=ignore)
    for dependency in ('.venv','node_modules'):(project/'server'/dependency).symlink_to(previous/'UzenetBrowser/server'/dependency)
    stage_public(args.frontend,hashes,release/'frontend')
    shutil.copy2(manifest,release/'frontend-manifest.json')
    staged=release/'bridge';staged.mkdir()
    for name in ('bridge.py','uzeweb_gateway.py'):
        new=staged/name;shutil.copy2(args.bridge/name,new);new.chmod(0o644)
        target=BRIDGE_ROOT/name
        state['changes'].append({'target':str(target),'new':str(new),'after':sha(new),'before':sha(target) if target.exists() else None})
    runtime_canary(release)
    state['phase']='prepared';save(release,state);print('Prepared preview: '+str(release))

def rollback(release,state):
    if state['phase'] not in ('activating','active'):state['phase']='rolled-back';save(release,state);return
    if state['phase']=='active':
        if PROJECT_LINK.resolve()!=release/'UzenetBrowser' or FRONTEND_LINK.resolve()!=release/'frontend':raise RuntimeError('A later deployment changed the active links')
        if any(not Path(item['target']).is_file() or sha(item['target'])!=item['after'] for item in state['changes']):raise RuntimeError('Bridge changed after activation; refusing rollback over it')
    for item in state['changes']:
        if item.get('backup'):atomic(item['backup'],item['target'])
        elif item.get('absent'):Path(item['target']).unlink(missing_ok=True)
    restore_link(PROJECT_LINK,state['project_link']);restore_link(FRONTEND_LINK,state['frontend_link'])
    for unit in state.get('restart_units',UNITS):
        if state['services'][unit]=='active':run(['systemctl','restart',unit])
    state['phase']='rolled-back';save(release,state)

def activate(release,state):
    if state['kind']!='browser-preview' or state['phase']!='prepared':raise RuntimeError('Preview is not prepared')
    if link_state(PROJECT_LINK)!=state['project_link'] or link_state(FRONTEND_LINK)!=state['frontend_link']:raise RuntimeError('Deployment links changed after preparation')
    for item in state['changes']:
        target=Path(item['target'])
        if target.is_symlink() or (sha(target) if target.exists() else None)!=item['before'] or sha(item['new'])!=item['after']:raise RuntimeError('Bridge changed after preparation')
    if verify_frontend(release/'frontend',release/'frontend-manifest.json')!=state['frontend_sha256']:raise RuntimeError('Frontend manifest changed after preparation')
    backup=release/'rollback';backup.mkdir(mode=0o700)
    for index,item in enumerate(state['changes']):
        target=Path(item['target'])
        if target.exists():
            old=backup/str(index);shutil.copy2(target,old);metadata=target.stat();os.chown(old,metadata.st_uid,metadata.st_gid);item['backup']=str(old)
        else:item['absent']=True
    state['restart_units']=list(UNITS if any(item['before']!=item['after'] for item in state['changes']) else UNITS[:1])
    state['phase']='activating';save(release,state)
    try:
        for item in state['changes']:atomic(item['new'],item['target'])
        switch_link(PROJECT_LINK,release/'UzenetBrowser');switch_link(FRONTEND_LINK,release/'frontend')
        for unit in state['restart_units']:run(['systemctl','restart',unit])
        deadline=time.monotonic()+30
        while not all(status(unit)=='active' for unit in UNITS):
            if time.monotonic()>deadline:raise RuntimeError('Browser services did not become active')
            time.sleep(.5)
        runtime_canary(release)
        state['phase']='active';save(release,state);print('Active preview: '+str(release))
    except BaseException:rollback(release,state);raise

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase',choices=('prepare','activate','rollback'))
    parser.add_argument('--project',type=Path);parser.add_argument('--frontend',type=Path);parser.add_argument('--frontend-manifest',type=Path)
    parser.add_argument('--bridge',type=Path);parser.add_argument('--release',required=True,type=Path);parser.add_argument('--previous',type=Path)
    parser.add_argument('--previous-frontend',type=Path,help='Pin a separately deployed existing frontend directory')
    parser.add_argument('--update-existing',action='store_true',help='Update a hash-checked existing preview')
    args=parser.parse_args()
    if os.geteuid()!=0:parser.error('Run the reviewed helper on the server as root')
    for name in ('project','frontend','frontend_manifest','bridge','release','previous','previous_frontend'):
        if getattr(args,name):setattr(args,name,getattr(args,name).resolve())
    os.umask(0o022)
    if args.phase=='prepare':
        if not all((args.project,args.frontend,args.bridge,args.previous)):parser.error('prepare requires --project --frontend --bridge --previous')
        prepare(args)
    else:
        state=json.loads((args.release/STATE).read_text())
        (activate if args.phase=='activate' else rollback)(args.release,state)

if __name__=='__main__':main()
