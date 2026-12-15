"""Create the game's private kernel snapshot once, without modifying upstream."""
from pathlib import Path
import hashlib,json,shutil
root=Path(__file__).resolve().parents[1]
source=(root/'../../../uzebox-master/kernel').resolve()
target=root/'kernel'
assert source.is_dir() and not target.exists(), 'Private kernel already exists; do not overwrite local changes'
files={p.relative_to(source).as_posix():{'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'bytes':p.stat().st_size} for p in source.rglob('*') if p.is_file()}
shutil.copytree(source,target)
for name,entry in files.items():
 assert hashlib.sha256((target/name).read_bytes()).hexdigest()==entry['sha256'],name
 assert hashlib.sha256((source/name).read_bytes()).hexdigest()==entry['sha256'],name
(target/'UPSTREAM_MANIFEST.json').write_text(json.dumps({'origin':'C:/uzebox-master/kernel','files':files},indent=2)+'\n')
print(f'Copied and verified {len(files)} files ({sum(e["bytes"] for e in files.values())} bytes) to {target}')
