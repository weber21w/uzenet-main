#!/usr/bin/env python3
"""Reviewed target-host upgrade. No SSH, account data or configuration reads.

The candidate tree must already contain the minimal browser patch applied to
the actual production sources. Historical production source releases remain
unchanged; this helper only builds a new candidate and updates narrow runtimes.
"""
from pathlib import Path
import argparse
import grp
import hashlib
import json
import os
import pwd
import re
import shutil
import stat
import subprocess
import time
import urllib.request

UNITS=('uzenet-identity.service','uzenet-room.service','uzenet-api.service','uzenet-web.service')
STATE='upgrade-state.json'
RUNTIMES=Path('/opt/uzenet/runtimes')
BROWSERS=RUNTIMES/'playwright-1.64.1/browsers'
APPARMOR=Path('/etc/apparmor.d/uzenet-web-chromium')
BROWSER_LINK=Path('/opt/uzenet/UzenetBrowser')

class RuntimeCheckError(RuntimeError):pass

def run(command,**kwargs):
    print('+ '+' '.join(map(str,command)),flush=True)
    return subprocess.run(list(map(str,command)),check=True,**kwargs)

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def save(release,state):
    path=release/STATE;temporary=path.with_suffix('.tmp')
    temporary.write_text(json.dumps(state,indent=2)+'\n');temporary.chmod(0o600);os.replace(temporary,path)
def status(unit,operation):
    return subprocess.run(['systemctl',operation,unit],capture_output=True,text=True).stdout.strip()
def atomic(source,target):
    source,target=Path(source),Path(target);temporary=target.with_name('.'+target.name+'.browser-new')
    target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,temporary)
    if target.exists():
        old=target.stat();os.chown(temporary,old.st_uid,old.st_gid)
    os.replace(temporary,target)

def native_sources(candidate,destination):
    for module in ('uzenet-room','uzenet-identity','uzenet-audit','uzenet-unfs','uzenet-common','custom-firmware'):
        roots=[candidate/module] if module!='custom-firmware' else [candidate/module/name for name in ('src','include','server')]
        for root in roots:
            if not root.is_dir():continue
            for path in root.rglob('*'):
                if not path.is_file() or any(part in ('.git','node_modules','__pycache__') for part in path.parts):continue
                if path.suffix not in ('.c','.h','.inc','.s','.S') and path.name!='Makefile':continue
                target=destination/path.relative_to(candidate);target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)

def apply_overlay(candidate,source,shared,manifest,runtime_root=Path('/opt/uzenet')):
    metadata=json.loads(manifest.read_text())
    if metadata.get('tunnel')!=11 or metadata.get('permission')!='browser.use':raise RuntimeError('Unexpected shared overlay contract')
    for item in metadata['files']:
        relative=Path(item['path'])
        if relative.is_absolute() or '..' in relative.parts:raise RuntimeError('Unsafe overlay path')
        new=shared/relative
        if sha(new)!=item['after_sha256']:raise RuntimeError('Payload overlay checksum mismatch: '+str(relative))
        previous=candidate/relative
        if relative.parts[0] in ('uzenet-api','uzenet-site'):previous=runtime_root/relative
        if sha(previous) not in (item['before_sha256'],item['after_sha256']):raise RuntimeError('Production changed from reviewed baseline: '+str(previous))
        target=source/relative;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(new,target)

def node_runtime(release,version):
    installed=RUNTIMES/('node-v'+version)
    if installed.exists():
        if installed.stat().st_uid!=0:raise RuntimeError('Node runtime is not root-owned')
        return installed/'bin'
    filename='node-v%s-linux-x64.tar.xz'%version
    base='https://nodejs.org/dist/v%s/'%version
    downloads=release/'downloads';downloads.mkdir()
    with urllib.request.urlopen(base+'SHASUMS256.txt',timeout=30) as response:checksums=response.read(1024*1024).decode()
    expected=next((line.split()[0] for line in checksums.splitlines() if line.split()[-1:]==[filename]),None)
    if not expected:raise RuntimeError('Official Node checksum list has no requested Linux x64 archive')
    archive=downloads/filename
    with urllib.request.urlopen(base+filename,timeout=60) as response,archive.open('wb') as output:shutil.copyfileobj(response,output)
    if sha(archive)!=expected:raise RuntimeError('Node download checksum mismatch')
    # Only the checksum-verified official archive is extracted.
    run(['tar','--no-same-owner','--no-same-permissions','-xJf',archive,'-C',downloads])
    RUNTIMES.mkdir(parents=True,exist_ok=True)
    os.replace(downloads/filename.removesuffix('.tar.xz'),installed)
    return installed/'bin'

