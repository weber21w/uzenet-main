"""Actual AVR Kano air throw against the independently recovered MKSLAM wakes."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_air_slam import model,eligible


def exercise(api,symbols,reset,smoke=False,edges=False,voices=False):
    out=asset_dir();s=Scene(api,symbols);meta=json.loads((out/'air-slam.json').read_text());cases=[]
    roster=(1,2,3,5,6,4,7,8)
    names=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');fighters=[Fighter(d.get(f'{n}/{n}.BIN'),e) for n in names[:8 if voices else 6]];d.file.close()
    if voices:
        from source_wasted_audio import audio,VOICE_BASE
        helpers=[address for name,address in symbols.items() if name.startswith('WastedVoice')]
        assert len(helpers)==1,'Expected actual native victim voice helper'
        def voice_hits():return api.command(f'READ_PROFILE {helpers[0]//2} 1')['samples'][0]['hits']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0):keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0):ready();sim(p,key)
    def setup(p,vi,face,first,fraction):
        reset(1,face);ready();t=1-p;f=[1,1];f[t]=roster[vi];s.store('mk_fighter',f);s.store('mk_roster',f)
        s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[p if first else t]);s.store('mk_no_repell',[255])
        base=s.camera()>>16;points=[0,0];points[p]=((base+160)<<16)+12345;points[t]=points[p]+(-40 if face else 40)*65536+30000;s.place_roots(points);s.face_players()
        for q in (0,1):pair('mk_native_jump',q,1);pair('mk_stance',q,4);pair('mk_native_y',q,(-60 if q==p else -50)&255);pair('mk_jump_fields',q,40);pair('mk_movement_step',q,0);words('mk_jump_fraction',q,fraction if q==p else 63001)
        s.store('__bss_end',[165]*16);return points
    for vi in (() if edges else (1,) if smoke else range(len(fighters))):
      for p in ((0,) if smoke else (0,1)):
       for face in ((False,) if smoke else (False,True)):
        first=(p==0);fraction=65535 if face else 12345;points=setup(p,vi,face,first,fraction)
        reference=model(fighters[0],fighters[vi],y=-60*65536+fraction,face=face,owner_first=first,x=points[p])
        if voices:
            s.store('spiram_adpcm_sfx_active',[0,0])
            api.command('PROFILE CLEAR');api.command('PROFILE ON')
        sim(p,2048)
        assert val('mk_action',p)==12 and val('mk_strike_kind',p)==17,('native air-throw command rejected',p,vi,face)
        for n,row in enumerate(reference['fields']):
            if n:field(p)
            if voices:
                expected_calls=int(n>=reference['first_land'])
                assert voice_hits()==expected_calls,(p,vi,face,n,'Native air-bounce voice timing',voice_hits(),expected_calls)
                if n==reference['first_land']:
                    group=audio()['groups'][vi]
                    published=raw('audio_sfx_current')[p]
                    assert published in (VOICE_BASE+group*2,VOICE_BASE+group*2+1),(p,vi,face,n,'Native first-impact clip',published)
            if n<reference['owner_end']:
                q=(word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
                if n>=reference['owner_landing']:q=word('mk_jump_fraction',p)
                assert q==row['owner_post_y'],(p,vi,face,n,'owner16.16 Y',q,row['owner_post_y'])
                expected=meta['atlas_ids'][0][hex(row['owner_pose'])]
                assert word('mk_dispatch_pose',p)==expected,(p,vi,face,n,'owner image',word('mk_dispatch_pose',p),expected)
            assert s.q16(p)+(48<<16)==points[p],(n,'air-throw owner X moved')
            if n<reference['victim_end']:
                assert s.q16(1-p)+(48<<16)==row['victim_post_x'],(p,vi,face,n,'native victim16.16 X',s.q16(1-p)+(48<<16),row['victim_post_x'])
                q=(word('mk_prop_y',1-p,True)<<16)+word('mk_jump_fraction',1-p)
                assert q==row['victim_post_y'],(p,vi,face,n,'victim16.16 Y',q,row['victim_post_y'],val('mk_action',1-p),val('mk_strike_kind',1-p))
                expected=meta['atlas_ids'][vi][hex(row['victim_pose'])]
                assert word('mk_dispatch_pose',1-p)==expected,(p,vi,face,n,'victim image/cursor',word('mk_dispatch_pose',1-p),expected)
                assert val('mk_dispatch_face',1-p)==row['victim_face'],'air throw changed captured victim image facing'
            expected_damage=(16*100+83)//166 if n>=reference['first_land'] else 0
            assert word('mk_damage',1-p)==expected_damage,(n,'air-throw damage timing/amount',word('mk_damage',1-p),expected_damage)
            assert word('mk_hits',p)==int(n>=reference['first_land']),'air throw hit counter changed outside impact'
        assert raw('__bss_end',16)==bytes([165])*16,'air throw stack guard overwritten during this pairing'
        if voices:api.command('PROFILE OFF')
        cases.append(dict(test='complete native capture, independent fall/bounce and recovery',player=p,victim=vi,face=face,owner_first=first,fraction=fraction,owner_landing=reference['owner_landing'],first_impact=reference['first_land'],second_landing=reference['second_land']))
        if voices:cases[-1].update(native_voice_requests=1,voice_at_first_impact_only=True,victim_fighter=roster[vi])
        print('Native air slam passed',p,vi,face,flush=True)
    if edges:
        samples=[(-132,-154,40),(-133,-154,40),(-134,-154,40),(-160,-152,40),(-160,-153,40),(-160,-154,40),
            (-133,-201,40),(-133,-202,40),(-222,-154,40),(-223,-154,40),(-160,-160,64),(-160,-160,65)]
        for p in (0,1):
          for face in (False,True):
            for own,other,gap in samples:
                points=setup(p,1,face,True,65535);t=1-p
                pair('mk_native_y',p,own+fighters[0].ground);pair('mk_native_y',t,other+fighters[1].ground)
                points[t]=points[p]+(-gap if face else gap)*65536+30000;s.place_roots(points);s.face_players()
                sim(p,2048);accepted=val('mk_action',p)==12 and val('mk_strike_kind',p)==17
                assert accepted==eligible(own,other,gap),(p,face,own,other,gap,'air grab native integer predicate',accepted)
                cases.append(dict(test='inclusive owner height/range and exclusive victim-height boundary',player=p,face=face,owner_y=own,victim_y=other,gap=gap))
        for extra in (1,2,256,512,1024):
            setup(0,1,False,True,12345);sim(0,2048|extra)
            assert val('mk_action')==12 and val('mk_strike_kind')==17,'air grab applied a nonexistent legal-button mask'
            cases.append(dict(test='native Block handler accepts other held buttons',extra=extra))
        setup(0,1,False,True,12345);words('previous',0,512);words('previous2',0,512);sim(0,2048)
        assert not(val('mk_action')==12 and val('mk_strike_kind')==17),'held Block retriggered air grab'
        cases.append(dict(test='held Block requires a new accepted close'))
        setup(0,1,False,True,12345);pair('mk_reaction',1,38);pair('mk_action',1,4);words('mk_prop_y',1,-50)
        # Give the injected native reaction its actual descriptor; its next
        # process visit must remain valid after the predicate rejects it.
        reactions=json.loads((out/'reactions.json').read_text())['fighters'][1]
        bank=(out/'MK.DAT').read_bytes();s.store('react_rule',raw('react_rule',8)+bank[reactions['reaction_directory']+74*8:reactions['reaction_directory']+75*8])
        sim(0,2048);assert not(val('mk_action')==12 and val('mk_strike_kind')==17),'air grab accepted ACT_REACT_FLIPK'
        cases.append(dict(test='native flip-kick reaction exclusion'))
    assert raw('__bss_end',16)==bytes([165])*16,'air throw stack guard overwritten'
    return dict(passed=True,cases=cases)
