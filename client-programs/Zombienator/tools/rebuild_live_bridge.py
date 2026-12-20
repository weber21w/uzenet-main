from pathlib import Path
import subprocess,hashlib,json,os,shutil
r=Path('/home/ubuntu/releases/zombienator-live-20261025');b=r/'uzenet-browser';live=Path('/opt/uzenet/uzenet-browser')
sources=['../custom-firmware/src/un_'+n+'.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I../custom-firmware/include','endpoint.c',*sources,'-lcrypto','-o','endpoint.so'],cwd=b,check=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=json.loads((r/'manifest.json').read_text())
for n in ('endpoint.so','packet-frontend'):
 p=live/n;assert sha(p)==m['candidates'][str(p)]['sha256']
 tmp=p.with_name(n+'.live-new');shutil.copyfile(b/n,tmp);st=p.stat();os.chown(tmp,st.st_uid,st.st_gid);os.chmod(tmp,st.st_mode);os.replace(tmp,p)
 m['candidates'][str(p)]['sha256']=sha(p)
(r/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
subprocess.run(['systemctl','restart','uzenet-browser'],check=True)
for n in ('uzenet-browser','uzenet-packets'):subprocess.run(['systemctl','is-active','--quiet',n],check=True)
(r/'bridge-rebuilt.json').write_text(json.dumps({n:sha(live/n) for n in ('endpoint.so','packet-frontend')},indent=2)+'\n')
print('Rebuilt native gateway and UART endpoint, services healthy')
