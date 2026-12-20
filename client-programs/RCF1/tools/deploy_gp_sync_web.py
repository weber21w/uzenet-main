"""Publish checked browser assets and application-only module bundles."""
from pathlib import Path
import hashlib,json,os,shutil,zipfile
r=Path('/home/ubuntu/releases/rcf1-gp-sync-20261024');live=Path('/opt/uzenet/uzenet-site/try')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
checks=json.loads((r/'verification.json').read_text());assert checks['passed'] and checks['live_browser'] and checks['firmware_checks']
manifest=json.loads((r/'web-manifest.json').read_text())
for n,digest in manifest['previous'].items():assert sha(live/n)==digest,(n,'production changed')
for n,digest in manifest['candidate'].items():assert sha(r/'web'/n)==digest,(n,'candidate changed')
backup=r/'deployment-backup';backup.mkdir()
for n in manifest['previous']:shutil.copy2(live/n,backup/n)
downloads=r/'downloads';downloads.mkdir(exist_ok=True)
for profile in ('uzebox-pa7','uzebox-1m'):
 folder=r/'source/uzenet-master/custom-firmware/build/dist'/profile
 assert (folder/'README.md').exists() or (folder/'README.txt').exists()
 with zipfile.ZipFile(downloads/(profile+'-rcf1-gp-sync.zip'),'w',zipfile.ZIP_DEFLATED) as z:
  for p in folder.iterdir():
   if p.is_file():z.write(p,profile+'/'+p.name)
shutil.copyfile(r/'rcf1-build12-source.tar.gz',downloads/'rcf1-build12-source.tar.gz')
(downloads/'rcf1-gp-sync-README.txt').write_text('RCF1 build 12 and shared snapshot packet ordering fix\n\nThe browser embeds the updated module. Physical modules need the application-only\nZIP matching their existing 2 MB dual-OTA (uzebox-pa7) or 1 MB single-slot\n(uzebox-1m) layout. Preserve settings and credentials; follow the included README.\nNo devices were flashed. Physical hardware remains untested. UART stays 57600.\n')
(downloads/'rcf1-gp-sync-SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(downloads.iterdir()) if p.is_file()))
public=Path('/opt/uzenet/uzenet-site/downloads/rcf1-lobby-1')
for p in downloads.iterdir():
 target=public/p.name;assert not target.exists(),target
 shutil.copyfile(p,target);target.chmod(0o644)
try:
 for n in manifest['candidate']:
  target=live/n;stat=target.stat();temp=live/(n+'.gp-sync-new')
  shutil.copyfile(r/'web'/n,temp);temp.chmod(stat.st_mode&0o777);os.chown(temp,stat.st_uid,stat.st_gid);temp.replace(target)
except BaseException:
 for n in manifest['previous']:shutil.copy2(backup/n,live/n)
 raise
(r/'web-deployed.json').write_text(json.dumps(manifest['candidate'],indent=2)+'\n')
print('Published browser and both module bundles; no device flashing or service restart.')
