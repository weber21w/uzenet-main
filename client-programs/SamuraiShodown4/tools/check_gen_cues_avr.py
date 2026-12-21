"""Controller-driven Gen supers: real AVR/audio playback and combat stack probe."""
import hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/gen-cue-release'))
D=O/'gen-cues';D.mkdir(exist_ok=True);rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
m=json.loads((O/'assets.json').read_text());layout=json.loads((O/'gen-test-layout.json').read_text())
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
gen=5;startup=m['audio_voice_ids'][gen][8];follow=m['audio_voice_ids'][gen][14]
charge=next(c['id'] for c in m['audio_sfx_clips'] if c['fighter']=='Misc' and c['source'].endswith('/super_charge.wav'))
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
proc=None;api=None;report=dict(passed=False);cases=[]
try:
    proc=subprocess.Popen([os.environ.get('CUZEBOX',str(R/'build/network-stack/emulator/cuzebox')),str(rom)],cwd=D,
         stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    for _ in range(150):
        try:api=Api(port,False);break
        except OSError:time.sleep(.1)
    assert api
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
    def put(n,data):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,data)))
    def gameput(offset,data):api.command(f'WRITE_MEM SRAM {(sym["game"]+offset)&4095} '+' '.join(map(str,data)))
    def goto(n,timeout=45):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(timeout)
    api.combat_boot(sym);goto('walk_presented',180)
    for family,level,mode in [(0,1,'hit'),(0,2,'block'),(0,3,'far'),
                              (1,1,'hit'),(1,2,'block'),(1,3,'far'),
                              (2,1,'far'),(2,2,'far'),(2,3,'far')]:
        api.command('SET_INPUT 0 8 4');goto('GameReset')
        put('game_player',[6 if family==2 else gen]);put('game_opponent',[2]);put('game_mode',[1])
        api.command('SET_INPUT 0 0 4');api.command('SET_INPUT 1 0 4');api.command('STEP_INTO');api.frames(10);goto('walk_presented',180)
        while not read('walk_ready'):goto('walk_presented',180)
        put('game_prefight',[0,0]);put('presentation_mode',[0]);put('presentation_mask',[0]);api.frames(180)
        gameput(0,(0 if mode=='far' else 128).to_bytes(2,'little'))
        gameput(layout['fighter_bytes'],(368 if mode=='far' else 148).to_bytes(2,'little'))
        gameput(layout['super_offset'],[144,0]);put('game_meter_event',[0])
        api.command('STACK_PROBE CLEAR')
        api.command(f'SET_INPUT 1 {160 if mode=="block" else 0} 2000')
        press=[2,512,1024][level-1] if family==2 else sum([2,512,1024][:level])
        motion=[32,96,64|press] if family==2 else [32,96,64,32,96,64|press] if family else [32,160,128,32,160,128|press]
        for n,pad in enumerate(motion):
            api.command(f'SET_INPUT 0 {pad} 4');api.frames(3)
        api.command('SET_INPUT 0 0 2000')
        assert api.memory('SRAM',sym['game']+2,1)[0]==19,'Super motion was not accepted'
        # Motion entry spans video fields here; normalize its walking drift
        # before the active portion so it matches the native contact fixture.
        gameput(0,(0 if mode=='far' else 128).to_bytes(2,'little'))
        gameput(layout['fighter_bytes'],(368 if mode=='far' else 148).to_bytes(2,'little'))
        seen=[];last=None;charge_seen=False;blocked_seen=False
        defender_states=set();pads=set()
        expected=[m['audio_voice_ids'][6][1]] if family==2 else [follow] if family else [startup,follow]
        for field in range(340):
            api.frames(1);state=api.memory('SRAM',sym['game'],layout['game_bytes'])
            active=read('spiram_adpcm_sfx_active');current=read('audio_sfx_current');age=state[layout['age_offset']]
            blocked_seen|=state[layout['fighter_bytes']+2] in (6,13)
            defender_states.add(state[layout['fighter_bytes']+2]);pads.add(int.from_bytes(state[24:26],'little'))
            if active and current==charge:charge_seen=True
            live=current if active else None
            if live in expected and live!=last:
                seen.append(dict(id=live,age=age,field=field,state=state[2]))
            last=live
            if state[2]!=19 and len(seen)>=len(expected) and not active:break
        assert [v['id'] for v in seen]==expected,(family,level,mode,seen)
        if family!=2:assert charge_seen,(level,'charge not observed')
        if mode=='block' and not family:assert blocked_seen,('Guard control did not block a contact',read('game_mode'),sorted(defender_states),sorted(pads),state[layout['fighter_bytes']+layout['hp_offset']])
        hp=state[layout['fighter_bytes']+layout['hp_offset']]
        if mode=='hit' and not family:assert hp<144
        if mode=='far':assert hp==144
        start_age=18 if family==2 else (15 if level==1 else 19) if family else 19
        assert start_age<=seen[0]['age']<=start_age+2,(family,level,'startup age',seen)
        if not family:
            cue_age=[92,89,88][level-1]
            assert cue_age<=seen[1]['age']<=cue_age+2,(level,'follow-up age',seen)
        assert not read('audio_music_underruns') and not read('audio_sfx_underruns',2)
        stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(sym['__bss_end']&65535)
        assert stack['gap_bytes']>=32,stack
        cases.append(dict(family=family,level=level,mode=mode,onsets=seen,charge_before_voice=charge_seen,p2_inputs=sorted(pads),
            opponent_hp=hp,blocked_contact_observed=blocked_seen,stack=stack))
        print(cases[-1],flush=True)
    report.update(passed=True,cases=cases,minimum_tested_stack_gap=min(c['stack']['gap_bytes'] for c in cases),
        emulator_sha256=hashlib.sha256(Path(os.environ.get('CUZEBOX',str(R/'build/network-stack/emulator/cuzebox'))).read_bytes()).hexdigest(),
        keyboard_peripheral_disabled_for_fixture=bool(os.environ.get('SFA2_GEN_PAD_FIXTURE')),
        code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest(),
        rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),audio_underruns=0,hardware_tested=False)
finally:
    (O/'gen-cue-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
