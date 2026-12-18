#!/usr/bin/env python3
"""Publish only the authorized Spy preview files and its two download cards."""
import argparse
from datetime import datetime,timezone
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from prepare_preview import ROOT,WORK,RELEASE,NAME

SSH=['ssh','-o','BatchMode=yes','-o','ConnectTimeout=10','uzenet-maintenance']
MARKER=' <main class="narrow wide">\n'


def digest(path):return sha256(path.read_bytes()).hexdigest()


def snapshot():
    script='''import json,hashlib
from pathlib import Path
s=Path('/opt/uzenet/uzenet-site');out={}
for label,p in [('roms',s/'roms.html'),('downloads-index',s/'downloads/index.html')]:
 b=p.read_bytes();out[label]={'sha256':hashlib.sha256(b).hexdigest(),'text':b.decode()}
print(json.dumps(out))
'''
    response=subprocess.run([*SSH,'python3 -'],input=script,text=True,capture_output=True,check=True)
    pages=json.loads(response.stdout);card=(WORK/'preview-card.html').read_text()
    for label,item in pages.items():
        before=item['text'];assert before.count(MARKER)==1
        assert 'id="spy-vs-spy-preview"' not in before
        after=before.replace(MARKER,MARKER+card,1)
        assert after.replace(card,'',1)==before
        (WORK/(label+'.before.html')).write_text(before)
        (WORK/(label+'.after.html')).write_text(after)
    (WORK/'site-before.json').write_text(json.dumps({k:v['sha256'] for k,v in pages.items()},indent=2)+'\n')
    print('Prepared both download-card insertions; all existing entries preserved')


def publish():
    assert not (WORK/'deployment.json').exists(),'Deployment receipt already exists; verify existing publication'
    prepared=json.loads((WORK/'prepared.json').read_text())
    assert prepared['prepared'] and prepared['name']==NAME and prepared['preview_only']
    expected=prepared['files']
    assert set(expected)=={'SpyVsSpy.uze','README.txt','validation.json','source.zip','index.html','SHA256SUMS.txt'}
    for name,h in expected.items():assert digest(RELEASE/name)==h,name
    assert digest(WORK/'preview-card.html')==prepared['card_sha256']
    card=(WORK/'preview-card.html').read_text()
    before=json.loads((WORK/'site-before.json').read_text())
    for label,h in before.items():
        assert digest(WORK/(label+'.before.html'))==h
        assert (WORK/(label+'.after.html')).read_text()==(WORK/(label+'.before.html')).read_text().replace(MARKER,MARKER+card,1)
    stage='/tmp/'+NAME+'-'+expected['SpyVsSpy.uze'][:12]
    subprocess.run([*SSH,'mkdir -p '+stage],check=True)
    subprocess.run(['scp','-o','BatchMode=yes','-o','ConnectTimeout=10',
        *[str(RELEASE/n) for n in sorted(expected)],str(WORK/'preview-card.html'),
        'uzenet-maintenance:'+stage+'/'],check=True)
    config=dict(stage=stage,name=NAME,expected=expected,before=before,
                card_sha256=prepared['card_sha256'],marker=MARKER)
    script='CONFIG='+repr(config)+'''\nimport hashlib,json,os,shutil
from pathlib import Path
c=CONFIG;s=Path('/opt/uzenet/uzenet-site');stage=Path(c['stage']);target=s/'downloads'/c['name']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert not target.exists(),'Preview directory already exists; inspect before retry'
for n,h in c['expected'].items():assert sha(stage/n)==h,n
card=(stage/'preview-card.html').read_bytes().decode();assert sha(stage/'preview-card.html')==c['card_sha256']
plans=[]
for label,p in [('roms',s/'roms.html'),('downloads-index',s/'downloads/index.html')]:
 assert sha(p)==c['before'][label],'Concurrent download index change'
 before=p.read_bytes().decode();assert 'id="spy-vs-spy-preview"' not in before
 assert before.count(c['marker'])==1
 after=before.replace(c['marker'],c['marker']+card,1);assert after.replace(card,'',1)==before
 plans.append((label,p,before,after,sha(p)))
backup=Path('/var/backups/uzenet')/c['name'];assert not backup.exists();backup.mkdir(parents=True)
for label,p,before,after,h in plans:(backup/(label+'.html')).write_bytes(before.encode())
pending=s/'downloads'/('.'+c['name']+'.pending');assert not pending.exists();pending.mkdir(mode=0o755)
for n,h in c['expected'].items():
 shutil.copyfile(stage/n,pending/n);os.chmod(pending/n,0o644);assert sha(pending/n)==h,n
for label,p,before,after,h in plans:assert sha(p)==h,'Index changed during staging'
os.replace(pending,target);receipts=[]
for label,p,before,after,h in plans:
 assert sha(p)==h,'Index changed after preview staging'
 tmp=p.with_name(p.name+'.spy-preview.tmp');assert not tmp.exists()
 tmp.write_bytes(after.encode());os.chmod(tmp,0o644);assert sha(p)==h
 os.replace(tmp,p);assert p.read_bytes().decode()==after
 receipts.append({'path':str(p),'before_sha256':h,'after_sha256':sha(p)})
result={'published':True,'preview_only':True,'remote_directory':str(target),'backup_directory':str(backup),'files':c['expected'],'indexes':receipts,'official_catalog_changed':False,'services_changed':False}
(backup/'deployment.json').write_text(json.dumps(result,indent=2)+'\\n');print(json.dumps(result))
'''
    (WORK/'remote-publish.py').write_text(script)
    response=subprocess.run([*SSH,'sudo -n python3 -'],input=script,text=True,capture_output=True,check=True)
    result=json.loads(response.stdout);assert result['published'] and result['files']==expected
    result.update(public_url=prepared['public_url'],authorized_by_user=True,
                  published_at_utc=datetime.now(timezone.utc).isoformat())
    (WORK/'deployment.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Published '+result['public_url'])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--publish',action='store_true')
    args=parser.parse_args();publish() if args.publish else snapshot()
