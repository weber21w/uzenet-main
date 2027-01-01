"""Pad-driven native takeoff voices, silence and uninterrupted jump timing."""
import struct
from native_fixture import Scene
from source_movement import JUMP_VOICE_BASE,flight
from source_jump import callback_wakes


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    # Native ochar_voice_groups, independently pinned to the supplied EXE.
    roster=((1,3),(2,4),(3,0),(5,6),(6,None),(4,None),(7,1),(8,None))
    def val(n,p=0):return s.raw(n,2)[p]
    def count():return int.from_bytes(s.raw('audio_effects',2),'little')
    def pair(n,p,v):b=list(s.raw(n,2));b[p]=v;s.store(n,b)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,keys=0):
        run('mk_input_ready');pads=[0,0];pads[p]=keys
        s.store('mk_input_raw',struct.pack('<HH',*pads));run('mk_simulated')
    def quiet():
        s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0])
        s.store('sfx_left',bytes(4));s.store('queued_name',[255])
    def setup(f,p,mirror):
        reset(f,mirror);base=s.camera()>>16;points=[0,0]
        points[p]=(base+(240 if mirror else 80))<<16
        points[1-p]=points[p]+((-180 if mirror else 180)<<16)
        s.place_roots(points);s.face_players();s.store('mk_no_repell',[255])
        pair('mk_action',1-p,14);pair('mk_stun',1-p,250)
        yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));quiet()
    for f,group in roster:
        for p in (0,1):
            for direction in (0,-1,1):
                setup(f,p,bool(p));before=count()
                api.command('PROFILE CLEAR');api.command('PROFILE ON')
                keys=16|(64 if direction<0 else 128 if direction else 0)
                for entry in range(4):
                    field(p,keys)
                    if val('mk_native_jump',p):break
                else:raise AssertionError(('jump did not start',f,p,direction))
                expected=before+int(group is not None)
                assert count()==expected,(f,p,direction,'takeoff voice count',count(),expected)
                if group is not None:
                    assert val('audio_sfx_last')==JUMP_VOICE_BASE+group,(f,p,direction,'wrong voice')
                assert val('mk_movement_step',p)==1,'audio delayed first flight field'
                # Release the physical direction; it cannot steer or replay a
                # takeoff call. Retain all native flight/landing sleeps.
                path=flight();length=len(path);landing=3 if direction else 6
                for age in range(1,length+landing+1):
                    assert val('mk_movement_step',p)==age,(f,p,direction,age,'sleep changed')
                    y=struct.unpack('bb',s.raw('mk_native_y',2))[p]
                    assert y==(path[age-1]>>16 if age<=length else 0),(f,p,direction,age,'flight changed',y)
                    landed=int(age>length)
                    allowed=sum(w<age for w in callback_wakes(length)) if direction else 0
                    assert expected+landed<=count()<=expected+landed+allowed,(f,p,direction,age,'unexpected effect outside source callbacks')
                    if age==length+1:assert val('audio_sfx_last')==84,'native soft landing sample'
                    field()
                assert not val('mk_native_jump',p),(f,p,direction,'landing did not exit')
                api.command('PROFILE OFF')
                takeoffs=api.command(f'READ_PROFILE {symbols["NativeJumpStart"]//2} 1')['samples'][0]['hits']
                assert takeoffs==1,(f,p,direction,'takeoff/voice entry replayed',takeoffs)
                cases.append(dict(fighter=f,player=p,direction=direction,entry_fields=entry+1,
                    voice=JUMP_VOICE_BASE+group if group is not None else None,flight_fields=length,landing_fields=landing))
        print('Native jump voice/silence and unchanged flight passed:',f,flush=True)
    # A cyborg's absent voice must leave an existing effect alone. An audible
    # jumper uses the spare lane while an actual announcer is speaking.
    for f,group in roster:
        for p in (0,1):
            setup(f,p,bool(p));s.store('audio_sfx_request',[65]);field()
            assert val('audio_sfx_current')==65 and val('spiram_adpcm_sfx_active')
            before=count();field(p,16)
            assert val('mk_native_jump',p) and val('mk_movement_step',p)==1
            assert val('audio_sfx_current')==65 and val('spiram_adpcm_sfx_active'),'jump replaced Fight'
            assert count()==before+int(group is not None)
            if group is not None:assert val('audio_sfx_current',1)==JUMP_VOICE_BASE+group
            cases.append(dict(fighter=f,player=p,test='Fight survives audible or silent jump entry'))
    for f,group in roster:
        if group is not None:continue
        for p in (0,1):
            setup(f,p,bool(p));forward=64 if p else 128
            field(p,forward|1024)
            assert val('mk_running',p) and val('audio_sfx_current',p)==80 and val('spiram_adpcm_sfx_active',p)
            before=count();field(p,forward|16)
            assert val('mk_native_jump',p) and not val('mk_running',p),'Run did not transfer to angle jump'
            assert count()==before and val('audio_sfx_current',p)==80 and val('spiram_adpcm_sfx_active',p),'silent robot takeoff cancelled the existing Run voice'
            cases.append(dict(fighter=f,player=p,test='silent Run-to-jump transfer preserves the active Run voice'))
    return dict(passed=True,cases=cases,scope='48 full physical-input jump/landing traces, 16 announcer-priority cases and six active Run-to-jump transfers; native entry voices, silent robot group, one soft landing callback and unchanged flight. The takeoff entry executes exactly once; idle-lane flip callbacks have their own exact-wake and takeover checks.')
