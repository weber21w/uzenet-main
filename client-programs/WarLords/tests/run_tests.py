#!/usr/bin/env python3
"""Production core, ownership protocol, adapter and custom-firmware regressions."""
from pathlib import Path
import argparse,json,os,re,subprocess
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--firmware',type=Path,default=root/'vendor/uzenet/custom-firmware');a=p.parse_args()
fw=a.firmware.resolve();boot=fw.parent/'uzenet-uzebox-client';out=root/'default/tests';out.mkdir(exist_ok=True)
common=['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Wno-misleading-indentation','-Wno-unused-function','-Wno-array-parameter','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-I'+str(root/'tests/include'),'-I'+str(fw/'client'),'-I'+str(fw/'include')]
env=dict(os.environ);env.setdefault('ASAN_OPTIONS','detect_leaks=0')
def run(name,sources,flags=()):
 exe=out/name
 subprocess.run([*common,*flags,*sources,'-o',exe],check=True)
 result=subprocess.run([exe],env=env,capture_output=True,text=True)
 (out/f'{name}.log').write_text(result.stdout+result.stderr)
 print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
 return result.stdout
for name,extra in [('game',[root/'Assets.c']),('classic',[root/'Assets.c',root/'Flight.c']),('controls',[root/'Controls.c']),('flight',[root/'Game.c',root/'Assets.c',root/'Flight.c']),('authority',[root/n for n in ('Game.c','Assets.c','Flight.c','Controls.c','tests/support.c')]),('network',[root/'tests/support.c',root/'Controls.c',fw/'client/un_minimal.c',fw/'src/un_wire.c'])]:
 text=run(name,[root/f'tests/test_{name}.c',*extra],['-DWL_HOST_TEST',*(['-DWL_WITH_NETWORK'] if name=='authority' else [])])
 if name in ('game','classic'):
  matches=[dict(seed=int(s),ticks=int(t),alive=int(a),winner=int(w)) for s,t,a,w in re.findall(r'CPU seed (\d+): (\d+) ticks, (\d+) alive, winner (\d+)',text)]
  (out/('cpu-reference-neo.json' if name=='game' else 'cpu-reference-classic.json')).write_text(json.dumps(matches,indent=2)+'\n')
backend=[fw/f'src/un_{n}.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob','scores')]
run('transport',[root/'tests/test_transport.c',root/'tests/support.c',root/'Controls.c',fw/'client/un_minimal.c',*backend,fw/'tests/relay_crypto.c','-lcrypto'],['-DWL_HOST_TEST'])
for name in ('endpoint','minimal_protocol'):
 run(name,[*backend,fw/'tests/relay_crypto.c',fw/f'tests/test_{name}.c',*([fw/'client/un_minimal.c',fw/'src/un_session.c'] if name=='minimal_protocol' else []),'-lcrypto'])
for name in ('boot_client','boot_cancel'):
 run(name,[boot/'uzenet_boot_client.c',boot/f'tests/test_{name}.c'],['-D_GNU_SOURCE','-I'+str(boot)])
(out/'host-results.json').write_text(json.dumps({'passed':True,'suites':['game','classic','controls','flight','authority','network','transport','endpoint','minimal_protocol','boot_client','boot_cancel'],'sanitizers':['address','undefined-behavior']},indent=2)+'\n')
