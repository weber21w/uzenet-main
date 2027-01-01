"""Once-only soft landing sound at the shared controlled-flight handoff."""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir

def exercise(api,symbols,reset):
    s=Scene(api,symbols);data=json.loads((asset_dir()/'actions.json').read_text())['fighters'];cases=[]
    def val(n,p=0):return s.raw(n,2)[p]
    def pair(n,p,v):b=list(s.raw(n,2));b[p]=v&255;s.store(n,b)
    def count():return int.from_bytes(s.raw('audio_effects',2),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(keys=(0,0)):
        run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def quiet():
        s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255])
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        for p in (0,1):
            for kind in range(4):
                reset(f,bool(p));t=1-p;base=s.camera()>>16;points=[0,0]
                points[p]=(base+(210 if p else 100))<<16;points[t]=points[p]+(-50 if p else 50)*65536
                s.place_roots(points);s.face_players();s.store('mk_no_repell',[255])
                pair('mk_action',p,8+(kind&1));pair('mk_action_tick',p,7);pair('mk_stance',p,4);pair('mk_launch_height',p,16)
                pair('jump_dx',p,(-24 if p else 24) if kind>=2 else 0);field()
                assert val('mk_skill_step',p)==1 and val('mk_hit_latched',p),'air contact fixture'
                # Isolate the attacker's landing from the victim's fall thud.
                pair('mk_action',t,14);pair('mk_reaction',t,0);pair('mk_stun',t,250)
                pair('mk_react_pending',t,0);pair('react_edge',t,0);pair('mk_prop_ready',t,0)
                pair('mk_launch_height',t,180);pair('mk_jump_height',t,0)
                yy=list(struct.unpack('<hh',s.raw('mk_prop_y',4)));yy[t]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy))
                r=data[slot]['programs'][data[slot]['air'][kind]]
                pair('mk_action_tick',p,r['landing']-bool(r['flags']&1));quiet();before=count();field()
                assert val('mk_native_jump',p) and val('mk_movement_step',p)==41,'native landing handoff'
                assert count()==before+1 and val('audio_sfx_last')==84,(f,p,kind,'soft landing callback')
                for _ in range(7):field()
                assert count()==before+1,(f,p,kind,'repeated landing sound')
                cases.append(dict(fighter=f,player=p,kind=kind,source_landing=r['landing'],sound=84))
        print('Controlled air-contact landing sound passed:',f,flush=True)
    for p in (0,1):
        for angle in (False,True):
            reset(1,bool(p));t=1-p;pair('mk_action',t,14);pair('mk_stun',t,250);pair('mk_launch_height',t,180)
            pair('mk_native_jump',p,1);pair('mk_jump_fields',p,40);pair('mk_movement_step',p,39)
            pair('mk_stance',p,4);pair('jump_dx',p,24 if angle else 0);quiet()
            s.store('audio_sfx_request',[65]);field()
            assert val('audio_sfx_current')==65 and val('spiram_adpcm_sfx_active')
            before=count();field()
            assert val('mk_movement_step',p)==41 and count()==before+1+int(angle) and val('audio_sfx_last')==84
            assert val('audio_sfx_current')==65 and val('spiram_adpcm_sfx_active'),'landing cut off Fight'
            assert val('audio_sfx_current',1)==84 and val('spiram_adpcm_sfx_active',1)
            cases.append(dict(test='Fight survives soft landing',player=p,angle=angle))
    return dict(passed=True,cases=cases,scope='64 controlled air-contact handoffs and four announcer-priority landings; all fighters/pads/four air attack kinds; sample84 exactly once, no replay through the native landing tail. Natural jump traces run separately.')
