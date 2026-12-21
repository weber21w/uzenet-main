"""Deploy the reviewed ready-lobby browser/Room candidates with hash guards."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,sys
r=Path(__file__).resolve().parent;m=json.loads((r/'web-manifest.json').read_text());backup=r/'web-backup'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def replace(src,dst):
    temp=dst.with_name(dst.name+'.mb-ready-new');shutil.copy2(src,temp)
    st=dst.stat();os.chown(temp,st.st_uid,st.st_gid);temp.chmod(st.st_mode);os.replace(temp,dst)
def services():
    subprocess.run(['systemctl','restart','uzenet-room','uzenet-browser'],check=True,timeout=180)
    subprocess.run(['systemctl','is-active','uzenet-room','uzenet-browser'],check=True,timeout=20)
targets=list(m['candidates'])
if '--rollback' in sys.argv:
    for i,n in enumerate(targets):replace(backup/str(i),Path(n))
    services();raise SystemExit('Rolled back ready-lobby browser/Room update')
assert not backup.exists() or '--retry' in sys.argv,'Inspect the existing deployment before retrying'
for n,c in m['candidates'].items():
    assert sha(Path(n))==m['previous'][n], 'Live file changed: '+n
    assert sha(Path(c['file']))==c['sha256'], 'Candidate changed: '+n
if not backup.exists():
    backup.mkdir(mode=0o700)
    for i,n in enumerate(targets):shutil.copy2(n,backup/str(i))
else:
    for i,n in enumerate(targets):assert sha(backup/str(i))==m['previous'][n]
try:
    for n,c in m['candidates'].items():replace(Path(c['file']),Path(n))
    services()
    subprocess.run(['curl','--fail','--silent','--output','/dev/null','https://uzenet.us/try/build.json'],check=True,timeout=30)
except BaseException:
    for i,n in enumerate(targets):replace(backup/str(i),Path(n))
    services();raise
(r/'web-deployment.json').write_text(json.dumps({n:sha(Path(n)) for n in targets},indent=2)+'\n')
print('Ready-lobby browser/Room update deployed.')
