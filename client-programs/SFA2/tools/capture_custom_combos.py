"""Compact original-ROM Custom Combo activation and idle-expiry controls."""
import argparse,itertools,json,os,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/custom-combo';O.mkdir(exist_ok=True)
ap=argparse.ArgumentParser(description=__doc__)
mode=ap.add_mutually_exclusive_group()
mode.add_argument('--probe',action='store_true');mode.add_argument('--contracts',action='store_true');mode.add_argument('--combat',action='store_true');args=ap.parse_args()
inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
exe=O/('capture-combat.exe' if args.combat else 'capture-contract.exe' if args.contracts else 'capture.exe');subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],
    'tools/capture_custom_combo.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o',str(exe)],cwd=R,check=True)
P=[2,512,1024];K=[1,256,2048]
if args.combat:
    folder=O/'combat-meter-144';folder.mkdir(exist_ok=True);stream=[];cases=[]
    for name in ('jab-hit','jab-block','receive-hit','receive-hit-control','heavy-cancels','heavy-control','fireball','fireball-control'):
        values=[0]*600
        if not name.endswith('-control'):
            for t in range(126,130):values[t]=515
        if name.startswith('jab'):
            for t in range(180,260,4):values[t]|=2
        if name=='jab-block':
            for t in range(170,330):values[t]|=128<<16
        if name.startswith('receive-hit'):
            for t in range(180,184):values[t]|=1024<<16
        if name.startswith('heavy'):
            for t in range(180,260,4):values[t]|=1024 if t%8==4 else 2048
        if name.startswith('fireball'):
            for t in range(180,183):values[t]|=32
            for t in range(183,186):values[t]|=32|128
            for t in range(186,190):values[t]|=128|(2 if t==186 else 0)
        cases.append(dict(name=name,first_field=len(stream)));stream.extend(values)
    (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
    (folder/'plan.json').write_text(json.dumps(dict(fighter='Ryu',original_id=0,victim='Ken',meter=144,gap=64,period=600,cases=cases),indent=2)+'\n')
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),str(folder/'inputs.txt'),'600','144','64','0'],cwd=R,check=True)
    print('captured combat',len(cases),'cases',flush=True)
    raise SystemExit
button_sets=[dict(name='PPK',buttons=P[0]|P[1]|K[0]),dict(name='KKP',buttons=K[0]|K[1]|P[0])]
if args.contracts:
    for meter in (48,72,96,144):
        folder=O/f'contract-meter-{meter}';folder.mkdir(exist_ok=True);stream=[];cases=[]
        for name in ('idle-PPK','idle-KKP','crouch','air','walk','stagger-1','stagger-2','held-one','jab-cancels','jab-control'):
            values=[0]*600
            if name!='jab-control':
                for t in range(126,130):values[t]=515 if name!='idle-KKP' else 259
            if name=='crouch':
                for t in range(110,150):values[t]|=32
            if name=='air':
                for t in range(110,114):values[t]|=16
            if name=='walk':
                for t in range(110,150):values[t]|=128
            if name.startswith('stagger'):
                separation=int(name[-1])
                for t in range(126-2*separation,130):values[t]|=2
                for t in range(126-separation,130):values[t]|=512
            if name=='held-one':
                for t in range(112,130):values[t]|=2
            if name in ('jab-cancels','jab-control'):
                for t in range(180,250,4):values[t]|=2
            cases.append(dict(name=name,first_field=len(stream)));stream.extend(values)
        (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
        (folder/'plan.json').write_text(json.dumps(dict(fighter='Ryu',original_id=0,victim='Ken',meter=meter,gap=180,period=600,cases=cases),indent=2)+'\n')
        subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),str(folder/'inputs.txt'),'600',str(meter),'180','0'],cwd=R,check=True,env=dict(os.environ,SFA2_CUSTOM_CODE='1'))
        print('captured contracts meter',meter,'cases',len(cases),flush=True)
    raise SystemExit
if not args.probe:
    button_sets=[dict(name=name,buttons=sum(pair)|single) for name,a,b in [('PPK',P,K),('KKP',K,P)] for pair in itertools.combinations(a,2) for single in b]
    button_sets += [dict(name='PPP-control',buttons=sum(P)),dict(name='KKK-control',buttons=sum(K)),dict(name='PK-control',buttons=P[0]|K[0])]
for meter in ([144] if args.probe else [47,48,72,96,144]):
    folder=O/f'ryu-meter-{meter}';folder.mkdir(exist_ok=True);stream=[];cases=[]
    for c in button_sets:
        first=len(stream)
        stream.extend(c['buttons'] if 126<=t<130 else 0 for t in range(600))
        cases.append(dict(**c,first_field=first))
    (folder/'inputs.txt').write_text(' '.join(map(str,stream)))
    (folder/'plan.json').write_text(json.dumps(dict(fighter='Ryu',original_id=0,victim='Ken',meter=meter,gap=180,period=600,cases=cases),indent=2)+'\n')
    subprocess.run([str(exe),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),str(folder/'inputs.txt'),'600',str(meter),'180','0'],cwd=R,check=True)
    print('captured meter',meter,'cases',len(cases),flush=True)
