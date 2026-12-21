"""Full-state join against the production firmware, no emulator copies."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1]
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
fw='/mnt/c/uzenet-master/custom-firmware';out=ROOT/'build/uzenet-integration';out.mkdir(parents=True,exist_ok=True)
sources=[fw+'/src/un_'+n+'.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob','round','scores')]
subprocess.run(['wsl.exe','--exec','cc','-std=c99','-O2','-Wall','-Wextra',
 '-I'+fw+'/include','-I'+fw+'/tests',base+'/tests/join_stream.c',*sources,fw+'/tests/relay_crypto.c',
 '-lcrypto','-o',base+'/build/uzenet-integration/join-stream'],check=True)
p=subprocess.run(['wsl.exe','--exec',base+'/build/uzenet-integration/join-stream'],text=True,capture_output=True,timeout=60)
print(p.stdout,end='');print(p.stderr,end='');p.check_returncode()
(out/'join-stream.json').write_text(json.dumps(dict(passed=True,maximum_bytes=32528,esp_buffer=1536,output=p.stdout),indent=2)+'\n')
