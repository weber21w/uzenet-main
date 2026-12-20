"""Two native AVR emulators and an isolated Room server, including a paused peer."""
import hashlib, json, os, socket, struct, subprocess, sys, time
from pathlib import Path

R=Path(__file__).resolve().parents[1]
U=Path(os.environ.get('UZEBOX_ROOT',str(R.parents[2]/'uzebox-master')))
F=R.parents[1]/'custom-firmware'
D=R/'default/network-test';D.mkdir(exist_ok=True)
sys.path.insert(0,str(U/'demos/SFA2/tools'))
from emulator_api import Api
EMU=Path(os.environ.get('CUZEBOX',str(R.parent/'WolfenduinoEX/build/uzenet-v4-emulator/cuzebox')))
PROFILES=Path(os.environ['BA_UZENET_PROFILES'])
S={v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(R/'default/BlockAttackNet.elf')],text=True).splitlines() if len(v:=line.split())==3}
fields=['offsetof(BA_Network,phase)','offsetof(BA_Async,role)','offsetof(BA_Async,failed)',
        'offsetof(BA_Async,captured)','offsetof(BA_Async,played)','offsetof(BA_Async,ticks)',
        'offsetof(BA_Versus,p2)','offsetof(BA_Game,cursor_x)','offsetof(BA_Game,cursor_y)',
        'offsetof(BA_Game,next_garbage_number)','offsetof(BA_Async,done)','offsetof(BA_Game,game_over)']
(D/'async-layout.c').write_text('#include <stddef.h>\n#include "ba_network.c"\nconst unsigned short offsets[]={'+','.join(fields)+'};\n')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=3','-DMAX_SPRITES=0','-DF_CPU=28636360UL','-fdata-sections',
    '-I'+str(R),'-I'+str(U/'kernel'),'-I'+str(F/'client'),'-I'+str(F/'include'),'-c',str(D/'async-layout.c'),'-o',str(D/'async-layout.o')],check=True)
subprocess.run(['avr-objcopy','-O','binary','-j','.rodata.offsets',str(D/'async-layout.o'),str(D/'async-layout.bin')],check=True)
L=dict(zip(['phase','role','failed','captured','played','ticks','p2','x','y','garbage','done','game_over'],struct.unpack('<'+'H'*len(fields),(D/'async-layout.bin').read_bytes())))
apis=[];procs=[];logs=[]
report={'passed':False,'sha256':hashlib.sha256((R/'default/BlockAttackNet.uze').read_bytes()).hexdigest()}
def rd(i,name,n=1,off=0):return int.from_bytes(apis[i].memory('SRAM',S[name]+off,n),'little')
def status():return [dict(phase=rd(i,'net',off=L['phase']),role=rd(i,'ba_netplay',off=L['role']),failed=rd(i,'ba_netplay',off=L['failed']),captured=rd(i,'ba_netplay',2,L['captured']),played=rd(i,'ba_netplay',2,L['played']),frontend=rd(i,'ba_frontend_state'),error=rd(i,'ba_title_status'),done=rd(i,'ba_netplay',off=L['done'])) for i in range(2)]
def frames(n):
    for a in apis:a.command('RUN_FRAMES '+str(n))
    for a in apis:a.wait()
def check():
    for s in status():assert s['phase']==5 and not s['failed'] and s['frontend']==1,s

def press(mask):
    for a in apis:a.command(f'SET_INPUT 0 {mask} 4')
    frames(8)
    for a in apis:a.command('CLEAR_INPUT 0')
    frames(4)
