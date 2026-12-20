"""Prepare isolated SDK/browser sources for the reordered-roster fix; no deploy."""
from pathlib import Path
import shutil,tarfile
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024')
fw=r/'source/uzenet-master/custom-firmware'
old=Path('/home/ubuntu/releases/rcf1-lobby-20261024/source/uzenet-master/custom-firmware/upstream')
for name in ('esp-at','esp-at-1m'):
 source=old/name;target=fw/'upstream'/name
 def ignore(path,names):return {'build','__pycache__'} if Path(path)==source else {'__pycache__'}
 if not target.exists():shutil.copytree(source,target,ignore=ignore)
web=r/'web-build';web.mkdir(exist_ok=True)
if not (web/'cuzebox-ex/Makefile').exists():
 with tarfile.open('/opt/uzenet/uzenet-site/try/source.tar.gz') as tar:tar.extractall(web,filter='data')
shutil.copy2(fw/'src/un_endpoint.c',web/'cuzebox-ex/browser_firmware/src/un_endpoint.c')
print('Prepared isolated 2 MB/1 MB ESP SDKs and current browser sources; production untouched')
