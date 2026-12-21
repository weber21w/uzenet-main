"""Guarded atomic update of the browser's manual ROM picker."""
import hashlib,json,os,stat,sys,tempfile
from pathlib import Path
stage=Path(sys.argv[1]);target=Path('/opt/uzenet/uzenet-site/try/index.html')
before=(stage/'index-before.html').read_bytes();after=(stage/'index.html').read_bytes()
test=json.loads((stage/'manual-staged.json').read_text())
assert test['passed'] and test['title_input_verified'] and 'WORLD.DAT' in test['files']
assert b'Module.installBundledFiles(b,"/user/roms")' in after
current=target.read_bytes()
if current==after:print(json.dumps({'unchanged':True}));sys.exit(0)
assert current==before,'Live page changed; review required'
if '--publish' not in sys.argv:print(json.dumps({'ready':True,'sha256':hashlib.sha256(after).hexdigest()}));sys.exit(0)
backup=stage/'index-remote-before.html';assert not backup.exists()
backup.write_bytes(current);backup.chmod(0o600)
info=target.stat()
with tempfile.NamedTemporaryFile(dir=target.parent,prefix='.index-la-',delete=False) as f:
    f.write(after);f.flush();os.fsync(f.fileno());name=f.name
os.chmod(name,stat.S_IMODE(info.st_mode));os.chown(name,info.st_uid,info.st_gid);os.replace(name,target)
print(json.dumps({'published':True,'sha256':hashlib.sha256(target.read_bytes()).hexdigest()}))
