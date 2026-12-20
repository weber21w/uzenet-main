"""Check START confirmation, B navigation and menu layouts in the shipped ROM."""
from pathlib import Path
import hashlib, json, os, socket, subprocess, time
from emulator_api import Api

root=Path(__file__).resolve().parents[1]
out=root/'build/adpcm'
d=out/'menu-controls-preview';d.mkdir(exist_ok=True)
syms={p[-1].split('.lto_priv')[0]:int(p[0],16) for line in (out/'Wolfenduino.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
layout=json.loads((out/'emulator_layout.json').read_text())
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
bundle=d/'WOLFEX.UZE'
if bundle.exists():bundle.unlink()
os.link(root/'default/WOLFEX.UZE',bundle)
(d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=None
if os.name=='nt':
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
log=(d/'emulator.log').open('w');api=None
exe=os.environ.get('CUZEBOX','C:/uzebox-master/demos/SFA2/build/audio-fifo/cuzebox.exe')
proc=subprocess.Popen([exe,str(bundle)],cwd=d,startupinfo=startup,stdout=log,stderr=log)
report=dict(passed=False,rom_sha256=hashlib.sha256((out/'Wolfenduino.bin').read_bytes()).hexdigest())
try:
    for attempt in range(100):
        try:api=Api(port);break
        except OSError:time.sleep(.1)
    assert api
    def rd(name,n=1):return int.from_bytes(api.memory('SRAM',syms[name],n),'little')
    def erd(field,n=1):return int.from_bytes(api.memory('SRAM',syms['engine']+layout[field],n),'little')
    def write(address,data):api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
    def menu(name):
        assert erd('menu',2)==syms[name], (name,erd('menu',2),erd('state'))
        assert not rd('WolfAudio_error') and not rd('WolfSpi_faultCode')
        assert not rd('audio_music_underruns') and not rd('audio_sfx_underruns',2), (name,rd('audio_music_underruns'),rd('audio_sfx_underruns',2))
    def press(button):
        api.command(f'SET_INPUT 0 {button} 8');api.frames(30)
        event=dict(button=button,state=erd('state'),menu=erd('menu',2),music_underruns=rd('audio_music_underruns'),sfx_underruns=rd('audio_sfx_underruns',2))
        report.setdefault('events',[]).append(event)
        print(json.dumps(event),flush=True)
    def select(index):
        api.command(f'RUN_TO {syms["WolfProfile_frame_begin"]//2}');api.wait()
        write(syms['engine']+layout['menu']+2,[index])
        api.frames(20)
        assert api.memory('SRAM',syms['engine']+layout['menu']+2,1)==bytes([index])
    def capture(name):api.screenshot(d/(name+'.png'))
    api.command('LOAD_ROM WAIT '+str(bundle));api.frames(850)
    menu('Menu_Main');capture('main')
    markers=[]
    for phase in (0,8,16,24):
        api.command(f'RUN_TO {syms["WolfProfile_scene_begin"]//2}');api.wait()
        write(syms['engine']+layout['frame'],phase.to_bytes(2,'little'))
        api.command(f'RUN_TO {syms["WolfProfile_scene_end"]//2}');api.wait()
        pixels=api.memory('SRAM',rd('sBuffer',2),1024)
        markers.append([(pixels[x+(y//8)*128]>>(y%8))&1 for y in range(25,30) for x in range(5,9)])
        api.command(f'RUN_TO {syms["WolfProfile_frame_begin"]//2}');api.wait()
    assert set(markers[0])=={0,1} and all(m==markers[0] for m in markers)
    report['steady_arrow_phases']=[0,8,16,24]
    report['marker_pixels_equal']=True
    press(256);menu('Menu_Main') # A cannot confirm.
    press(1);assert erd('state')==0;capture('title')
    press(256);assert erd('state')==0
    press(8);menu('Menu_Main');assert erd('state')==1
    press(8);menu('Menu_GameMode');capture('game-mode')
    press(256);menu('Menu_GameMode')
    press(8)
    menu('Menu_ChooseDifficulty');capture('difficulty')
    select(3);capture('difficulty-hard')
    press(1);menu('Menu_GameMode')
    press(1);menu('Menu_Main')
    for selection,target,name in ((2,'Menu_Help','help'),(3,'Menu_DebugLevel','debug-level')):
        select(selection);press(8);menu(target);capture(name)
        press(256);menu(target)
        press(1);menu('Menu_Main')
    report['main_and_submenus']=True
    # Start a real level, then ensure START on a pause submenu does not also
    # invoke the old unconditional resume action.
    press(8);menu('Menu_GameMode');press(8);menu('Menu_ChooseDifficulty');press(8)
    for _ in range(30):
        api.frames(120)
        if erd('state')==4:break
    assert erd('state')==4
    press(8);menu('Menu_Paused');assert erd('state')==2;capture('pause')
    select(1);press(8);menu('Menu_GameMode');assert erd('state')==2
    press(1);menu('Menu_Paused')
    select(3);press(8);menu('Menu_Help');assert erd('state')==2
    press(1);menu('Menu_Paused');capture('pause-back')
    press(1);assert erd('state')==4
    press(8);menu('Menu_Paused')
    press(8);assert erd('state')==4
    report['pause_confirm_and_back']=True
    # Result screens are reached by normal gameplay; inject only the screen
    # choice here so their buttons can be checked without completing 60 levels.
    for target,name in (('Menu_FloorComplete','floor-complete'),('Menu_GameOver','game-over'),('Menu_YouWin','you-win')):
        api.command(f'RUN_TO {syms["WolfProfile_frame_begin"]//2}');api.wait()
        write(syms['engine']+layout['state'],[1])
        write(syms['engine']+layout['menu'],syms[target].to_bytes(2,'little')+bytes([0,0]))
        api.frames(20);menu(target);capture(name)
        press(256);menu(target)
        press(1);menu('Menu_Main');assert erd('state')==1
    report['results_back']=True
    report['music_underruns']=rd('audio_music_underruns')
    report['sfx_underruns']=rd('audio_sfx_underruns',2)
    report['passed']=True
    print(json.dumps(report,indent=2))
finally:
    (d/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:
        try:api.command('QUIT')
        except Exception:pass
        api.close()
    try:proc.wait(timeout=5)
    except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=5)
    log.close()