def runtime_check(release,room=True):
    server=release/'UzenetBrowser/server';node=Path(json.loads((release/STATE).read_text())['node_directory'])
    command=['systemd-run','--quiet','--wait','--collect','--pipe','--unit=uzeweb-check-'+release.name,
             '--property=User=uzenet-web','--property=Group=uzenet','--property=NoNewPrivileges=true',
             '--property=PrivateTmp=true','--property=ProtectHome=true','--property=ProtectSystem=strict',
             '--property=StateDirectory=uzenet-web','--property=StateDirectoryMode=0700',
             '--property=CacheDirectory=uzenet-web','--property=CacheDirectoryMode=0700',
             '--property=MemoryHigh=384M','--property=MemoryMax=512M','--property=TasksMax=512',
             '--setenv=PLAYWRIGHT_BROWSERS_PATH='+str(BROWSERS),
             '--setenv=PATH='+str(node)+':/usr/local/bin:/usr/bin:/bin','--working-directory='+str(server),
             server/'.venv/bin/python',release/'UzenetBrowser/deployment/runtime_health.py','--server',server,
             '--public-url','https://example.com']
    if room:command+=['--room-socket','/run/uzenet/room.sock']
    result=subprocess.run(list(map(str,command)),capture_output=True,text=True)
    print(result.stdout,end='');print(result.stderr,end='')
    if result.returncode:raise RuntimeCheckError(result.stdout+result.stderr)

def install_namespace_profile(release,state):
    executables=sorted(path for name in ('chrome','chrome-headless-shell') for path in BROWSERS.rglob(name) if path.is_file())
    if not executables:raise RuntimeError('No installed Chromium executables for the namespace profile')
    text='abi <abi/4.0>,\ninclude <tunables/global>\n'
    for index,path in enumerate(executables):
        for entry in (path,*path.parents):
            metadata=entry.stat()
            if metadata.st_uid or metadata.st_mode&0o022:raise RuntimeError('AppArmor attachment is not root protected: '+str(entry))
        text+='profile uzenet-web-chromium-%d "%s" flags=(unconfined) {\n  userns,\n}\n'%(index,path)
    prepared=release/'uzenet-web-chromium.apparmor';prepared.write_text(text)
    run(['apparmor_parser','--skip-kernel-load','--skip-read-cache',prepared])
    if APPARMOR.exists():
        backup=release/'previous-apparmor-profile';shutil.copy2(APPARMOR,backup);state['apparmor_backup']=str(backup)
    else:state['apparmor_absent']=True
    save(release,state);atomic(prepared,APPARMOR)
    state['apparmor_installed']=True;save(release,state)
    run(['apparmor_parser','--replace','--skip-read-cache',APPARMOR])

def restore_namespace_profile(state):
    if state.get('apparmor_installed'):
        subprocess.run(['apparmor_parser','--remove',APPARMOR],check=False)
    if state.get('apparmor_backup'):
        atomic(state['apparmor_backup'],APPARMOR);run(['apparmor_parser','--replace',APPARMOR])
    elif state.get('apparmor_absent'):APPARMOR.unlink(missing_ok=True)

