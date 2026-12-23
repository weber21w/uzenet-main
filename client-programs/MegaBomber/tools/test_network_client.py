"""Run MegaBomber policy tests and, optionally, actual firmware contract tests.
Run in WSL. All outputs stay in this project's build directory.
"""
from pathlib import Path
import argparse, subprocess
R=Path(__file__).resolve().parents[1]
out=R/'build/network-test'
out.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser()
p.add_argument('--firmware',type=Path)
a=p.parse_args()
def run(*cmd): subprocess.run(list(map(str,cmd)),cwd=R,check=True,timeout=90)
common=['cc','-std=c99','-Wall','-Wextra','-Werror','-O1','-g',
        '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Inetwork/v4']
for edition in ('midi','ex','distributed','pipeline','pipeline-midi'):
    exe=out/('test-client-'+edition)
    defines=['-DMEGABOMBER_ADPCM=1'] if edition not in ('midi','pipeline-midi') else []
    if edition in ('distributed','pipeline','pipeline-midi'):defines+=['-DMB_NET_DISTRIBUTED=1']
    if edition in ('pipeline','pipeline-midi'):defines+=['-DMB_NET_PIPELINE=1']
    run(*common,*defines,'tools/test_network_client.c','network/v4/un_minimal.c',
        'network/v4/un_wire.c','-o',exe)
    for seat in range(4):
        run(exe,str(seat));run(exe,str(seat),'results');run(exe,str(seat),'menu')
    for count in range(1,4):
        for seat in range(count):run(exe,str(seat),'humans'+str(count))
    for seat in (2,3):run(exe,str(seat),'menu-host2')
    if edition in ('pipeline','pipeline-midi'):run(exe,'0','hash-mismatch')
    run(exe,'0','command');run(exe,'0','fail')
    run(exe,'0','fallback-err');run(exe,'0','fallback-timeout')
    run(exe,'0','low-ack-retry');run(exe,'0','no-status');run(exe,'0','warm-reuse')
    run(exe,'0','missing-name')
    for bad in range(1,6):run(exe,'0','bad'+str(bad))
if a.firmware:
    f=a.firmware.resolve()
    run(*common,'-I'+str(f/'include'),f/'src/un_round.c',f/'tests/test_round.c',
        '-o',out/'test-round')
    run(out/'test-round')
    backend=[f/'src'/('un_'+n+'.c') for n in
             ('endpoint','services','game','client','direct','relay','pace','oob')]
    for name in ('minimal','endpoint','minimal_protocol','services'):
        sources=['network/v4/un_wire.c']
        if name not in ('endpoint','services'):sources+=['network/v4/un_minimal.c']
        if name!='minimal':sources+=backend+[f/'tests/relay_crypto.c']
        if name=='minimal_protocol':sources+=[f/'src/un_session.c']
        exe=out/('test-'+name)
        run(*common,'-I'+str(f/'include'),*sources,f/'tests'/('test_'+name+'.c'),'-lcrypto','-o',exe)
        run(exe)
run('python3','tools/test_midi_mixer_timing.py')
run('python3','tools/test_adpcm4_seek_timing.py')