def board(i):return L['p2'] if rd(i,'ba_netplay',off=L['role'])==2 else 0
try:
    for i in range(2):
        d=D/str(i);d.mkdir(exist_ok=True)
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        config=f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=0\nFrameRateLimiter=1\nAudioMasterVolume=0\nSerialRoute=1\nEspEmulationModel=1\nBaud="115200"\nWifiMode="1"\nWifiName="UzenetTest"\nWifiPass="test"\n'
        config+=(PROFILES/f'player-{i+1}'/'config.cfg').read_text()
        (d/'config.cfg').write_text(config)
        log=(d/'emulator.log').open('w');logs.append(log)
        procs.append(subprocess.Popen([str(EMU),'--config',str(d/'config.cfg'),str(R/'default/BlockAttackNet.uze')],cwd=d,stdout=log,stderr=log,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'}))
        for _ in range(100):
            try:a=Api(port);break
            except OSError:assert procs[-1].poll() is None;time.sleep(.1)
        else:raise RuntimeError('Emulator startup')
        apis.append(a);a.command('LOAD_ROM WAIT '+str(R/'default/BlockAttackNet.uze'))
        a.command('RUN_TO '+str(S['main']//2));a.wait()
        end=S['__bss_end']&4095;sp=a.command('READ_REGS')['sp']
        a.command(f'WRITE_MEM SRAM {end} '+' '.join(['165']*(sp-end+1)))
        a.command('SERIAL_SET ESP_MODEL 1');a.command('SERIAL_SET AT_FIRMWARE 2');a.command('SERIAL_SET ROUTE 1')
    frames(90)
    for a in apis:a.command("SERIAL_SET ESP_MODEL 1");a.command("SERIAL_SET ROUTE 1")
    press(32);press(8)
    for _ in range(15):
        frames(60);print('Connect',status(),flush=True)
        if any(s['error']==3 for s in status()):
            print([a.command('SERIAL_STATUS') for a in apis],flush=True);break
        if all(s['phase']==5 for s in status()):break
    check();assert {s['role'] for s in status()}=={1,2}
    frames(240);check()
    report['latency_fields']=[]
    for i in range(2):
        for _ in range(2):
            x=rd(i,'ba_vs',off=board(i)+L['x']);key=128 if x<3 else 64
            apis[i].command(f'SET_INPUT 0 {key} 20')
            for elapsed in range(1,13):
                frames(1);check()
                if rd(i,'ba_vs',off=board(i)+L['x'])!=x:break
            else:raise AssertionError('No local cursor response')
            report['latency_fields'].append(elapsed)
            assert elapsed<=3,('Delayed local input',elapsed)
            apis[i].command('CLEAR_INPUT 0');frames(8)
    before=status()[0]['captured'];x=rd(0,'ba_vs',off=board(0)+L['x'])
    apis[0].command(f'SET_INPUT 0 {128 if x<3 else 64} 30')
    apis[0].frames(30)
    after=status()[0]['captured']
    assert after-before>=20,('Local simulation waited for paused peer',before,after,status())
    assert rd(0,'ba_vs',off=board(0)+L['x'])!=x
    report['paused_peer_fields']=30;report['local_steps_while_peer_paused']=after-before
    apis[0].command('CLEAR_INPUT 0');frames(180);check()
    for batch in range(0 if os.environ.get('BA_QUICK') else 8):
        for i,a in enumerate(apis):a.command(f'SET_INPUT 0 {256|(64 if (batch+i)%2 else 128)} 20')
        frames(90);check();print('Play',status(),flush=True)
    report['final']=status()
    report['serial']=[a.command('SERIAL_STATUS') for a in apis]
    for i,a in enumerate(apis):
        a.screenshot(D/f'player-{i}.png')
    report['stack_untouched']=[]
    for i,a in enumerate(apis):
        data=a.memory('SRAM',S['__bss_end'],4096-(S['__bss_end']&4095))
        count=0
        for b in data:
            if b!=165:break
            count+=1
        report['stack_untouched'].append(count)
    assert min(report['stack_untouched'])>128,report['stack_untouched']
    print('Latency and pause',report['latency_fields'],report['local_steps_while_peer_paused'],flush=True)
    # Both can cancel and enter another match without reloading the cartridge.
    press(12)
    frames(30)
    assert all(rd(i,'ba_frontend_state')==0 for i in range(2)),status()
    frames(120)
    press(8)
    for _ in range(15):
        frames(60)
        print('Rematch', status(), flush=True)
        if any(s['error']==3 for s in status()):break
        if all(s['phase']==5 for s in status()):break
    check();frames(180);check();report['rematch']=status()
    report['passed']=True
    (D/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='serial'}),flush=True)
except BaseException:
    (D/'failed-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    raise
finally:
    for a in apis:a.close()
    for p in procs:
        p.terminate()
        try:p.wait(timeout=10)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for log in logs:log.close()
