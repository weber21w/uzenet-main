"""Native run callbacks and two-lane priorities on the actual linked AVR.

Expected cursor events come from supplied character animation commands; sample
groups are independently pinned to retail WESS tables by source tests.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene
from native_picture import asset_dir
from psx_assets import Disc,Fighter
from source_run import script,audio,RUN_RATES,RUN_VOICE_BASE,FOOTSTEP_BASE

def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir();cases=[]
    d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    try:
        exe=d.get('MK3.EXE')
        scripts=[script(Fighter(d.get(n+'/'+n+'.BIN'),exe)) for n in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')]
    finally:d.file.close()
    native=json.loads((out/'reactions.json').read_text())['fighters'];groups=audio()['groups']
    def raw(n,size=2):return s.raw(n,size)
    def val(n,p=0):return raw(n)[p]
    def word(n):return int.from_bytes(raw(n,2),'little')
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def quiet():
        s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255])
    def setup(f,p,mirror):
        reset(f,mirror);base=s.camera()>>16;points=[0,0];points[p]=(base+(240 if mirror else 60))<<16;points[1-p]=points[p]+((-180 if mirror else 180)<<16)
        s.place_roots(points);s.face_players();s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[1-p]);pair('mk_action',1-p,14);pair('mk_stun',1-p,250)
        yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));quiet()
        return 64 if mirror else 128
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        r=scripts[slot];rate=RUN_RATES[slot]
        for p in (0,1):
            mirror=bool(p);forward=setup(f,p,mirror);before=word('audio_effects');field(p,forward|1024)
            assert word('audio_effects')==before+1 and val('audio_sfx_last')==RUN_VOICE_BASE+groups[slot],('run entry voice',f,p)
            assert val('mk_run_tick',p)==0
            cursor=0;events=[]
            for wake in range(1,50):
                quiet();before=word('audio_effects');field(p,forward)
                step=(wake-1)%rate==0 and cursor in r['footsteps']
                assert word('audio_effects')==before+int(step),(f,p,wake,'footstep callback count',cursor)
                if step:
                    assert FOOTSTEP_BASE<=val('audio_sfx_last')<FOOTSTEP_BASE+4,(f,p,wake,'native footstep sample')
                    events.append(wake)
                if wake<=48:
                    expected=native[slot]['frames'].index(r['frames'][cursor])
                    actual=struct.unpack('<HH',raw('mk_dispatch_pose',4))[p]
                    assert actual==expected,(f,p,wake,'cached run image',actual,expected)
                if wake%rate==0:
                    cursor+=1
                    if cursor==len(r['frames']):cursor=r['loop_start']
            assert not val('mk_running',p),'run audio changed exhaustion wake'
            cases.append(dict(fighter=f,player=p,mirror=mirror,fields=50,voice=RUN_VOICE_BASE+groups[slot],footsteps=events))
        print('Native run voice, pictures and cursor footsteps passed:',f,flush=True)
    # Real sample publication, with an actual second announcement queued.
    setup(1,0,False);s.store('audio_sfx_request',[70]);field()
    assert val('audio_sfx_current')==70 and val('spiram_adpcm_sfx_active')
    before=word('audio_effects');s.store('audio_sfx_request',[28]);field()
    assert val('audio_sfx_current')==70 and val('queued_name')==28 and word('audio_effects')==before,'flawless cut off Smoke wins'
    s.store('audio_sfx_request',[8]);field()
    assert val('audio_sfx_current')==70 and val('audio_sfx_current',1)==8 and val('queued_name')==28,'impact replaced the announcer'
    for age in range(240):
        field()
        if val('audio_sfx_current')==28 and val('spiram_adpcm_sfx_active'):break
    else:raise AssertionError('queued flawless never followed Smoke wins')
    assert val('queued_name')==255
    cases.append(dict(test='Smoke wins finishes before queued flawless while impact uses second lane',wait_fields=age+1))
    for p in (0,1):
        forward=setup(1,p,False);s.store('audio_sfx_request',[65]);field()
        field(p,forward|1024)
        assert val('audio_sfx_current')==65 and val('audio_sfx_current',1)==RUN_VOICE_BASE+groups[0],'run voice interrupted Fight'
        pair('mk_run_tick',p,12);before=word('audio_effects');field(p,forward)
        assert word('audio_effects')==before,'footstep interrupted two occupied lanes'
        s.store('spiram_adpcm_sfx_active',[0,1]);s.store('spiram_adpcm_sfx_volume',[0,192]);pair('mk_run_tick',p,27);before=word('audio_effects');field(p,forward)
        assert word('audio_effects')==before+1 and FOOTSTEP_BASE<=val('audio_sfx_current')<FOOTSTEP_BASE+4
        assert val('audio_sfx_current',1)==RUN_VOICE_BASE+groups[0],'footstep replaced active run voice despite free lane'
        cases.append(dict(test='Fight protected; busy footsteps dropped and free lane reused',player=p))
    return dict(passed=True,cases=cases,scope='16 full native run traces plus real announcer queue and footstep-priority playback; 60Hz logic, independent display.')
