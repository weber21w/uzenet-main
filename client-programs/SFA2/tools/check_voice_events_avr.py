"""Run semantic voice selection and meter audio through the actual AVR mixer.

Only the voice-bank identity is changed during AudioGameEvents; restore it
before gameplay resumes so this fixture does not need to reload fighter art.
"""
import hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api

R=Path(__file__).resolve().parents[1]
O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/audio-fifo'))
D=O/'voice-events';D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
meta=json.loads((O/'assets.json').read_text())
symbols={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
roster=json.loads((R/'assets/fighters.json').read_text())
ryu=next(i for i,f in enumerate(roster) if f['name']=='Ryu')
zangief=next(i for i,f in enumerate(roster) if f['name']=='Zangief')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
proc=None;api=None;report=dict(passed=False)
try:
    proc=subprocess.Popen([os.environ.get('CUZEBOX',str(R/'build/network-stack/emulator/cuzebox')),str(rom)],
        cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    for _ in range(150):
        try:api=Api(port,False);break
        except OSError:time.sleep(.1)
    assert api
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
    def write(name,*data):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,data)))
    def goto(name,timeout=45):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[name]//2}');api.wait(timeout)
    api.combat_boot(symbols);goto('walk_presented',180)
    # Current startup opens the title. Enter a real match so the permanent
    # voice directory and samples have been loaded into SPI RAM.
    for _ in range(300):
        if read('game_menu')==0 and read('walk_ready'):break
        if read('game_menu') in (1,2):
            api.command('SET_INPUT 0 8 8');api.frames(8)
            api.command('SET_INPUT 0 0 5000')
        api.frames(8)
    assert read('game_menu')==0 and read('walk_ready'),{n:read(n,k) for n,k in [('game_menu',1),('walk_ready',1),('game_prefight',2),('game_select_slot',1),('game_mode',1)]}
    write('game_mode',1);write('game_prefight',0,0);api.frames(200)
    results=[]
    cases=[(ryu,'super'),(ryu,'throw'),(zangief,'victory'),(zangief,'victory2'),(ryu,'meter_level')]
    cases += [(next(i for i,f in enumerate(roster) if f['name']==c['fighter']),c['event']) for c in meta['audio_sfx_clips'] if c.get('resident_extension')and not c.get('presentation_only')]
    for identity,event in cases:
        api.frames(150)
        assert not read('spiram_adpcm_sfx_active',2)
        goto('AudioGameEvents')
        player=read('game_player');write('game_player',identity)
        write('game_voice',255,255);write('game_sfx',0,0)
        wins_address=(symbols['game']+9)&4095 # Game.fighter[0].wins, verified Fighter layout.
        old_wins=None
        if event=='meter_level':
            write('game_meter_event',1)
            expected=next(c for c in meta['audio_sfx_clips'] if c['fighter']=='Misc' and c['source'].endswith('/super_level.wav'))
        else:
            e=meta['audio_voice_events'].index(event)
            expected=meta['audio_sfx_clips'][meta['audio_voice_ids'][identity][e]]
            if event in ('victory','victory2'):
                # Exercise the real wins==2 remap, not just direct event 12.
                old_wins=api.memory('SRAM',wins_address,1)[0]
                api.command(f'WRITE_MEM SRAM {wins_address} {2 if event=="victory2" else 1}')
                e=meta['audio_voice_events'].index('victory')
            write('game_voice',e,255)
        goto('AudioTick')
        if event!='meter_level':assert read('voice_request')==expected['id'],(event,read('voice_request'),expected,{n:read(n,k) for n,k in [('game_pause',1),('game_menu',1),('game_voice',2),('voice_request',2),('voice_priority',2),('voice_ttl',2),('game_player',1)]},api.memory('SPIRAM',meta['audio_voice_offset']+identity*len(meta['audio_voice_events']),len(meta['audio_voice_events'])).hex())
        write('game_player',player)
        if old_wins is not None:api.command(f'WRITE_MEM SRAM {wins_address} {old_wins}')
        goto('walk_presented')
        # A real victory first queues YOU WIN. Let it finish rather than
        # bypassing the announcer or injecting the alternate event directly.
        wait=0
        while read('audio_sfx_current')!=expected['id'] and wait<150:
            api.frames(1);wait+=1
        assert read('audio_sfx_current')==expected['id'],(event,read('audio_sfx_current'),expected)
        assert read('spiram_adpcm_sfx_active')
        extra={}
        if expected.get('sequence_parts'):
            api.frames(48)
            assert read('audio_sfx_current')==expected['id'] and read('spiram_adpcm_sfx_active')
            if 'audio_producer_cursors' in symbols:
                position=int.from_bytes(api.memory('SRAM',symbols['audio_producer_cursors']+6,3),'little')-expected['offset']
            else:position=read('sfx_pos',4)-expected['offset']
            assert position>expected['sequence_parts'][1]['start_sample']//4
            api.frames(65)
            assert not read('spiram_adpcm_sfx_active')
            extra=dict(second_phrase_active_after_fields=48,spi_bytes_read_at_second_phrase=position,finished_after_fields=113,announcer_wait_fields=wait)
        assert not read('audio_sfx_underruns',2) and not read('audio_music_underruns')
        results.append(dict(fighter=roster[identity]['name'],event=event,runtime_id=expected['id'],source=expected['source'],bytes=expected['bytes'],**extra))
    report.update(passed=True,events=results,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest(),
                  rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),audio_underruns=0,
                  hardware_tested=False,
                  emulator_sha256=hashlib.sha256(Path(os.environ.get('CUZEBOX',str(R/'build/network-stack/emulator/cuzebox'))).read_bytes()).hexdigest())
    print(json.dumps(report,indent=2))
finally:
    (O/'voice-event-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
