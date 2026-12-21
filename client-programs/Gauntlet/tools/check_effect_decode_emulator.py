"""Compare real audio ticks, including flash/SPI effects and mixer outputs."""
import json,os,shutil,socket,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/effect-decode'/label;folder.mkdir(exist_ok=True)
    for p in OUT.glob('*.DAT'):
        dest=folder/p.name
        if dest.exists() and not os.path.samefile(p,dest):dest.unlink()
        if not dest.exists():os.link(p,dest)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[]
    outputs=('ApuPulse1Amp','ApuPulse1DutyLimit','ApuPulse1StepLo','ApuPulse1StepHi',
        'ApuPulse2Amp','ApuPulse2DutyLimit','ApuPulse2StepLo','ApuPulse2StepHi',
        'ApuTriAmp','ApuTriStepLo','ApuTriStepHi','ApuNoiseAmp','ApuNoiseMode','ApuNoiseReload8')
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def put(name,value,n=1):
            data=value.to_bytes(n,'little') if isinstance(value,int) else value
            api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
        def get(name,n=1):return api.memory('SRAM',sym[name],n)
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        api.command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}');api.wait()
        sources=('nes_sound_1c','nes_sound_25','nes_sound_17',0x7000,0x8000,0x80ff)
        specs=[(source,channels,0,0) for source in sources for channels in range(16)]
        specs += [(0x7000,15,wait,paused) for wait,paused in ((5,0),(0,1),(5,1))]
        specs += [(None,15,0,0),('end',15,0,0)]
        specs=[(*spec,0) for spec in specs]
        specs += [(0x7000,15,0,0,1),(None,0,0,0,1),(0x7000,9,0,1,1)]
        for source,channels,wait,paused,music_due in specs:
            api.command(f'RUN_TO {sym["GameAudioTick"]//2}');api.wait()
            address=sym[source] if isinstance(source,str) and source!='end' else source if isinstance(source,int) else 0x7000 if source=='end' else 0
            if isinstance(source,int) or source=='end':
                data=bytes([0 if source=='end' else 5,(channels*7)&15])+bytes((i*13+31)&255 for i in range(16))
                for offset,value in enumerate(data):
                    p=(address+offset)&65535
                    physical=16064+p-0x8000 if p>>8==0x80 else 65536+p
                    api.command(f'WRITE_MEM SPIRAM {physical} {value}')
            for name,value in (('SpeechEnabled',0),('music_wait',0 if music_due else 200),('effect',address),('effect_wait',wait),('effect_mask',channels),('game_sfx',7),('game_music_frames',10)):
                put(name,value,2 if name in ('effect','game_music_frames') else 1)
            put('music',2,2);put('gauntlet_frontend',0)
            put('effect_state',bytes([0xa5]*8));put('music_state',bytes(range(16)))
            for name in outputs:put(name,0x33)
            api.command(f'WRITE_REG R24 {paused}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(source,channels,'ABI')
            end=int.from_bytes(get('effect',2),'little')
            cases.append((end==0,(end-address)&65535 if end else 0,get('effect_wait').hex(),get('effect_state',8).hex(),get('music_state',16).hex(),get('music_wait').hex(),get('music',2).hex(),get('game_sfx').hex(),get('game_music_frames',2).hex(),b''.join(get(name) for name in outputs).hex()))
            cycles.append(after['cycle']-before['cycle'])
        return cases,cycles
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old_cycles=capture(ROOT/'build/effect-decode/before','emulator-before')
after,new_cycles=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 scope='Complete GameAudioTick: flash effects, both SPI tags and tag boundary, all channel masks, waits, pause, absent/end effects, music/effect decoding together, mixer writes and return ABI')
(ROOT/'build/effect-decode/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