def prepare(args):
    release=args.release
    if release.exists():raise RuntimeError('Choose a new release path; existing releases are never overwritten')
    if not str(release).startswith('/opt/uzenet/'):raise RuntimeError('Install releases under /opt/uzenet so ProtectHome does not hide them')
    if not re.fullmatch(r'[A-Za-z0-9_.-]+',release.name):raise RuntimeError('Use a simple release name')
    for unit in UNITS[:3]:
        if status(unit,'is-active')!='active':raise RuntimeError('Expected active production service '+unit)
    if not args.candidate or not args.project:raise RuntimeError('prepare needs --candidate and --project')
    release.mkdir(parents=True,mode=0o755)
    state={'release':str(release),'phase':'preparing','changes':[],
           'services':{unit:{'active':status(unit,'is-active'),'enabled':status(unit,'is-enabled')} for unit in UNITS}}
    save(release,state)
    source=release/'candidate';native_sources(args.candidate,source)
    apply_overlay(args.candidate,source,args.shared or args.project/'deployment/overlay',args.manifest or args.project/'deployment/overlay-manifest.json')
    run(['make','-B','-C',source/'uzenet-identity'])
    run(['make','-B','-C',source/'uzenet-room'])
    ignore=shutil.ignore_patterns('.git','.agents','.codex','.venv','node_modules','__pycache__','backups','obj-*','proof','*.elf','*.hex','*.map','*.log','packrom','test_client')
    shutil.copytree(args.project,release/'UzenetBrowser',ignore=ignore)
    server=release/'UzenetBrowser/server';node=node_runtime(release,args.node_version)
    state['node_directory']=str(node);save(release,state)
    environment=dict(os.environ);environment['PATH']=str(node)+':/usr/local/bin:/usr/bin:/bin'
    try:pwd.getpwnam('uzenet-web')
    except KeyError:run(['useradd','--system','--gid','uzenet','--home-dir','/var/lib/uzenet-web','--no-create-home','--shell','/usr/sbin/nologin','uzenet-web'])
    account=pwd.getpwnam('uzenet-web');group=grp.getgrnam('uzenet').gr_gid
    for directory in (Path('/var/lib/uzenet-web'),Path('/var/cache/uzenet-web')):
        directory.mkdir(parents=True,exist_ok=True);os.chown(directory,account.pw_uid,group);directory.chmod(0o700)
    BROWSERS.mkdir(parents=True,exist_ok=True)
    for directory in (BROWSERS,*BROWSERS.parents):
        metadata=directory.stat()
        if metadata.st_uid or metadata.st_mode&0o022:raise RuntimeError('Browser runtime ancestor must be root-owned and not group/world writable: '+str(directory))
    run(['python3','-m','venv',server/'.venv'])
    run([server/'.venv/bin/pip','--isolated','install','--index-url','https://pypi.org/simple','-r',server/'requirements.txt'])
    run([node/'npm','install','--omit=dev','--no-audit','--no-fund'],cwd=server,env=environment)
    cli=server/'node_modules/playwright/cli.js'
    if args.install_system_deps:run([node/'node',cli,'install-deps','chromium'],env=environment)
    browser_env=dict(environment,PLAYWRIGHT_BROWSERS_PATH=str(BROWSERS))
    run([node/'node',cli,'install','chromium'],cwd=server,env=browser_env)
    unit=(server/'uzenet-web.service').read_text().replace('Group=nogroup','Group=uzenet')
    unit=unit.replace('/var/cache/uzenet-web/ms-playwright',str(BROWSERS))
    unit=unit.replace('EnvironmentFile=','Environment=PATH='+str(node)+':/usr/local/bin:/usr/bin:/bin\nEnvironmentFile=',1)
    (release/'uzenet-web.service').write_text(unit)
    pairs=[(source/'uzenet-room/uzenet-room-server',Path('/usr/local/bin/uzenet-room-server')),
           (source/'uzenet-identity/uzenet-identity-server',Path('/usr/local/bin/uzenet-identity-server')),
           (source/'uzenet-api/account_store.py',Path('/opt/uzenet/uzenet-api/account_store.py')),
           (source/'uzenet-site/account.js',Path('/opt/uzenet/uzenet-site/account.js')),
           (source/'uzenet-site/admin/admin.js',Path('/opt/uzenet/uzenet-site/admin/admin.js')),
           (release/'uzenet-web.service',Path('/etc/systemd/system/uzenet-web.service'))]
    staged=release/'staged';staged.mkdir()
    for index,(new,target) in enumerate(pairs):
        copy=staged/str(index);shutil.copy2(new,copy)
        copy.chmod(0o755 if index<2 else 0o644)
        state['changes'].append({'target':str(target),'new':str(copy),'before':sha(target) if target.exists() else None})
    save(release,state)
    try:
        runtime_check(release)
    except RuntimeCheckError as exc:
        if not any(word in str(exc).lower() for word in ('sandbox','namespace','operation not permitted','apparmor')):raise
        try:
            install_namespace_profile(release,state)
            runtime_check(release)
        except BaseException:
            restore_namespace_profile(state);raise
    state['phase']='prepared';save(release,state)
    print('Prepared: '+str(release))

