"""Accepted air strikes, held inputs and live effect priority on the AVR ROM.

The existing local group0 samples are reused; robot group5 stays silent.
Whooshes requested by the same native routines remain separate work.
"""
import struct
from native_fixture import Scene
from source_quick_audio import ROSTER,voice_base


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def val(n,p=0):return s.raw(n,p+1)[p]
    def word(n):return int.from_bytes(s.raw(n,2),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');pads=[0,0];pads[p]=key;s.store('mk_input_raw',struct.pack('<HH',*pads));run('mk_simulated')
    def quiet():
        s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255]);s.store('audio_sfx_request',[255])
    def setup(f,p,direction):
        reset(f,bool(p));base=s.camera()>>16;points=[0,0];points[p]=(base+160)<<16;points[1-p]=(base+(360 if not p else -40))<<16
        s.place_roots(points);s.face_players();s.store('mk_no_repell',[255]);state=[0,0];state[1-p]=14;s.store('mk_action',state);state[1-p]=250;s.store('mk_stun',state);yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));quiet()
        keys=16|(64 if direction<0 else 128 if direction else 0)
        for _ in range(4):
            field(p,keys)
            if val('mk_native_jump',p):break
        else:raise AssertionError(('jump not accepted',f,p,direction))
        assert val('mk_movement_step',p)==1
        field();field();assert val('mk_movement_step',p)==3
        quiet()
    for f in ROSTER:
        voice=voice_base(f,0)
        for p in (0,1):
            for direction in (-1,0,1):
                for button in (2,1,512,256):
                    setup(f,p,direction);before=word('audio_effects');field(p,button)
                    expected=8 if button in (2,1) else 9
                    assert val('mk_action',p)==expected,(f,p,direction,button,'air attack not accepted')
                    assert (word('audio_effects')-before)&65535==int(voice!=255),(f,p,direction,button,'entry voice missing or duplicated')
                    if voice!=255:assert val('audio_sfx_current',1) in (voice,voice+1) and val('spiram_adpcm_sfx_active',1),(f,p,direction,button,'wrong source voice group')
                    before=word('audio_effects');field(p,button);field(p,button)
                    assert word('audio_effects')==before,(f,p,direction,button,'held air input retriggered voice')
                    cases.append(dict(fighter=f,player=p,direction=direction,button=button,voice_base=voice,test='accepted air entry and held-input silence'))
        print('Air quick voice groups and held-input silence passed:',f,flush=True)
    # Real clip requests establish priority. A voice may use a free lane,
    # but must yield when an announcer plus an impact occupy both lanes.
    for p in (0,1):
        for busy in (False,True):
            setup(1,p,0)
            if busy:s.store('audio_sfx_request',[65]);field()
            s.store('audio_sfx_request',[7]);field();assert val('spiram_adpcm_sfx_active',1) and val('audio_sfx_current',1)==7
            old=s.raw('audio_sfx_current',2);before=word('audio_effects');field(p,512)
            assert val('mk_action',p)==9
            assert val('audio_sfx_current',1)==7,'air voice replaced an impact'
            if busy:assert s.raw('audio_sfx_current',2)==old and word('audio_effects')==before,'air voice replaced the announcer/impact pair'
            else:assert val('audio_sfx_current',0) in (101,102) and word('audio_effects')==before+1,'free voice lane was not used'
            cases.append(dict(player=p,both_lanes_busy=busy,test='existing impact/announcer priority'))
    return dict(passed=True,cases=cases,scope='192 actual accepted ordinary air attacks: all eight fighters, both players, all three directions and four face buttons; held-input silence and four real impact/announcer priority cases. Existing native group0 clips reused; voice variation and effect-lane capacity remain adapted. Ordinary attack whooshes are separate work.')
