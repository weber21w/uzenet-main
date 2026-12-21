"""Game policy against the actual local Uzenet ESP endpoint, via WSL."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1]
base='/mnt/'+ROOT.drive[0].lower()+str(ROOT)[2:].replace('\\','/')
fw='/mnt/c/uzenet-master/custom-firmware';out=ROOT/'build/uzenet';out.mkdir(parents=True,exist_ok=True)
sources=[fw+'/src/un_'+n+'.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
command=['wsl.exe','--exec','cc','-std=c99','-O2','-Wall','-Wextra','-Werror',
 '-I'+base+'/network','-I'+fw+'/include','-I'+fw+'/client',
 base+'/network/confirmed.c',base+'/tests/confirmed_endpoint.c',fw+'/client/un_minimal.c',
 *sources,fw+'/tests/relay_crypto.c','-lcrypto','-o',base+'/build/uzenet/confirmed-endpoint']
subprocess.run(command,check=True)
p=subprocess.run(['wsl.exe','--exec',base+'/build/uzenet/confirmed-endpoint'],text=True,capture_output=True,timeout=60)
print(p.stdout,end='');print(p.stderr,end='');p.check_returncode()
(out/'confirmed-endpoint.json').write_text(json.dumps(dict(passed=True,updates=10800,
    actual_endpoint=True,delay_range=[0,8],both_seats=True,room_server=False,
    initial_world_barrier=False,hardware=False,output=p.stdout),indent=2)+'\n')