def rollback(release,state):
    if state['phase'] not in ('activating','active'):
        restore_namespace_profile(state);state['phase']='rolled-back';save(release,state);return
    subprocess.run(['systemctl','stop','uzenet-web.service'],check=False)
    if state['services']['uzenet-web.service']['enabled']!='enabled':subprocess.run(['systemctl','disable','uzenet-web.service'],check=False)
    for item in state['changes']:
        if 'backup' in item:atomic(item['backup'],item['target'])
        elif item.get('absent'):Path(item['target']).unlink(missing_ok=True)
    link=BROWSER_LINK;old=state.get('browser_link')
    if old:
        if link.is_symlink():link.unlink()
        if old['kind']=='symlink':link.symlink_to(old['target'])
        elif old['kind']=='directory' and Path(old['backup']).exists():os.replace(old['backup'],link)
    run(['systemctl','daemon-reload'])
    restore_namespace_profile(state)
    for unit in UNITS:
        if state['services'][unit]['active']=='active':run(['systemctl','restart',unit])
    state['phase']='rolled-back';save(release,state)

def activate(release,state):
    if state['phase']!='prepared':raise RuntimeError('Release must pass preparation before activation')
    for item in state['changes']:
        target=Path(item['target'])
        if (sha(target) if target.exists() else None)!=item['before']:raise RuntimeError('Production changed after preparation: '+str(target))
    backups=release/'rollback';backups.mkdir(mode=0o700)
    for index,item in enumerate(state['changes']):
        target=Path(item['target'])
        if target.exists():
            backup=backups/str(index);shutil.copy2(target,backup);metadata=target.stat();os.chown(backup,metadata.st_uid,metadata.st_gid)
            item['backup']=str(backup)
        else:item['absent']=True
    link=BROWSER_LINK
    if link.is_symlink():state['browser_link']={'kind':'symlink','target':os.readlink(link)}
    elif link.exists():state['browser_link']={'kind':'directory','backup':str(backups/'previous-browser')}
    else:state['browser_link']={'kind':'absent'}
    state['phase']='activating';save(release,state)
    try:
        for item in state['changes']:atomic(item['new'],item['target'])
        if state['browser_link']['kind']=='directory':os.replace(link,state['browser_link']['backup'])
        temporary=link.with_name('.UzenetBrowser.new');temporary.unlink(missing_ok=True)
        temporary.symlink_to(release/'UzenetBrowser');os.replace(temporary,link)
        run(['systemctl','daemon-reload'])
        for unit in UNITS:run(['systemctl','restart',unit])
        deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            if all(status(unit,'is-active')=='active' for unit in UNITS):break
            time.sleep(1)
        else:raise RuntimeError('An upgraded service is not active')
        deadline=time.monotonic()+30
        while True:
            try:
                with urllib.request.urlopen('http://127.0.0.1:5000/api/health',timeout=5) as response:
                    if response.status==200:break
            except OSError:pass
            if time.monotonic()>=deadline:raise RuntimeError('API health failed')
            time.sleep(.5)
        runtime_check(release)
        run(['systemctl','enable','uzenet-web.service'])
        state['phase']='active';save(release,state);print('Active: '+str(release))
    except BaseException:rollback(release,state);raise

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase',choices=('prepare','activate','rollback'))
    parser.add_argument('--release',required=True,type=Path)
    parser.add_argument('--candidate',type=Path,help='Reviewed production-composed patched source tree')
    parser.add_argument('--project',type=Path,help='Uploaded UzenetBrowser project')
    parser.add_argument('--shared',type=Path,help='Reviewed production overlay directory')
    parser.add_argument('--manifest',type=Path,help='Reviewed production overlay manifest')
    parser.add_argument('--node-version',default='24.24.0')
    parser.add_argument('--install-system-deps',action='store_true')
    args=parser.parse_args()
    if os.geteuid()!=0:parser.error('Run on the target host as root after reviewing candidate changes')
    args.release=args.release.resolve()
    os.umask(0o022)
    for name in ('candidate','project','shared','manifest'):
        if getattr(args,name):setattr(args,name,getattr(args,name).resolve())
    if args.phase=='prepare':prepare(args)
    else:
        state=json.loads((args.release/STATE).read_text())
        (activate if args.phase=='activate' else rollback)(args.release,state)

if __name__=='__main__':main()
