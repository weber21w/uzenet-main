"""Install the reviewed baud-dependent browser entry fix; preserve rollback."""
from pathlib import Path
import hashlib,json,os,shutil
r=Path('/home/ubuntu/releases/rcf1-lobby-20261024');live=Path('/opt/uzenet/uzenet-site/try')
old=json.loads((r/'deployment.json').read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
names=('index.html','cuzebox.js','cuzebox.wasm','source.tar.gz','build.json')
for name in names:assert sha(live/name)==old[str(live/name)],'Live browser changed: '+name
backup=r/'browser-entry-backup';backup.mkdir(mode=0o700)
for name in names:shutil.copy2(live/name,backup/name)
try:
 for name in names:
  target=live/name;tmp=target.with_name(name+'.rcf1-new');st=target.stat()
  shutil.copy2(r/'web'/name,tmp);os.chown(tmp,st.st_uid,st.st_gid);tmp.chmod(st.st_mode);tmp.replace(target)
  old[str(target)]=sha(target)
except BaseException:
 for name in names:shutil.copy2(backup/name,live/name)
 raise
(r/'deployment.json').write_text(json.dumps(old,indent=2)+'\n')
print('Browser entry allowance now follows the AVR UART divider.')
