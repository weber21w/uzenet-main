"""Exercise real controller menu navigation and ADPCM output, not video FPS."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'audio-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe');copy_fixture(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,format="ADPCM4 + 2 x ADPCM2",rom_sha256=hashlib.sha256((OUT/'MORTALK1.UZE').read_bytes()).hexdigest())
try:
    proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    def read(n,size=1):return api.memory('SRAM',sym[n],size)
    def number(n,size=1):return int.from_bytes(read(n,size),'little')
    def write(n,v,size=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(size,'little'))))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
    def press(mask,player=0,frames=10):
        api.command(f'SET_INPUT {player} {mask} 4');api.frames(frames);api.command(f'CLEAR_INPUT {player}');api.frames(5)
    run('mk_front_ready');api.frames(120)
    assert number('mk_audio_underflows')==0,'Frontend ADPCM starved'
    audio_base=json.loads((OUT/'audio.json').read_text())['base']
    resident=json.loads((OUT/'audio.json').read_text())['resident_bytes']
    assert api.memory('SPIRAM',audio_base,resident)==(OUT/'AUDIO.DAT').read_bytes()[:resident]
    # Inject after a complete menu iteration, not midway through input handling.
    run('mk_front_presented');write('mk_front_state',4);run('mk_presented');api.fight_ready(sym);api.frames(8);write('mk_audio_underflows',0)
    meta=json.loads((OUT/'audio.json').read_text());bank=(OUT/'AUDIO.DAT').read_bytes()
    def check_queue():
        head=number('audio_music_head');tail=number('audio_music_tail');count=(head-tail)%192
        ring=read('audio_music_ring',192);pos=number('music_pos',4)
        # Producer can already be on the next segment while the ring drains.
        segment=meta['segments'][number('producer_segment')]
        consumed=pos-segment['address']
        if count<=consumed:
            assert bytes(ring[(tail+i)%192] for i in range(count))==api.memory('SPIRAM',pos-count,count)
        assert number('mk_audio_underflows')==0
        return count
    def check_loop(ident):
        first,end,loop=meta['tracks'][ident];last=end-1;seg=meta['segments'][last]
        write('producer_segment',last);write('music_pos',seg['address']+seg['quads']*4-40,4);write('music_left',40,4)
        before=number('audio_boundaries',2);api.frames(8)
        assert number('producer_segment')==loop and number('audio_boundaries',2)>before
        assert number('mk_audio_underflows')==0
    def check_front_music(name):
        ident=next(i for i,c in enumerate(meta['clips']) if c['name']==name)
        for field in range(120):
            assert number('mk_audio_underflows')==0,('menu audio',name,field,number('mk_front_tick',2),number('audio_music_underruns'),list(read('audio_sfx_underruns',2)))
            api.frames(1)
        assert number('mk_music')==ident
        check_queue();check_loop(ident)
    api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_SCOPE ENABLE')
    checks=[]
    for stage in range(3):
        write('mk_stage',stage);run('mk_presented');run('mk_presented');api.frames(100)
        assert number('mk_music')==stage and number('mk_loaded_music')==stage
        clip=meta['clips'][stage];disk=clip['disk_offset']
        assert api.memory('SPIRAM',meta['music_slot'],clip['bytes'])==bank[disk:disk+clip['bytes']]
        count=check_queue();check_loop(stage)
        checks.append(dict(stage=stage,queue_bytes=count,loop_verified=True,resident_bank_verified=True))
    api.command('AUDIO_DEBUG CLEAR');api.frames(60)
    trace=api.command('AUDIO_DEBUG READ');values=[e['value'] for e in trace['events']]
    assert values and 0<min(values)<max(values)<255,'PWM silent/clipping'
    (OUT/'audio-debug.json').write_text(json.dumps(trace,indent=2))
    press(8);assert number('mk_paused')==1
    # Compare the cached pause mask with the original exported mask, pixel for
    # pixel, including selected text and cursor. No screenshot heuristics.
    import re
    header=(OUT/'audio_assets.h').read_text()
    def mask_values(name):return bytes(map(int,re.search(name+r'[^=]*=\{([^}]+)\}',header)[1].split(',')))
    ids=mask_values('mk_pause_row_ids');masks=mask_values('mk_pause_rows')
    palette=read('walk_palette',16)
    white=max(range(16),key=lambda i:(palette[i]&7)+((palette[i]>>3)&7)+(palette[i]>>6)*2)
    red=max(range(16),key=lambda i:(palette[i]&7)*4+31-((palette[i]>>3)&7)-(palette[i]>>6)*2)
    for y in range(64):
        pixels=[]
        for x in range(128):
            on=masks[ids[y]*16+x//8]&(128>>(x&7)) or (6<=x<=10 and 22<=y<=26)
            pixels.append(1 if bool(on) ^ (19<=y<31) else 15)
        expected=bytes(pixels[x]*16+pixels[x+1] for x in range(0,128,2))
        assert api.memory('SPIRAM',63*65536+(y+32)*80+8,64)==expected,('pause mask',y)
    report['pause_cache_pixels']=8192
    frozen=read('mk_presentations',2)+read('mk_stage_shown',2)+read('mk_x',2)+read('sample',2)
    api.frames(120)
    assert frozen==read('mk_presentations',2)+read('mk_stage_shown',2)+read('mk_x',2)+read('sample',2),'Pause advances simulation'
    assert number('mk_audio_underflows')==0 and number('walk_missed')==0
    api.screenshot(OUT/'pause-menu.bmp')
    press(256);assert number('mk_paused')==0,'BACK did not resume'
    press(8,player=1);assert number('mk_paused')==1
    press(1,player=1);assert number('mk_paused')==0,'P2 B did not resume'
    press(8);press(32);assert number('mk_pause_choice')==1
    api.command('SET_INPUT 0 256 4');run('mk_front_ready')
    assert number('mk_front_state')==2,'CHARACTER SELECT wrong destination'
    api.command('CLEAR_INPUT 0');check_front_music('select')
    api.command('CLEAR_INPUT 0');api.frames(8);press(256);assert number('mk_front_state')==3
    api.command('SET_INPUT 1 256 4');run('mk_presented');api.command('CLEAR_INPUT 1');api.frames(12)
    press(8);press(32);press(32);assert number('mk_pause_choice')==2
    api.command('SET_INPUT 0 256 4');run('mk_front_ready');api.command('CLEAR_INPUT 0')
    assert number('mk_front_state')==1,'QUIT wrong destination'
    api.frames(8);assert number('mk_front_state')==1,'Held confirm leaked into title'
    check_front_music('title')
    # SFA2's event request interface exercises every effect on its normal lane.
    # Combat-only cues reuse menu-music space and load at normal match entry.
    write('mk_title_choice',1);press(256);run('mk_front_presented');run('mk_front_presented');assert number('mk_front_state')==2
    press(256);assert number('mk_front_state')==3,('combat audio selection',number('mk_front_state'),number('mk_select_ready'),number('mk_game_mode'))
    api.command('SET_INPUT 1 256 4');run('mk_presented');api.command('CLEAR_INPUT 1');api.fight_ready(sym);write('mk_game_mode',1)
    effects=[]
    for ident,clip in enumerate(meta['clips']):
        if clip['kind']!='sfx':continue
        write('audio_sfx_request',ident);api.frames(2)
        lane=0 if 11<=ident<29 or ident==44 else 1
        assert read('audio_sfx_current',2)[lane]==ident
        api.command('AUDIO_DEBUG CLEAR');api.frames(4)
        head=read('audio_sfx_head',2)[lane];tail=read('audio_sfx_tail',2)[lane];count=(head-tail)%96
        ring=read('audio_sfx_ring',192)[lane*96:(lane+1)*96];pos=int.from_bytes(read('sfx_pos',8)[lane*4:lane*4+4],'little')
        assert bytes(ring[(tail+i)%96] for i in range(count))==api.memory('SPIRAM',pos-count,count)
        values_sfx=[e['value'] for e in api.command('AUDIO_DEBUG READ')['events']]
        api.frames(int(clip['seconds']*61)+8)
        assert read('spiram_adpcm_sfx_active',2)[lane]==0
        assert int.from_bytes(read('sfx_pos',8)[lane*4:lane*4+4],'little')==clip['offset']+clip['bytes']
        assert number('mk_audio_underflows')==0
        effects.append(dict(name=clip['name'],lane=lane,queued_bytes=count))
    # Voice and UI effect coexist without restarting or stealing the voice lane.
    write('audio_sfx_request',18);api.frames(3)
    voice_pos=int.from_bytes(read('sfx_pos',8)[:4],'little')
    write('audio_sfx_request',6);api.frames(3)
    assert all(read('spiram_adpcm_sfx_active',2))
    assert read('audio_sfx_current',2)==bytes([18,6])
    assert int.from_bytes(read('sfx_pos',8)[:4],'little')>voice_pos
    api.frames(150)
    press(8);press(32);press(32);api.command('SET_INPUT 0 256 4');run('mk_front_ready');api.command('CLEAR_INPUT 0');api.frames(8)
    press(256);assert number('mk_front_state')==2
    # Read the values the mixer writes to the audio output. The emulator's own
    # playback scope only fills in real time and reads silence on a busy machine.
    api.command('AUDIO_DEBUG CLEAR');api.frames(120)
    menu=[e['value'] for e in api.command('AUDIO_DEBUG READ')['events']];scope=dict(kind='output register',count=len(menu),min=min(menu),max=max(menu))
    assert scope['max']-scope['min']>8,('Menu music silent after a second quit',scope)
    report.update(passed=True,tracks=checks,effects=effects,pwm=dict(samples=len(values),minimum=min(values),maximum=max(values)),audio_output={k:v for k,v in scope.items() if k!='samples'},pause_freezes_simulation=True,both_controllers=True,back_resumes=True,character_select_reloads=True,quit_to_title=True,adpcm_underflows=0,two_independent_effect_lanes=True,missed_video_deadlines=number('walk_missed'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/'audio-menu-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
